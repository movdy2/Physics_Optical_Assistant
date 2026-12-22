#include "ScientificKeyboard.h"
#include "Components.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "ThemeManager.h"
#include "ui_ScientificKeyboard.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStyle>
#include <QTextCursor>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <numeric>
#include <utility>

namespace phy104 {

qsizetype ScientificKeyboard::caretOffset(const QString& latex) {
    qsizetype i = latex.indexOf("{}");
    if (i >= 0) return i + 1;
    i = latex.indexOf("()");
    if (i >= 0) return i + 1;
    i = latex.indexOf("\\right|");
    if (i >= 0) return i;
    return latex.size();
}

ScientificKeyboard::ScientificKeyboard(std::vector<ScientificPage> pages, QWidget* parent)
    : QFrame(parent), m_pages(std::move(pages)) {
    // Keep the keypad focused on PHY104 essentials; the Variables tab is curated in the content database.
    // Equation Lab's extracted variable list remains separate and equation-specific.
    const QStringList categories{"Greek symbols", "Math operators", "Functions", "Variables"};
    std::vector<ScientificPage> calculatorPages;
    for (const QString& category : categories) {
        const auto page = std::find_if(m_pages.begin(), m_pages.end(), [&category](const ScientificPage& candidate) {
            return QString::fromStdString(candidate.name) == category;
        });
        if (page == m_pages.end()) { calculatorPages.clear(); break; }
        calculatorPages.push_back(*page);
    }
    if (calculatorPages.size() == static_cast<std::size_t>(categories.size())) m_pages = std::move(calculatorPages);
    Ui::ScientificKeyboard form;
    form.setupUi(this);
    setObjectName("sciKeyboard");
    setFocusPolicy(Qt::StrongFocus);
    auto* close = form.keyClose;
    close->setAccessibleName(QStringLiteral("Close (Esc)"));
    form.keyAngleMode->setObjectName("caption");
    m_display = form.lcdKeyDisplay;
    m_caption = form.lcdCaption;
    m_caption->setObjectName("lcdCaption");
    LanguageManager::setVerbatim(m_display);                 // the keys pressed so far, not a sentence

    QStringList names;
    for (const auto& p : m_pages) names << QString::fromStdString(p.name);
    m_tabs = new ModeTabs(names);
    m_tabs->setObjectName("scientificKeyboardCategories");
    form.categoryTabsLayout->addWidget(m_tabs);

    m_stack = form.keyPagesStack;
    m_stack->setMinimumHeight(0);
    m_stack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    for (const ScientificPage& page : m_pages) {
        const bool roomyKeys = page.rows.size() > 2;
        int gridColumns = 10;
        for (const auto& row : page.rows) {
            const int rowKeyCount = static_cast<int>(std::count_if(row.cbegin(), row.cend(), [](const ScientificKey& key) {
                return key.control.empty();
            }));
            if (rowKeyCount == 0) continue;
            const int candidateColumns = std::lcm(gridColumns, rowKeyCount);
            if (candidateColumns <= 30) gridColumns = candidateColumns;
        }

        auto* pageContents = new QWidget;
        auto* grid = new QGridLayout(pageContents);
        grid->setContentsMargins(
            0, 0,
            0, 0);
        grid->setSpacing(ThemeManager::space(roomyKeys ? UiSpace::Compact : UiSpace::Tight));
        const bool useLatex = page.name == "Variables";
        for (std::size_t r = 0; r < page.rows.size(); ++r) {
            const auto& row = page.rows[r];
            const int rowKeyCount = static_cast<int>(std::count_if(row.cbegin(), row.cend(), [](const ScientificKey& key) {
                return key.control.empty();
            }));
            if (rowKeyCount == 0) continue;
            const int columnSpan = rowKeyCount < gridColumns ? std::max(1, gridColumns / rowKeyCount) : 1;
            const int occupiedColumns = rowKeyCount * columnSpan;
            int column = (gridColumns - occupiedColumns) / 2;
            for (const ScientificKey& key : row) {
                if (!key.control.empty()) continue;                   // editing actions are shared below, not repeated per page

                const QString legend = QString::fromStdString(key.legend);
                auto* b = new QPushButton;
                b->setObjectName("rkey");
                b->setFocusPolicy(Qt::NoFocus);                       // the source editor keeps the caret
                b->setCursor(Qt::PointingHandCursor);
                b->setMinimumHeight(ThemeManager::scaled(roomyKeys ? 30 : 26));
                b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                b->setProperty("roomyKeys", roomyKeys);
                b->setProperty("legend", legend);
                b->setProperty("latex", QString::fromStdString(key.latex));
                b->setProperty("shiftLegend", QString::fromStdString(key.shiftLegend));
                b->setProperty("shiftLatex", QString::fromStdString(key.shiftLatex));
                b->setAccessibleName(legend);                          // icon-only LaTeX keys still have a spoken label
                if (useLatex) {
                    b->setProperty("latexIcon", true);
                    b->setToolTip(legend);
                } else {
                    b->setText(legend);
                }
                // A legend is a symbol or a function name (α, sin, floor, lambda): it is typed
                // into the source as it stands, so the language walk must leave it alone.
                LanguageManager::setVerbatim(b);
                connect(b, &QPushButton::clicked, this, [this, b] {
                    const QString shiftLatex = b->property("shiftLatex").toString();
                    const QString latex = m_shift && !shiftLatex.isEmpty()
                                              ? shiftLatex : b->property("latex").toString();
                    if (m_caret < 0 && (latex.contains("{}") || latex.contains("()") || latex.contains("\\right|")))
                        m_caret = m_pending.size() + caretOffset(latex);
                    m_pending += latex;
                    m_tokenLengths << latex.size();
                    refreshDisplay();
                });
                grid->addWidget(b, static_cast<int>(r), column, 1, columnSpan);
                column += columnSpan;
            }
        }
        for (int c = 0; c < gridColumns; ++c) grid->setColumnStretch(c, 1);

        if (roomyKeys) {
            // Keep the command row visible in a short dock; only the longer key pages scroll.
            auto* pageScroll = new QScrollArea;
            const QString scrollCategory = QString::fromStdString(page.name);
            const QString scrollName = scrollCategory.toLower().replace(QLatin1Char(' '), QLatin1Char('_'));
            pageScroll->setObjectName(QStringLiteral("scientificKeyboardKeysScroll_%1").arg(scrollName));
            pageScroll->setProperty("scientificKeyboardKeysScroll", true);
            pageScroll->setAccessibleName(scrollCategory);
            pageScroll->setFrameShape(QFrame::NoFrame);
            pageScroll->setFocusPolicy(Qt::NoFocus);
            pageScroll->setWidgetResizable(true);
            pageScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            pageScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            pageScroll->setAlignment(Qt::AlignTop);
            pageScroll->setWidget(pageContents);
            m_stack->addWidget(pageScroll);
        } else {
            m_stack->addWidget(pageContents);
        }
    }

    auto* controls = form.keyControlsLayout;
    auto makeControl = [this, controls](const QString& label, const QString& command, const QString& tip,
                                        int width) {
        auto* button = new QPushButton(label);
        button->setObjectName("rkeyCtl");
        button->setProperty("control", command);
        button->setFocusPolicy(Qt::NoFocus);
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumSize(ThemeManager::scaled(width), ThemeManager::scaled(26));
        button->setAccessibleName(label);
        button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        button->setToolTip(tip);
        if (command == "@shift") button->setCheckable(true);
        controls->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, command, button] { handleControl(command, button); });
        return button;
    };
    m_shiftButton = makeControl("SHIFT", "@shift", "Toggle capital Greek letters", 56);
    makeControl("←", "@left", "Move the source caret left", 38);
    makeControl("→", "@right", "Move the source caret right", 38);
    makeControl("⌫", "@back", "Delete the last key or source character", 38);
    makeControl("AC", "@clear", "Clear the pending keyboard buffer", 42);
    controls->addStretch(1);

    m_insert = form.insertButton;
    m_insert->setObjectName("primary");
    m_insert->setAccessibleName(m_insert->text());

    m_shiftButton->setEnabled(m_tabs->current() == 0);
    connect(m_tabs, &ModeTabs::currentChanged, m_stack, &QStackedWidget::setCurrentIndex);
    connect(m_tabs, &ModeTabs::currentChanged, this, [this](int index) {
        m_shiftButton->setEnabled(index == 0);
    });
    connect(m_insert, &QPushButton::clicked, this, &ScientificKeyboard::insertPending);
    connect(close, &QToolButton::clicked, this, &ScientificKeyboard::closeRequested);
    const auto refreshLatexKeyIcons = [this] {
        for (QPushButton* button : findChildren<QPushButton*>("rkey")) {
            if (!button->property("latexIcon").toBool()) continue;
            QFont keyFont(ThemeManager::monoFont());
            keyFont.setPixelSize(ThemeManager::scaled(15));
            button->setIcon(QIcon(LatexRenderer::render(button->property("latex").toString(), keyFont,
                                                        ThemeManager::instance().theme().text, 2.0)));
            button->setIconSize(QSize(ThemeManager::scaled(30), ThemeManager::scaled(16)));
        }
    };
    refreshLatexKeyIcons();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshLatexKeyIcons);
    refreshDisplay();
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this,
            &ScientificKeyboard::updateCaption);
}

void ScientificKeyboard::setTarget(QPlainTextEdit* target) {
    if (m_target) disconnect(m_target, nullptr, this, nullptr);
    m_target = target;
    if (target) {
        const auto rememberEditorState = [this] {
            rememberSourceCursor();
            updateCaption();
        };
        connect(target, &QPlainTextEdit::cursorPositionChanged, this, rememberEditorState);
        connect(target, &QPlainTextEdit::selectionChanged, this, rememberEditorState);
        rememberSourceCursor();
    } else {
        m_hasSavedCursor = false;
    }
    updateCaption();
}

int ScientificKeyboard::currentCategory() const { return m_tabs ? m_tabs->current() : 0; }

void ScientificKeyboard::rememberSourceCursor() {
    if (!m_target) { m_hasSavedCursor = false; return; }
    m_savedCursor = m_target->textCursor();
    m_hasSavedCursor = true;
}

QTextCursor ScientificKeyboard::sourceCursor() const {
    if (m_target && m_hasSavedCursor && m_savedCursor.document() == m_target->document()) return m_savedCursor;
    return m_target ? m_target->textCursor() : QTextCursor();
}

void ScientificKeyboard::updateCaption() {
    QString source = QStringLiteral("No source");
    if (m_target) {
        const QTextCursor c = sourceCursor();
        source = QStringLiteral("Line %1 · Column %2")
                     .arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1);
    }
    LanguageManager::instance().setTranslatedText(m_caption, QStringLiteral(" ") + source);
}

void ScientificKeyboard::refreshDisplay() {
    QString shown = m_pending;
    shown.insert(m_caret >= 0 ? std::min<qsizetype>(m_caret, shown.size()) : shown.size(), QChar(0x2502));     // caret bar
    m_display->setText(shown);
    m_insert->setEnabled(!m_pending.isEmpty() && m_target);
}

void ScientificKeyboard::handleControl(const QString& control, QPushButton* button) {
    if (control == "@shift") {
        m_shift = !m_shift;
        if (button) button->setChecked(m_shift);
        applyShift();
        return;
    }
    if (control == "@clear") {
        m_pending.clear();
        m_caret = -1;
        m_tokenLengths.clear();
        refreshDisplay();
        return;
    }
    if (control == "@left" || control == "@right") {
        if (!m_target) return;
        QTextCursor c = sourceCursor();
        if (c.hasSelection()) {
            c.setPosition(control == "@left" ? c.selectionStart() : c.selectionEnd());
        } else {
            c.movePosition(control == "@left" ? QTextCursor::PreviousCharacter : QTextCursor::NextCharacter);
        }
        m_target->setTextCursor(c);
        setFocus(Qt::OtherFocusReason);
        return;
    }
    if (control == "@back") {
        if (!m_tokenLengths.isEmpty()) {                         // remove the last pending token
            m_pending.chop(m_tokenLengths.takeLast());
            if (m_caret > m_pending.size()) m_caret = -1;
            refreshDisplay();
        } else if (m_target) {                                    // delete the selection or previous source character
            QTextCursor c = sourceCursor();
            if (c.hasSelection()) c.removeSelectedText(); else c.deletePreviousChar();
            m_target->setTextCursor(c);
            setFocus(Qt::OtherFocusReason);
        }
    }
}

void ScientificKeyboard::applyShift() {                           // SHIFT: capital Greek letters on the Greek page
    const auto buttons = findChildren<QPushButton*>("rkey");
    for (auto* b : buttons) {
        const QString capital = b->property("shiftLegend").toString();
        if (capital.isEmpty()) continue;
        const QString visibleLegend = m_shift ? capital : b->property("legend").toString();
        b->setText(visibleLegend);
        b->setAccessibleName(visibleLegend);
    }
}

void ScientificKeyboard::insertPending() {
    if (!m_target || m_pending.isEmpty()) return;
    QTextCursor c = sourceCursor();
    c.beginEditBlock();
    c.insertText(m_pending);                                       // replaces the selection
    const qsizetype end = c.position();
    const qsizetype caret = m_caret >= 0 ? m_caret : m_pending.size();
    c.setPosition(static_cast<int>(end - m_pending.size() + caret));
    c.endEditBlock();
    m_target->setTextCursor(c);
    m_target->setFocus();                                          // focus stays in the source editor
    const QString text = m_pending;
    m_pending.clear();
    m_caret = -1;
    m_tokenLengths.clear();
    refreshDisplay();
    emit inserted(text);
}

void ScientificKeyboard::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) { emit closeRequested(); return; }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) { insertPending(); return; }
    if (e->key() == Qt::Key_Backspace) { handleControl("@back"); return; }
    if (e->key() == Qt::Key_Left) { handleControl("@left"); return; }
    if (e->key() == Qt::Key_Right) { handleControl("@right"); return; }
    if (e->key() == Qt::Key_Delete && m_pending.isEmpty() && m_target) {
        QTextCursor c = sourceCursor();
        if (c.hasSelection()) c.removeSelectedText(); else c.deleteChar();
        m_target->setTextCursor(c);
        setFocus(Qt::OtherFocusReason);
        return;
    }
    QFrame::keyPressEvent(e);
}

} // namespace phy104
