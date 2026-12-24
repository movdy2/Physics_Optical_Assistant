#include "SolverEngine.h"

#include "NumberFormat.h"
#include "EquationSolver.h"
#include "ExpressionEvaluator.h"
#include "LatexFormatter.h"
#include "Units.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <sstream>

namespace phy104 {
namespace {

constexpr double kDegToRad = std::numbers::pi / 180.0;

std::string trim(const std::string& s) {
    const auto b = s.find_first_not_of(" \t");
    if (b == std::string::npos) return "";
    return s.substr(b, s.find_last_not_of(" \t") - b + 1);
}
bool isBlank(const std::string& s) { return s.find_first_not_of(" \\t") == std::string::npos; }
bool isDegreeUnit(const std::string& unit) { return unit == "deg" || unit == "°"; }

const std::string& declaredUnitOf(const Formula& formula, const Variable& variable) {
    const auto override = formula.unitOverrides.find(variable.id);
    return override != formula.unitOverrides.end() ? override->second : variable.unit;
}

const std::string& unitOf(const Formula& formula, const Variable& variable,
                          const std::map<std::string, std::string>& selectedUnits) {
    const auto selected = selectedUnits.find(variable.id);
    return selected != selectedUnits.end() ? selected->second : declaredUnitOf(formula, variable);
}

std::optional<double> factorForUnit(const std::string& unit, const std::string& declared) {
    if (unit != declared) {
        const auto choices = Units::choicesFor(declared);
        if (std::find(choices.begin(), choices.end(), unit) == choices.end()) return std::nullopt;
    }
    // In this formula model, D is optical power; the unit catalog leaves it unresolved because
    // free-text tools also use D for the debye.
    if (unit == "D" && declared == "D") return 1.0;
    return Units::toSI(unit);
}

bool contains(const std::vector<std::string>& v, const std::string& x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}

void replaceAll(std::string& text, const std::string& from, const std::string& to) {
    for (std::size_t pos = 0; (pos = text.find(from, pos)) != std::string::npos; pos += to.size())
        text.replace(pos, from.size(), to);
}

} // namespace

SolverEngine::SolverEngine(std::vector<PhysicsConstant> constants) {
    for (const auto& c : constants) {
        m_constants[c.id] = c.value;
        const bool ascii = std::all_of(c.symbol.begin(), c.symbol.end(),
                                       [](unsigned char ch) { return ch < 128; });
        if (!c.symbol.empty() && !ascii && c.symbol != "π")
            m_aliases.emplace_back(c.symbol, c.id);
    }
    // longest symbols first, so "ε₀" is replaced before "ε"
    std::sort(m_aliases.begin(), m_aliases.end(),
              [](const auto& a, const auto& b) { return a.first.size() > b.first.size(); });
}

std::string SolverEngine::formatNumber(double value) {
    // Six significant digits, as the stream had, but not its locale: this output is offered as the
    // answer to be typed back into the solver, and "3,00000" does not parse.
    return NumberFormat::general(value, 6);
}

std::string SolverEngine::substitute(const std::string& text,
                                     const std::map<std::string, std::string>& replacements) {
    // The evaluator's own tokenizer, so numbers ("3e8", "2n") and calls ("sin(x)") are split here
    // exactly as the parser splits them.
    std::string out;
    for (const auto& token : ExpressionEvaluator::tokenize(text)) {
        const auto it = token.kind == ExpressionEvaluator::TokenKind::Name ? replacements.find(token.text)
                                                                          : replacements.end();
        out += it != replacements.end() ? it->second : token.text;
    }
    return out;
}

std::string SolverEngine::prepareInput(const std::string& text, const std::string& unit) const {
    std::string t = text;
    // "°" in a degree field is only decoration; elsewhere it means "× π/180".
    replaceAll(t, "°", isDegreeUnit(unit) ? "" : "*(pi/180)");
    for (const auto& [symbol, id] : m_aliases) replaceAll(t, symbol, id);
    return t;
}

bool SolverEngine::isValidInputValue(const std::string& text, const std::string& unit) const {
    if (isBlank(text)) return false;
    try {
        return std::isfinite(ExpressionEvaluator::evaluate(prepareInput(text, unit), m_constants));
    } catch (const std::exception&) {
        return false;
    }
}

SolveResult SolverEngine::solve(const Formula& formula,
                                const std::map<std::string, std::string>& inputs,
                                const std::map<std::string, std::string>& selectedUnits) const {
    SolveResult result;
    result.formulaText = formula.equation;

    auto declaredUnitOf = [&](const Variable& v) -> const std::string& {
        const auto it = formula.unitOverrides.find(v.id);
        return it != formula.unitOverrides.end() ? it->second : v.unit;
    };
    auto unitOf = [&](const Variable& v) -> const std::string& {
        const auto selected = selectedUnits.find(v.id);
        return selected != selectedUnits.end() ? selected->second : declaredUnitOf(v);
    };
    auto factorFor = [](const std::string& unit, const std::string& declared) -> std::optional<double> {
        if (unit != declared) {
            const auto choices = Units::choicesFor(declared);
            if (std::find(choices.begin(), choices.end(), unit) == choices.end()) return std::nullopt;
        }
        // `Units` is used by free-text tools where D can also mean the debye, so it deliberately
        // leaves D unresolved. In this content model a variable that declares D is optical power
        // (see the variables table), where 1 D = 1 m^-1 is unambiguous. Do not accept D for every
        // inverse-length variable: grating density, for example, is not measured in dioptres.
        if (unit == "D" && declared == "D") return 1.0;
        return Units::toSI(unit);
    };
    auto internalUnitOf = [](const std::string& declared) {
        if (declared == "D") return std::string("1/m");
        if (isDegreeUnit(declared)) return std::string("rad");
        return declared;
    };

    // 1) split "lhs = rhs"
    const auto eq = formula.equation.find('=');
    if (eq == std::string::npos || formula.equation.find('=', eq + 1) != std::string::npos) {
        result.error = std::string("Formula '") + formula.id + "' must contain exactly one '='.";
        return result;
    }
    const std::string lhs = trim(formula.equation.substr(0, eq));
    const std::string rhs = trim(formula.equation.substr(eq + 1));

    // 2) find the single unknown
    std::vector<const Variable*> unknowns;
    for (const auto& var : formula.variables) {
        const auto it = inputs.find(var.id);
        if (it == inputs.end() || isBlank(it->second)) unknowns.push_back(&var);
    }
    if (unknowns.size() != 1) {
        result.error = unknowns.empty()
            ? "Leave exactly one field empty - that is the variable to calculate."
            : "Too many empty fields. Fill all variables except the one you want to find.";
        return result;
    }
    const Variable& unknown = *unknowns.front();
    const std::string& unknownDeclaredUnit = declaredUnitOf(unknown);
    const std::string& unknownUnit = unitOf(unknown);
    result.unknownId = unknown.id;
    result.unknownDisplay = unknown.display;
    result.unit = unknownUnit;
    const auto invalidUnit = [](const std::string& unit, const std::string& display) {
        return std::string("Invalid unit '") + unit + "' for " + display;
    };
    const auto unknownScale = factorFor(unknownUnit, unknownDeclaredUnit);
    if (!unknownScale) {
        result.error = invalidUnit(unknownUnit, unknown.display);
        return result;
    }
    const SearchDomain domain = isDegreeUnit(unknownDeclaredUnit) ? SearchDomain::Angle
                                : unknownDeclaredUnit == "rad"   ? SearchDomain::Phase
                                                                  : SearchDomain::General;

    // 3) parse known values in their selected units and convert to SI (angles to radians)
    VariableMap internal = m_constants;           // so equations may also use c, epsilon0 ... directly
    std::map<std::string, std::string> shown;     // SI text used in the "Substitute" step
    std::ostringstream knownText;
    bool usesDegrees = isDegreeUnit(unknownUnit);
    for (const auto& var : formula.variables) {
        if (&var == &unknown) continue;
        const std::string& declaredUnit = declaredUnitOf(var);
        const std::string& unit = unitOf(var);
        const auto scale = factorFor(unit, declaredUnit);
        if (!scale) {
            result.error = invalidUnit(unit, var.display);
            return result;
        }
        double userValue = 0.0;
        try {
            userValue = ExpressionEvaluator::evaluate(prepareInput(inputs.at(var.id), unit), m_constants);
        } catch (const std::exception& e) {
            // " · " keeps the two halves apart: the interface translates each one on its own, so the
            // variable name and whatever the evaluator quotes from the input stay verbatim.
            result.error = std::string("Invalid value for ") + var.display + std::string(" · ") + e.what();
            return result;
        }
        internal[var.id] = userValue * *scale;
        usesDegrees = usesDegrees || isDegreeUnit(unit);

        // Substitution is performed on the internal equation, so a field entered as 550 nm must
        // put 5.5e-7 into that equation rather than 550. Degrees keep their degree sign as the
        // human-readable spelling of the radian conversion used by the check below.
        std::string text = isDegreeUnit(unit) ? formatNumber(userValue) + "°"
                                              : formatNumber(internal[var.id]);
        shown[var.id] = (userValue < 0) ? std::string("(") + text + ")" : text;
        knownText << var.display << " = " << formatNumber(userValue);
        if (isDegreeUnit(unit)) knownText << "°";
        else if (!unit.empty()) knownText << ' ' << unit;
        const std::string internalUnit = internalUnitOf(declaredUnit);
        if (unit != internalUnit) {
            knownText << " = " << formatNumber(internal[var.id]);
            if (!internalUnit.empty()) knownText << ' ' << internalUnit;
        }
        knownText << "\n";
    }

    // 4) direct substitution or numeric solution
    const auto rhsIds = ExpressionEvaluator::identifiers(rhs);
    const auto lhsIds = ExpressionEvaluator::identifiers(lhs);
    double internalValue = 0.0;
    std::vector<double> internalOthers;
    std::string method;

    auto evalSide = [&](const std::string& expr) -> bool {
        try {
            internalValue = ExpressionEvaluator::evaluate(expr, internal);
        } catch (const std::exception& e) {
            // Domain guards (sqrt of a negative, asin/acos outside [-1, 1], log of a
            // non-positive, division by zero) mean the inputs describe something physics
            // forbids; syntax/unknown-name errors are bad input instead.
            const std::string what = e.what();
            const auto mentions = [&what](const char* needle) { return what.find(needle) != std::string::npos; };
            const bool domainError = mentions("requires") || mentions("Division by zero") ||
                                     mentions("undefined (division by zero)");
            if (domainError) {
                result.error = "The result is undefined for these inputs "
                               "(for example sin(angle) > 1 means total internal reflection).";
                result.physical = true;
                result.hint = formula.noSolutionHint;
            } else {
                result.error = std::string("Calculation error · ") + what;
            }
            return false;
        }
        if (!std::isfinite(internalValue)) {
            result.error = "The result is undefined for these inputs "
                           "(for example sin(angle) > 1 means total internal reflection).";
            result.physical = true;
            result.hint = formula.noSolutionHint;
            return false;
        }
        return true;
    };

    if (lhs == unknown.id && !contains(rhsIds, unknown.id)) {
        method = "direct";
        if (!evalSide(rhs)) return result;
    } else if (rhs == unknown.id && !contains(lhsIds, unknown.id)) {
        method = "direct";
        if (!evalSide(lhs)) return result;
    } else {
        method = "numeric";
        const RootResult root = EquationSolver::solve(lhs, rhs, unknown.id, internal, domain);
        if (!root.ok) {
            result.error = root.error;
            result.physical = true;
            result.hint = formula.noSolutionHint;
            return result;
        }
        internalValue = root.value;
        internalOthers = root.others;
    }

    // 5) back to the unit selected for the unknown
    result.value = internalValue / *unknownScale;
    for (double o : internalOthers) result.otherSolutions.push_back(o / *unknownScale);
    if (domain == SearchDomain::Angle) {
        // Keep only physical angles 0..90 (drops the 180° - θ mirror images), whichever angular
        // unit was chosen for display. `degreesPerUnit` is 1 for deg and π/180 for rad.
        const double degreesPerUnit = kDegToRad / *unknownScale;
        result.otherSolutions.erase(
            std::remove_if(result.otherSolutions.begin(), result.otherSolutions.end(),
                           [degreesPerUnit](double v) {
                               return v < -1e-9 * degreesPerUnit || v > (90.0 + 1e-9) * degreesPerUnit;
                           }),
            result.otherSolutions.end());
    }

    // 6) steps
    const std::string unitText = unknownUnit.empty() ? "" : std::string(" ") + unknownUnit;
    result.ok = true;
    result.steps.push_back(std::string("Formula: ") + formula.equation);
    result.steps.push_back(std::string("Known values:\n") + knownText.str() +
                           (usesDegrees ? "(Angles are entered in degrees; the calculation converts them to radians.)" : ""));
    if (method == "direct") {
        const std::string expr = (lhs == unknown.id) ? rhs : lhs;
        result.steps.push_back(std::string("Solve for ") + unknown.display + std::string(": ") + unknown.id + std::string(" = ") + expr);
        result.steps.push_back(std::string("Substitute: ") + unknown.id + std::string(" = ") + substitute(expr, shown));
    } else {
        result.steps.push_back(std::string("Unknown: ") + unknown.display + std::string(" (") + unknown.name + ")");
        result.steps.push_back(std::string("Substitute: ") + substitute(formula.equation, shown));
        result.steps.push_back(std::string("The equation is solved numerically for ") + unknown.id +
                               " (find the value that makes left side = right side).");
    }
    {   // verification, both sides with the solution
        VariableMap check = internal;
        check[unknown.id] = internalValue;
        try {
            const double l = ExpressionEvaluator::evaluate(lhs, check);
            const double r = ExpressionEvaluator::evaluate(rhs, check);
            result.checkSummary = std::string("left side = ") + formatNumber(l) + std::string(", right side = ") + formatNumber(r);
            result.steps.push_back(std::string("Check: ") + result.checkSummary);
        } catch (const std::exception&) {
            // Best-effort verification only: a check line that cannot be computed must not
            // turn an otherwise good solve into an error.
        }
    }
    result.answerLatex = LatexFormatter::answer(unknown.latex.empty() ? unknown.display : unknown.latex,
                                                result.value, unknownUnit);
    result.steps.push_back(std::string("Answer: ") + unknown.display + std::string(" = ") + formatNumber(result.value) + unitText);
    if (!result.otherSolutions.empty()) {
        std::string others;
        for (double o : result.otherSolutions) others += (others.empty() ? "" : ", ") + formatNumber(o);
        result.steps.push_back(std::string("Other mathematical solutions in the search range: ") + others + unitText);
    }
    return result;
}

bool SolverEngine::evaluateSides(const Formula& formula,
                                 const std::map<std::string, std::string>& inputs,
                                 const std::map<std::string, std::string>& selectedUnits,
                                 const std::string& unknownId, double value,
                                 double& lhs, double& rhs) const {
    // The unit helpers mirror solve()'s (declared unit with per-formula override, selected unit
    // from the caller's map, Units::toSI under the same quantity guard, D read as dioptre here).
    auto declaredUnitOf = [&](const Variable& v) -> const std::string& {
        const auto it = formula.unitOverrides.find(v.id);
        return it != formula.unitOverrides.end() ? it->second : v.unit;
    };
    auto unitOf = [&](const Variable& v) -> const std::string& {
        const auto selected = selectedUnits.find(v.id);
        return selected != selectedUnits.end() ? selected->second : declaredUnitOf(v);
    };
    auto factorFor = [](const std::string& unit, const std::string& declared) -> std::optional<double> {
        if (unit != declared) {
            const auto choices = Units::choicesFor(declared);
            if (std::find(choices.begin(), choices.end(), unit) == choices.end()) return std::nullopt;
        }
        if (unit == "D" && declared == "D") return 1.0;
        return Units::toSI(unit);
    };

    const Variable* unknown = formula.findVariable(unknownId);
    if (!unknown || !std::isfinite(value)) return false;
    const auto eq = formula.equation.find('=');
    if (eq == std::string::npos || formula.equation.find('=', eq + 1) != std::string::npos) return false;
    const std::string lhsText = trim(formula.equation.substr(0, eq));
    const std::string rhsText = trim(formula.equation.substr(eq + 1));

    VariableMap internal = m_constants;           // equations may use c, epsilon0 ... directly
    for (const auto& var : formula.variables) {
        if (var.id == unknownId) continue;
        const auto it = inputs.find(var.id);
        if (it == inputs.end() || isBlank(it->second)) return false;
        const std::string& declaredUnit = declaredUnitOf(var);
        const std::string& unit = unitOf(var);
        const auto scale = factorFor(unit, declaredUnit);
        if (!scale) return false;
        double userValue = 0.0;
        try {
            userValue = ExpressionEvaluator::evaluate(prepareInput(it->second, unit), m_constants);
        } catch (const std::exception&) {
            return false;
        }
        internal[var.id] = userValue * *scale;
    }
    const auto unknownScale = factorFor(unitOf(*unknown), declaredUnitOf(*unknown));
    if (!unknownScale) return false;
    internal[unknownId] = value * *unknownScale;
    try {
        lhs = ExpressionEvaluator::evaluate(lhsText, internal);
        rhs = ExpressionEvaluator::evaluate(rhsText, internal);
    } catch (const std::exception&) {
        return false;
    }
    return std::isfinite(lhs) && std::isfinite(rhs);
}

EquationPlotData SolverEngine::sampleEquation(const Formula& formula,
                                               const std::map<std::string, std::string>& inputs,
                                               const std::map<std::string, std::string>& selectedUnits,
                                               const std::vector<double>& xValues) const {
    EquationPlotData result;
    if (xValues.empty()) {
        result.error = "The equation graph needs at least one sample.";
        return result;
    }
    for (double x : xValues) {
        if (!std::isfinite(x)) {
            result.error = "The equation graph needs finite x values.";
            return result;
        }
    }

    const auto eq = formula.equation.find('=');
    if (eq == std::string::npos || formula.equation.find('=', eq + 1) != std::string::npos) {
        result.error = std::string("Formula '") + formula.id + "' must contain exactly one '='.";
        return result;
    }
    const std::string lhs = trim(formula.equation.substr(0, eq));
    const std::string rhs = trim(formula.equation.substr(eq + 1));

    std::vector<const Variable*> unknowns;
    for (const Variable& variable : formula.variables) {
        const auto input = inputs.find(variable.id);
        if (input == inputs.end() || isBlank(input->second)) unknowns.push_back(&variable);
    }
    if (unknowns.size() != 1) {
        result.error = unknowns.empty()
            ? "Leave exactly one field empty - that is the variable to calculate."
            : "Too many empty fields. Fill all variables except the one you want to find.";
        return result;
    }
    const Variable& unknown = *unknowns.front();
    const std::string& unknownDeclaredUnit = declaredUnitOf(formula, unknown);
    const std::string& unknownUnit = unitOf(formula, unknown, selectedUnits);
    result.unknownId = unknown.id;
    result.unit = unknownUnit;
    const auto unknownScale = factorForUnit(unknownUnit, unknownDeclaredUnit);
    if (!unknownScale) {
        result.error = std::string("Invalid unit '") + unknownUnit + "' for " + unknown.display;
        return result;
    }

    VariableMap internal = m_constants;
    for (const Variable& variable : formula.variables) {
        if (&variable == &unknown) continue;
        const std::string& declaredUnit = declaredUnitOf(formula, variable);
        const std::string& unit = unitOf(formula, variable, selectedUnits);
        const auto scale = factorForUnit(unit, declaredUnit);
        if (!scale) {
            result.error = std::string("Invalid unit '") + unit + "' for " + variable.display;
            return result;
        }
        const auto input = inputs.find(variable.id);
        if (input == inputs.end() || isBlank(input->second)) {
            result.error = std::string("Missing value for ") + variable.display;
            return result;
        }
        try {
            const double value = ExpressionEvaluator::evaluate(prepareInput(input->second, unit), m_constants);
            if (!std::isfinite(value)) {
                result.error = std::string("Invalid value for ") + variable.display;
                return result;
            }
            internal[variable.id] = value * *scale;
        } catch (const std::exception& e) {
            result.error = std::string("Invalid value for ") + variable.display + std::string(" · ") + e.what();
            return result;
        }
    }

    const double undefined = std::numeric_limits<double>::quiet_NaN();
    result.samples.reserve(xValues.size());
    for (double x : xValues) {
        internal[unknown.id] = x * *unknownScale;
        EquationPlotSample sample;
        sample.x = x;
        sample.left = undefined;
        sample.right = undefined;
        try {
            const double value = ExpressionEvaluator::evaluate(lhs, internal);
            if (std::isfinite(value)) sample.left = value;
        } catch (const std::exception&) {
            // An undefined point is a gap in the plotted curve, not a failure of the whole graph.
        }
        try {
            const double value = ExpressionEvaluator::evaluate(rhs, internal);
            if (std::isfinite(value)) sample.right = value;
        } catch (const std::exception&) {
            // The other side may still be defined and useful to plot.
        }
        result.samples.push_back(sample);
    }
    result.ok = true;
    return result;
}

} // namespace phy104
