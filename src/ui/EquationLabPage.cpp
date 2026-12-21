#include "EquationLabPage.h"
#include "AppContext.h"
#include "Components.h"
#include "EquationText.h"
#include "ExpressionEvaluator.h"
#include "LatexFormatter.h"
#include "LanguageManager.h"
#include "LatexRenderer.h"
#include "NourElAin.h"
#include "Plots.h"
#include "ScientificKeyboard.h"
#include "SolverEngine.h"
#include "ThemeManager.h"
#include "Units.h"
#include "ui_EquationLabPage.h"
#include "ui_EquationRenderPanel.h"
#include "ui_EquationSourcePanel.h"

#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSizePolicy>
#include <QTableWidget>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace phy104 {
namespace {

const char* const kStarter = "r_m = \\sqrt{\\frac{m\\lambda R}{n}}";

/// Sensible starting values for common optics symbols (the design example: m = 4, λ = 600 nm, R = 1 m, n = 1).
std::pair<QString, QString> defaultsFor(const std::string& id) {
    if (id == "lambda" || id == "lambda_0") return {"600", "nm"};
    if (id == "m") return {"4", ""};
    if (id == "R") return {"1", "m"};
    if (id == "r_m" || id == "r") return {"", "mm"};
    return {"1", ""};
}

/// 4 decimals like the LCD of the design ("1.5492"); very small or large values use scientific notation.
QString shownNumber(double v) {
    if (v == 0.0 || (std::fabs(v) >= 1e-3 && std::fabs(v) < 1e6)) return QString::number(v, 'f', 4);
    return QString::fromStdString(LatexFormatter::number(v));
}

std::string numberText(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.12g", v);
    return buf;
}

QString compactEquation(QString equation) {
    equation.remove(QRegularExpression(QString::fromLatin1(R"(\s+)")));
    equation.replace(QRegularExpression(QString::fromLatin1(R"((^|[=+\-*/(])1\*)")),
                      QString::fromLatin1(R"(\1)"));
    return equation;
}

} // namespace

EquationLabPage::EquationLabPage(AppContext* ctx, std::vector<ScientificPage> keyboardPages, QWidget* parent)
    : BasePage("Equation Lab", "LATEX WORKSPACE / Edit, preview & evaluate an optics equation", ctx, parent) {
    useSaveExportHeader();
    auto* equationLabFormHost = new QWidget(this);
    Ui::EquationLabPage form;
    form.setupUi(equationLabFormHost);
    content()->addWidget(equationLabFormHost, 1);

    // The Designer form owns the two-column page structure; C++ supplies the live editor panels.
    m_sourcePanel = new Panel("LaTeX source");
    auto* sourcePanelContent = new QWidget;
    Ui::EquationSourcePanel sourceForm;
    sourceForm.setupUi(sourcePanelContent);
    m_sourcePanel->body()->addWidget(sourcePanelContent, 1);
    form.sourcePanelLayout->addWidget(m_sourcePanel, 1);   // without this the panel (and its editor) never reaches the page tree

    auto* templates = sourceForm.insertTemplateButton;
    templates->setObjectName("fmt");
    auto* menu = new QMenu(templates);
    struct T { const char* name; const char* latex; };
    for (const T& t : {T{"Snell's law", "n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2"}, T{"Critical angle", "\\sin\\theta_c = \\frac{n_2}{n_1}"},
                       T{"Thin lens", "\\frac{1}{f} = \\frac{1}{d_o} + \\frac{1}{d_i}"}, T{"Newton's rings", "r_m = \\sqrt{\\frac{m\\lambda R}{n}}"},
                       T{"Double slit", "\\Delta y = \\frac{\\lambda L}{d}"}, T{"Single slit", "a \\sin\\theta = m\\lambda"},
                       T{"Grating", "d \\sin\\theta_m = m\\lambda"}, T{"Malus' law", "I = I_0 \\cos^2\\theta"}}) {
        QAction* a = menu->addAction(t.name);
        connect(a, &QAction::triggered, this, [this, latex = QString(t.latex)] {
            if (!m_source->document()->isEmpty()) m_source->appendPlainText("");
            m_source->textCursor().insertText(latex);
            m_source->setFocus();
        });
    }
    templates->setMenu(menu);
    m_keyboardToggle = sourceForm.equationKeyboardToggle;
    m_keyboardToggle->setObjectName("fmtAccent");
    m_keyboardToggle->setCheckable(true);
    m_keyboardToggle->setText("Keyboard · closed");
    sourceForm.sourceModeLabel->setObjectName("hint");

    m_source = sourceForm.sourceEditor;
    m_source->setObjectName("mdEditor");
    // The docked keyboard (300 px) is in the same column: without a floor here it squeezes the
    // editor to under 100 px at the collapsed-sidebar minimum window size.
    m_source->setMinimumHeight(ThemeManager::scaled(120));
    m_source->setPlaceholderText(QStringLiteral("LaTeX equation, e.g. n_1 \\sin\\theta_1 = n_2 \\sin\\theta_2"));
    const auto refreshSourceFont = [this] {
        QFont sourceFont(ThemeManager::monoFont());
        sourceFont.setPixelSize(ThemeManager::scaled(16));
        m_source->setFont(sourceFont);
        m_source->setTabStopDistance(m_source->fontMetrics().horizontalAdvance(' ') * 4);
    };
    refreshSourceFont();
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, refreshSourceFont);
    std::string initial = kStarter;
    if (!ctx->log.equations().empty()) {
        initial.clear();
        for (const auto& e : ctx->log.equations()) initial += (initial.empty() ? "" : "\n") + e;
    }
    m_source->setPlainText(QString::fromStdString(initial));
    m_position = sourceForm.sourcePosition;
    m_position->setObjectName("caption");
    m_parse = sourceForm.sourceParse;
    m_parse->setObjectName("hint");

    // ---------------------------------------------------------------- right: preview, result, variables
    m_renderPanel = new Panel("Live rendered equation", "VALID");
    auto* renderPanelContent = new QWidget;
    Ui::EquationRenderPanel renderForm;
    renderForm.setupUi(renderPanelContent);
    m_renderPanel->body()->addWidget(renderPanelContent, 1);

    m_rendered = new LatexWidget;
    m_rendered->setPointSize(30);
    renderForm.renderedEquationLayout->addWidget(m_rendered);
    m_substitution = new LatexWidget;
    m_substitution->setObjectName("equationSubstitution");
    m_substitution->setPointSize(16);
    renderForm.substitutionLayout->addWidget(m_substitution);
    m_result = new LatexWidget;
    m_result->setCardStyle(true);
    m_result->setPointSize(28);
    renderForm.equationResultLayout->addWidget(m_result, 1);

    // Optional graph: plotted when the active line is a bare expression in one variable.
    m_plot = new LineChart;
    m_plot->setMinimumHeight(150);
    m_plot->setAntialiased(true);
    m_plot->hide();
    renderForm.equationPlotLayout->addWidget(m_plot);
    form.renderPanelLayout->addWidget(m_renderPanel);

    m_varsPanel = new Panel("Extracted variables", "");
    m_vars = new QTableWidget(0, 4);
    m_vars->setHorizontalHeaderLabels({"SYMBOL", "VALUE", "UNIT", "STATUS"});
    m_vars->verticalHeader()->hide();
    m_vars->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_vars->setSelectionMode(QAbstractItemView::NoSelection);
    m_vars->setShowGrid(false);
    m_varsPanel->body()->setContentsMargins(12, 0, 12, 8);
    m_varsPanel->body()->addWidget(m_vars);
    form.variablesPanelLayout->addWidget(m_varsPanel, 1);

    // ---------------------------------------------------------------- keyboard popup (docked bottom-left)
    m_keyboard = new ScientificKeyboard(std::move(keyboardPages), this);
    m_keyboard->setTarget(m_source);
    m_keyboard->setMinimumSize(0, 0);
    m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(300), 270, 340));
    m_keyboard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sourceForm.keyboardHostLayout->addWidget(m_keyboard); // dock inside the source column; never cover the variables table
    m_keyboard->hide();

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(180);
    connect(m_timer, &QTimer::timeout, this, &EquationLabPage::evaluate);
    connect(m_source, &QPlainTextEdit::textChanged, m_timer, qOverload<>(&QTimer::start));
    connect(m_source, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        const QTextCursor c = m_source->textCursor();
        m_position->setText(QString("Ln %1, Col %2 · UTF-8").arg(c.blockNumber() + 1).arg(c.positionInBlock() + 1));
        m_timer->start();                                            // the active equation is the line under the caret
    });
    connect(m_vars, &QTableWidget::itemChanged, this, [this] { if (!m_updatingTable) m_timer->start(); });
    connect(m_keyboardToggle, &QToolButton::toggled, this, &EquationLabPage::showKeyboard);
    connect(m_keyboard, &ScientificKeyboard::closeRequested, this, [this] {
        m_keyboardToggle->setChecked(false);
        m_source->setFocus(Qt::OtherFocusReason);
    });
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        m_keyboard->setMaximumHeight(std::clamp(ThemeManager::scaled(300), 270, 340));
    });
    connect(m_source, &QPlainTextEdit::textChanged, this, [this] { saveEquations(); });
    evaluate();
}

QString EquationLabPage::resultText() const { return m_resultText; }

QString EquationLabPage::currentEquation() const {
    const QStringList lines = m_source->toPlainText().split('\n');
    const int idx = m_source->textCursor().blockNumber();
    if (idx >= 0 && idx < lines.size() && !lines[idx].trimmed().isEmpty()) return lines[idx].trimmed();
    for (const QString& l : lines) if (!l.trimmed().isEmpty()) return l.trimmed();
    return {};
}

void EquationLabPage::saveEquations() {
    std::vector<std::string> lines;
    for (const QString& l : m_source->toPlainText().split('\n')) if (!l.trimmed().isEmpty()) lines.push_back(l.toStdString());
    m_ctx->setEquations(std::move(lines));                  // kept in memory now, written to the session after a typing pause
}

void EquationLabPage::rebuildTable(const std::vector<std::string>& ids, const std::string& output) {
    m_updatingTable = true;
    for (const auto& id : ids)                                       // remember values; new symbols get defaults
        if (!m_values.count(id)) { const auto d = defaultsFor(id); m_values[id] = {d.first, d.second}; }
    m_vars->setRowCount(static_cast<int>(ids.size()));
    const Theme& t = ThemeManager::instance().theme();
    int known = 0;
    for (int r = 0; r < static_cast<int>(ids.size()); ++r) {
        const std::string& id = ids[static_cast<std::size_t>(r)];
        QString latex;
        // A variable name that will not render as LaTeX is shown as itself; that is a fallback, not
        // a swallowed fault, so only the exception EquationText actually throws is caught.
        try { latex = QString::fromStdString(EquationText::expressionToLatex(id)); } catch (const std::runtime_error&) { latex = QString::fromStdString(id); }
        auto* sym = new QTableWidgetItem(QString::fromStdString(id));
        sym->setFlags(Qt::ItemIsEnabled);
        sym->setForeground(t.amber);
        auto* val = new QTableWidgetItem(m_values[id].value);
        auto* unit = new QTableWidgetItem(m_values[id].unit);
        // The symbol, its value and its unit are the student's own text: the language walk leaves
        // them alone, otherwise a variable called "angle" would be shown (and read back) in Arabic.
        for (QTableWidgetItem* own : {sym, val, unit}) LanguageManager::setUserContent(own);
        QString status;
        if (id == output) { status = "Computed"; val->setForeground(t.dim); }
        else {
            ++known;
            bool ok = false;
            const double v = m_values[id].value.toDouble(&ok);
            status = !ok ? "Known" : (std::fabs(v - std::round(v)) < 1e-9 ? "Known · integer" : (v > 0 ? "Known · > 0" : "Known"));
        }
        auto* st = new QTableWidgetItem(status);
        st->setFlags(Qt::ItemIsEnabled);
        st->setForeground(id == output ? t.limeText : t.muted);
        m_vars->setItem(r, 0, sym); m_vars->setItem(r, 1, val); m_vars->setItem(r, 2, unit); m_vars->setItem(r, 3, st);
        m_vars->setRowHeight(r, 30);
    }
    m_varsPanel->setMeta(QString("%1 KNOWN · %2 OUTPUT").arg(known).arg(output.empty() ? 0 : 1));
    m_updatingTable = false;
}

void EquationLabPage::evaluate() {
    // keep what the user typed in the table
    for (int r = 0; r < m_vars->rowCount(); ++r) {
        const std::string id = m_vars->item(r, 0)->text().toStdString();
        m_values[id] = {m_vars->item(r, 1)->text(), m_vars->item(r, 2)->text()};
    }
    const QString line = currentEquation();
    m_rendered->setLatex(line);
    m_result->setLatex({});
    m_substitution->setLatex({});
    m_resultText.clear();
    m_plot->hide();
    m_parsedOk = false;

    if (NourElAin::isUnlockAlias(line)) {
        const bool unlocked = ThemeManager::isNourElAinUnlocked() || ThemeManager::instance().revealNourElAin();
        if (unlocked) {
            m_rendered->setLatex(QString());
            m_renderPanel->setMeta(QString());
            m_parse->setStyleSheet(QString());
            LanguageManager::instance().setTranslatedText(
                m_parse, QStringLiteral("Nour El Ain themes are now available in Appearance."));
            rebuildTable({}, "");
            return;
        }
    }

    std::string expr;
    try {
        expr = EquationText::latexToExpression(line.toStdString());
    } catch (const std::exception& e) {
        m_parse->setText(QString(" ") + LanguageManager::instance().text(QString::fromStdString(e.what())));
        m_parse->setStyleSheet(QString("color: %1;").arg(ThemeManager::instance().theme().error.name()));
        m_renderPanel->setMeta("INVALID");
        rebuildTable({}, "");
        return;
    }
    m_parse->setStyleSheet(QString());
    m_renderPanel->setMeta("VALID");

    const auto ids = ExpressionEvaluator::identifiers(expr);
    const auto eq = expr.find('=');
    std::string lhs = eq == std::string::npos ? expr : expr.substr(0, eq);
    const auto lhsIds = ExpressionEvaluator::identifiers(lhs);
    std::string output;
    if (eq != std::string::npos) {
        if (lhsIds.size() == 1 && lhs == lhsIds[0]) output = lhsIds[0];
        else for (const auto& id : ids) { const auto v = m_values.find(id); if (v != m_values.end() && v->second.value.trimmed().isEmpty()) { output = id; break; } }
    }
    rebuildTable(ids, output);
    m_parse->setText(QString("● Parsed · %1 variable%2 detected").arg(ids.size()).arg(ids.size() == 1 ? "" : "s"));
    m_parsedOk = true;

    // Resolve every unit once, including the output. Only these validated factors are used below;
    // an unknown unit must never silently become a factor of one.
    std::map<std::string, double> unitFactors;
    for (const auto& id : ids) {
        const auto& state = m_values[id];
        const auto scale = Units::toSI(state.unit.trimmed().isEmpty() ? "" : state.unit.toStdString());
        if (!scale) {
            // The message is assembled from three pieces the catalog can translate on its own - the
            // sentence, the unit and the variable name - rather than from one interpolated string,
            // which is what the rest of this page does and what the Arabic walk can check.
            m_parse->setText(LanguageManager::instance().text("No result · %1").arg(
                LanguageManager::instance().text(
                    "the unit \"%1\" of %2 is not one this page converts - use an SI unit, or leave the unit empty")
                .arg(state.unit, QString::fromStdString(id))));
            m_parse->setStyleSheet(QString("color: %1;").arg(ThemeManager::instance().theme().error.name()));
            m_renderPanel->setMeta("NO RESULT");
            m_parsedOk = false;
            return;
        }
        unitFactors.emplace(id, *scale);
    }

    try {
        if (eq == std::string::npos) {                               // a bare expression: just evaluate it
            VariableMap vars;
            for (const auto& id : ids) vars[id] = m_values[id].value.toDouble() * unitFactors.at(id);
            const double v = ExpressionEvaluator::evaluate(expr, vars);
            m_result->setLatex(QString("=") + shownNumber(v));
            m_resultText = QString(" ") + shownNumber(v);

            // Plot a single-variable expression (e.g. sin(x)/x)
            if (ids.size() == 1) {
                const std::string& varName = ids[0];
                const auto& vs = m_values[varName];
                const QString selectedUnit = vs.unit.trimmed();
                const bool angleInDegrees = selectedUnit == "deg" || selectedUnit == "°";
                const bool angleInRadians = selectedUnit == "rad";
                const bool isAngle = angleInDegrees || angleInRadians;
                const double angleToSI = isAngle ? unitFactors.at(varName) : 1.0;
                const int n = 400;
                QList<ChartSeries> series;
                ChartSeries s;
                s.line = true;
                s.color = ThemeManager::instance().theme().amber;
                s.points.reserve(n + 1);
                double xMin = 0, xMax = 10;
                if (angleInDegrees) xMax = 360;
                else if (angleInRadians) xMax = 2.0 * std::numbers::pi;
                for (int k = 0; k <= n; ++k) {
                    double x = xMin + (xMax - xMin) * k / n;
                    VariableMap cv = vars;
                    cv[varName] = isAngle ? x * angleToSI : x;
                    // A sample that throws is outside the function's domain - sqrt(x) below zero,
                    // tan(90°), a division by zero - and a sample that comes back non-finite is the
                    // same thing reached by a different route. Both are dropped, so the curve keeps
                    // its sample spacing. Nothing else in the loop body can throw: `expr` is already
                    // token-valid, because ExpressionEvaluator::identifiers() above tokenized it.
                    //
                    // std::runtime_error is the only thing evaluate() throws (all 17 throws in
                    // ExpressionEvaluator.cpp), so naming it means a std::bad_alloc is not silently
                    // swallowed here as if it were a domain error. The exception's message is not
                    // shown: it is one sample out of 401, and the expression's own syntax errors
                    // were already reported above by the parse that produced `expr`.
                    try {
                        const double y = ExpressionEvaluator::evaluate(expr, cv);
                        if (std::isfinite(y)) s.points.append({x, y});
                    } catch (const std::runtime_error&) {
                        // outside the domain at this x: leave the gap
                    }
                }
                series.append(s);
                m_plot->setSeries(series);
                const QString axisLabel = QString::fromStdString(varName) +
                    (angleInDegrees ? " (°)" : angleInRadians ? " (rad)" : "");
                m_plot->setAxes(xMin, xMax, 6, angleInDegrees ? 0 : 2, axisLabel,
                                -10, 10, 4, 2, "y");
                m_plot->show();
            } else {
                m_plot->hide();
            }
            return;
        }
        if (output.empty()) { m_parse->setText("Choose one unknown: leave its value empty or write y = … on the left."); return; }

        Formula formula;
        formula.id = "custom";
        formula.equation = expr;
        std::map<std::string, std::string> inputs;
        for (const auto& id : ids) {
            Variable v;
            v.id = id; v.display = id; v.name = id;
            formula.variables.push_back(v);
            if (id == output) { inputs[id] = ""; continue; }
            VariableMap none;
            const double base = ExpressionEvaluator::evaluate(m_values[id].value.toStdString(), none);
            inputs[id] = numberText(base * unitFactors.at(id));
        }
        const SolveResult r = SolverEngine().solve(formula, inputs);
        if (!r.ok) {
            m_parse->setText(LanguageManager::instance().text("No result · %1")
                                 .arg(LanguageManager::instance().text(QString::fromStdString(r.error))));
            m_renderPanel->setMeta("NO RESULT");
            return;
        }
        for (const auto& s : r.steps) if (s.rfind("Substitute:", 0) == 0) {
            const QString substituted = QString::fromStdString(s.substr(12));
            // The solver may echo the unchanged symbolic equation with a redundant 1* on
            // the output (for example, 1*r_m = sqrt(...)). It adds no new information.
            if (compactEquation(substituted) == compactEquation(QString::fromStdString(expr))) {
                m_substitution->setLatex({});
                continue;
            }
            try {
                m_substitution->setLatex(QString::fromStdString(EquationText::expressionToLatex(s.substr(12))));
            } catch (const std::exception&) {
                m_substitution->setLatex({});
            }
        }
        const std::string unit = m_values[output].unit.toStdString();
        const double shown = r.value / unitFactors.at(output);
        QString symbol;
        try { symbol = QString::fromStdString(EquationText::expressionToLatex(output)); } catch (const std::runtime_error&) { symbol = QString::fromStdString(output); }
        const QString resultUnit = unit.empty() ? QString() : QStringLiteral("\\,\\mathrm{") + QString::fromStdString(unit) + "}";
        m_result->setLatex(symbol + QString("=") + shownNumber(shown) + resultUnit);
        m_resultText = QString("%1 = %2%3").arg(QString::fromStdString(output), shownNumber(shown), unit.empty() ? "" : QString(" ") + QString::fromStdString(unit));
    } catch (const std::exception& e) {
        m_parse->setText(LanguageManager::instance().text("No result · %1")
                             .arg(LanguageManager::instance().text(QString::fromStdString(e.what()))));
        m_substitution->setLatex({});
        m_renderPanel->setMeta("NO RESULT");
    }
}

void EquationLabPage::showKeyboard(bool visible) {
    m_keyboardToggle->setText(visible ? "Keyboard · open" : "Keyboard · closed");
    m_keyboard->setVisible(visible);
    if (visible) m_keyboard->setFocus(Qt::OtherFocusReason);
}

} // namespace phy104
