#pragma once
#include "ExpressionEvaluator.h"
#include "Models.h"
#include <map>
#include <string>
#include <vector>

namespace phy104 {

struct SolveResult {
    bool ok = false;
    std::string error;                 // filled when ok == false
    std::string formulaText;
    std::string unknownId;             // "thetab"
    std::string unknownDisplay;        // "θ_b"
    double value = 0.0;                // in the unknown's unit (degrees for angles in deg)
    std::string unit;
    std::vector<double> otherSolutions;// extra solutions in the search range (same unit)
    std::vector<std::string> steps;    // readable solution steps
    std::string answerLatex;           // "\\theta_{b}=19.4712^{\\circ}" for the UI
    std::string checkSummary;          // "left side = 0.5, right side = 0.5"
    bool physical = false;             // true: no/undefined solution (a physics warning), false: bad input
    std::string hint;                  // formula-specific explanation, e.g. total internal reflection
};

/// One sample of an equation's two sides, evaluated with quantities in SI internally.
/// An undefined side (for example sqrt of a negative value) is represented by NaN.
struct EquationPlotSample {
    double x = 0.0;                    // in the selected display unit of the unknown
    double left = 0.0;
    double right = 0.0;
};

struct EquationPlotData {
    bool ok = false;
    std::string error;
    std::string unknownId;
    std::string unit;
    std::vector<EquationPlotSample> samples;
};

/// Solves a Formula for its single unknown:
///   * unknown alone on one side  ->  direct substitution
///   * otherwise                  ->  numeric root finding (EquationSolver)
/// Inputs and the result are converted between each variable's selected unit and SI internally;
/// trigonometric angles use radians internally. With no selected-unit map, the declared units are used.
class SolverEngine {
public:
    /// `constants` lets users type c, ε₀, μ₀, h ... inside input fields.
    explicit SolverEngine(std::vector<PhysicsConstant> constants = {});

    /// inputs: variable id -> text typed by the user (empty text = the unknown)
    /// selectedUnits: optional variable id -> display unit. An entry must be the declared unit or
    /// one of Units::choicesFor(declaredUnit), which keeps overrides within the same quantity.
    SolveResult solve(const Formula& formula, const std::map<std::string, std::string>& inputs,
                      const std::map<std::string, std::string>& selectedUnits = {}) const;

    /// Evaluates both equation sides at every requested value of the single blank field.
    /// The x coordinates use the selected display unit; plotted equation values are in SI.
    /// Undefined points are retained as NaN gaps so the rest of the curve remains usable.
    EquationPlotData sampleEquation(const Formula& formula,
                                    const std::map<std::string, std::string>& inputs,
                                    const std::map<std::string, std::string>& selectedUnits,
                                    const std::vector<double>& xValues) const;

    /// Returns whether a non-empty field expression can be evaluated to a finite value.
    /// Uses the same constants, symbol aliases, and degree-mark handling as solve().
    bool isValidInputValue(const std::string& text, const std::string& unit = {}) const;

    /// Evaluates both sides of the formula at a swept unknown value, for charting: every other
    /// variable comes from `inputs` converted exactly as in solve(), and `unknownId` is set to
    /// `value` in its display unit (the selected unit when given, else the declared one; degrees
    /// for angle variables). Both sides are returned in SI. Returns false when a known input is
    /// missing or invalid, a unit is not selectable, or either side is not finite there.
    bool evaluateSides(const Formula& formula,
                       const std::map<std::string, std::string>& inputs,
                       const std::map<std::string, std::string>& selectedUnits,
                       const std::string& unknownId, double value,
                       double& lhs, double& rhs) const;

    /// Number formatting used everywhere (6 significant digits).
    static std::string formatNumber(double value);

    /// Replaces variable ids in `text` by the given replacement strings (functions untouched).
    static std::string substitute(const std::string& text, const std::map<std::string, std::string>& replacements);

private:
    std::string prepareInput(const std::string& text, const std::string& unit) const;

    VariableMap m_constants;                                       // id -> value
    std::vector<std::pair<std::string, std::string>> m_aliases;    // "ε₀" -> "epsilon0"
};

} // namespace phy104
