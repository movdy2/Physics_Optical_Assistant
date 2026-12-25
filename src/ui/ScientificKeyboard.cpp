#include "ScientificKeyboard.h"
#include "Components.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "ThemeManager.h"
#include "ui_ScientificKeyboard.h"

#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStringList>
#include <QSizePolicy>
#include <QToolButton>
#include <algorithm>
#include <numeric>
#include <utility>

namespace phy104 {

namespace {

/// Keys that get their own button on a page row (control entries belong to the shared row).
int visibleKeyCount(const std::vector<ScientificKey>& row) {
    return static_cast<int>(std::count_if(row.cbegin(), row.cend(), [](const ScientificKey& key) {
        return key.control.empty();
    }));
}

/// Grid columns for a page: the smallest width (starting at 10) that divides every
/// row evenly, capped at 30 so sparse rows widen their keys instead of stretching
/// the grid.
int gridColumnsFor(const ScientificPage& page) {
    int columns = 10;
    for (const auto& row : page.rows) {
        const int rowKeyCount = visibleKeyCount(row);
        if (rowKeyCount == 0) continue;
        const int candidate = std::lcm(columns, rowKeyCount);
        if (candidate <= 30) columns = candidate;
    }
    return columns;
}

/// Long pages (>2 rows) scroll inside their dock; short pages fit without scrolling.
bool isRoomyPage(const ScientificPage& page) { return page.rows.size() > 2; }

QString scrollObjectName(const QString& category) {
    return QStringLiteral("scientificKeyboardKeysScroll_%1")
        .arg(category.toLower().replace(QLatin1Char(' '), QLatin1Char('_')));
}

/// The keypad keeps the four curated calculator categories, in tab order, when the
/// content database provides all of them; otherwise the loaded pages pass through.
std::vector<ScientificPage> curatedPages(std::vector<ScientificPage> pages) {
    const QStringList categories{"Greek symbols", "Math operators", "Functions", "Variables"};
    std::vector<ScientificPage> curated;
    for (const QString& category : categories) {
        const auto page = std::find_if(pages.begin(), pages.end(), [&category](const ScientificPage& candidate) {
            return QString::fromStdString(candidate.name) == category;
        });
        if (page == pages.end()) return pages;
        curated.push_back(*page);
    }
    return curated;
}

} // namespace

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
    : QFrame(parent), m_pages(curatedPages(std::move(pages))) {
    Ui::ScientificKeyboard form;
    form.setupUi(this);
    setObjectName("sciKeyboard");
    setFocusPolicy(Qt::StrongFocus);

    form.keyClose->setAccessibleName(QStringLiteral("Close (Esc)"));
    form.keyAngleMode->setObjectName("caption");
    m_display = form.lcdKeyDisplay;
    m_caption = form.lcdCaption;
    m_caption->setObjectName("lcdCaption");
    LanguageManager::setVerbatim(m_display);                 // the keys pressed so far, not a sentence

    QStringList names;
    for (const auto& page : m_pages) names << QString::fromStdString(page.name);
    m_tabs = new ModeTabs(names);
    m_tabs->setObjectName("scientificKeyboardCategories");
    form.categoryTabsLayout->addWidget(m_tabs);

    m_stack = form.keyPagesStack;
    m_stack->setMinimumHeight(0);
    m_stack->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    for (const ScientificPage& page : m_pages) m_stack->addWidget(buildKeyPage(page));

    buildControls(form.keyControlsLayout);

    m_insert = form.insertButton;
    m_insert->setObjectName("primary");
    m_insert->setAccessibleName(m_insert->text());

    m_shiftButton->setEnabled(m_tabs->current() == 0);
    connect(m_tabs, &ModeTabs::currentChanged, m_stack, &QStackedWidget::setCurrentIndex);
    connect(m_tabs, &ModeTabs::currentChanged, this, [this](int index) {
        m_shiftButton->setEnabled(index == 0);               // SHIFT only relabels the Greek page
    });
    connect(m_insert, &QPushButton::clicked, this, &ScientificKeyboard::insertPending);
    connect(form.keyClose, &QToolButton::clicked, this, &ScientificKeyboard::closeRequested);
    refreshLatexIcons();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this,
            &ScientificKeyboard::refreshLatexIcons);
    refreshDisplay();
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this,
            &ScientificKeyboard::updateCaption);
}

// ---------------------------------------------------------------------------
// Construction: one key grid per category page, one shared control row.
//

QWidget* ScientificKeyboard::buildKeyPage(const ScientificPage& page) {
    const bool roomy = isRoomyPage(page);
    const int columns = gridColumnsFor(page);

    auto* contents = new QWidget;
    auto* grid = new QGridLayout(contents);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(ThemeManager::space(roomy ? UiSpace::Compact : UiSpace::Tight));
    const bool latexIcons = page.name == "Variables";

    for (std::size_t r = 0; r < page.rows.size(); ++r) {
        const auto& row = page.rows[r];
        const int rowKeyCount = visibleKeyCount(row);
        if (rowKeyCount == 0) continue;
        const int columnSpan = rowKeyCount < columns ? std::max(1, columns / rowKeyCount) : 1;
        int column = (columns - rowKeyCount * columnSpan) / 2;   // centre short rows
        for (const ScientificKey& key : row) {
            if (!key.control.empty()) continue;                   // editing actions are shared below, not repeated per page
            grid->addWidget(makeKeyButton(key, roomy, latexIcons),
                            static_cast<int>(r), column, 1, columnSpan);
            column += columnSpan;
        }
    }
    for (int c = 0; c < columns; ++c) grid->setColumnStretch(c, 1);

    if (!roomy) return contents;

    // Keep the command row visible in a short dock; only the longer key pages scroll.
    const QString category = QString::fromStdString(page.name);
    auto* scroll = new QScrollArea;
    scroll->setObjectName(scrollObjectName(category));
    scroll->setProperty("scientificKeyboardKeysScroll", true);
    scroll->setAccessibleName(category);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setAlignment(Qt::AlignTop);
    scroll->setWidget(contents);
    return scroll;
}

QPushButton* ScientificKeyboard::makeKeyButton(const ScientificKey& key, bool roomy, bool latexIcons) {
    const QString legend = QString::fromStdString(key.legend);
    auto* button = new QPushButton;
    button->setObjectName("rkey");
    button->setFocusPolicy(Qt::NoFocus);                       // the source editor keeps the caret
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(ThemeManager::scaled(roomy ? 30 : 26));
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    button->setProperty("roomyKeys", roomy);
    button->setProperty("legend", legend);
    button->setProperty("latex", QString::fromStdString(key.latex));
    button->setProperty("shiftLegend", QString::fromStdString(key.shiftLegend));
    button->setProperty("shiftLatex", QString::fromStdString(key.shiftLatex));
    button->setAccessibleName(legend);                          // icon-only LaTeX keys still have a spoken label
    if (latexIcons) {
        button->setProperty("latexIcon", true);
        button->setToolTip(legend);
    } else {
        button->setText(legend);
    }
    // A legend is a symbol or a function name (α, sin, floor, lambda): it is typed
    // into the source as it stands, so the language walk must leave it alone.
    LanguageManager::setVerbatim(button);
    connect(button, &QPushButton::clicked, this, [this, button] { pressKey(button); });
    return button;
}

void ScientificKeyboard::buildControls(QHBoxLayout* layout) {
    m_shiftButton = makeControlButton(layout, "SHIFT", "@shift", "Toggle capital Greek letters", 56);
    makeControlButton(layout, "←", "@left", "Move the source caret left", 38);
    makeControlButton(layout, "→", "@right", "Move the source caret right", 38);
    makeControlButton(layout, "⌫", "@back", "Delete the last key or source character", 38);
    makeControlButton(layout, "AC", "@clear", "Clear the pending keyboard buffer", 42);
    layout->addStretch(1);
}

QPushButton* ScientificKeyboard::makeControlButton(QHBoxLayout* layout, const QString& label,
                                                   const QString& command, const QString& tip, int width) {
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
    layout->addWidget(button);
    connect(button, &QPushButton::clicked, this, [this, command, button] { handleControl(command, button); });
    return button;
}

// ---------------------------------------------------------------------------
// Pending token buffer: keys accumulate here until INSERT commits them.
//

void ScientificKeyboard::pressKey(QPushButton* button) {
    const QString shiftLatex = button->property("shiftLatex").toString();
    const QString latex = m_shift && !shiftLatex.isEmpty() ? shiftLatex : button->property("latex").toString();
    appendToken(latex);
}

void ScientificKeyboard::appendToken(const QString& latex) {
    if (m_caret < 0 && (latex.contains("{}") || latex.contains("()") || latex.contains("\\right|")))
        m_caret = m_pending.size() + caretOffset(latex);       // first template places the insertion caret
    m_pending += latex;
    m_tokenLengths << latex.size();
    refreshDisplay();
}

bool ScientificKeyboard::dropLastToken() {
    if (m_tokenLengths.isEmpty()) return false;
    m_pending.chop(m_tokenLengths.takeLast());                  // remove the last pending token
    if (m_caret > m_pending.size()) m_caret = -1;
    refreshDisplay();
    return true;
}

void ScientificKeyboard::clearPending() {
    m_pending.clear();
    m_caret = -1;
    m_tokenLengths.clear();
    refreshDisplay();
}

void ScientificKeyboard::refreshDisplay() {
    QString shown = m_pending;
    shown.insert(m_caret >= 0 ? std::min<qsizetype>(m_caret, shown.size()) : shown.size(), QChar(0x2502));     // caret bar
    m_display->setText(shown);
    m_insert->setEnabled(!m_pending.isEmpty() && m_target);
}

// ---------------------------------------------------------------------------
// Target editor: its caret is saved while the keyboard holds focus and
// restored around every edit the keyboard makes.
//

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
        const QTextCursor cursor = sourceCursor();
        source = QStringLiteral("Line %1 · Column %2")
                     .arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1);
    }
    LanguageManager::instance().setTranslatedText(m_caption, QStringLiteral(" ") + source);
}

void ScientificKeyboard::insertPending() {
    if (!m_target || m_pending.isEmpty()) return;
    QTextCursor cursor = sourceCursor();
    cursor.beginEditBlock();
    cursor.insertText(m_pending);                                       // replaces the selection
    const qsizetype end = cursor.position();
    const qsizetype caret = m_caret >= 0 ? m_caret : m_pending.size();
    cursor.setPosition(static_cast<int>(end - m_pending.size() + caret));
    cursor.endEditBlock();
    m_target->setTextCursor(cursor);
    m_target->setFocus();                                               // focus stays in the source editor
    const QString text = m_pending;
    clearPending();
    emit inserted(text);
}

// ---------------------------------------------------------------------------
// Control row actions and the SHIFT latch.
//

void ScientificKeyboard::handleControl(const QString& control, QPushButton* button) {
    if (control == "@shift") {
        m_shift = !m_shift;
        if (button) button->setChecked(m_shift);
        applyShift();
        return;
    }
    if (control == "@clear") {
        clearPending();
        return;
    }
    if (control == "@left" || control == "@right") {
        if (!m_target) return;
        QTextCursor cursor = sourceCursor();
        cursor.movePosition(control == "@left" ? QTextCursor::PreviousCharacter : QTextCursor::NextCharacter);
        m_target->setTextCursor(cursor);
        setFocus(Qt::OtherFocusReason);
        return;
    }
    if (control == "@back" && !dropLastToken()) {
        if (!m_target) return;                                          // delete the selection or previous source character
        QTextCursor cursor = sourceCursor();
        if (cursor.hasSelection()) cursor.removeSelectedText(); else cursor.deletePreviousChar();
        m_target->setTextCursor(cursor);
        setFocus(Qt::OtherFocusReason);
    }
}

void ScientificKeyboard::applyShift() {                                 // SHIFT: capital Greek letters on the Greek page
    for (auto* button : findChildren<QPushButton*>("rkey")) {
        const QString capital = button->property("shiftLegend").toString();
        if (capital.isEmpty()) continue;
        const QString visibleLegend = m_shift ? capital : button->property("legend").toString();
        button->setText(visibleLegend);
        button->setAccessibleName(visibleLegend);
    }
}

void ScientificKeyboard::refreshLatexIcons() {
    for (QPushButton* button : findChildren<QPushButton*>("rkey")) {
        if (!button->property("latexIcon").toBool()) continue;
        QFont keyFont(ThemeManager::monoFont());
        keyFont.setPixelSize(ThemeManager::scaled(15));
        button->setIcon(QIcon(LatexRenderer::render(button->property("latex").toString(), keyFont,
                                                    ThemeManager::instance().theme().text, 2.0)));
        button->setIconSize(QSize(ThemeManager::scaled(30), ThemeManager::scaled(16)));
    }
}

// ---------------------------------------------------------------------------
// Hardware keys while the keyboard holds focus.
//

void ScientificKeyboard::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Escape) { emit closeRequested(); return; }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) { insertPending(); return; }
    if (event->key() == Qt::Key_Backspace) { handleControl("@back"); return; }
    if (event->key() == Qt::Key_Left) { handleControl("@left"); return; }
    if (event->key() == Qt::Key_Right) { handleControl("@right"); return; }
    if (event->key() == Qt::Key_Delete && m_pending.isEmpty() && m_target) {
        QTextCursor cursor = sourceCursor();
        if (cursor.hasSelection()) cursor.removeSelectedText(); else cursor.deleteChar();
        m_target->setTextCursor(cursor);
        setFocus(Qt::OtherFocusReason);
        return;
    }
    QFrame::keyPressEvent(event);
}

} // namespace phy104
