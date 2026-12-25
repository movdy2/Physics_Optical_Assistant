#include "EquationLabPage.h"
#include "AppContext.h"
#include "Components.h"
#include "EquationText.h"
#include "ExpressionEvaluator.h"
#include "LatexFormatter.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "NourElAin.h"
#include "NumberFormat.h"
#include "Plots.h"
#include "ScientificKeyboard.h"
#include "SolverEngine.h"
#include "ThemeManager.h"
#include "Units.h"
#include "ui_EquationLabPage.h"
#include "ui_EquationRenderPanel.h"
#include "ui_EquationSourcePanel.h"

#include <QApplication>
#include <QColor>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStyle>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFormat>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace phy104 {
namespace {

constexpr int kComputedPreviewRole = Qt::UserRole + 1;

/// Sensible starting values for common optics symbols (the design example: m = 4, λ = 600 nm, R = 1 m, n = 1).
std::pair<QString, QString> defaultsFor(const std::string& id) {
    if (id == "lambda" || id == "lambda_0") return {"600", "nm"};
    if (id == "m") return {"4", ""};
    if (id == "R") return {"1", "m"};
    if (id == "r_m" || id == "r" || id == "Delta_y") return {"", "mm"};
    return {"1", ""};
}

/// 4 decimals like the LCD of the design ("1.5492"); very small or large values use LaTeX scientific notation.
QString shownLatexNumber(double v) {
    if (v == 0.0 || (std::fabs(v) >= 1e-3 && std::fabs(v) < 1e6)) return QString::number(v, 'f', 4);
    return QString::fromStdString(LatexFormatter::number(v));
}

/// Plain-text companion for table cells and accessible result text (avoids raw "\times10^{...}").
QString shownPlainNumber(double v) {
    if (v == 0.0 || (std::fabs(v) >= 1e-3 && std::fabs(v) < 1e6)) return QString::number(v, 'f', 4);
    return QString::fromStdString(NumberFormat::general(v, 6));
}

std::string numberText(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.12g", v);
    return buf;
}

QString compactEquation(QString equation) {
    static const QRegularExpression whitespace(QString::fromLatin1(R"(\s+)"));
    static const QRegularExpression implicitOne(QString::fromLatin1(R"((^|[=+\-*/(])1\*)"));
    equation.remove(whitespace);
    equation.replace(implicitOne, QString::fromLatin1(R"(\1)"));
    return equation;
}

QString normalizeNumericSource(const QString& raw, const QString& unit) {
    QString out;
    out.reserve(raw.size());
    const QString trimmedUnit = unit.trimmed();
    const bool degreeField = trimmedUnit == QStringLiteral("deg") || trimmedUnit == QStringLiteral("°");
    const QString trimmedRaw = raw.trimmed();
    for (const QChar ch : trimmedRaw) {
        const ushort u = ch.unicode();
        if (u >= 0x0660 && u <= 0x0669) {
            out.append(QLatin1Char(static_cast<char>('0' + (u - 0x0660))));
        } else if (u >= 0x06F0 && u <= 0x06F9) {
            out.append(QLatin1Char(static_cast<char>('0' + (u - 0x06F0))));
        } else if (u == 0x066B || ch == QLatin1Char(',')) {
            out.append(QLatin1Char('.'));
        } else if (u == 0x00B0) {
            if (!degreeField) out.append(QStringLiteral("*(pi/180)"));
        } else {
            out.append(ch);
        }
    }
    return out.trimmed();
}

bool numericValue(const QString& text, double* value, QString* reason = nullptr, const QString& unit = {}) {
    const QString source = normalizeNumericSource(text, unit);
    if (source.isEmpty()) {
        if (reason) *reason = QStringLiteral("Enter a numeric value.");
        return false;
    }
    try {
        const double parsed = ExpressionEvaluator::evaluate(source.toStdString(), {});
        if (!std::isfinite(parsed)) {
            if (reason) *reason = QStringLiteral("The value must be finite.");
            return false;
        }
        if (value) *value = parsed;
        return true;
    } catch (const std::exception& error) {
        if (reason) *reason = QString::fromUtf8(error.what());
        return false;
    }
}

SolveResult solveEquationWithAngleDomains(Formula formula,
                                          const std::map<std::string, std::string>& inputs,
                                          const std::string& output,
                                          bool isAngleOutput,
                                          const std::map<std::string, double>& knownValuesSI) {
    SolverEngine engine;
    const std::size_t eq = formula.equation.find('=');
    if (!isAngleOutput || eq == std::string::npos) return engine.solve(formula, inputs);

    const std::string lhs = formula.equation.substr(0, eq);
    const std::string rhs = formula.equation.substr(eq + 1);
    const auto lhsIds = ExpressionEvaluator::identifiers(lhs);
    const auto rhsIds = ExpressionEvaluator::identifiers(rhs);
    const bool isolatedLhs = lhs == output && std::find(rhsIds.begin(), rhsIds.end(), output) == rhsIds.end();
    const bool isolatedRhs = rhs == output && std::find(lhsIds.begin(), lhsIds.end(), output) == lhsIds.end();
    if (isolatedLhs || isolatedRhs) return engine.solve(formula, inputs);

    auto setUnknownUnit = [&](const std::string& u) {
        for (auto& v : formula.variables) {
            if (v.id == output) v.unit = u;
        }
    };

    std::vector<double> candidates;
    SolveResult baseResult;

    // 1. Acute/supplementary physical angle sweep [0, pi] (0.05 deg uniform grid).
    setUnknownUnit("deg");
    SolveResult acute = engine.solve(formula, inputs);
    if (acute.ok) {
        if (acute.value >= -1e-6 && acute.value <= 90.0 + 1e-6) {
            acute.value *= std::numbers::pi / 180.0;
            return acute;
        }
        baseResult = acute;
        candidates.push_back(acute.value * std::numbers::pi / 180.0);
        for (double other : acute.otherSolutions) {
            candidates.push_back(other * std::numbers::pi / 180.0);
        }
    }

    auto residualAt = [&](double x) -> double {
        VariableMap vars;
        for (const auto& [k, v] : knownValuesSI) vars[k] = v;
        vars[output] = x;
        try {
            const double l = ExpressionEvaluator::evaluate(lhs, vars);
            const double r = ExpressionEvaluator::evaluate(rhs, vars);
            if (!std::isfinite(l) || !std::isfinite(r)) return std::numeric_limits<double>::infinity();
            const double scale = std::max({1.0, std::fabs(l), std::fabs(r)});
            return std::fabs(l - r) / scale;
        } catch (const std::exception&) {
            return std::numeric_limits<double>::infinity();
        }
    };

    // 2. Uniform phase sweep [0, 4*pi] + wrapped negative branch [-2*pi, 0] for negative orders/grazing.
    setUnknownUnit("rad");
    SolveResult phase = engine.solve(formula, inputs);
    if (phase.ok) {
        if (!baseResult.ok) baseResult = phase;
        std::vector<double> raw = {phase.value};
        raw.insert(raw.end(), phase.otherSolutions.begin(), phase.otherSolutions.end());
        for (double r : raw) {
            candidates.push_back(r);
            for (double shift : {std::numbers::pi, 2.0 * std::numbers::pi}) {
                const double wrapped = r - shift;
                if (residualAt(wrapped) <= 1e-8) candidates.push_back(wrapped);
            }
        }
    }

    // 3. General real-line sweep for non-periodic angle expressions.
    setUnknownUnit("");
    SolveResult general = engine.solve(formula, inputs);
    if (general.ok) {
        if (!baseResult.ok) baseResult = general;
        candidates.push_back(general.value);
        candidates.insert(candidates.end(), general.otherSolutions.begin(), general.otherSolutions.end());
    }

    if (candidates.empty()) return general;

    auto rankOf = [](double x) -> std::pair<int, double> {
        constexpr double pi = std::numbers::pi;
        constexpr double eps = 1e-7;
        if (x >= -pi / 2.0 - eps && x <= pi / 2.0 + eps) return {0, std::fabs(x)};
        if (x >= -eps && x <= pi + eps) return {1, std::fabs(x)};
        if (x >= -pi - eps && x <= pi + eps) return {2, std::fabs(x)};
        return {3, std::fabs(x)};
    };

    double best = candidates.front();
    for (double c : candidates) {
        if (rankOf(c) < rankOf(best)) best = c;
    }
    baseResult.ok = true;
    baseResult.value = best;
    return baseResult;
}

void setTranslatedPanelMeta(Panel* panel, const QString& source) {
    if (!panel) return;
    panel->setMeta(source);
    if (QLabel* label = panel->findChild<QLabel*>(QStringLiteral("panelMeta")))
        LanguageManager::instance().setTranslatedText(label, source.toUpper());
}

} // namespace

EquationLabPage::EquationLabPage(AppContext* ctx, std::vector<ScientificPage> keyboardPages,
                                 std::vector<Chapter> chapters, std::vector<Formula> formulas, QWidget* parent)
    : BasePage("Equation Lab", "LATEX WORKSPACE / Edit, preview & evaluate an optics equation", ctx, parent) {
    useSaveExportHeader();
    auto* equationLabFormHost = new QWidget(this);
    Ui::EquationLabPage form;
    form.setupUi(equationLabFormHost);
    form.eqColumns->setStretch(0, 6); // give the source and docked keyboard a little more working width
    form.eqColumns->setStretch(1, 5);
    form.eqColumns->setSpacing(ThemeManager::space(UiSpace::Section));
    content()->addWidget(equationLabFormHost, 1);

    // The Designer form owns the two-column page structure; C++ supplies the live editor panels.
    m_sourcePanel = new Panel("LaTeX source");
    auto* sourcePanelContent = new QWidget;
    Ui::EquationSourcePanel sourceForm;
    sourceForm.setupUi(sourcePanelContent);
    m_sourcePanel->body()->addWidget(sourcePanelContent, 1);
    form.eqSourceHostLayout->addWidget(m_sourcePanel, 1);   // without this the panel (and its editor) never reaches the page tree

    // The same Formulas button and the same formula data as the Notes toolbar,
    // replacing the old Insert template menu: quick optics formulas first, then
    // every shipped course formula grouped by chapter from the content database.
    // Unlike Notes, Equation Lab source lines are bare LaTeX, so formulas are
    // inserted without the surrounding $...$ math markers.
    auto* formulasButton = sourceForm.eqFormulasButton;
    formulasButton->setText(QStringLiteral("Formulas"));
    formulasButton->setToolTip(QStringLiteral("Insert a standard optics formula"));
    formulasButton->setAccessibleName(QStringLiteral("Formulas"));
    formulasButton->setProperty("accessibleNameSourceKey", QStringLiteral("Formulas"));
    formulasButton->setFocusPolicy(Qt::StrongFocus);
    formulasButton->setCursor(Qt::PointingHandCursor);
    formulasButton->setMinimumWidth(30);
    formulasButton->setMinimumHeight(ThemeManager::scaled(30));
    formulasButton->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    formulasButton->setPopupMode(QToolButton::InstantPopup);
    auto* menu = new QMenu(formulasButton);
    struct F { const char* name; const char* latex; };
    const F quickFormulas[] = {
        {"Snell's law", "n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2"},
        {"Critical angle", "\\sin\\theta_c = \\frac{n_2}{n_1}"},
        {"Thin lens", "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}"},
        {"Lens / mirror equation", "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}"},
        {"Magnification", "m = -\\frac{d_i}{d_o}"},
        {"Prism deviation", "\\delta = i_1 + i_2 - A"},
        {"Double slit", "\\Delta y = \\frac{\\lambda L}{d}"},
        {"Single slit", "a \\sin\\theta = m\\lambda"},
        {"Grating", "d \\sin\\theta_m = m\\lambda"},
        {"Newton's rings", "r_m = \\sqrt{\\frac{m\\lambda R}{n}}"},
        {"Malus' law", "I = I_0 \\cos^2\\theta"},
        {"Brewster's angle", "\\tan\\theta_p = \\frac{n_2}{n_1}"}};
    for (const F& formula : quickFormulas) {
        QAction* action = menu->addAction(formula.name);
        connect(action, &QAction::triggered, this, [this, latex = QString(formula.latex)] {
            insertFormulaLine(latex);
        });
    }
    for (const Chapter& chapter : chapters) {
        std::vector<const Formula*> matching;
        for (const Formula& formula : formulas) {
            if (formula.chapter == chapter.id && !formula.latex.empty()) matching.push_back(&formula);
        }
        if (matching.empty()) continue;
        auto* chapterMenu = new QMenu(QString::fromStdString(chapter.title), menu);
        for (const Formula* formula : matching) {
            QAction* action = chapterMenu->addAction(QString::fromStdString(formula->name));
            connect(action, &QAction::triggered, this, [this, latex = QString::fromStdString(formula->latex)] {
                insertFormulaLine(latex);
            });
        }
        menu->addMenu(chapterMenu);
    }
    formulasButton->setMenu(menu);
    m_keyboardToggle = sourceForm.eqKeyboardToggle;
    m_keyboardToggle->setObjectName("fmtAccent");
    m_keyboardToggle->setCheckable(true);
    m_keyboardToggle->setText("Keyboard · closed");
    sourceForm.eqSourceModeLabel->setObjectName("hint");
    sourceForm.eqSourceModeLabel->setText("One equation per line · the caret selects the active line");
    sourceForm.eqSourceModeLabel->setToolTip("Each source line is parsed independently; move the caret to switch equations.");

    m_source = sourceForm.eqSourceEditor;
    m_source->setObjectName("mdEditor");
    m_source->setAccessibleName("LaTeX equation source");
    m_source->setPlaceholderText(LanguageManager::instance().text(
        QStringLiteral("Type a LaTeX equation here. Example: r_m = \\sqrt{\\frac{m\\lambda R}{n}}")));
    m_source->setMinimumHeight(ThemeManager::scaled(120));
    m_source->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    const auto refreshSourceFont = [this] {
        QFont sourceFont(ThemeManager::monoFont());
        sourceFont.setPixelSize(ThemeManager::scaled(16));
        m_source->setFont(sourceFont);
        m_source->setTabStopDistance(m_source->fontMetrics().horizontalAdvance(' ') * 4);
    };
    refreshSourceFont();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshSourceFont);
    std::string initial;
    if (!ctx->log.equations().empty()) {
        for (const auto& e : ctx->log.equations()) initial += (initial.empty() ? "" : "\n") + e;
    }
    m_source->setPlainText(QString::fromStdString(initial));
    m_position = sourceForm.eqSourcePosition;
    m_position->setObjectName("eqSourcePosition");
    m_position->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_parse = sourceForm.eqSourceParse;
    m_parse->setObjectName("eqParseDiagnostic");

    // ---------------------------------------------------------------- right: source equation, substitutions and computed result stay visually distinct
    m_renderPanel = new Panel("Equation preview and result", "");
    auto* renderPanelContent = new QWidget;
    Ui::EquationRenderPanel renderForm;
    renderForm.setupUi(renderPanelContent);
    m_renderPanel->body()->addWidget(renderPanelContent, 1);
    renderForm.eqRenderedCaption->setObjectName("eqRenderedCaptionLabel");
    renderForm.eqRenderedCaption->setProperty("equationSectionLabel", true);
    renderForm.eqSubstitutionCaption->setObjectName("eqSubstitution");
    renderForm.eqSubstitutionCaption->setProperty("equationSectionLabel", true);
    renderForm.eqComputedCaption->setObjectName("eqComputedCaptionLabel");
    renderForm.eqComputedCaption->setProperty("equationSectionLabel", true);
    m_substitutionLabel = renderForm.eqSubstitutionCaption;
    m_substitutionHost = renderForm.eqSubstitutionHost;
    m_resultUnits = renderForm.eqResultUnits;
    m_resultUnits->setObjectName("eqResultUnits");

    m_rendered = new LatexWidget;
    m_rendered->setObjectName("eqRenderedSource");
    m_rendered->setAccessibleName("Rendered source equation");
    m_rendered->setPointSize(30);
    renderForm.eqRenderedLayout->addWidget(m_rendered);
    m_substitution = new LatexWidget;
    m_substitution->setObjectName("eqSubstitution");
    m_substitution->setPointSize(16);
    renderForm.eqSubstitutionLayout->addWidget(m_substitution);
    m_result = new LatexWidget;
    m_result->setObjectName("eqComputedResult");
    m_result->setAccessibleName("Computed equation result");
    m_result->setCardStyle(true);
    m_result->setPointSize(28);
    renderForm.eqResultLayout->addWidget(m_result, 1);

    // Optional graph: plotted when the active line is a bare expression in one variable.
    m_plot = new LineChart;
    m_plot->setMinimumHeight(150);
    m_plot->setAntialiased(true);
    m_plot->hide();
    renderForm.eqPlotLayout->addWidget(m_plot);
    form.eqRenderHostLayout->addWidget(m_renderPanel);

    m_varsPanel = new Panel("Extracted variables", "");
    m_vars = new QTableWidget(0, 4);
    m_vars->setObjectName("eqVariablesTable");
    m_vars->setHorizontalHeaderLabels({"SYMBOL", "VALUE", "UNIT", "STATUS"});
    m_vars->verticalHeader()->hide();
    m_vars->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_vars->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_vars->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_vars->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_vars->setSelectionMode(QAbstractItemView::SingleSelection);
    m_vars->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_vars->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::SelectedClicked |
                            QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
    m_vars->setShowGrid(false);
    m_vars->setToolTip("Edit known values and units directly. Units are converted to SI; dimensional compatibility is not inferred.");
    m_varsPanel->body()->setContentsMargins(
        ThemeManager::space(UiSpace::Section), 0,
        ThemeManager::space(UiSpace::Section), ThemeManager::space(UiSpace::Standard));
    m_varsPanel->body()->addWidget(m_vars);
    form.eqVariablesHostLayout->addWidget(m_varsPanel, 1);

    // ---------------------------------------------------------------- keyboard popup (docked bottom-left)
    m_keyboard = new ScientificKeyboard(std::move(keyboardPages), this);
    m_keyboard->setTarget(m_source);
    m_keyboard->setMinimumSize(0, ThemeManager::scaled(205));
    m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(260), 220, 315));
    m_keyboard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sourceForm.eqKeyboardHostLayout->addWidget(m_keyboard); // dock inside the source column; never cover the variables table
    m_keyboard->hide();

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(120);
    connect(m_timer, &QTimer::timeout, this, &EquationLabPage::evaluate);
    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        const QTextCursor cursor = m_source->textCursor();
        const QString positionSource = QStringLiteral("Line %1 · Column %2")
                                           .arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1);
        LanguageManager::instance().setTranslatedText(m_position, positionSource);
        m_position->setAccessibleName(m_position->text());
        const QString keyboardState = m_keyboardToggle->isChecked()
            ? QStringLiteral("Keyboard · open") : QStringLiteral("Keyboard · closed");
        m_keyboardToggle->setText(LanguageManager::instance().text(keyboardState));
    });
    connect(m_source, &QPlainTextEdit::textChanged, m_timer, qOverload<>(&QTimer::start));
    connect(m_source, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        const QTextCursor cursor = m_source->textCursor();
        const QString positionSource = QStringLiteral("Line %1 · Column %2")
                                           .arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1);
        LanguageManager::instance().setTranslatedText(m_position, positionSource);
        m_position->setAccessibleName(m_position->text());
        refreshSourceDecorations();
        m_timer->start();                                            // the active equation is the line under the caret
    });
    connect(m_vars, &QTableWidget::itemChanged, this, [this] { if (!m_updatingTable) m_timer->start(); });
    connect(m_keyboardToggle, &QToolButton::toggled, this, &EquationLabPage::showKeyboard);
    connect(m_keyboard, &ScientificKeyboard::closeRequested, this, [this] {
        m_keyboardToggle->setChecked(false);
        m_source->setFocus(Qt::OtherFocusReason);
    });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        m_source->setMinimumHeight(ThemeManager::scaled(120));
        m_keyboard->setMinimumHeight(ThemeManager::scaled(205));
        m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(260), 220, 315));
        refreshSourceDecorations();
        evaluate();
    });
    connect(m_source, &QPlainTextEdit::textChanged, this, [this] { saveEquations(); });
    connect(ctx, &AppContext::sessionReset, this, [this] {
        // A new session cleared the equations: reload from the (now empty) log without
        // writing the cleared editor straight back as a fresh edit.
        const QSignalBlocker blocker(m_source);
        m_source->clear();
        evaluate();
    });
    const QTextCursor initialCursor = m_source->textCursor();
    LanguageManager::instance().setTranslatedText(m_position,
        QStringLiteral("Line %1 · Column %2").arg(initialCursor.blockNumber() + 1).arg(initialCursor.positionInBlock() + 1));
    m_position->setAccessibleName(m_position->text());
    refreshSourceDecorations();
    evaluate();
}

void EquationLabPage::insertFormulaLine(const QString& latex) {
    if (m_source->toPlainText().trimmed().isEmpty()) {
        m_source->setPlainText(latex);
        QTextCursor cursor = m_source->textCursor();
        cursor.movePosition(QTextCursor::End);
        m_source->setTextCursor(cursor);
    } else {
        QTextCursor cursor = m_source->textCursor();
        cursor.movePosition(QTextCursor::End);
        cursor.insertBlock();
        cursor.insertText(latex);
        m_source->setTextCursor(cursor);
    }
    m_source->setFocus(Qt::OtherFocusReason);
}

QString EquationLabPage::resultText() const { return m_resultText; }

QTextBlock EquationLabPage::activeEquationBlock() const {
    const QTextBlock current = m_source->textCursor().block();
    if (current.isValid() && !current.text().trimmed().isEmpty()) return current;
    for (QTextBlock block = m_source->document()->begin(); block.isValid(); block = block.next())
        if (!block.text().trimmed().isEmpty()) return block;
    return {};
}

QString EquationLabPage::currentEquation() const {
    const QTextBlock block = activeEquationBlock();
    return block.isValid() ? block.text() : QString();
}

void EquationLabPage::saveEquations() {
    std::vector<std::string> lines;
    const QStringList allLines = m_source->toPlainText().split('\n');
    for (const QString& l : allLines) if (!l.trimmed().isEmpty()) lines.push_back(l.toStdString());
    m_ctx->setEquations(std::move(lines));                  // kept in memory now, written to the session after a typing pause
}

void EquationLabPage::rebuildTable(const std::vector<std::string>& ids, const std::string& output) {
    m_updatingTable = true;
    for (const auto& id : ids)
        if (!m_values.count(id)) { const auto d = defaultsFor(id); m_values[id] = {d.first, d.second}; }

    m_vars->setRowCount(static_cast<int>(ids.size()));
    const Theme& theme = ThemeManager::instance().theme();
    int known = 0;
    for (int row = 0; row < static_cast<int>(ids.size()); ++row) {
        const std::string& id = ids[static_cast<std::size_t>(row)];
        const QString idText = QString::fromStdString(id);
        QString latex;
        try {
            latex = QString::fromStdString(EquationText::expressionToLatex(id));
        } catch (const std::runtime_error&) {
            latex = idText;
        }

        auto* symbol = new QTableWidgetItem(idText); // stable parser key, kept separate from the rendered label
        symbol->setData(Qt::UserRole, idText);
        symbol->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        symbol->setForeground(theme.amberText);
        symbol->setToolTip(idText);
        LanguageManager::setUserContent(symbol);

        auto* symbolView = new LatexWidget;
        symbolView->setObjectName(QStringLiteral("eqVariableSymbol"));
        symbolView->setLatex(latex);
        symbolView->setPointSize(14);
        symbolView->setAccessibleName(idText);
        symbolView->setToolTip(idText);
        LanguageManager::setUserContent(symbolView);

        const VarState& state = m_values[id];
        const bool isOutput = id == output;
        auto* value = new QTableWidgetItem(state.value);
        auto* unit = new QTableWidgetItem(state.unit);
        value->setData(Qt::UserRole, isOutput);
        Qt::ItemFlags valueFlags = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
        if (!isOutput) valueFlags |= Qt::ItemIsEditable;
        value->setFlags(valueFlags);
        unit->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        value->setToolTip(isOutput ? QStringLiteral("Computed output; enter its display unit in the UNIT column.")
                                   : QStringLiteral("Known value; edit directly."));
        unit->setToolTip(QStringLiteral("Supported units convert to SI. Leave empty for a dimensionless value."));
        LanguageManager::setUserContent(value);
        LanguageManager::setUserContent(unit);

        const std::string unitName = state.unit.trimmed().isEmpty() ? std::string() : state.unit.trimmed().toStdString();
        const bool validUnit = Units::toSI(unitName).has_value();
        double parsedValue = 0.0;
        const bool validValue = isOutput || numericValue(state.value, &parsedValue, nullptr, state.unit);
        QString status;
        if (isOutput) {
            status = QStringLiteral("Output");
            value->setForeground(theme.dim);
        } else {
            ++known;
            if (!validUnit) status = QStringLiteral("Invalid unit");
            else if (state.value.trimmed().isEmpty()) status = QStringLiteral("Enter value");
            else if (!validValue) status = QStringLiteral("Invalid value");
            else status = QStringLiteral("Known");
        }
        if (!validUnit) {
            unit->setForeground(theme.errorText);
            unit->setBackground(theme.errorBg);
            unit->setToolTip(LanguageManager::instance().text(QStringLiteral("Unknown unit; use a supported SI unit or leave it empty.")));
        }
        if (!isOutput && !validValue && !state.value.trimmed().isEmpty()) {
            value->setForeground(theme.errorText);
            value->setBackground(theme.errorBg);
        }
        auto* stateItem = new QTableWidgetItem(LanguageManager::instance().text(status));
        stateItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        stateItem->setForeground((!validUnit || (!isOutput && !validValue)) ? theme.errorText
                                  : isOutput ? theme.limeText : theme.mutedText);
        stateItem->setToolTip(LanguageManager::instance().text(status));

        m_vars->setItem(row, 0, symbol);
        m_vars->setCellWidget(row, 0, symbolView);
        m_vars->setItem(row, 1, value);
        m_vars->setItem(row, 2, unit);
        m_vars->setItem(row, 3, stateItem);
        m_vars->setRowHeight(row, ThemeManager::scaled(34));
    }
    const QString tableMetaSource = QStringLiteral("%1 KNOWN · %2 OUTPUT").arg(known).arg(output.empty() ? 0 : 1);
    setTranslatedPanelMeta(m_varsPanel, tableMetaSource);
    m_updatingTable = false;
}

void EquationLabPage::refreshSourceDecorations() {
    if (!m_source) return;
    QList<QTextEdit::ExtraSelection> selections;
    const Theme& theme = ThemeManager::instance().theme();
    const QTextCursor active = m_source->textCursor();
    if (!active.hasSelection()) {
        QTextEdit::ExtraSelection currentLine;
        currentLine.cursor = active;
        currentLine.cursor.clearSelection();
        currentLine.cursor.select(QTextCursor::LineUnderCursor);
        QColor lineColor = theme.accentPrimaryTint;
        lineColor.setAlpha(60);
        currentLine.format.setBackground(lineColor);
        currentLine.format.setProperty(QTextFormat::FullWidthSelection, true);
        selections.append(currentLine);
    }
    if (m_errorBlockNumber >= 0 && m_errorOffsetInBlock >= 0) {
        const QTextBlock block = m_source->document()->findBlockByNumber(m_errorBlockNumber);
        if (block.isValid()) {
            const int lineLength = static_cast<int>(block.text().size());
            int start = block.position() + std::clamp(m_errorOffsetInBlock, 0, lineLength);
            int end = start;
            if (m_errorOffsetInBlock < lineLength) end = std::min(start + std::max(1, m_errorSpan), block.position() + lineLength);
            else if (lineLength > 0) { start = block.position() + lineLength - 1; end = start + 1; }
            if (end > start) {
                QTextEdit::ExtraSelection error;
                error.cursor = QTextCursor(m_source->document());
                error.cursor.setPosition(start);
                error.cursor.setPosition(end, QTextCursor::KeepAnchor);
                error.format.setBackground(theme.errorBg);
                error.format.setUnderlineColor(theme.errorText);
                error.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
                selections.append(error);
            }
        }
    }
    m_source->setExtraSelections(selections);
}

void EquationLabPage::setParseDiagnostic(const QString& sourceMessage, bool error) {
    setParseDiagnostic(sourceMessage, LanguageManager::instance().text(sourceMessage), error);
}

void EquationLabPage::setParseDiagnostic(const QString& sourceMessage, const QString& displayMessage, bool error) {
    const QString paddedSource = QStringLiteral(" ") + sourceMessage;
    const QString paddedDisplay = QStringLiteral(" ") + displayMessage;
    m_parse->setProperty("i18nSource_text", paddedSource);
    m_parse->setProperty("i18nLast_text", paddedDisplay);
    m_parse->setProperty("i18nLanguage_text", LanguageManager::instance().isArabic() ? 1 : 0);
    m_parse->setText(paddedDisplay);
    if (!m_parse->property("hasDiagnosticError").isValid() ||
        m_parse->property("hasDiagnosticError").toBool() != error) {
        m_parse->setProperty("hasDiagnosticError", error);
        if (m_parse->style()) {
            m_parse->style()->unpolish(m_parse);
            m_parse->style()->polish(m_parse);
        }
        m_parse->update();
    }
}

void EquationLabPage::evaluate() {
    // Keep direct edits before rebuilding the rows, using the parser id rather than the rendered symbol.
    for (int row = 0; row < m_vars->rowCount(); ++row) {
        const QTableWidgetItem* symbol = m_vars->item(row, 0);
        const QTableWidgetItem* value = m_vars->item(row, 1);
        const QTableWidgetItem* unit = m_vars->item(row, 2);
        if (!symbol || !value || !unit) continue;
        const QString idText = symbol->data(Qt::UserRole).toString().isEmpty()
                                   ? symbol->text() : symbol->data(Qt::UserRole).toString();
        VarState& state = m_values[idText.toStdString()];
        // The output row's value cell is read-only in the UI, but whatever text stands there is the
        // student's and must survive a rebuild like every other cell (the language walk relies on
        // the same rule): ignore only the solver preview string this page wrote itself.
        const QString previewText = value->data(kComputedPreviewRole).toString();
        if (previewText.isEmpty() || value->text() != previewText) {
            state.value = value->text();
        }
        state.unit = unit->text();
    }

    const QString line = currentEquation();
    m_rendered->setLatex(line.trimmed());
    m_result->setLatex({});
    m_substitution->setLatex({});
    m_substitutionLabel->hide();
    m_substitutionHost->hide();
    m_resultUnits->clear();
    m_resultUnits->hide();
    m_resultText.clear();
    m_plot->hide();
    m_parsedOk = false;
    m_errorBlockNumber = -1;
    m_errorOffsetInBlock = -1;
    m_parse->setProperty("diagnosticLine", -1);
    m_parse->setProperty("diagnosticColumn", -1);
    m_parse->setProperty("diagnosticOffset", -1);
    refreshSourceDecorations();

    const auto& language = LanguageManager::instance();
    if (line.trimmed().isEmpty()) {
        m_rendered->setLatex({});
        setTranslatedPanelMeta(m_renderPanel, QString());
        setParseDiagnostic(QStringLiteral("Type a LaTeX equation or choose a template."), false);
        rebuildTable({}, "");
        return;
    }

    if (NourElAin::isUnlockAlias(line)) {
        const bool wasUnlocked = ThemeManager::isNourElAinUnlocked();
        const bool unlocked = wasUnlocked || ThemeManager::instance().revealNourElAin();
        if (unlocked) {
            m_rendered->setLatex(QString());
            setTranslatedPanelMeta(m_renderPanel, QString());
            if (wasUnlocked) {
                // Second visit: wear the palette, not just reveal it. The first entry keeps the
                // reveal-only contract (the Appearance menu gains the variants, nothing changes).
                const QString id = ThemeManager::instance().isDark()
                    ? QStringLiteral("nour-el-ain-dark-ocean")
                    : QStringLiteral("nour-el-ain-light");
                // apply() emits themeChanged, and this page re-runs evaluate() on it with the
                // alias still in the editor: applying the already-active palette again would
                // recurse until the watchdog kills the process. Wear it only when it is new.
                if (qApp && ThemeManager::themeId() != id) ThemeManager::instance().apply(*qApp, id);
                setParseDiagnostic(QStringLiteral("Nour El Ain applied."), false);
            } else {
                setParseDiagnostic(QStringLiteral("Nour El Ain themes are now available in Appearance."), false);
            }
            rebuildTable({}, "");
            return;
        }
    }

    const QByteArray sourceBytes = line.toUtf8();
    const auto showLatexError = [this, &sourceBytes, &language](const QString& message, std::size_t byteOffset) {
        const QTextBlock block = activeEquationBlock();
        const std::size_t boundedOffset = std::min(byteOffset, static_cast<std::size_t>(sourceBytes.size()));
        const int byteCount = static_cast<int>(boundedOffset);
        const int columnOffset = static_cast<int>(QString::fromUtf8(sourceBytes.constData(), byteCount).size());
        const int lineNumber = block.isValid() ? block.blockNumber() + 1 : m_source->textCursor().blockNumber() + 1;
        const int columnNumber = columnOffset + 1;
        m_errorBlockNumber = block.isValid() ? block.blockNumber() : m_source->textCursor().blockNumber();
        m_errorOffsetInBlock = columnOffset;
        int spanChars = 0;
        if (boundedOffset < static_cast<std::size_t>(sourceBytes.size())) {
            spanChars = 1;
            if (sourceBytes[byteCount] == '\\') {
                std::size_t endByte = boundedOffset + 1;
                while (endByte < static_cast<std::size_t>(sourceBytes.size()) &&
                       std::isalpha(static_cast<unsigned char>(sourceBytes[static_cast<qsizetype>(endByte)])) != 0) {
                    ++endByte;
                }
                if (endByte == boundedOffset + 1 && endByte < static_cast<std::size_t>(sourceBytes.size())) ++endByte;
                spanChars = static_cast<int>(endByte - boundedOffset);
            }
        }
        m_errorSpan = spanChars;
        m_parse->setProperty("diagnosticLine", lineNumber);
        m_parse->setProperty("diagnosticColumn", columnNumber);
        m_parse->setProperty("diagnosticOffset", columnOffset);
        const QString diagnosticPattern = QStringLiteral("Invalid LaTeX at line %1, column %2: %3");
        const QString sourceMessage = diagnosticPattern.arg(lineNumber).arg(columnNumber).arg(message);
        const QString displayMessage = language.text(diagnosticPattern).arg(lineNumber).arg(columnNumber).arg(language.text(message));
        setParseDiagnostic(sourceMessage, displayMessage, true);
        setTranslatedPanelMeta(m_renderPanel, QStringLiteral("INVALID"));
        m_parsedOk = false;
        rebuildTable({}, "");
        refreshSourceDecorations();
    };

    std::string expr;
    try {
        expr = EquationText::latexToExpression(sourceBytes.toStdString());
    } catch (const EquationText::ParseError& error) {
        showLatexError(QString::fromUtf8(error.what()), error.byteOffset());
        return;
    } catch (const std::exception& error) {
        showLatexError(QString::fromUtf8(error.what()), static_cast<std::size_t>(sourceBytes.size()));
        return;
    }

    m_errorBlockNumber = -1;
    m_errorOffsetInBlock = -1;
    m_parse->setProperty("diagnosticLine", -1);
    m_parse->setProperty("diagnosticColumn", -1);
    m_parse->setProperty("diagnosticOffset", -1);
    refreshSourceDecorations();

    const std::vector<std::string> ids = ExpressionEvaluator::identifiers(expr);
    const std::size_t equalsPosition = expr.find('=');
    const std::string lhs = equalsPosition == std::string::npos ? expr : expr.substr(0, equalsPosition);
    const std::vector<std::string> lhsIds = ExpressionEvaluator::identifiers(lhs);

    for (const std::string& id : ids)
        if (!m_values.count(id)) { const auto d = defaultsFor(id); m_values[id] = {d.first, d.second}; }
    std::vector<std::string> emptyIds;
    for (const std::string& id : ids)
        if (m_values[id].value.trimmed().isEmpty()) emptyIds.push_back(id);
    std::string output;
    if (equalsPosition != std::string::npos) {
        if (emptyIds.size() == 1) {
            output = emptyIds.front();
        } else if (emptyIds.empty() && lhsIds.size() == 1 && lhs == lhsIds.front()) {
            output = lhsIds.front();
        }
    }
    rebuildTable(ids, output);
    const QString parsedMessage = QStringLiteral("● Parsed · %1 variable%2 detected")
                                      .arg(ids.size()).arg(ids.size() == 1 ? QString() : QStringLiteral("s"));
    setParseDiagnostic(parsedMessage, false);
    setTranslatedPanelMeta(m_renderPanel, QStringLiteral("VALID"));
    m_parsedOk = true;

    // Validate all declared units, including the output unit. Never turn an unknown spelling into 1.
    std::map<std::string, double> unitFactors;
    for (const std::string& id : ids) {
        const VarState& state = m_values[id];
        const QString displayUnit = state.unit.trimmed();
        const std::string unitName = displayUnit.toStdString();
        const auto scale = Units::toSI(unitName);
        if (!scale) {
            const QString explanationPattern = QStringLiteral("Unknown unit %1 for %2. Use a supported SI unit or leave it empty.");
            const QString explanationSource = explanationPattern.arg(displayUnit, QString::fromStdString(id));
            const QString explanationDisplay = language.text(explanationPattern).arg(displayUnit, QString::fromStdString(id));
            const QString noResultPattern = QStringLiteral("No result · %1");
            setParseDiagnostic(noResultPattern.arg(explanationSource),
                               language.text(noResultPattern).arg(explanationDisplay), true);
            setTranslatedPanelMeta(m_renderPanel, QStringLiteral("NO RESULT"));
            m_parsedOk = false;
            return;
        }
        unitFactors.emplace(id, *scale);
    }

    std::map<std::string, double> knownValuesSI;
    for (const std::string& id : ids) {
        if (id == output) continue;
        const VarState& state = m_values[id];
        double rawValue = 0.0;
        QString reason;
        if (!numericValue(state.value, &rawValue, &reason, state.unit)) {
            const QString explanationPattern = QStringLiteral("Invalid value for %1: %2");
            const QString symbol = QString::fromStdString(id);
            const QString explanationSource = explanationPattern.arg(symbol, reason);
            const QString explanationDisplay = language.text(explanationPattern).arg(symbol, language.text(reason));
            const QString noResultPattern = QStringLiteral("No result · %1");
            setParseDiagnostic(noResultPattern.arg(explanationSource),
                               language.text(noResultPattern).arg(explanationDisplay), true);
            setTranslatedPanelMeta(m_renderPanel, QStringLiteral("NO RESULT"));
            m_parsedOk = false;
            return;
        }
        knownValuesSI[id] = rawValue * unitFactors.at(id);
    }

    try {
        if (equalsPosition == std::string::npos) { // a bare expression: evaluate with the table's known values
            VariableMap vars;
            for (const auto& [id, value] : knownValuesSI) vars[id] = value;
            const double result = ExpressionEvaluator::evaluate(expr, vars);
            m_result->setLatex(QStringLiteral("=") + shownLatexNumber(result));
            m_resultText = shownPlainNumber(result);
            LanguageManager::instance().setTranslatedText(m_resultUnits, QStringLiteral(
                "Numeric result · input units converted to SI; no output unit inferred"));
            m_resultUnits->show();

            // Plot a single-variable expression (e.g. sin(x)/x).
            if (ids.size() == 1) {
                const std::string& varName = ids.front();
                const QString selectedUnit = m_values[varName].unit.trimmed();
                const bool angleInDegrees = selectedUnit == QStringLiteral("deg") || selectedUnit == QStringLiteral("°");
                const bool angleInRadians = selectedUnit == QStringLiteral("rad");
                const bool isAngle = angleInDegrees || angleInRadians;
                const double angleToSI = isAngle ? unitFactors.at(varName) : 1.0;
                constexpr int samples = 400;
                QList<ChartSeries> series;
                ChartSeries curve;
                curve.line = true;
                curve.color = ThemeManager::instance().theme().amber;
                curve.points.reserve(samples + 1);
                const double xMin = 0.0;
                const double xMax = angleInDegrees ? 360.0 : angleInRadians ? 2.0 * std::numbers::pi : 10.0;
                std::vector<double> sampledY;
                sampledY.reserve(static_cast<std::size_t>(samples + 1));
                for (int sample = 0; sample <= samples; ++sample) {
                    const double x = xMin + (xMax - xMin) * sample / samples;
                    VariableMap plotted = vars;
                    plotted[varName] = isAngle ? x * angleToSI : x;
                    try {
                        const double y = ExpressionEvaluator::evaluate(expr, plotted);
                        if (std::isfinite(y)) {
                            curve.points.append({x, y});
                            sampledY.push_back(y);
                        }
                    } catch (const std::runtime_error&) {
                        // A sample outside the function domain is a gap, not a parse failure.
                    }
                }
                double yMin = -1.0;
                double yMax = 1.0;
                if (!sampledY.empty()) {
                    std::sort(sampledY.begin(), sampledY.end());
                    double lo = sampledY.front();
                    double hi = sampledY.back();
                    if (sampledY.size() >= 20) {
                        const double p05 = sampledY[sampledY.size() * 5 / 100];
                        const double p95 = sampledY[sampledY.size() * 95 / 100];
                        if ((hi - lo) > 25.0 * std::max(1e-6, p95 - p05)) {
                            lo = p05;
                            hi = p95;
                        }
                    }
                    const double span = hi - lo;
                    if (span < 1e-6) {
                        const double mid = 0.5 * (lo + hi);
                        const double half = std::max(0.5, 0.1 * std::fabs(mid));
                        yMin = mid - half;
                        yMax = mid + half;
                    } else {
                        const double pad = 0.1 * span;
                        yMin = lo - pad;
                        yMax = hi + pad;
                    }
                }
                series.append(curve);
                m_plot->setSeries(series);
                const QString axisLabel = QString::fromStdString(varName) +
                    (angleInDegrees ? QStringLiteral(" (°)") : angleInRadians ? QStringLiteral(" (rad)") : QString());
                m_plot->setAxes(xMin, xMax, 6, angleInDegrees ? 0 : 2, axisLabel, yMin, yMax, 4, 2, QStringLiteral("y"));
                m_plot->show();
            }
            return;
        }

        if (output.empty()) {
            setParseDiagnostic(QStringLiteral(
                "Choose one unknown: leave its value empty or write y = … on the left."), false);
            setTranslatedPanelMeta(m_renderPanel, QStringLiteral("NO RESULT"));
            m_parsedOk = false;
            return;
        }

        Formula formula;
        formula.id = "custom";
        formula.equation = expr;
        std::map<std::string, std::string> inputs;
        for (const std::string& id : ids) {
            Variable variable;
            variable.id = id;
            variable.display = id;
            variable.name = id;
            formula.variables.push_back(variable);
            if (id == output) {
                inputs[id] = "";
                continue;
            }
            inputs[id] = numberText(knownValuesSI.at(id));
        }
        const VarState& outputState = m_values[output];
        const QString unit = outputState.unit.trimmed();
        const bool isAngleOutput = unit == QStringLiteral("deg") ||
                                   unit == QStringLiteral("°") ||
                                   unit == QStringLiteral("rad");
        const SolveResult solved = solveEquationWithAngleDomains(
            formula, inputs, output, isAngleOutput, knownValuesSI);
        if (!solved.ok) {
            const QString noResultPattern = QStringLiteral("No result · %1");
            const QString errorSource = QString::fromStdString(solved.error);
            const QString errorDisplay = language.text(errorSource);
            setParseDiagnostic(noResultPattern.arg(errorSource),
                               language.text(noResultPattern).arg(errorDisplay), false);
            setTranslatedPanelMeta(m_renderPanel, QStringLiteral("NO RESULT"));
            return;
        }

        for (const auto& step : solved.steps) {
            if (step.rfind("Substitute:", 0) != 0) continue;
            const std::string substitutedExpression = step.substr(12);
            const QString substituted = QString::fromStdString(substitutedExpression);
            if (compactEquation(substituted) == compactEquation(QString::fromStdString(expr))) continue;
            try {
                m_substitution->setLatex(QString::fromStdString(EquationText::expressionToLatex(substitutedExpression)));
                m_substitutionLabel->show();
                m_substitutionHost->show();
            } catch (const std::exception&) {
                m_substitution->setLatex({});
            }
        }

        const double shown = solved.value / unitFactors.at(output);
        QString symbol;
        try {
            symbol = QString::fromStdString(EquationText::expressionToLatex(output));
        } catch (const std::runtime_error&) {
            symbol = QString::fromStdString(output);
        }
        const QString resultUnit = unit.isEmpty()
            ? QString()
            : (unit == QStringLiteral("°")
                   ? QStringLiteral("^{\\circ}")
                   : QStringLiteral("\\,\\mathrm{") + unit + QStringLiteral("}"));
        m_result->setLatex(symbol + QStringLiteral("=") + shownLatexNumber(shown) + resultUnit);
        const QString plainShown = shownPlainNumber(shown);
        m_resultText = QStringLiteral("%1 = %2%3")
                           .arg(QString::fromStdString(output), plainShown,
                                unit.isEmpty() ? QString() : QStringLiteral(" ") + unit);
        m_updatingTable = true; // the read-only output preview is a calculation result, not a new input edit
        for (int row = 0; row < m_vars->rowCount(); ++row) {
            const QTableWidgetItem* symbolItem = m_vars->item(row, 0);
            QTableWidgetItem* outputValue = m_vars->item(row, 1);
            if (!symbolItem || !outputValue || symbolItem->data(Qt::UserRole).toString() != QString::fromStdString(output))
                continue;
            outputValue->setText(plainShown);
            outputValue->setData(kComputedPreviewRole, plainShown);
            outputValue->setForeground(ThemeManager::instance().theme().limeText);
            break;
        }
        m_updatingTable = false;
        const QString unitMessage = unit.isEmpty()
            ? QStringLiteral("No output unit specified")
            : QStringLiteral("Result unit: %1").arg(unit);
        LanguageManager::instance().setTranslatedText(m_resultUnits, unitMessage);
        m_resultUnits->show();
    } catch (const std::exception& error) {
        const QString noResultPattern = QStringLiteral("No result · %1");
        const QString errorSource = QString::fromUtf8(error.what());
        const QString errorDisplay = language.text(errorSource);
        setParseDiagnostic(noResultPattern.arg(errorSource),
                           language.text(noResultPattern).arg(errorDisplay), true);
        m_substitution->setLatex({});
        m_substitutionLabel->hide();
        m_substitutionHost->hide();
        setTranslatedPanelMeta(m_renderPanel, QStringLiteral("NO RESULT"));
        m_parsedOk = false;
    }
}

void EquationLabPage::showKeyboard(bool visible) {
    const QString state = visible ? QStringLiteral("Keyboard · open") : QStringLiteral("Keyboard · closed");
    m_keyboardToggle->setText(LanguageManager::instance().text(state));
    m_keyboard->setVisible(visible); // pending keys, caret-in-token and category survive hide/show
    if (visible) m_keyboard->setFocus(Qt::OtherFocusReason);
    else m_source->setFocus(Qt::OtherFocusReason);
}

} // namespace phy104
