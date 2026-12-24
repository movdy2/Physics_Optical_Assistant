#pragma once
#include "BasePage.h"
#include "Models.h"

#include <QString>
#include <map>
#include <vector>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QTextBlock;
class QTimer;
class QToolButton;

namespace phy104 {

class LatexWidget;
class LineChart;
class Panel;
class ScientificKeyboard;

/// Equation Lab: write an equation in LaTeX, see it typeset, and evaluate it.
///  source editor  -> LaTeX -> plain math (EquationText) -> variables table -> SolverEngine
/// The variable left empty (or the single symbol on the left of "=") is the output.
class EquationLabPage : public BasePage {
    Q_OBJECT
public:
    EquationLabPage(AppContext* context, std::vector<struct ScientificPage> keyboardPages,
                    std::vector<Chapter> chapters = {}, std::vector<Formula> formulas = {},
                    QWidget* parent = nullptr);

    QPlainTextEdit* source() const { return m_source; }
    ScientificKeyboard* keyboard() const { return m_keyboard; }
    QTableWidget* variablesTable() const { return m_vars; }
    bool parsed() const { return m_parsedOk; }
    QString resultText() const;                 // the LCD result as plain text, e.g. "r_m = 1.5492 mm"

public slots:
    void evaluate();

private:
    struct VarState { QString value; QString unit; };
    QString currentEquation() const;
    QTextBlock activeEquationBlock() const;
    void rebuildTable(const std::vector<std::string>& ids, const std::string& output);
    void refreshSourceDecorations();
    void setParseDiagnostic(const QString& sourceMessage, bool error);
    void setParseDiagnostic(const QString& sourceMessage, const QString& displayMessage, bool error);
    void showKeyboard(bool visible);
    void saveEquations();
    void insertFormulaLine(const QString& latex);

    QPlainTextEdit* m_source;
    LatexWidget* m_rendered;
    LatexWidget* m_result;
    LineChart* m_plot;
    QLabel *m_position, *m_parse;
    QLabel *m_substitutionLabel = nullptr;
    QLabel *m_resultUnits = nullptr;
    QWidget* m_substitutionHost = nullptr;
    LatexWidget* m_substitution;
    Panel *m_sourcePanel, *m_renderPanel, *m_varsPanel;
    QTableWidget* m_vars;
    QToolButton* m_keyboardToggle;
    ScientificKeyboard* m_keyboard;
    QTimer* m_timer;
    QString m_resultText;
    std::map<std::string, VarState> m_values;
    bool m_parsedOk = false;
    bool m_updatingTable = false;
    int m_errorBlockNumber = -1;
    int m_errorOffsetInBlock = -1;
    int m_errorSpan = 1;
};

} // namespace phy104
