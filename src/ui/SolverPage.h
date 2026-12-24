#pragma once
#include "FormulaEngine.h"
#include "FormulaManager.h"
#include "SolverEngine.h"
#include "BasePage.h"
#include <QPointF>
#include <QWidget>
#include <map>
#include <memory>

class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPaintEvent;
class QPushButton;
class QSplitter;
class QPlainTextEdit;
class QTimer;
class QToolButton;

namespace phy104 {

class LatexWidget;
class LineChart;

/// Chart of the solved equation against the unknown: both sides as curves (or their
/// residual in the toggle mode), with a marker at the solution. Points arrive already
/// evaluated by SolverEngine::evaluateSides in SI; the solution is in display units.
class SolverGraphCanvas final : public QWidget {
public:
    explicit SolverGraphCanvas(QWidget* parent = nullptr);
    void setData(std::vector<QPointF> lhs, std::vector<QPointF> rhs, double solution,
                 QString xLabel, QString lhsLabel, QString rhsLabel, QString residualLabel);
    void setResidualMode(bool residual);
    bool residualMode() const { return m_residual; }
    bool hasData() const { return !m_lhs.empty(); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    std::vector<QPointF> m_lhs, m_rhs;          // (unknown in display unit, side value in SI)
    double m_solution = 0.0;
    QString m_xLabel, m_lhsLabel, m_rhsLabel, m_residualLabel;
    bool m_residual = false;
};

/// Formula Solver page.
///  left : search box, chapter filter, paged list of formula cards
///  right: LaTeX formula, input fields, equation graph, status, answer and solution steps.
class SolverPage : public BasePage {
    Q_OBJECT
public:
    SolverPage(std::shared_ptr<FormulaEngine> engine, std::shared_ptr<FormulaManager> manager,
               std::shared_ptr<SolverEngine> solver, AppContext* context, QWidget* parent = nullptr);

public slots:
    /// Selects a formula by id (also makes sure it is visible in the list).
    void selectFormula(const QString& id);

private slots:
    void onSearchChanged();
    void onChapterChanged();
    void onPageSizeChanged();
    void onItemSelected();
    void prevPage();
    void nextPage();
    void onSolve();
    void onClear();

private:
    void refreshList(bool resetPage);
    void refreshChapterCombo();
    void showFormula(const Formula& formula);
    /// Keep Solve disabled unless exactly one field is blank and all known inputs are valid.
    void updateSolveEnabled();
    /// Reflow the scrollable solver form after results, steps or localized labels change its minimum height.
    void updateSolverContentMinimumHeight();
    /// Plot both equation sides against the blank variable, using the current known values.
    void updateEquationGraph(const SolveResult* solved = nullptr);
    void setStatus(const QString& kind, const QString& text);   // kind: Ok | Warn | Error | "" (hide)

    std::shared_ptr<FormulaEngine> m_engine;
    std::shared_ptr<FormulaManager> m_manager;
    std::shared_ptr<SolverEngine> m_solver;
    const Formula* m_current = nullptr;

    // browser (left)
    QLineEdit* m_search;
    QComboBox* m_chapter;
    QComboBox* m_pageSize;
    QListWidget* m_list;
    QPushButton* m_prev;
    QPushButton* m_next;
    QLabel* m_pageLabel;
    QLabel* m_emptyState;                                        // shown when no formulas match
    std::vector<const Formula*> m_results;
    int m_pageIndex = 0;

    // solver (right)
    QSplitter* m_splitter;
    QWidget* m_solverControls = nullptr;
    QLabel* m_formulaName;
    QLabel* m_formulaChapter;
    QLabel* m_formulaDescription;
    LatexWidget* m_formulaLatex;
    QFormLayout* m_form;
    std::map<std::string, QLineEdit*> m_edits;
    std::map<std::string, QComboBox*> m_units;
    std::map<std::string, QLabel*> m_fieldErrors;
    QLabel* m_status;
    QPushButton* m_solveButton = nullptr;
    LatexWidget* m_answer;
    QWidget* m_stepsFoldout = nullptr;
    QToolButton* m_stepsToggle = nullptr;
    QPlainTextEdit* m_steps = nullptr;
    QLabel* m_graphHint = nullptr;
    LineChart* m_graph = nullptr;
    QTimer* m_graphUpdateTimer = nullptr;
};

} // namespace phy104