#include "MarkdownWorkspace.h"
#include "Components.h"
#include "LatexRenderer.h"
#include "LanguageManager.h"
#include "MarkdownHighlighter.h"
#include "ThemeManager.h"
#include "ui_MarkdownWorkspace.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QSizePolicy>
#include <QSplitter>
#include <QStyle>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <functional>

namespace phy104 {
namespace {

void repolishWidget(QWidget* widget) {
    if (!widget || !widget->style()) return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QString collapseMultilineDisplayMath(const QString& markdown) {
    const QStringList lines = markdown.split('\n');
    QStringList out;
    out.reserve(lines.size());
    bool fenced = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QString& line = lines[i];
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith(QStringLiteral("```"))) {
            fenced = !fenced;
            out << line;
            continue;
        }
        if (!fenced && trimmed == QStringLiteral("$$")) {
            int closeIdx = -1;
            QStringList mathLines;
            for (int j = i + 1; j < lines.size(); ++j) {
                if (lines[j].trimmed() == QStringLiteral("$$")) {
                    closeIdx = j;
                    break;
                }
                mathLines << lines[j].trimmed();
            }
            if (closeIdx > i) {
                const QString joined = mathLines.join(QLatin1Char(' ')).trimmed();
                if (!joined.isEmpty()) out << (QStringLiteral("$$") + joined + QStringLiteral("$$"));
                i = closeIdx;
                continue;
            }
        }
        out << line;
    }
    return out.join('\n');
}

} // namespace

// ============================================================================ MarkdownEditor
MarkdownEditor::MarkdownEditor(QWidget* parent) : QPlainTextEdit(parent) {
    setObjectName("mdEditor");
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    const auto refreshEditorFont = [this] {
        QFont editorFont(ThemeManager::uiFont());
        editorFont.setFamilies(ThemeManager::uiFontFamilies());
        editorFont.setPixelSize(ThemeManager::scaled(13));
        setFont(editorFont);
        setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
        document()->setDocumentMargin(ThemeManager::scaled(8));
    };
    refreshEditorFont();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshEditorFont);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    QTextOption textOption = document()->defaultTextOption();
    textOption.setTextDirection(Qt::LayoutDirectionAuto);
    document()->setDefaultTextOption(textOption);
    setPlaceholderText("Write physics notes in Markdown…\n\n# Title   ## Chapter   ### Formula name   #### Exam warning\n- bullet points      $ n₁ sin θ₁ = n₂ sin θ₂ $ for formulas");
    setUndoRedoEnabled(true);
}

void MarkdownEditor::insertSnippet(const QString& text) {
    QTextCursor c = textCursor();
    const QString selected = c.selectedText().replace(QChar(0x2029), '\n');
    const qsizetype marker = text.indexOf("%1");
    c.beginEditBlock();
    c.removeSelectedText();
    const int start = c.position();
    c.insertText(marker >= 0 ? QString(text).replace("%1", selected) : text);
    if (marker >= 0) {
        const qsizetype cursorPosition = static_cast<qsizetype>(start) + marker +
                                         (selected.isEmpty() ? qsizetype{0} : selected.size());
        c.setPosition(static_cast<int>(cursorPosition));
    }
    c.endEditBlock();
    setTextCursor(c);
    ensureCursorVisible();
    setFocus();
}

bool MarkdownEditor::isCursorInsideInlineMath() const {
    const QTextCursor cursor = textCursor();
    if (cursor.hasSelection()) return false;
    const QString line = cursor.block().text();
    const int pos = cursor.positionInBlock();
    int i = 0;
    while (i < line.size()) {
        if (line[i] == QLatin1Char('$')) {
            if (i + 1 < line.size() && line[i + 1] == QLatin1Char('$')) {
                const int closeDisplay = static_cast<int>(line.indexOf(QStringLiteral("$$"), i + 2));
                if (closeDisplay >= 0) {
                    if (pos >= i + 2 && pos <= closeDisplay) return true;
                    i = closeDisplay + 2;
                    continue;
                }
            }
            const int closeInline = static_cast<int>(line.indexOf(QLatin1Char('$'), i + 1));
            if (closeInline < 0) return false;
            if (pos >= i + 1 && pos <= closeInline) return true;
            i = closeInline + 1;
            continue;
        }
        ++i;
    }
    return false;
}

void MarkdownEditor::setHeadingLevel(int level) {
    QTextCursor orig = textCursor();
    const int oldPosInBlock = orig.positionInBlock();
    QTextCursor c = orig;
    c.beginEditBlock();
    c.movePosition(QTextCursor::StartOfBlock);
    static const QRegularExpression marker("^#{1,6}\\s*");
    const QString line = c.block().text();
    const auto m = marker.match(line);
    const int oldPrefixLen = m.hasMatch() ? static_cast<int>(m.capturedLength()) : 0;
    const int existing = m.hasMatch() ? static_cast<int>(m.captured().count('#')) : 0;
    c.setPosition(c.block().position() + oldPrefixLen, QTextCursor::KeepAnchor);
    c.removeSelectedText();
    int newPrefixLen = 0;
    if (level > 0 && existing != level) {
        const QString prefix = QString(level, '#') + QStringLiteral(" "); // same level again = toggle off
        c.insertText(prefix);
        newPrefixLen = static_cast<int>(prefix.size());
    }
    const int bodyOffset = std::max(0, oldPosInBlock - oldPrefixLen);
    const int maxOffset = static_cast<int>(c.block().text().size());
    c.setPosition(c.block().position() + std::min(maxOffset, newPrefixLen + bodyOffset));
    c.endEditBlock();
    setTextCursor(c);
    ensureCursorVisible();
    setFocus();
}

void MarkdownEditor::toggleBullet() {
    QTextCursor orig = textCursor();
    const int oldPosInBlock = orig.positionInBlock();
    QTextCursor c = orig;
    c.beginEditBlock();
    c.movePosition(QTextCursor::StartOfBlock);
    static const QRegularExpression bullet("^(\\s*)([-*+])\\s");
    static const QRegularExpression ordered("^(\\s*)\\d+[.)]\\s");
    const QString line = c.block().text();
    const auto bm = bullet.match(line);
    const auto om = ordered.match(line);
    int delta = 0;
    if (bm.hasMatch()) {
        const int indentLen = static_cast<int>(bm.capturedLength(1));
        const int fullLen = static_cast<int>(bm.capturedLength());
        c.setPosition(c.block().position() + indentLen);
        c.setPosition(c.block().position() + fullLen, QTextCursor::KeepAnchor);
        c.removeSelectedText();
        delta = -(fullLen - indentLen);
    } else if (om.hasMatch()) {
        const int indentLen = static_cast<int>(om.capturedLength(1));
        const int fullLen = static_cast<int>(om.capturedLength());
        c.setPosition(c.block().position() + indentLen);
        c.setPosition(c.block().position() + fullLen, QTextCursor::KeepAnchor);
        c.insertText(QStringLiteral("- "));
        delta = 2 - (fullLen - indentLen);
    } else {
        c.insertText(QStringLiteral("- "));
        delta = 2;
    }
    const int maxOffset = static_cast<int>(c.block().text().size());
    c.setPosition(c.block().position() + std::clamp(oldPosInBlock + delta, 0, maxOffset));
    c.endEditBlock();
    setTextCursor(c);
    ensureCursorVisible();
    setFocus();
}

void MarkdownEditor::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Tab && !(e->modifiers() & Qt::ControlModifier)) { insertPlainText("    "); return; }
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && !(e->modifiers() & Qt::ShiftModifier)) {
        // continue a list: QString("m") + Enter -> "- "; Enter on an empty item ends the list
        static const QRegularExpression item("^(\\s*)([-*+]|\\d+[.)])\\s(.*)$");
        QTextCursor c = textCursor();
        const QString line = c.block().text();
        const auto m = item.match(line);
        if (m.hasMatch() && !c.hasSelection() && c.positionInBlock() >= m.capturedStart(3)) {
            if (m.captured(3).trimmed().isEmpty()) {
                c.select(QTextCursor::BlockUnderCursor);                  // remove the empty marker line's content
                c.movePosition(QTextCursor::StartOfBlock);
                c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                c.removeSelectedText();
                setTextCursor(c);
                return;
            }
            QString marker = m.captured(2);
            if (!marker.back().isDigit() && (marker.endsWith('.') || marker.endsWith(')'))) {
                const int n = marker.left(marker.size() - 1).toInt();
                marker = QString::number(n + 1) + marker.back();
            }
            QPlainTextEdit::keyPressEvent(e);
            insertPlainText(m.captured(1) + marker + " ");
            return;
        }
    }
    QPlainTextEdit::keyPressEvent(e);
}

// ============================================================================ MarkdownWorkspace
QString MarkdownWorkspace::starterNotes() {
    // Keep the built-in template in one canonical language. LanguageManager translates it only
    // while the editor still contains this untouched starter; user-authored notes are never rewritten.
    return "# Lab notes\n\n## Refraction & TIR\n\n### Snell's law\n- $n₁ sin θ₁ = n₂ sin θ₂$\n- compare the fitted index with the reference value\n\n"
           "#### Exam warning\nAngles are measured from the normal, not from the surface.\n";
}

QString MarkdownWorkspace::problemTemplate() {
    if (LanguageManager::instance().isArabic())
        return "### المعطيات:\n- \n\n### المعادلة:\n- [اكتب المعادلة]\n\n### التعويض والحل:\n- \n";
    return "### Given:\n- \n\n### Formula:\n- [Enter formula]\n\n### Substitution & Solution:\n- \n";
}

int MarkdownWorkspace::countWords(const QString& markdown) {
    if (markdown.isEmpty()) return 0;
    static const QRegularExpression whitespace(QStringLiteral("\\s+"));
    static const QRegularExpression wordChar(QStringLiteral("[\\p{L}\\p{N}]"));
    int count = 0;
    const QStringList tokens = markdown.split(whitespace, Qt::SkipEmptyParts);
    for (const QString& token : tokens) {
        if (token.startsWith(QStringLiteral("```"))) continue;
        if (wordChar.match(token).hasMatch()) ++count;
    }
    return count;
}

QString MarkdownWorkspace::toPreviewMarkdown(const QString& markdown) {
    static const QRegularExpression block("\\$\\$\\s*([^$\\n]+?)\\s*\\$\\$");
    static const QRegularExpression inl("\\$(?!\\s)([^$\\n]*[^$\\s]|[^$\\s])\\$");
    static const QRegularExpression paren("\\\\\\(\\s*([^\\n]*?)\\s*\\\\\\)");
    const QString normalized = collapseMultilineDisplayMath(markdown);
    QStringList out;
    bool fenced = false;
    const QStringList lines = normalized.split('\n');
    for (const QString& sourceLine : std::as_const(lines)) {
        QString line = sourceLine;
        if (line.trimmed().startsWith("```")) fenced = !fenced;
        if (!fenced) {
            line.replace(block, "`\\1`");
            line.replace(inl, "`\\1`");
            line.replace(paren, "`\\1`");
        }
        out << line;
    }
    return out.join('\n');
}

MarkdownWorkspace::MarkdownWorkspace(QWidget* parent) : QWidget(parent) {
    Ui::MarkdownWorkspace form;
    form.setupUi(this);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    form.workspaceTitle->setObjectName("caption");

    m_titleEdit = form.noteTitleEdit;
    m_titleEdit->setObjectName(QStringLiteral("noteTitleEdit"));
    m_titleEdit->setAccessibleName(QStringLiteral("Rename note title"));
    m_titleEdit->setProperty("accessibleNameSourceKey", QStringLiteral("Rename note title"));
    m_titleEdit->setMinimumWidth(ThemeManager::scaled(140));
    m_titleEdit->setMaximumWidth(ThemeManager::scaled(280));
    m_headerExtraLayout = form.headerExtraLayout;

    m_modeTabs = new ModeTabs({"Edit", "Split", "Preview"});
    m_modeTabs->setMinimumWidth(ThemeManager::scaled(228));
    m_modeTabs->setCurrent(Split);
    form.modeTabsLayout->addWidget(m_modeTabs);

    auto* toolbarScroll = form.markdownToolbarScroll;
    toolbarScroll->setFixedHeight(ThemeManager::scaled(48));
    buildToolbar(form);

    m_editor = new MarkdownEditor;
    form.markdownEditorSlot->setMinimumSize(ThemeManager::scaled(160), ThemeManager::scaled(100));
    form.markdownPreviewSlot->setMinimumSize(ThemeManager::scaled(160), ThemeManager::scaled(100));
    form.markdownEditorSlotLayout->addWidget(m_editor, 1);
    m_highlighter = new MarkdownHighlighter(m_editor->document());
    m_preview = form.mdPreview;
    m_preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_preview->document()->setDocumentMargin(ThemeManager::scaled(8));
    m_preview->setPlaceholderText(QStringLiteral("Empty note — start typing or insert a template above"));
    QTextOption previewTextOption = m_preview->document()->defaultTextOption();
    previewTextOption.setTextDirection(Qt::LayoutDirectionAuto);
    m_preview->document()->setDefaultTextOption(previewTextOption);
    m_preview->setOpenExternalLinks(true);

    m_splitter = form.markdownSplitter;
    m_splitter->setHandleWidth(ThemeManager::scaled(8));
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({1, 1});

    const auto refreshScaledGeometry = [this, toolbarScroll, editorSlot = form.markdownEditorSlot,
                                        previewSlot = form.markdownPreviewSlot] {
        m_modeTabs->setMinimumWidth(ThemeManager::scaled(228));
        m_titleEdit->setMinimumWidth(ThemeManager::scaled(140));
        m_titleEdit->setMaximumWidth(ThemeManager::scaled(280));
        toolbarScroll->setFixedHeight(ThemeManager::scaled(48));
        editorSlot->setMinimumSize(ThemeManager::scaled(160), ThemeManager::scaled(100));
        previewSlot->setMinimumSize(ThemeManager::scaled(160), ThemeManager::scaled(100));
        if (m_preview) m_preview->document()->setDocumentMargin(ThemeManager::scaled(8));
        if (m_splitter) m_splitter->setHandleWidth(ThemeManager::scaled(8));
        updateResponsiveSplitter();
    };
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshScaledGeometry);

    m_stats = form.workspaceStats;
    m_saved = form.workspaceSaved;
    setSavedState(QStringLiteral("Autosave on"), false);

    // Synchronize scroll ratios between Editor and Preview in Split mode and across mode switches.
    connect(m_editor->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (m_syncingScroll || m_restoringScroll || m_loading) return;
        const int maxVal = m_editor->verticalScrollBar()->maximum();
        m_scrollRatio = maxVal > 0 ? std::clamp(static_cast<double>(value) / static_cast<double>(maxVal), 0.0, 1.0) : 0.0;
        if (m_mode == Split && m_preview && m_preview->isVisible()) {
            const int previewMax = m_preview->verticalScrollBar()->maximum();
            if (previewMax > 0) {
                m_syncingScroll = true;
                m_preview->verticalScrollBar()->setValue(qRound(m_scrollRatio * previewMax));
                m_syncingScroll = false;
            }
        }
    });
    connect(m_preview->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int value) {
        if (m_syncingScroll || m_restoringScroll || m_loading) return;
        const int maxVal = m_preview->verticalScrollBar()->maximum();
        m_scrollRatio = maxVal > 0 ? std::clamp(static_cast<double>(value) / static_cast<double>(maxVal), 0.0, 1.0) : 0.0;
        if (m_mode == Split && m_editor && m_editor->isVisible()) {
            const int editorMax = m_editor->verticalScrollBar()->maximum();
            if (editorMax > 0) {
                m_syncingScroll = true;
                m_editor->verticalScrollBar()->setValue(qRound(m_scrollRatio * editorMax));
                m_syncingScroll = false;
            }
        }
    });
    connect(m_editor->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int maxVal) {
        if (m_loading || maxVal <= 0 || m_mode == Preview) return;
        m_syncingScroll = true;
        m_editor->verticalScrollBar()->setValue(qRound(m_scrollRatio * maxVal));
        m_syncingScroll = false;
    });
    connect(m_preview->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int maxVal) {
        if (m_loading || maxVal <= 0 || m_mode == Edit) return;
        m_syncingScroll = true;
        m_preview->verticalScrollBar()->setValue(qRound(m_scrollRatio * maxVal));
        m_syncingScroll = false;
    });

    // timers: autosave 0.7 s after the last keystroke; the preview and statistics refresh sooner
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(700);
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(120);
    m_statsTimer = new QTimer(this);
    m_statsTimer->setSingleShot(true);
    m_statsTimer->setInterval(120);
    connect(m_saveTimer, &QTimer::timeout, this, &MarkdownWorkspace::flush);
    connect(m_previewTimer, &QTimer::timeout, this, &MarkdownWorkspace::renderPreview);
    connect(m_statsTimer, &QTimer::timeout, this, &MarkdownWorkspace::updateStats);
    connect(m_editor, &QPlainTextEdit::textChanged, this, [this] {
        if (m_loading) return;
        if (m_editor->property("i18nBuiltinContent").toBool()) {
            const QString source = m_editor->property("i18nBuiltinSource").toString();
            const QString current = m_editor->toPlainText();
            const QString lastText = m_editor->property("i18nBuiltinLastText").toString();
            const bool stillBuiltin = !source.isEmpty() &&
                (current == source || current == lastText || current == LanguageManager::instance().text(source));
            if (!stillBuiltin) {
                m_editor->setProperty("i18nBuiltinContent", false);
                m_editor->setProperty("i18nBuiltinSource", QString());
            }
        }
        const bool wasUnsaved = hasUnsavedChanges();
        m_pending = true;
        setSavedState(QStringLiteral("Unsaved changes"), true);
        if (!wasUnsaved) emit unsavedStateChanged(true);
        m_saveTimer->start();
        m_statsTimer->start();
        if (m_mode != Edit) m_previewTimer->start();
    });
    connect(m_titleEdit, &QLineEdit::textEdited, this, [this] {
        if (m_loading) return;
        const bool wasUnsaved = hasUnsavedChanges();
        m_titlePending = true;
        setSavedState(QStringLiteral("Unsaved changes"), true);
        if (!wasUnsaved) emit unsavedStateChanged(true);
        m_saveTimer->start();
    });
    connect(m_titleEdit, &QLineEdit::editingFinished, this, &MarkdownWorkspace::flush);
    connect(m_modeTabs, &ModeTabs::currentChanged, this, [this](int i) { setMode(static_cast<Mode>(i)); });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &MarkdownWorkspace::flush);          // never lose the last edit
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &MarkdownWorkspace::applyTheme);
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        updateStats();
        if (m_mode != Edit) renderPreview();
    });

    applyTheme();
    setMode(Split);
    updateResponsiveSplitter(true);
    updateStats();
}

void MarkdownWorkspace::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateResponsiveSplitter(!m_splitterInitialized);
    restoreScrollRatio();
}

void MarkdownWorkspace::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    updateResponsiveSplitter(!m_splitterInitialized);
    restoreScrollRatio();
}

void MarkdownWorkspace::updateResponsiveSplitter(bool forceBalance) {
    if (!m_splitter) return;
    const Qt::Orientation desired = width() < ThemeManager::scaled(900)
        ? Qt::Vertical : Qt::Horizontal;
    const bool orientationChanged = m_splitter->orientation() != desired;
    if (orientationChanged) m_splitter->setOrientation(desired);
    const int extent = desired == Qt::Horizontal ? m_splitter->width() : m_splitter->height();
    if (orientationChanged || forceBalance) {
        if (extent > 20) {
            m_splitter->setSizes({extent / 2, extent - extent / 2});
            m_splitterInitialized = true;
        } else {
            m_splitter->setSizes({1, 1});
        }
    }
}

void MarkdownWorkspace::addHeaderControl(QWidget* control) {
    if (!control || !m_headerExtraLayout) return;
    m_headerExtraLayout->addWidget(control, 0, Qt::AlignVCenter);
}

void MarkdownWorkspace::setNoteTitle(const QString& title) {
    if (!m_titleEdit) return;
    m_loading = true;
    m_titleEdit->setText(title.trimmed());
    m_loading = false;
    m_titlePending = false;
}

QString MarkdownWorkspace::noteTitle() const {
    return m_titleEdit ? m_titleEdit->text().trimmed() : QString();
}

void MarkdownWorkspace::insertFormula(const QString& name, const QString& expression) {
    if (m_mode == Preview) setMode(Split);
    const QTextCursor c = m_editor->textCursor();
    if (m_editor->isCursorInsideInlineMath()) {
        m_editor->insertSnippet(expression);
        return;
    }
    if (c.hasSelection() || !c.block().text().trimmed().isEmpty()) {
        m_editor->insertSnippet(QStringLiteral("$") + expression + QStringLiteral("$"));
        return;
    }
    m_editor->insertSnippet(QStringLiteral("### ") + LanguageManager::instance().text(name) +
                            QStringLiteral("\n- $") + expression + QStringLiteral("$\n"));
}

void MarkdownWorkspace::setCourseFormulas(const std::vector<Chapter>& chapters, const std::vector<Formula>& formulas) {
    if (!m_formulaMenu) return;
    for (QMenu* old : std::as_const(m_chapterMenus)) {
        m_formulaMenu->removeAction(old->menuAction());
        old->deleteLater();
    }
    m_chapterMenus.clear();
    if (formulas.empty()) return;

    for (const Chapter& chapter : chapters) {
        std::vector<const Formula*> matching;
        for (const Formula& formula : formulas) {
            if (formula.chapter == chapter.id && !formula.latex.empty()) matching.push_back(&formula);
        }
        if (matching.empty()) continue;
        auto* chapterMenu = new QMenu(QString::fromStdString(chapter.title), m_formulaMenu);
        for (const Formula* formula : matching) {
            const QString formulaName = QString::fromStdString(formula->name);
            const QString formulaLatex = QString::fromStdString(formula->latex);
            QAction* action = chapterMenu->addAction(formulaName);
            connect(action, &QAction::triggered, this, [this, formulaName, formulaLatex] {
                insertFormula(formulaName, formulaLatex);
            });
        }
        m_formulaMenu->addMenu(chapterMenu);
        m_chapterMenus.append(chapterMenu);
    }
    if (LanguageManager::instance().isArabic()) LanguageManager::instance().apply(m_formulaMenu);
}

void MarkdownWorkspace::buildToolbar(Ui::MarkdownWorkspace& form) {
    const auto activate = [this](const std::function<void()>& action) {
        if (m_mode == Preview) setMode(Split);
        action();
    };
    auto button = [this, &activate](QToolButton* b, const QString& label, const QString& tip,
                                    const std::function<void()>& action, bool verbatim,
                                    const QString& accessibleSource) {
        b->setObjectName(QStringLiteral("fmt"));
        b->setText(label);
        b->setToolTip(tip);
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::StrongFocus);                              // keyboard users can reach every toolbar action
        b->setMinimumWidth(30);
        b->setMinimumHeight(ThemeManager::scaled(30));
        b->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
        if (!accessibleSource.isEmpty()) {
            b->setAccessibleName(accessibleSource);
            b->setProperty("accessibleNameSourceKey", accessibleSource);
        }
        if (verbatim) LanguageManager::setVerbatimText(b);
        connect(b, &QToolButton::clicked, this, [activate, action] { activate(action); });
        return b;
    };
    auto popupButton = [this, &button](QToolButton* b, const QString& label,
                                       const QString& accessibleSource, const QString& objectName) {
        button(b, label, accessibleSource, [] {}, true, accessibleSource);
        b->setObjectName(objectName);
        b->setPopupMode(QToolButton::InstantPopup);
        return b;
    };
    struct Sym { const char* label; const char* insertion; const char* tip; };
    const Sym quickSymbols[] = {{"θ", "θ", "theta - angle"}, {"λ", "λ", "lambda - wavelength"},
                                {"n₁", "n₁", "refractive index 1"}, {"n₂", "n₂", "refractive index 2"}};
    QToolButton* quickButtons[] = {form.markdownThetaKey, form.markdownLambdaKey,
                                   form.markdownN1Key, form.markdownN2Key};
    for (int i = 0; i < 4; ++i) {
        const Sym& symbol = quickSymbols[i];
        button(quickButtons[i], symbol.label, symbol.tip,
               [this, insertion = QString(symbol.insertion)] { snippet(insertion); }, true, QString());
    }

    auto* symbolsButton = popupButton(form.markdownSymbolsButton, QString::fromUtf8("θ …"),
                                      QStringLiteral("Symbols"), QStringLiteral("markdownSymbolsButton"));
    auto* symbolsMenu = new QMenu(symbolsButton);
    symbolsMenu->setObjectName(QStringLiteral("markdownSymbolsMenu"));
    const Sym moreSymbols[] = {{"φ", "φ", "phi"}, {"α", "α", "alpha"}, {"β", "β", "beta"},
                               {"γ", "γ", "gamma"}, {"δ", "δ", "delta - deviation"}, {"Δ", "Δ", "Delta - difference"},
                               {"π", "π", "pi"}, {"μ", "μ", "mu"}, {"ε", "ε", "epsilon"}, {"ω", "ω", ""},
                               {"σ", "σ", ""}, {"°", "°", "degree"}, {"×", "×", "times"},
                               {"√", "√(%1)", "square root"}, {"≈", "≈", "approximately"},
                               {"≠", "≠", ""}, {"≤", "≤", ""}, {"≥", "≥", ""},
                               {"∝", "∝", ""}, {"∞", "∞", ""}, {"→", "→", "arrow"}, {"±", "±", "plus-minus"}};
    for (const Sym& symbol : moreSymbols) {
        QAction* action = symbolsMenu->addAction(symbol.label);
        if (symbol.tip[0] != '\0') action->setToolTip(symbol.tip);
        else action->setProperty("i18nSkip", true);
        connect(action, &QAction::triggered, this, [this, insertion = QString(symbol.insertion)] {
            if (m_mode == Preview) setMode(Split);
            snippet(insertion);
        });
    }
    symbolsButton->setMenu(symbolsMenu);

    auto* functionsButton = popupButton(form.markdownFunctionsButton, QStringLiteral("f(x)"),
                                        QStringLiteral("Functions"), QStringLiteral("markdownFunctionsButton"));
    auto* functionsMenu = new QMenu(functionsButton);
    functionsMenu->setObjectName(QStringLiteral("markdownFunctionsMenu"));
    for (const QString& function : {QStringLiteral("sin"), QStringLiteral("cos"), QStringLiteral("tan"),
                                    QStringLiteral("arcsin"), QStringLiteral("arccos"), QStringLiteral("arctan"),
                                    QStringLiteral("ln"), QStringLiteral("log"), QStringLiteral("exp")}) {
        QAction* action = functionsMenu->addAction(function);
        action->setProperty("i18nSkip", true);                            // keep function identifiers verbatim
        connect(action, &QAction::triggered, this, [this, function] {
            if (m_mode == Preview) setMode(Split);
            snippet(function + QStringLiteral("(%1)"));
        });
    }
    functionsButton->setMenu(functionsMenu);

    auto* inlineFormula = button(form.markdownInlineFormulaButton, QStringLiteral("$ $"),
                                 QStringLiteral("Inline formula"), [this] { snippet(QStringLiteral("$%1$")); },
                                 true, QStringLiteral("Inline formula"));
    inlineFormula->setObjectName(QStringLiteral("markdownInlineFormulaButton"));

    auto* formulas = form.markdownFormulaMenu;
    formulas->setText(QStringLiteral("Formulas"));
    formulas->setToolTip(QStringLiteral("Insert a standard optics formula"));
    formulas->setAccessibleName(QStringLiteral("Formulas"));
    formulas->setProperty("accessibleNameSourceKey", QStringLiteral("Formulas"));
    formulas->setFocusPolicy(Qt::StrongFocus);
    formulas->setCursor(Qt::PointingHandCursor);
    formulas->setMinimumWidth(30);
    formulas->setMinimumHeight(ThemeManager::scaled(30));
    formulas->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    formulas->setPopupMode(QToolButton::InstantPopup);
    m_formulaMenu = new QMenu(formulas);
    struct F { const char* name; const char* formula; };
    // Quick core optics equations, shared by name with Equation Lab's Formulas menu
    // (which inserts LaTeX forms); course chapter submenus are appended below by
    // setCourseFormulas().
    const F formulaList[] = {
        {"Snell's law", "n₁ sin θ₁ = n₂ sin θ₂"},
        {"Critical angle", "sin θc = n₂ / n₁"},
        {"Thin lens", "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}"},
        {"Lens / mirror equation", "1/f = 1/dₒ + 1/dᵢ"},
        {"Magnification", "m = -dᵢ/dₒ = hᵢ/hₒ"},
        {"Prism deviation", "δ = i₁ + i₂ - A"},
        {"Double slit", "\\Delta y = \\frac{\\lambda L}{d}"},
        {"Single slit", "a \\sin\\theta = m\\lambda"},
        {"Grating", "d \\sin\\theta_m = m\\lambda"},
        {"Newton's rings", "r_m = \\sqrt{\\frac{m\\lambda R}{n}}"},
        {"Malus' law", "I = I₀ cos²θ"},
        {"Brewster's angle", "tan θp = n₂ / n₁"}};
    for (const F& formula : formulaList) {
        QAction* action = m_formulaMenu->addAction(formula.name);
        connect(action, &QAction::triggered, this,
                [this, name = QString(formula.name), expression = QString(formula.formula)] {
            insertFormula(name, expression);
        });
    }
    formulas->setMenu(m_formulaMenu);

    auto* headingsButton = popupButton(form.markdownHeadingsButton, QStringLiteral("H1–4"),
                                       QStringLiteral("Heading levels"), QStringLiteral("markdownHeadingsButton"));
    auto* headingsMenu = new QMenu(headingsButton);
    headingsMenu->setObjectName(QStringLiteral("markdownHeadingsMenu"));
    struct Heading { const char* label; const char* tip; int level; };
    const Heading headingItems[] = {{"H1", "Title (yellow, 18 pt)", 1}, {"H2", "Chapter (orange, 14 pt)", 2},
                                    {"H3", "Section / formula name (green, 12 pt)", 3},
                                    {"H4 ⚠", "Exam warning / note (red, 11 pt)", 4}};
    for (const Heading& heading : headingItems) {
        QAction* action = headingsMenu->addAction(heading.label);
        action->setToolTip(heading.tip);
        connect(action, &QAction::triggered, this, [this, level = heading.level] {
            if (m_mode == Preview) setMode(Split);
            m_editor->setHeadingLevel(level);
        });
    }
    headingsButton->setMenu(headingsMenu);

    auto* bullet = button(form.markdownBulletButton, QStringLiteral("•"), QStringLiteral("Bullet list"),
                          [this] { m_editor->toggleBullet(); }, true, QStringLiteral("Bullet list"));
    bullet->setObjectName(QStringLiteral("markdownBulletButton"));
    auto* tmpl = button(form.markdownTemplateButton, QStringLiteral("Problem template"),
                        QStringLiteral("Problem template"), [this] { insertTemplate(); },
                        false, QStringLiteral("Problem template"));
    tmpl->setObjectName(QStringLiteral("fmtAccent"));
}

void MarkdownWorkspace::snippet(const QString& text) { m_editor->insertSnippet(text); }

void MarkdownWorkspace::insertTemplate() {
    QTextCursor c = m_editor->textCursor();
    const bool startOfLine = c.atBlockStart() && c.block().text().isEmpty();
    const bool emptyDoc = m_editor->document()->isEmpty();
    const QString prefix = (emptyDoc || startOfLine) ? QString() : QString("\n\n");
    c.beginEditBlock();
    c.insertText(prefix);
    const qsizetype start = c.position();
    const QString content = problemTemplate();
    c.insertText(content);
    const qsizetype firstBullet = content.indexOf("- ");
    const qsizetype firstInputPosition = start + (firstBullet >= 0 ? firstBullet + 2 : content.size());
    c.setPosition(static_cast<int>(firstInputPosition)); // QTextCursor uses int positions; the built-in template is short.
    c.endEditBlock();
    m_editor->setTextCursor(c);
    m_editor->ensureCursorVisible();
    m_editor->setFocus();
}

void MarkdownWorkspace::setMarkdown(const QString& markdown) {
    m_editor->setProperty("i18nBuiltinContent", false);
    m_loading = true;
    m_editor->setPlainText(markdown);
    QTextOption editorTextOption = m_editor->document()->defaultTextOption();
    editorTextOption.setTextDirection(Qt::LayoutDirectionAuto);
    m_editor->document()->setDefaultTextOption(editorTextOption);
    m_loading = false;
    m_pending = false;
    m_scrollRatio = 0.0;
    renderPreview();
    updateStats();
}

QString MarkdownWorkspace::markdown() const { return m_editor->toPlainText(); }

void MarkdownWorkspace::flush() {
    m_saveTimer->stop();
    const bool bodyWasPending = m_pending;
    const bool titleWasPending = m_titlePending;
    if (!bodyWasPending && !titleWasPending) return;
    m_pending = false;
    m_titlePending = false;
    emit unsavedStateChanged(false);
    if (titleWasPending) emit titleChanged(noteTitle());
    if (bodyWasPending) emit contentChanged(markdown());
}

void MarkdownWorkspace::setSavedText(const QString& text) {
    setSavedState(text, false);
}

void MarkdownWorkspace::setSavedState(const QString& sourceText, bool unsaved) {
    if (!m_saved) return;
    LanguageManager::instance().setTranslatedText(m_saved, sourceText);
    if (m_saved->property("hasUnsavedChanges").toBool() != unsaved) {
        m_saved->setProperty("hasUnsavedChanges", unsaved);
        repolishWidget(m_saved);
    }
}

void MarkdownWorkspace::captureScrollRatio(Mode sourceMode) {
    auto ratioFrom = [](QScrollBar* bar) -> double {
        if (!bar || bar->maximum() <= 0) return -1.0;
        return std::clamp(static_cast<double>(bar->value()) / static_cast<double>(bar->maximum()), 0.0, 1.0);
    };
    double captured = -1.0;
    if (sourceMode == Edit && m_editor) captured = ratioFrom(m_editor->verticalScrollBar());
    else if (sourceMode == Preview && m_preview) captured = ratioFrom(m_preview->verticalScrollBar());
    else {
        if (m_editor) captured = ratioFrom(m_editor->verticalScrollBar());
        if (captured < 0.0 && m_preview) captured = ratioFrom(m_preview->verticalScrollBar());
    }
    if (captured >= 0.0) m_scrollRatio = captured;
}

void MarkdownWorkspace::restoreScrollRatio() {
    m_syncingScroll = true;
    if (m_editor && m_mode != Preview) {
        if (QScrollBar* bar = m_editor->verticalScrollBar(); bar && bar->maximum() > 0)
            bar->setValue(qRound(m_scrollRatio * bar->maximum()));
    }
    if (m_preview && m_mode != Edit) {
        if (QScrollBar* bar = m_preview->verticalScrollBar(); bar && bar->maximum() > 0)
            bar->setValue(qRound(m_scrollRatio * bar->maximum()));
    }
    m_syncingScroll = false;
}

void MarkdownWorkspace::setMode(Mode mode) {
    const Mode previous = m_mode;
    if (!m_restoringScroll) captureScrollRatio(previous);
    const double savedRatio = m_scrollRatio;
    m_restoringScroll = true;
    m_mode = mode;
    m_modeTabs->setCurrent(mode);
    m_editor->setVisible(mode != Preview);
    m_preview->setVisible(mode != Edit);
    // The Designer splitter contains host slots so the MarkdownEditor subclass can keep its
    // editing behavior. Hide those slots too, otherwise the empty half would still reserve space.
    if (m_editor->parentWidget()) m_editor->parentWidget()->setVisible(mode != Preview);
    if (m_preview->parentWidget()) m_preview->parentWidget()->setVisible(mode != Edit);
    if (mode == Split) updateResponsiveSplitter(!m_splitterInitialized);
    if (mode != Edit) renderPreview();
    if (layout()) layout()->activate();
    m_scrollRatio = savedRatio;
    restoreScrollRatio();
    QTimer::singleShot(0, this, [this, savedRatio] {
        m_scrollRatio = savedRatio;
        restoreScrollRatio();
        m_restoringScroll = false;
    });
}

void MarkdownWorkspace::updateStats() {
    const QString text = markdown();
    const int words = countWords(text);
    const int chars = static_cast<int>(text.size());
    const int lines = text.isEmpty() ? 0 : m_editor->document()->blockCount();
    LanguageManager::instance().setTranslatedText(
        m_stats, QStringLiteral("%1 words · %2 characters · %3 lines").arg(words).arg(chars).arg(lines));
}

/// $x$, $$x$$ and \(x\) become images rendered by the LaTeX engine (readable unicode maths is converted first).
QString MarkdownWorkspace::withFormulaImages(const QString& markdown, QList<QPair<QString, QPixmap>>& resources) const {
    static const QRegularExpression block("\\$\\$\\s*([^$\\n]+?)\\s*\\$\\$");
    static const QRegularExpression inl("\\$(?!\\s)([^$\\n]*[^$\\s]|[^$\\s])\\$");
    static const QRegularExpression paren("\\\\\\(\\s*([^\\n]*?)\\s*\\\\\\)");
    const MarkdownPalette pal = m_highlighter->palette();
    QFont f(ThemeManager::uiFont());
    f.setFamilies(ThemeManager::uiFontFamilies());
    f.setPixelSize(ThemeManager::scaled(15));
    auto image = [&](const QString& formula) {
        const QString name = QString("latex://%1").arg(resources.size());
        const QString latex = LatexRenderer::fromPlainMath(formula);
        QPixmap rendered = LatexRenderer::render(latex, f, pal.math, 2.0);
        resources.append({name, std::move(rendered)});
        return QString("![formula](%1)").arg(name);           // alt text is required: Qt's importer drops ![](...)
    };
    const QString normalized = collapseMultilineDisplayMath(markdown);
    QStringList out;
    bool fenced = false;
    const QStringList lines = normalized.split('\n');
    for (const QString& sourceLine : std::as_const(lines)) {
        QString line = sourceLine;
        if (line.trimmed().startsWith("```")) fenced = !fenced;
        if (!fenced) {
            static const QRegularExpression emptyAlt("!\\[\\s*\\]\\(");   // QTextDocument drops images whose alt text is empty
            line.replace(emptyAlt, "![image](");                          // give them one so the preview keeps them
            for (const QRegularExpression* re : {&block, &inl, &paren}) {
                QString result;
                int last = 0;
                for (auto it = re->globalMatch(line); it.hasNext();) {
                    const auto mt = it.next();
                    result += line.mid(last, mt.capturedStart() - last) + image(mt.captured(1));
                    last = static_cast<int>(mt.capturedEnd());
                }
                line = result + line.mid(last);
            }
        }
        out << line;
    }
    return out.join('\n');
}

void MarkdownWorkspace::renderPreview() {
    if (m_mode == Edit || !m_preview) return;
    if (m_mode == Preview && m_preview->verticalScrollBar()->maximum() > 0) {
        m_scrollRatio = std::clamp(static_cast<double>(m_preview->verticalScrollBar()->value()) /
                                       static_cast<double>(m_preview->verticalScrollBar()->maximum()),
                                   0.0, 1.0);
    }
    m_syncingScroll = true;
    QTextDocument* previewDocument = m_preview->document();
    const QString raw = markdown();
    if (raw.trimmed().isEmpty()) {
        previewDocument->clear();
        previewDocument->setDocumentMargin(ThemeManager::scaled(8));
        m_syncingScroll = false;
        return;
    }
    QList<QPair<QString, QPixmap>> resources;
    const QString source = withFormulaImages(raw, resources);
    previewDocument->setMarkdown(source);
    previewDocument->setDocumentMargin(ThemeManager::scaled(8));
    QTextOption previewTextOption = previewDocument->defaultTextOption();
    previewTextOption.setTextDirection(Qt::LayoutDirectionAuto);
    previewDocument->setDefaultTextOption(previewTextOption);
    for (const auto& [name, pix] : std::as_const(resources))       // resources are added after setMarkdown (it clears the document)
        previewDocument->addResource(QTextDocument::ImageResource, QUrl(name), pix);
    restylePreview();
    if (QScrollBar* bar = m_preview->verticalScrollBar(); bar && bar->maximum() > 0)
        bar->setValue(qRound(m_scrollRatio * bar->maximum()));
    m_syncingScroll = false;
}

/// The Markdown importer knows headings, lists and code spans; reuse the editor's active theme roles.
void MarkdownWorkspace::restylePreview() {
    const MarkdownPalette pal = m_highlighter->palette();
    QTextDocument* doc = m_preview->document();
    struct CharJob { int pos, len; QTextCharFormat fmt; };
    struct ImageJob { int pos, len; QTextImageFormat fmt; };
    struct BlockJob { int pos; QTextBlockFormat fmt; };
    QList<CharJob> charJobs;
    QList<ImageJob> imageJobs;
    QList<BlockJob> blockJobs;
    static const double sizes[] = {0, 18, 14, 12, 11};
    const QColor colors[] = {QColor(), pal.h1, pal.h2, pal.h3, pal.h4};
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const int level = std::min(4, b.blockFormat().headingLevel());
        const bool isQuote = b.blockFormat().property(QTextFormat::BlockQuoteLevel).toInt() > 0;
        if (level > 0) {
            QTextBlockFormat bf = b.blockFormat();
            bf.setTopMargin(level == 1 ? 6 : 8);
            bf.setBottomMargin(4);
            blockJobs.append({b.position(), bf});
        }
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (frag.charFormat().isImageFormat()) {
                QTextImageFormat imgFmt = frag.charFormat().toImageFormat();
                if (imgFmt.name().startsWith(QStringLiteral("latex://"))) {
                    const QVariant res = doc->resource(QTextDocument::ImageResource, QUrl(imgFmt.name()));
                    const QPixmap pix = res.value<QPixmap>();
                    if (!pix.isNull()) {
                        const QSizeF logical = pix.deviceIndependentSize();
                        imgFmt.setWidth(logical.width());
                        imgFmt.setHeight(logical.height());
                        imgFmt.setVerticalAlignment(QTextCharFormat::AlignMiddle);
                        imageJobs.append({frag.position(), frag.length(), imgFmt});
                    }
                }
                continue;
            }
            QTextCharFormat f;
            if (level > 0) {
                f.setForeground(colors[level]);
                f.setFontWeight(QFont::Bold);
                f.setFontPointSize(sizes[level]);
            } else if (frag.charFormat().fontFixedPitch()) {
                f.setForeground(pal.math);
                f.setFontFamilies({ThemeManager::monoFont(), "monospace"});
            } else if (isQuote) {
                f.setForeground(pal.quote);
            } else if (b.textList()) {
                f.setForeground(pal.bullet);
            } else continue;
            charJobs.append({frag.position(), frag.length(), f});
        }
    }
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const BlockJob& bj : std::as_const(blockJobs)) {
        c.setPosition(bj.pos);
        c.setBlockFormat(bj.fmt);
    }
    for (const ImageJob& ij : std::as_const(imageJobs)) {
        c.setPosition(ij.pos);
        c.setPosition(ij.pos + ij.len, QTextCursor::KeepAnchor);
        c.setCharFormat(ij.fmt);
    }
    for (const CharJob& j : std::as_const(charJobs)) {
        c.setPosition(j.pos);
        c.setPosition(j.pos + j.len, QTextCursor::KeepAnchor);
        c.mergeCharFormat(j.fmt);
    }
    c.endEditBlock();
}

void MarkdownWorkspace::applyTheme() {
    m_highlighter->setPalette(MarkdownPalette::forCurrentTheme());
    if (m_mode != Edit && m_preview) renderPreview();
}

} // namespace phy104
