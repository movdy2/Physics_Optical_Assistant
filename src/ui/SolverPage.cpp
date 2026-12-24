#include "SolverPage.h"
#include "AppContext.h"
#include "Components.h"
#include "FormulaListDelegate.h"
#include "LatexRenderer.h"
#include "LanguageManager.h"
#include "Plots.h"
#include "Units.h"

#include "ThemeManager.h"
#include "ui_SolverPage.h"

#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QPlainTextEdit>
#include <QSizePolicy>
#include <QStringList>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace phy104 {
namespace {
constexpr int kSolverValueFieldMinimumWidth = 220;
constexpr int kSolverUnitSelectorWidth = 112;

QString formulaLabelWithTheme(QString html, const Theme& theme) {
    html.replace("@primary@", theme.text.name());
    html.replace("@metadata@", theme.muted.name());
    html.replace("@error@", theme.error.name());
    html.replace("@aqua@", theme.accentTeal.name());
    return html;
}
} // namespace

namespace {
/// The name of a formula variable and what it is, as one tooltip. The two parts are catalog keys
/// of their own and the language walk translates them one by one across the " · " separator.
QString variableToolTip(const Variable& var) {
    if (var.description.empty()) return QString::fromStdString(var.name);
    return QString::fromStdString(var.name) + QStringLiteral(" · ") + QString::fromStdString(var.description);
}
} // namespace

namespace {
/// Linear interpolation of a swept series at x; the solution rarely lands on a sample.
bool interpY(const std::vector<QPointF>& series, double x, double& y) {
    if (series.empty()) return false;
    if (x <= series.front().x()) { y = series.front().y(); return true; }
    if (x >= series.back().x()) { y = series.back().y(); return true; }
    for (std::size_t i = 1; i < series.size(); ++i) {
        if (series[i].x() >= x) {
            const double span = series[i].x() - series[i - 1].x();
            y = span > 0 ? series[i - 1].y() + (series[i].y() - series[i - 1].y()) * (x - series[i - 1].x()) / span
                         : series[i].y();
            return true;
        }
    }
    return false;
}
} // namespace

SolverGraphCanvas::SolverGraphCanvas(QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("solverGraphView"));
    setMinimumHeight(170);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setAccessibleName(LanguageManager::instance().text(QStringLiteral("Equation graph")));
}

void SolverGraphCanvas::setData(std::vector<QPointF> lhs, std::vector<QPointF> rhs, double solution,
                                QString xLabel, QString lhsLabel, QString rhsLabel, QString residualLabel) {
    m_lhs = std::move(lhs);
    m_rhs = std::move(rhs);
    m_solution = solution;
    m_xLabel = std::move(xLabel);
    m_lhsLabel = std::move(lhsLabel);
    m_rhsLabel = std::move(rhsLabel);
    m_residualLabel = std::move(residualLabel);
    update();
}

void SolverGraphCanvas::setResidualMode(bool residual) {
    if (m_residual != residual) {
        m_residual = residual;
        update();
    }
}

void SolverGraphCanvas::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const Theme& t = ThemeManager::instance().theme();
    const QRectF full = rect();
    p.fillRect(full, t.canvas);
    p.setPen(QPen(t.borderCard, 1.0));
    p.setBrush(Qt::NoBrush);
    p.drawRect(full.adjusted(0.5, 0.5, -0.5, -0.5));

    std::vector<QPointF> residualSeries;
    const std::vector<QPointF>* seriesA = &m_lhs;   // left side, or the residual in toggle mode
    const std::vector<QPointF>* seriesB = &m_rhs;   // right side, sides mode only
    if (m_residual) {
        const std::size_t n = std::min(m_lhs.size(), m_rhs.size());
        residualSeries.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            residualSeries.emplace_back(m_lhs[i].x(), m_lhs[i].y() - m_rhs[i].y());
        seriesA = &residualSeries;
        seriesB = nullptr;
    }
    if (seriesA->empty() || width() < 80 || height() < 60) return;

    double xMin = seriesA->front().x(), xMax = xMin, yMin = seriesA->front().y(), yMax = yMin;
    const auto extend = [&](const std::vector<QPointF>& s) {
        for (const QPointF& pt : s) {
            xMin = std::min(xMin, pt.x()); xMax = std::max(xMax, pt.x());
            yMin = std::min(yMin, pt.y()); yMax = std::max(yMax, pt.y());
        }
    };
    extend(*seriesA);
    if (seriesB) extend(*seriesB);
    if (m_residual) { yMin = std::min(yMin, 0.0); yMax = std::max(yMax, 0.0); }
    if (xMax <= xMin) { xMin -= 0.5; xMax += 0.5; }
    if (yMax <= yMin) { yMin -= 0.5; yMax += 0.5; }
    const double padX = (xMax - xMin) * 0.02, padY = (yMax - yMin) * 0.10;
    xMin -= padX; xMax += padX; yMin -= padY; yMax += padY;

    const QRectF plot(48, 12, width() - 48 - 12, height() - 12 - 34);
    const auto X = [&](double x) { return plot.left() + (x - xMin) / (xMax - xMin) * plot.width(); };
    const auto Y = [&](double y) { return plot.bottom() - (y - yMin) / (yMax - yMin) * plot.height(); };

    QFont tickFont = font();
    tickFont.setPointSize(8);
    p.setFont(tickFont);
    QColor gridColor = t.borderCard;
    gridColor.setAlpha(110);
    p.setPen(QPen(gridColor, 1.0));
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i <= 4; ++i) {
        const double yv = yMin + (yMax - yMin) * i / 4.0;
        const double yy = Y(yv);
        p.drawLine(QPointF(plot.left(), yy), QPointF(plot.right(), yy));
        p.setPen(t.muted);
        p.drawText(QRectF(2, yy - 8, plot.left() - 8, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(yv, 'g', 4));
        p.setPen(QPen(gridColor, 1.0));
    }
    p.setPen(t.muted);
    for (int i = 0; i <= 4; ++i) {
        const double xv = xMin + (xMax - xMin) * i / 4.0;
        p.drawText(QRectF(X(xv) - 32, plot.bottom() + 4, 64, 14), Qt::AlignCenter,
                   QString::number(xv, 'g', 4));
    }
    p.setPen(QPen(t.borderCard, 1.0));
    p.drawRect(plot);

    if (m_residual && yMin < 0.0 && yMax > 0.0) {
        QPen zeroPen(t.dim, 1.0);
        zeroPen.setStyle(Qt::DashLine);
        p.setPen(zeroPen);
        p.drawLine(QPointF(plot.left(), Y(0.0)), QPointF(plot.right(), Y(0.0)));
    }
    const auto drawSeries = [&](const std::vector<QPointF>& s, const QColor& color) {
        QPainterPath path;
        bool started = false;
        for (const QPointF& pt : s) {
            const QPointF q(X(pt.x()), Y(pt.y()));
            if (!started) { path.moveTo(q); started = true; }
            else path.lineTo(q);
        }
        p.setPen(QPen(color, 2.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    };
    drawSeries(*seriesA, t.accentPrimary);
    if (seriesB) drawSeries(*seriesB, t.amber);

    if (std::isfinite(m_solution) && m_solution >= xMin && m_solution <= xMax) {
        const double mx = X(m_solution);
        QPen dashPen(t.lime, 1.2);
        dashPen.setStyle(Qt::DashLine);
        p.setPen(dashPen);
        p.drawLine(QPointF(mx, plot.top()), QPointF(mx, plot.bottom()));
        const auto dot = [&](const std::vector<QPointF>& s) {
            double y = 0.0;
            if (interpY(s, m_solution, y)) {
                p.setPen(QPen(t.canvas, 1.0));
                p.setBrush(t.lime);
                p.drawEllipse(QPointF(mx, Y(y)), 3.5, 3.5);
            }
        };
        dot(*seriesA);
        if (seriesB) dot(*seriesB);
        p.setBrush(Qt::NoBrush);
    }

    QFont legendFont = font();
    legendFont.setPointSize(9);
    p.setFont(legendFont);
    double ly = plot.top() + 8;
    const auto legend = [&](const QColor& color, const QString& text) {
        p.setPen(QPen(color, 2.5));
        p.drawLine(QPointF(plot.left() + 8, ly + 5), QPointF(plot.left() + 24, ly + 5));
        p.setPen(t.text);
        p.drawText(QPointF(plot.left() + 29, ly + 9), text);
    };
    legend(t.accentPrimary, m_residual ? m_residualLabel : m_lhsLabel);
    if (!m_residual) {
        ly += 16;
        legend(t.amber, m_rhsLabel);
    }
    p.setFont(tickFont);
    p.setPen(t.muted);
    p.drawText(QRectF(plot.left(), height() - 16, plot.width(), 14), Qt::AlignCenter, m_xLabel);
}

SolverPage::SolverPage(std::shared_ptr<FormulaEngine> engine, std::shared_ptr<FormulaManager> manager,
                       std::shared_ptr<SolverEngine> solver, AppContext* context, QWidget* parent)
    : BasePage("Formula Solver", "Search equations and solve for one unknown.", context, parent),
      m_engine(std::move(engine)), m_manager(std::move(manager)), m_solver(std::move(solver)) {

    // Static browser/solver structure is stored in Qt Designer; this constructor supplies the
    // data-driven formula rows, rendered equations, and signal wiring.
    auto* solverFormHost = new QWidget(this);
    Ui::SolverPage form;
    form.setupUi(solverFormHost);
    content()->addWidget(solverFormHost, 1);

    form.solverBrowserTitle->setObjectName("sectionTitle");
    form.solverPageSizeLabel->setObjectName("muted");
    form.solverPageLabel->setObjectName("muted");
    form.solverSolveButton->setObjectName("primary");
    form.solverClearButton->setObjectName("secondary");

    m_search = form.solverSearch;
    m_chapter = form.solverChapterFilter;
    m_pageSize = form.solverPageSize;
    m_list = form.solverList;
    m_prev = form.solverPrevButton;
    m_next = form.solverNextButton;
    m_pageLabel = form.solverPageLabel;
    m_emptyState = form.solverEmptyState;
    m_splitter = form.solverSplitter;
    m_solverControls = form.solverControlsPanel;
    const int controlsIndex = m_splitter->indexOf(m_solverControls);
    if (controlsIndex >= 0) {
        auto* controlsScroll = new QScrollArea;
        controlsScroll->setObjectName(QStringLiteral("solverControlsScrollArea"));
        controlsScroll->setFrameShape(QFrame::NoFrame);
        controlsScroll->setWidgetResizable(true);
        controlsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        controlsScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        controlsScroll->setFocusPolicy(Qt::StrongFocus);
        m_splitter->replaceWidget(controlsIndex, controlsScroll);
        m_solverControls->setMinimumWidth(0);
        m_solverControls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        controlsScroll->setWidget(m_solverControls);
    }
    m_formulaName = form.solverName;
    m_formulaChapter = form.solverChapter;
    m_formulaDescription = form.solverDescription;
    m_form = form.solverFieldsLayout;
    m_status = form.solverStatusLabel;
    m_solveButton = form.solverSolveButton;
    m_solveButton->setEnabled(false);

    // The paged formula list fills the browser column now that the recent-formulas panel is gone.
    form.solverBrowserLayout->setStretchFactor(m_list, 1);
    m_list->setItemDelegate(new FormulaListDelegate(m_list));
    m_list->setMouseTracking(true);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setFrameShape(QFrame::NoFrame);
    m_emptyState->setObjectName("hint");
    m_emptyState->setAlignment(Qt::AlignCenter);
    m_emptyState->setWordWrap(true);
    m_emptyState->hide();

    for (int n : {3, 5, 10, 20}) m_pageSize->addItem(QString::number(n), n);
    m_pageSize->setCurrentIndex(1);                                // 5 equations on screen by default
    m_pageSize->setToolTip("How many equations are shown at the same time");
    m_pageLabel->setAlignment(Qt::AlignCenter);

    m_formulaName->setObjectName("sectionTitle");
    m_formulaName->setProperty("solverRole", QStringLiteral("solverName"));
    m_formulaChapter->setObjectName("muted");
    m_formulaChapter->setProperty("solverRole", QStringLiteral("formulaCategory"));
    m_formulaDescription->setObjectName("muted");
    m_formulaDescription->setProperty("solverRole", QStringLiteral("solverDescription"));
    m_formulaDescription->setWordWrap(true);
    form.solverFieldsHint->setObjectName("muted");
    form.solverFieldsHint->setProperty("solverRole", QStringLiteral("solverFieldsHint"));

    m_formulaLatex = new LatexWidget;
    m_formulaLatex->setObjectName("solverFormulaCard");
    m_formulaLatex->setCardStyle(true);                             // formula on a highlighted card
    m_formulaLatex->setPointSize(24);
    form.solverLatexLayout->addWidget(m_formulaLatex);

    m_form->setObjectName("solverFieldsLayout");
    m_form->setContentsMargins(
        0, 0,
        0, 0);
    m_form->setHorizontalSpacing(ThemeManager::space(UiSpace::Section));
    m_form->setVerticalSpacing(ThemeManager::space(UiSpace::Section));
    m_form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);

    m_status->setWordWrap(true);
    m_status->hide();
    m_answer = new LatexWidget;
    m_answer->setObjectName("solverAnswerLabel");
    m_answer->setCardStyle(true);
    m_answer->setPointSize(26);
    m_answer->hide();
    form.solverAnswerPanelLayout->addWidget(m_answer);

    auto* stepsBody = foldout(form.solverStepsPanelLayout, LanguageManager::instance().text("Steps"), nullptr,
                              QStringLiteral("solverStepsFoldout"));
    m_stepsFoldout = stepsBody->parentWidget();
    m_stepsToggle = m_stepsFoldout->findChild<QToolButton*>(QStringLiteral("solverStepsFoldout"));
    m_steps = new QPlainTextEdit(stepsBody);
    m_steps->setObjectName(QStringLiteral("solverStepsDetails"));
    m_steps->setReadOnly(true);
    m_steps->setLayoutDirection(Qt::LeftToRight);
    m_steps->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_steps->setMinimumHeight(64);
    m_steps->setMaximumHeight(160);
    m_steps->setAccessibleName(LanguageManager::instance().text("Steps"));
    if (auto* bodyLayout = qobject_cast<QVBoxLayout*>(stepsBody->layout())) bodyLayout->addWidget(m_steps);
    m_stepsFoldout->hide();
    connect(m_stepsToggle, &QToolButton::toggled, this, [this] {
        QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
    });

    form.solverGraphPanelTitle->setObjectName("sectionTitle");
    LanguageManager::instance().setTranslatedText(form.solverGraphPanelTitle, QStringLiteral("Equation graph"));
    m_graphHint = form.solverGraphPanelHint;
    m_graphHint->setObjectName("muted");
    m_graphHint->setWordWrap(true);
    LanguageManager::instance().setTranslatedText(
        m_graphHint, QStringLiteral("Enter valid values in all but one field to graph the equation."));
    m_graph = new LineChart(form.solverGraphPanel);
    m_graph->setObjectName(QStringLiteral("solverChart"));
    m_graph->setMinimumHeight(220);
    m_graph->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_graph->setAccessibleName(LanguageManager::instance().text(QStringLiteral("Equation graph")));
    form.solverGraphPanelLayout->addWidget(m_graph);

    m_graphUpdateTimer = new QTimer(this);
    m_graphUpdateTimer->setSingleShot(true);
    m_graphUpdateTimer->setInterval(100);
    connect(m_graphUpdateTimer, &QTimer::timeout, this, [this] { updateEquationGraph(); });

    connect(&LanguageManager::instance(), &LanguageManager::languageChanged, this, [this] {
        const QString label = LanguageManager::instance().text("Steps");
        m_stepsToggle->setText(label);
        m_stepsToggle->setAccessibleName(label);
        m_steps->setAccessibleName(label);
        for (const auto& entry : m_fieldErrors)
            LanguageManager::instance().setTranslatedText(entry.second, QStringLiteral("Enter a valid value."));
        updateSolveEnabled();
        QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
    });

    // Give the solver side more initial space.
    m_splitter->setStretchFactor(0, 0);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({340, 660});

    // ============================================================ connections
    connect(m_search, &QLineEdit::textChanged, this, &SolverPage::onSearchChanged);
    connect(m_chapter, &QComboBox::currentIndexChanged, this, &SolverPage::onChapterChanged);
    connect(m_pageSize, &QComboBox::currentIndexChanged, this, &SolverPage::onPageSizeChanged);
    connect(m_list, &QListWidget::itemSelectionChanged, this, &SolverPage::onItemSelected);
    connect(m_prev, &QPushButton::clicked, this, &SolverPage::prevPage);
    connect(m_next, &QPushButton::clicked, this, &SolverPage::nextPage);
    connect(m_solveButton, &QPushButton::clicked, this, &SolverPage::onSolve);
    connect(form.solverClearButton, &QPushButton::clicked, this, &SolverPage::onClear);
    connect(&ThemeManager::instance(), &ThemeManager::themeChanged, this, [this] {
        const Theme& theme = ThemeManager::instance().theme();
        for (int row = 0; row < m_form->rowCount(); ++row) {
            auto* label = qobject_cast<QLabel*>(m_form->itemAt(row, QFormLayout::LabelRole)
                                                   ? m_form->itemAt(row, QFormLayout::LabelRole)->widget() : nullptr);
            if (label)
                label->setText(formulaLabelWithTheme(label->property("formulaLabelTemplate").toString(), theme));
        }
        updateEquationGraph();
        QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
    });

    refreshChapterCombo();
    refreshList(true);
    if (m_list->count() > 0) {                                     // select the first real formula
        for (int i = 0; i < m_list->count(); ++i) { m_list->setCurrentRow(i); break; }
    }
}

// ------------------------------------------------------------------ browser logic
void SolverPage::refreshChapterCombo() {
    const std::string query = m_search->text().toStdString();
    const auto counts = m_manager->countByChapter(query);
    const QString previous = m_chapter->currentData().toString();

    QSignalBlocker block(m_chapter);
    m_chapter->clear();
    // The list is rebuilt on every search, so each item is shown in the language of the moment and
    // keeps its English text for the next language switch.
    const auto addChapter = [this](const QString& source, const QString& id) {
        const int index = m_chapter->count();
        m_chapter->addItem(source, id);
        LanguageManager::instance().setTranslatedText(m_chapter, index, source);
    };
    int total = 0;
    for (const auto& [id, n] : counts) total += n;
    addChapter(QString("All chapters (%1)").arg(total), QString());
    for (const Chapter& c : m_manager->chapters()) {
        const auto it = counts.find(c.id);
        const int n = it == counts.end() ? 0 : it->second;
        addChapter(QString("%1 (%2)").arg(QString::fromStdString(c.title)).arg(n),
                   QString::fromStdString(c.id));
    }
    const int idx = m_chapter->findData(previous);
    m_chapter->setCurrentIndex(idx >= 0 ? idx : 0);
}

void SolverPage::refreshList(bool resetPage) {
    m_results = m_manager->search(m_search->text().toStdString(), m_chapter->currentData().toString().toStdString());
    if (resetPage) m_pageIndex = 0;
    const FormulaPage page = FormulaManager::paginate(m_results, m_pageIndex, m_pageSize->currentData().toInt());
    m_pageIndex = page.pageIndex;

    const QString keepId = m_current ? QString::fromStdString(m_current->id) : QString();
    QSignalBlocker block(m_list);
    m_list->clear();
    std::string lastChapter;
    int reselect = -1;
    for (const Formula* f : page.items) {
        auto* item = new QListWidgetItem(QString::fromStdString(f->name));
        item->setData(FormulaListDelegate::IdRole, QString::fromStdString(f->id));
        item->setData(FormulaListDelegate::ChapterRole,
                      f->chapter != lastChapter ? QString::fromStdString(m_manager->chapterTitle(f->chapter)) : QString());
        item->setData(FormulaListDelegate::LatexRole,
                      QString::fromStdString(f->latex.empty() ? f->equation : f->latex));
        const std::string& tooltipSource = !f->noSolutionHint.empty() ? f->noSolutionHint
                                              : (f->description.empty() ? f->name : f->description);
        item->setToolTip(QString::fromStdString(tooltipSource));
        lastChapter = f->chapter;
        m_list->addItem(item);
        if (QString::fromStdString(f->id) == keepId) reselect = m_list->count() - 1;
    }
    if (reselect >= 0) m_list->setCurrentRow(reselect);

    const bool empty = page.total == 0;
    m_emptyState->setVisible(empty);
    m_list->setVisible(!empty);
    m_emptyState->setText(empty
        ? QString("No formulas match “%1”.\nTry a different keyword or clear the search box.")
              .arg(m_search->text())
        : QString());
    m_pageLabel->setText(page.total == 0
        ? QString("No formulas found")
        : QString("Page %1 / %2 · %3 formulas").arg(page.pageIndex + 1).arg(page.pageCount).arg(page.total));
    m_prev->setEnabled(page.pageIndex > 0);
    m_next->setEnabled(page.pageIndex + 1 < page.pageCount);
}

void SolverPage::onSearchChanged()   { refreshChapterCombo(); refreshList(true); }
void SolverPage::onChapterChanged()  { refreshList(true); }
void SolverPage::onPageSizeChanged() { refreshList(true); }
void SolverPage::prevPage()          { --m_pageIndex; refreshList(false); }
void SolverPage::nextPage()          { ++m_pageIndex; refreshList(false); }

void SolverPage::onItemSelected() {
    const auto items = m_list->selectedItems();
    if (items.isEmpty()) return;
    const Formula* f = m_engine->findById(items.first()->data(FormulaListDelegate::IdRole).toString().toStdString());
    if (f && f != m_current) showFormula(*f);
}

void SolverPage::selectFormula(const QString& id) {
    const Formula* f = m_engine->findById(id.toStdString());
    if (!f) return;
    m_search->clear();
    QSignalBlocker block(m_chapter);
    m_chapter->setCurrentIndex(0);
    refreshChapterCombo();
    m_results = m_manager->search("", "");
    const int size = m_pageSize->currentData().toInt();
    for (std::size_t i = 0; i < m_results.size(); ++i)
        if (m_results[i] == f) { m_pageIndex = static_cast<int>(i) / size; break; }
    m_current = f;
    refreshList(false);
    showFormula(*f);
}

// ------------------------------------------------------------------ solver logic
void SolverPage::updateSolveEnabled() {
    int emptyFields = 0;
    bool knownValuesValid = true;
    bool contentHeightChanged = false;
    for (const auto& [id, edit] : m_edits) {
        const QString text = edit->text().trimmed();
        bool valueValid = true;
        std::string unit;
        const auto unitIt = m_units.find(id);
        if (unitIt != m_units.end()) unit = unitIt->second->currentData().toString().toStdString();
        if (text.isEmpty()) {
            ++emptyFields;
        } else {
            valueValid = m_solver->isValidInputValue(text.toStdString(), unit);
            if (!valueValid) knownValuesValid = false;
        }

        // Let students finish typing an expression before surfacing its validation error.
        const bool invalid = !text.isEmpty() && !valueValid && edit->property("solverValidationTouched").toBool();
        const auto errorIt = m_fieldErrors.find(id);
        if (errorIt != m_fieldErrors.end()) {
            QLabel* error = errorIt->second;
            if (error->isHidden() == invalid) {
                error->setVisible(invalid);
                contentHeightChanged = true;
            }
            const QString accessibleDescription = invalid ? error->text() : QString();
            if (edit->accessibleDescription() != accessibleDescription)
                edit->setAccessibleDescription(accessibleDescription);
        }
        if (edit->property("error").toBool() != invalid) {
            edit->setProperty("error", invalid);
            edit->style()->unpolish(edit);
            edit->style()->polish(edit);
            edit->update();
        }
    }
    m_solveButton->setEnabled(m_current && !m_edits.empty() && emptyFields == 1 && knownValuesValid);
    if (contentHeightChanged)
        QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
    if (m_graphUpdateTimer) {
        if (m_solveButton->isEnabled()) {
            m_graphUpdateTimer->start();
        } else {
            m_graphUpdateTimer->stop();
            updateEquationGraph();
        }
    }
}

void SolverPage::updateEquationGraph(const SolveResult* solved) {
    if (!m_graph || !m_graphHint) return;
    const auto setHint = [this](const QString& source) {
        LanguageManager::instance().setTranslatedText(m_graphHint, source);
    };
    const auto clearGraph = [this, &setHint](const QString& hint) {
        m_graph->setSeries({});
        m_graph->setLegend(QStringList{}, QString());
        m_graph->clearAnnotations();
        m_graph->setAxes(0.0, 1.0, 4, 1, QString(), 0.0, 1.0, 4, 1, QString());
        setHint(hint);
    };
    const QString inputHint = QStringLiteral("Enter valid values in all but one field to graph the equation.");
    if (!m_current || !m_solveButton || !m_solveButton->isEnabled()) {
        clearGraph(inputHint);
        return;
    }

    std::map<std::string, std::string> inputs;
    for (const auto& [id, edit] : m_edits) inputs[id] = edit->text().toStdString();
    std::map<std::string, std::string> selectedUnits;
    for (const auto& [id, selector] : m_units)
        selectedUnits[id] = selector->currentData().toString().toStdString();

    const Variable* unknown = nullptr;
    for (const Variable& variable : m_current->variables) {
        const auto input = inputs.find(variable.id);
        if (input == inputs.end() || input->second.find_first_not_of(" \t") == std::string::npos) {
            if (unknown) {
                clearGraph(inputHint);
                return;
            }
            unknown = &variable;
        }
    }
    if (!unknown) {
        clearGraph(inputHint);
        return;
    }

    SolveResult calculated;
    if (!solved) {
        calculated = m_solver->solve(*m_current, inputs, selectedUnits);
        solved = &calculated;
    }
    if (!solved->ok && !solved->physical) {
        clearGraph(solved->error.empty() ? inputHint : QString::fromStdString(solved->error));
        return;
    }

    const auto selected = selectedUnits.find(unknown->id);
    const auto override = m_current->unitOverrides.find(unknown->id);
    const std::string& declaredUnit = override != m_current->unitOverrides.end() ? override->second : unknown->unit;
    const std::string& xUnit = selected != selectedUnits.end() ? selected->second : declaredUnit;
    std::optional<double> xScale = Units::toSI(xUnit);
    if (xUnit == "D" && declaredUnit == "D") xScale = 1.0;
    if (!xScale || !std::isfinite(*xScale) || *xScale <= 0.0) {
        clearGraph(QStringLiteral("Unknown unit; use a supported SI unit or leave it empty."));
        return;
    }

    double xMin = -1.0;
    double xMax = 1.0;
    if (declaredUnit == "deg" || declaredUnit == "°") {
        xMin = 0.0;
        xMax = (std::numbers::pi / 2.0) / *xScale;
    } else if (declaredUnit == "rad") {
        xMin = 0.0;
        xMax = (4.0 * std::numbers::pi) / *xScale;
    } else if (solved->ok && std::isfinite(solved->value)) {
        const double center = solved->value;
        double span = 1.0;
        if (center != 0.0) {
            const double decade = std::pow(10.0, std::floor(std::log10(std::abs(center))));
            span = std::max(decade * 0.75, std::abs(center) * 0.2);
        }
        xMin = center - span;
        xMax = center + span;
    }
    if (!std::isfinite(xMin) || !std::isfinite(xMax) || !(xMax > xMin)) {
        xMin = -1.0;
        xMax = 1.0;
    }

    std::vector<double> xValues;
    xValues.reserve(130);
    constexpr int sampleCount = 121;
    for (int i = 0; i < sampleCount; ++i)
        xValues.push_back(xMin + (xMax - xMin) * i / (sampleCount - 1));
    std::vector<double> solutionXs;
    if (solved->ok) {
        if (solved->value >= xMin && solved->value <= xMax) solutionXs.push_back(solved->value);
        for (double value : solved->otherSolutions)
            if (std::isfinite(value) && value >= xMin && value <= xMax) solutionXs.push_back(value);
    }
    xValues.insert(xValues.end(), solutionXs.cbegin(), solutionXs.cend());
    std::sort(xValues.begin(), xValues.end());
    const double xTolerance = 8.0 * std::numeric_limits<double>::epsilon() *
                              std::max({std::abs(xMin), std::abs(xMax), std::abs(xMax - xMin),
                                        std::numeric_limits<double>::min()});
    xValues.erase(std::unique(xValues.begin(), xValues.end(), [xTolerance](double a, double b) {
        return std::abs(a - b) <= xTolerance;
    }), xValues.end());

    const EquationPlotData data = m_solver->sampleEquation(*m_current, inputs, selectedUnits, xValues);
    if (!data.ok) {
        clearGraph(data.error.empty() ? inputHint : QString::fromStdString(data.error));
        return;
    }

    const Theme& theme = ThemeManager::instance().theme();
    QList<ChartSeries> series;
    std::vector<double> yValues;
    bool leftHasCurve = false;
    bool rightHasCurve = false;
    bool hasUndefinedValues = false;
    const auto appendSide = [&](bool leftSide, const QColor& color) {
        bool& hasCurve = leftSide ? leftHasCurve : rightHasCurve;
        ChartSeries segment;
        segment.line = true;
        segment.color = color;
        const auto flush = [&] {
            if (segment.points.size() >= 2) {
                series.push_back(segment);
                hasCurve = true;
            }
            segment.points.clear();
        };
        for (const EquationPlotSample& sample : data.samples) {
            const double y = leftSide ? sample.left : sample.right;
            if (std::isfinite(y)) {
                segment.points.push_back(QPointF(sample.x, y));
                yValues.push_back(y);
            } else {
                hasUndefinedValues = true;
                flush();
            }
        }
        flush();
    };
    appendSide(true, theme.amber);
    appendSide(false, theme.accentTeal);
    if (!leftHasCurve || !rightHasCurve) {
        const std::string& message = solved->physical && !solved->hint.empty() ? solved->hint : solved->error;
        const QString hint = message.empty()
            ? QStringLiteral("The graph needs drawable values on both sides of the equation.")
            : QString::fromStdString(message);
        clearGraph(hint);
        return;
    }

    QList<ChartPoint> intersections;
    for (double root : solutionXs) {
        const auto sample = std::min_element(data.samples.cbegin(), data.samples.cend(), [root](
            const EquationPlotSample& a, const EquationPlotSample& b) {
            return std::abs(a.x - root) < std::abs(b.x - root);
        });
        if (sample == data.samples.cend()) continue;
        const double tolerance = 16.0 * std::numeric_limits<double>::epsilon() *
                                 std::max({std::abs(root), std::abs(xMax - xMin), std::numeric_limits<double>::min()});
        if (std::abs(sample->x - root) > tolerance || !std::isfinite(sample->left) || !std::isfinite(sample->right)) continue;
        const double y = sample->left / 2.0 + sample->right / 2.0;
        yValues.push_back(y);
        ChartPoint point;
        point.x = root;
        point.y = y;
        point.label = QStringLiteral("Solution");
        point.color = theme.lime;
        point.crosshair = true;
        intersections.push_back(point);
    }

    std::sort(yValues.begin(), yValues.end());
    const std::size_t last = yValues.size() - 1;
    double yMin = yValues[static_cast<std::size_t>(std::floor(0.02 * last))];
    double yMax = yValues[static_cast<std::size_t>(std::ceil(0.98 * last))];
    for (const ChartPoint& point : intersections) {
        yMin = std::min(yMin, point.y);
        yMax = std::max(yMax, point.y);
    }
    if (!(yMax > yMin)) {
        double padding = std::abs(yMin) * 0.05;
        if (!(padding > 0.0) || !std::isfinite(padding)) padding = 1.0;
        yMin -= padding;
        yMax += padding;
    } else {
        const double padding = (yMax - yMin) * 0.08;
        yMin -= padding;
        yMax += padding;
    }

    const auto decimalsForStep = [](double span, int ticks) {
        const double step = span / std::max(1, ticks);
        if (!(step > 0.0) || !std::isfinite(step)) return 2;
        const int decimals = static_cast<int>(std::ceil(-std::log10(step))) + 1;
        return std::clamp(decimals, 0, 14);
    };
    QString xLabel = QString::fromStdString(unknown->display);
    if (!xUnit.empty()) xLabel += QStringLiteral(" (%1)").arg(QString::fromStdString(xUnit));
    m_graph->setLegend({QStringLiteral("Left side"), QStringLiteral("Right side")}, QString(),
                       {theme.amber, theme.accentTeal}, true);
    m_graph->setAxes(xMin, xMax, 6, decimalsForStep(xMax - xMin, 6), xLabel,
                     yMin, yMax, 4, decimalsForStep(yMax - yMin, 4), QStringLiteral("Equation value (SI)"));
    m_graph->setSeries(series);
    m_graph->setAnnotations({}, {}, {}, intersections);
    if (solved->ok && hasUndefinedValues) {
        setHint(QStringLiteral("Gaps in the curves mark values where an equation side is undefined."));
    } else if (solved->ok) {
        setHint(QString());
    } else {
        const std::string& message = solved->physical && !solved->hint.empty() ? solved->hint : solved->error;
        setHint(QString::fromStdString(message));
    }
}

void SolverPage::showFormula(const Formula& formula) {
    m_current = &formula;
    if (m_graphUpdateTimer) m_graphUpdateTimer->stop();
    if (m_graph) {
        m_graph->setSeries({});
        m_graph->clearAnnotations();
    }
    m_steps->clear();
    m_stepsFoldout->hide();

    m_formulaName->setText(QString::fromStdString(formula.name));
    m_formulaChapter->setText(QString::fromStdString(m_manager->chapterTitle(formula.chapter)));
    LanguageManager::instance().setTranslatedText(m_formulaDescription, QString::fromStdString(formula.description));
    m_formulaDescription->setVisible(!formula.description.empty());
    m_formulaLatex->setLatex(QString::fromStdString(formula.latex.empty() ? formula.equation : formula.latex));

    while (m_form->rowCount() > 0) m_form->removeRow(0);          // deletes the old widgets
    m_edits.clear();
    m_units.clear();
    m_fieldErrors.clear();
    const auto invalidateResult = [this] {
        setStatus("", "");
        m_answer->hide();
        m_stepsFoldout->hide();
        updateSolveEnabled();
    };
    for (const auto& var : formula.variables) {
        auto* edit = new QLineEdit(QString::fromStdString(var.defaultValue));
        edit->setObjectName("lcdInput");
        edit->setProperty("variableId", QString::fromStdString(var.id));
        edit->setFont(qApp->font());
        edit->setLayoutDirection(Qt::LeftToRight);                 // keep variables and scientific notation readable in Arabic UI
        const auto ov = formula.unitOverrides.find(var.id);
        const std::string unit = ov != formula.unitOverrides.end() ? ov->second : var.unit;
        const auto unitChoices = Units::choicesFor(unit);
        const bool selectableUnit = unitChoices.size() > 1;
        edit->setPlaceholderText(QStringLiteral("number"));
        edit->setToolTip(variableToolTip(var));
        edit->setMinimumWidth(kSolverValueFieldMinimumWidth);
        const QString nameKey = QString::fromStdString(var.name);
        const auto spokenUnit = [](const QString& symbol) { return symbol == "deg" ? QStringLiteral("°") : symbol; };
        const QString initialUnit = spokenUnit(QString::fromStdString(unit));
        edit->setProperty("accessibleNameSourceKey", nameKey);
        edit->setProperty("accessibleUnitText", initialUnit);
        edit->setAccessibleName(LanguageManager::instance().text(nameKey) +
                                (initialUnit.isEmpty() ? QString() : QStringLiteral(" · ") + initialUnit));
        edit->setProperty("solverValidationTouched", false);
        connect(edit, &QLineEdit::returnPressed, this, &SolverPage::onSolve);
        connect(edit, &QLineEdit::textChanged, edit, invalidateResult);
        connect(edit, &QLineEdit::editingFinished, this, [this, edit] {
            if (!edit->text().trimmed().isEmpty())
                edit->setProperty("solverValidationTouched", true);
            updateSolveEnabled();
        });
        m_edits[var.id] = edit;

        auto* field = new QWidget;
        field->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto* fieldLayout = new QVBoxLayout(field);
        fieldLayout->setContentsMargins(0, 0, 0, 0);
        fieldLayout->setSpacing(ThemeManager::space(UiSpace::Micro));
        auto* valueRow = new QWidget(field);
        valueRow->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto* row = new QHBoxLayout(valueRow);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(ThemeManager::space(UiSpace::Standard));
        row->addWidget(edit, 1);

        if (selectableUnit) {
            auto* selector = new QComboBox(valueRow);
            selector->setObjectName("solverFieldUnitSelector");
            selector->setProperty("variableId", QString::fromStdString(var.id));
            selector->setLayoutDirection(Qt::LeftToRight);         // unit symbols stay LTR in the Arabic interface
            selector->setFixedWidth(kSolverUnitSelectorWidth);
            const QString unitCaption = QStringLiteral("Unit for %1").arg(QString::fromStdString(var.name));
            selector->setToolTip(unitCaption);
            selector->setProperty("accessibleNameSourceKey", unitCaption);
            selector->setAccessibleName(LanguageManager::instance().text(unitCaption));
            // Qt reports a combo box's own Name differently on Linux and Windows. A real buddy
            // relation gives assistive technology the field caption on both; the label itself need
            // not be painted beside the unit symbol the student already sees.
            auto* unitLabel = new QLabel(unitCaption, valueRow);
            unitLabel->setObjectName("solverFieldUnitLabel");
            unitLabel->setBuddy(selector);
            unitLabel->hide();
            for (const std::string& choice : unitChoices) {
                const QString symbol = QString::fromStdString(choice);
                const int index = selector->count();
                selector->addItem(symbol, symbol);
                // Scientific symbols are not prose: "m" and "rad" must not enter the word fallback.
                LanguageManager::instance().setUserContent(selector, index);
            }
            const int declared = selector->findData(QString::fromStdString(unit));
            selector->setCurrentIndex(declared >= 0 ? declared : 0);
            connect(selector, &QComboBox::currentIndexChanged, edit,
                    [this, edit, selector, nameKey, spokenUnit, invalidateResult] {
                        const QString symbol = spokenUnit(selector->currentData().toString());
                        // LanguageManager appends accessibleUnitText *after* translating the source
                        // key; never concatenate the unit into that key itself.
                        edit->setProperty("accessibleUnitText", symbol);
                        edit->setAccessibleName(LanguageManager::instance().text(nameKey) +
                                                QStringLiteral(" · ") + symbol);
                        invalidateResult();
                    });
            m_units[var.id] = selector;
            row->addWidget(selector);
        }

        fieldLayout->addWidget(valueRow);
        auto* error = new QLabel(field);
        error->setObjectName("fieldError");
        error->setProperty("variableId", QString::fromStdString(var.id));
        error->setWordWrap(true);
        LanguageManager::instance().setTranslatedText(error, QStringLiteral("Enter a valid value."));
        error->hide();
        fieldLayout->addWidget(error);
        m_fieldErrors[var.id] = error;

        // Keep the source markup tokenized so inline semantic colors can follow theme changes
        // without rebuilding the form or discarding the user's inputs/result.
        const bool optional = !var.defaultValue.empty();
        QString tag = optional
            ? " <span style='color:@metadata@;font-size:8pt;'>(optional)</span>"
            : " <span style='color:@error@;font-size:8pt;'>(required)</span>";
        QString unitChip;
        if (!selectableUnit && !unit.empty()) {
            unitChip = QString(" <span style='color:@aqua@;font-size:8pt;'>[<bdi dir='ltr'>")
                       + QString::fromStdString(unit).toHtmlEscaped() + "</bdi>]</span>";
        }
        const QString displaySymbol = QString::fromStdString(var.display);
        const qsizetype subscriptAt = displaySymbol.indexOf('_');
        const QString symbolMarkup = subscriptAt > 0
            ? displaySymbol.left(subscriptAt).toHtmlEscaped() + QStringLiteral("<sub>") +
                displaySymbol.mid(subscriptAt + 1).toHtmlEscaped() + QStringLiteral("</sub>")
            : displaySymbol.toHtmlEscaped();
        QString labelTemplate = QString("<span style='color:@primary@'><bdi dir='ltr'>%1</bdi></span>  <span style='color:@metadata@'>")
                                    .arg(symbolMarkup);
        labelTemplate += QString::fromStdString(var.name).toHtmlEscaped() + QStringLiteral("</span>") + tag + unitChip;
        auto* label = new QLabel(formulaLabelWithTheme(labelTemplate, ThemeManager::instance().theme()));
        label->setProperty("formulaLabelTemplate", labelTemplate);
        label->setTextFormat(Qt::RichText);
        label->setToolTip(variableToolTip(var));
        label->setBuddy(edit);
        m_form->addRow(label, field);
    }
    setStatus("", "");
    m_answer->hide();
    updateSolveEnabled();
    QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
}

void SolverPage::updateSolverContentMinimumHeight() {
    if (!m_solverControls || !m_solverControls->layout()) return;
    m_solverControls->layout()->activate();
    const int contentHeight = m_solverControls->minimumSizeHint().height();
    if (contentHeight > 0 && m_solverControls->minimumHeight() != contentHeight)
        m_solverControls->setMinimumHeight(contentHeight);
}

void SolverPage::setStatus(const QString& kind, const QString& text) {
    if (kind.isEmpty()) {
        m_status->hide();
        QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
        return;
    }
    m_status->setObjectName(QString("s") + kind);
    m_status->setText(text);
    m_status->style()->unpolish(m_status);                        // re-apply the style sheet for the new objectName
    m_status->style()->polish(m_status);
    m_status->show();
    QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);
}

void SolverPage::onSolve() {
    if (!m_current) return;
    if (m_graphUpdateTimer) m_graphUpdateTimer->stop();
    // Enter can reach this slot even when Solve is disabled; explain the required unknown count.
    int blanks = 0;
    for (const auto& entry : m_edits)
        if (entry.second->text().trimmed().isEmpty()) ++blanks;
    const auto& language = LanguageManager::instance();
    if (blanks == 0) {
        setStatus("Error", QStringLiteral(" ") +
                  language.text(QStringLiteral("Leave exactly one field empty - that is the variable to calculate.")));
        return;
    }
    if (blanks > 1) {
        setStatus("Error", QStringLiteral(" ") +
                  language.text(QStringLiteral("Too many empty fields. Fill all variables except the one you want to find.")));
        return;
    }
    // Keep enter-key feedback for invalid known values; the solver returns the field-specific error.
    std::map<std::string, std::string> inputs;
    for (const auto& [id, edit] : m_edits) inputs[id] = edit->text().toStdString();
    std::map<std::string, std::string> units;
    for (const auto& [id, selector] : m_units) units[id] = selector->currentData().toString().toStdString();

    const SolveResult r = m_solver->solve(*m_current, inputs, units);
    updateEquationGraph(&r);
    m_answer->hide();
    m_stepsFoldout->hide();
    if (!r.ok) {
        // Both are catalog keys: the solver's own sentence and the formula's hint ("the hole is
        // not a resistor..."). They were shown raw, which left the one explanation a student gets
        // for "no solution" in English whatever the interface language was.
        const QString message = LanguageManager::instance().text(QString::fromStdString(r.error));
        if (r.physical) {                                         // physics warning: orange
            const QString hint = LanguageManager::instance().text(QString::fromStdString(r.hint));
            setStatus("Warn", QString("⚠ ") + (hint.isEmpty() ? message : hint));
        } else {                                                  // input mistake: red
            setStatus("Error", QString(" ") + message);
        }
        return;
    }

    setStatus("Ok", LanguageManager::instance().text("Solved") + QString(" · ") +
                       QString::fromStdString(r.checkSummary));
    m_answer->setLatex(QString::fromStdString(r.answerLatex));
    m_answer->setInkColor(ThemeManager::instance().theme().lime);
    m_answer->show();
    QStringList stepLines;
    stepLines.reserve(static_cast<qsizetype>(r.steps.size()));
    for (const std::string& step : r.steps) stepLines.push_back(QString::fromStdString(step));
    m_steps->setPlainText(stepLines.join(QLatin1Char('\n')));
    m_stepsFoldout->show();
    QTimer::singleShot(0, this, &SolverPage::updateSolverContentMinimumHeight);

}

void SolverPage::onClear() {
    if (m_current) showFormula(*m_current);
}

void SolverPage::hideGraph() {
    if (m_graphHost) m_graphHost->hide();
    m_graphActive = false;
}

void SolverPage::updateGraph() {
    hideGraph();
    if (!m_current || m_graphUnknownId.isEmpty()) return;
    const Formula& formula = *m_current;
    const Variable* unknown = formula.findVariable(m_graphUnknownId.toStdString());
    if (!unknown) return;

    std::map<std::string, std::string> inputs, units;
    for (const auto& [id, edit] : m_edits) inputs[id] = edit->text().toStdString();
    for (const auto& [id, selector] : m_units) units[id] = selector->currentData().toString().toStdString();

    const std::string declaredUnit = [&] {
        const auto it = formula.unitOverrides.find(unknown->id);
        return it != formula.unitOverrides.end() ? it->second : unknown->unit;
    }();
    const std::string displayUnit = units.count(unknown->id) ? units[unknown->id] : declaredUnit;
    const bool isDeg = displayUnit == "deg" || displayUnit == "°";
    const bool isRad = displayUnit == "rad";

    const double sol = m_graphValue;
    double half = std::abs(sol) > 0 ? std::abs(sol) * 0.6 : (isDeg ? 30.0 : isRad ? 0.5 : 1.0);
    if (isDeg) half = std::max(half, 15.0);
    if (isRad) half = std::max(half, 0.25);

    std::vector<QPointF> lhsPoints, rhsPoints;
    for (double mul : {1.0, 0.5, 1.8, 0.15, 3.0}) {
        double lo = sol - half * mul, hi = sol + half * mul;
        if (isDeg) { lo = std::max(lo, 0.0); hi = std::min(hi, 180.0); }
        if (isRad) { lo = std::max(lo, 0.0); hi = std::min(hi, std::numbers::pi); }
        if (lo >= sol) lo = sol - (hi - sol);
        if (hi <= sol) hi = sol + (sol - lo);
        if (!(hi > lo)) continue;
        lhsPoints.clear();
        rhsPoints.clear();
        bool below = false, above = false;
        for (int i = 0; i <= 60; ++i) {
            const double x = lo + (hi - lo) * i / 60.0;
            double lhs = 0.0, rhs = 0.0;
            if (!m_solver->evaluateSides(formula, inputs, units, unknown->id, x, lhs, rhs)) continue;
            lhsPoints.emplace_back(x, lhs);
            rhsPoints.emplace_back(x, rhs);
            below = below || x < sol;
            above = above || x > sol;
        }
        if (lhsPoints.size() >= 8 && below && above) break;
        lhsPoints.clear();
        rhsPoints.clear();
    }
    if (lhsPoints.size() < 8) return;            // nothing chartable here; the answer stands alone

    const QString spokenUnit = isDeg ? QStringLiteral("°") : QString::fromStdString(displayUnit);
    QString xLabel = QString::fromStdString(unknown->display).remove(QLatin1Char('_'));
    if (!spokenUnit.isEmpty()) xLabel += QStringLiteral(" (") + spokenUnit + QStringLiteral(")");
    const auto& language = LanguageManager::instance();
    m_graph->setData(std::move(lhsPoints), std::move(rhsPoints), sol, xLabel,
                     language.text(QStringLiteral("Left side")), language.text(QStringLiteral("Right side")),
                     language.text(QStringLiteral("Residual")));
    m_graph->setResidualMode(m_graphMode->currentData().toInt() == 1);
    m_graphHost->show();
    m_graphActive = true;
}

} // namespace phy104