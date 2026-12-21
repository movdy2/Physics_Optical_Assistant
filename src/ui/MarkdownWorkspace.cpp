#include "MarkdownWorkspace.h"
#include "Components.h"
#include "LatexRenderer.h"
#include "LanguageManager.h"
#include "MarkdownHighlighter.h"
#include "ThemeManager.h"
#include "ui_MarkdownWorkspace.h"

#include <QApplication>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QTextOption>
#include <QTimer>
#include <QUrl>
#include <QToolButton>
#include <algorithm>
#include <functional>

namespace phy104 {

// ============================================================================ MarkdownEditor
MarkdownEditor::MarkdownEditor(QWidget* parent) : QPlainTextEdit(parent) {
    setObjectName("mdEditor");
    const auto refreshEditorFont = [this] {
        QFont editorFont(ThemeManager::uiFont());
        editorFont.setFamilies(ThemeManager::uiFontFamilies());
        editorFont.setPixelSize(ThemeManager::scaled(13));
        setFont(editorFont);
        setTabStopDistance(fontMetrics().horizontalAdvance(' ') * 4);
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
    setFocus();
}

void MarkdownEditor::setHeadingLevel(int level) {
    QTextCursor c = textCursor();
    c.beginEditBlock();
    c.movePosition(QTextCursor::StartOfBlock);
    QTextCursor end = c;
    end.movePosition(QTextCursor::EndOfBlock);
    static const QRegularExpression marker("^#{1,6}\\s*");
    const QString line = c.block().text();
    const auto m = marker.match(line);
    const int existing = m.hasMatch() ? static_cast<int>(m.captured().count('#')) : 0;
    c.setPosition(c.block().position() + static_cast<int>(m.hasMatch() ? m.capturedLength() : 0), QTextCursor::KeepAnchor);
    c.removeSelectedText();
    c.setPosition(textCursor().block().position());
    if (level > 0 && existing != level) c.insertText(QString(level, '#') + " ");     // same level again = toggle off
    c.endEditBlock();
    setTextCursor(c);
    setFocus();
}

void MarkdownEditor::toggleBullet() {
    QTextCursor c = textCursor();
    c.beginEditBlock();
    c.movePosition(QTextCursor::StartOfBlock);
    static const QRegularExpression bullet("^\\s*[-*+]\\s");
    const auto m = bullet.match(c.block().text());
    if (m.hasMatch()) { c.setPosition(c.position() + static_cast<int>(m.capturedLength()), QTextCursor::KeepAnchor); c.removeSelectedText(); }
    else c.insertText("- ");
    c.endEditBlock();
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
            if (marker.back().isDigit() == false && (marker.endsWith('.') || marker.endsWith(')'))) {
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

QString MarkdownWorkspace::toPreviewMarkdown(const QString& markdown) {
    static const QRegularExpression block("\\$\\$\\s*([^$\\n]+?)\\s*\\$\\$");
    static const QRegularExpression inl("\\$(?!\\s)([^$\\n]*[^$\\s]|[^$\\s])\\$");
    static const QRegularExpression paren("\\\\\\(\\s*([^\\n]*?)\\s*\\\\\\)");
    QStringList out;
    bool fenced = false;
    const QStringList lines = markdown.split('\n');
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
    form.workspaceTitle->setObjectName("caption");

    m_modeTabs = new ModeTabs({"Edit", "Split", "Preview"});
    m_modeTabs->setFixedWidth(ThemeManager::scaled(210));
    m_modeTabs->setCurrent(Split);
    form.modeTabsLayout->addWidget(m_modeTabs);

    auto* toolbarScroll = form.markdownToolbarScroll;
    toolbarScroll->setFixedHeight(ThemeManager::scaled(48));
    buildToolbar(form);
    const auto refreshScaledGeometry = [this, toolbarScroll] {
        m_modeTabs->setFixedWidth(ThemeManager::scaled(210));
        toolbarScroll->setFixedHeight(ThemeManager::scaled(48));
        if (m_splitter) m_splitter->setHandleWidth(ThemeManager::scaled(6));
        updateResponsiveSplitter();
    };
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshScaledGeometry);

    m_editor = new MarkdownEditor;
    form.markdownEditorSlotLayout->addWidget(m_editor);
    m_highlighter = new GruvboxMarkdownHighlighter(m_editor->document());
    m_preview = form.mdPreview;
    QTextOption previewTextOption = m_preview->document()->defaultTextOption();
    previewTextOption.setTextDirection(Qt::LayoutDirectionAuto);
    m_preview->document()->setDefaultTextOption(previewTextOption);
    m_preview->setOpenExternalLinks(true);
    m_splitter = form.markdownSplitter;
    m_splitter->setHandleWidth(ThemeManager::scaled(6));
    m_splitter->setSizes({1, 1});

    m_stats = form.workspaceStats;
    m_saved = form.workspaceSaved;
    m_stats->setObjectName("caption");
    m_saved->setObjectName("caption");

    // timers: autosave 0.7 s after the last keystroke; the preview and statistics refresh sooner
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(700);
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(120);
    m_statsTimer = new QTimer(this);
    m_statsTimer->setSingleShot(true);
    m_statsTimer->setInterval(200);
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
        m_pending = true;
        m_saved->setText("Editing…");
        m_saveTimer->start();
        m_statsTimer->start();
        if (m_mode != Edit) m_previewTimer->start();
    });
    connect(m_modeTabs, &ModeTabs::currentChanged, this, [this](int i) { setMode(static_cast<Mode>(i)); });
    connect(qApp, &QCoreApplication::aboutToQuit, this, &MarkdownWorkspace::flush);          // never lose the last edit
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, &MarkdownWorkspace::applyTheme);

    applyTheme();
    setMode(Split);
    updateResponsiveSplitter();
    updateStats();
}

void MarkdownWorkspace::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateResponsiveSplitter();
}

void MarkdownWorkspace::updateResponsiveSplitter() {
    if (!m_splitter) return;
    const Qt::Orientation desired = width() < ThemeManager::scaled(900)
        ? Qt::Vertical : Qt::Horizontal;
    if (m_splitter->orientation() == desired) return;
    m_splitter->setOrientation(desired);
    const int extent = desired == Qt::Horizontal ? m_splitter->width() : m_splitter->height();
    if (extent > 1) m_splitter->setSizes({extent / 2, extent - extent / 2});
    else m_splitter->setSizes({1, 1});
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
    auto separator = [this](QFrame* line) {
        line->setFrameShape(QFrame::VLine);
        line->setFixedSize(1, ThemeManager::scaled(18));
        line->setStyleSheet(QString("background-color: %1; border: none;")
                                .arg(ThemeManager::instance().theme().border.name()));
    };
    separator(form.markdownSeparator1);
    separator(form.markdownSeparator2);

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
                               {"π", "π", "pi"}, {"μ", "μ", "mu"}, {"ε", "ε", "epsilon"}, {"°", "°", "degree"},
                               {"×", "×", "times"}, {"√", "√(%1)", "square root"}, {"≈", "≈", "approximately"},
                               {"→", "→", "arrow"}, {"±", "±", "plus-minus"}};
    for (const Sym& symbol : moreSymbols) {
        QAction* action = symbolsMenu->addAction(symbol.label);
        action->setToolTip(symbol.tip);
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
    for (const QString& function : {QStringLiteral("sin"), QStringLiteral("arcsin"),
                                    QStringLiteral("cos"), QStringLiteral("tan")}) {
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
    auto* formulaMenu = new QMenu(formulas);
    struct F { const char* name; const char* formula; };
    const F formulaList[] = {{"Snell's law", "n₁ sin θ₁ = n₂ sin θ₂"}, {"Critical angle", "sin θc = n₂ / n₁"},
                             {"Lens / mirror equation", "1/f = 1/dₒ + 1/dᵢ"}, {"Magnification", "m = -dᵢ/dₒ = hᵢ/hₒ"},
                             {"Prism deviation", "δ = i₁ + i₂ - A"}, {"Double slit", "β = λL / d"},
                             {"Malus' law", "I = I₀ cos²θ"}, {"Brewster's angle", "tan θp = n₂ / n₁"}};
    for (const F& formula : formulaList) {
        QAction* action = formulaMenu->addAction(formula.name);
        connect(action, &QAction::triggered, this,
                [this, name = QString(formula.name), expression = QString(formula.formula)] {
            if (m_mode == Preview) setMode(Split);
            snippet(QStringLiteral("### ") + LanguageManager::instance().text(name) +
                    QStringLiteral("\n- $") + expression + QStringLiteral("$\n"));
        });
    }
    formulas->setMenu(formulaMenu);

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
    renderPreview();
    updateStats();
}

QString MarkdownWorkspace::markdown() const { return m_editor->toPlainText(); }

void MarkdownWorkspace::flush() {
    m_saveTimer->stop();
    if (!m_pending) return;
    m_pending = false;
    emit contentChanged(markdown());
}

void MarkdownWorkspace::setSavedText(const QString& text) { m_saved->setText(text); }

void MarkdownWorkspace::setMode(Mode mode) {
    m_mode = mode;
    m_modeTabs->setCurrent(mode);
    m_editor->setVisible(mode != Preview);
    m_preview->setVisible(mode != Edit);
    // The Designer splitter contains host slots so the MarkdownEditor subclass can keep its
    // editing behavior. Hide those slots too, otherwise the empty half would still reserve space.
    if (m_editor->parentWidget()) m_editor->parentWidget()->setVisible(mode != Preview);
    if (m_preview->parentWidget()) m_preview->parentWidget()->setVisible(mode != Edit);
    if (mode != Edit) renderPreview();
}

void MarkdownWorkspace::updateStats() {
    static const QRegularExpression whitespace("\\s+");
    const QString text = markdown();
    const int words = static_cast<int>(text.split(whitespace, Qt::SkipEmptyParts).size());
    m_stats->setText(QString("%1 words · %2 characters · %3 lines").arg(words).arg(text.size()).arg(m_editor->document()->blockCount()));
}

/// $x$, $$x$$ and \(x\) become images rendered by the LaTeX engine (readable unicode maths is converted first).
QString MarkdownWorkspace::withFormulaImages(const QString& markdown, QList<QPair<QString, QPixmap>>& resources) const {
    static const QRegularExpression block("\\$\\$\\s*([^$\\n]+?)\\s*\\$\\$");
    static const QRegularExpression inl("\\$(?!\\s)([^$\\n]*[^$\\s]|[^$\\s])\\$");
    static const QRegularExpression paren("\\\\\\(\\s*([^\\n]*?)\\s*\\\\\\)");
    const MarkdownPalette pal = m_highlighter->palette();
    QFont f(ThemeManager::uiFont());
    f.setFamilies(ThemeManager::uiFontFamilies());
    f.setPixelSize(ThemeManager::scaled(16));
    auto image = [&](const QString& formula) {
        const QString name = QString("latex://%1").arg(resources.size());
        resources.append({name, LatexRenderer::render(LatexRenderer::fromPlainMath(formula), f, pal.math, 2.0)});
        return QString("![formula](%1)").arg(name);           // alt text is required: Qt's importer drops ![](...)
    };
    QStringList out;
    bool fenced = false;
    const QStringList lines = markdown.split('\n');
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
    if (m_mode == Edit) return;
    const int scroll = m_preview->verticalScrollBar()->value();
    QList<QPair<QString, QPixmap>> resources;
    const QString source = withFormulaImages(markdown(), resources);
    QTextDocument* previewDocument = m_preview->document();
    previewDocument->setMarkdown(source);
    QTextOption previewTextOption = previewDocument->defaultTextOption();
    previewTextOption.setTextDirection(Qt::LayoutDirectionAuto);
    previewDocument->setDefaultTextOption(previewTextOption);
    for (const auto& [name, pix] : std::as_const(resources))       // resources are added after setMarkdown (it clears the document)
        m_preview->document()->addResource(QTextDocument::ImageResource, QUrl(name), pix);
    restylePreview();
    m_preview->verticalScrollBar()->setValue(scroll);
}

/// The Markdown importer knows headings, lists and code spans; give them the Gruvbox roles of the editor.
void MarkdownWorkspace::restylePreview() {
    const MarkdownPalette pal = m_highlighter->palette();
    QTextDocument* doc = m_preview->document();
    struct Job { int pos, len; QTextCharFormat fmt; };
    QList<Job> jobs;
    static const double sizes[] = {0, 18, 14, 12, 11};
    const QColor colors[] = {QColor(), pal.h1, pal.h2, pal.h3, pal.h4};
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        const int level = std::min(4, b.blockFormat().headingLevel());
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (frag.charFormat().isImageFormat()) continue;                   // formulas are images now
            QTextCharFormat f;
            if (level > 0) {
                f.setForeground(colors[level]);
                f.setFontWeight(QFont::Bold);
                f.setFontPointSize(sizes[level]);
            } else if (frag.charFormat().fontFixedPitch()) {
                f.setForeground(pal.math);
                f.setFontFamilies({ThemeManager::monoFont(), "monospace"});
            } else if (b.textList()) {
                f.setForeground(pal.bullet);
            } else continue;
            jobs.append({frag.position(), frag.length(), f});
        }
    }
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const Job& j : std::as_const(jobs)) {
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
