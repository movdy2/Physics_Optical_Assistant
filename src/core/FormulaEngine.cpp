#include "FormulaEngine.h"

#include "NumberFormat.h"
#include "ExpressionEvaluator.h"

#include <algorithm>

namespace phy104 {

FormulaEngine::FormulaEngine(std::unique_ptr<IFormulaRepository> formulaRepo,
                             const IVariableRepository& variableRepo,
                             const IConstantsRepository& constantsRepo)
    : m_formulas(formulaRepo->loadAll()) {

    std::map<std::string, Variable> dictionary;
    for (auto& v : variableRepo.loadAll()) dictionary[v.id] = v;
    std::map<std::string, PhysicsConstant> constants;
    for (auto& c : constantsRepo.loadAll()) constants[c.id] = c;

    for (auto& formula : m_formulas) {
        if (auto problem = validate(formula)) m_warnings.push_back(*problem);

        for (const auto& id : ExpressionEvaluator::identifiers(formula.equation)) {
            Variable var;
            const auto d = dictionary.find(id);
            if (d != dictionary.end()) {
                var = d->second;
            } else {
                var.id = var.display = var.name = id;
                m_warnings.push_back(std::string("Variable '") + id + std::string("' (formula ") + formula.id +
                                     ") is missing from the content database");
            }
            const auto c = constants.find(id);                 // c, epsilon0, mu0 -> pre-filled
            if (c != constants.end()) {
                // Twelve significant digits. This text pre-fills a field that is parsed back as an
                // expression (SolverPage), so it must not pick up a comma decimal point.
                var.defaultValue = NumberFormat::general(c->second.value, 12);
            }
            formula.variables.push_back(std::move(var));
        }
    }
}

const Formula* FormulaEngine::findById(const std::string& id) const {
    for (const auto& f : m_formulas)
        if (f.id == id) return &f;
    return nullptr;
}

std::vector<std::string> FormulaEngine::chapters() const {
    std::vector<std::string> result;
    for (const auto& f : m_formulas)
        if (std::find(result.begin(), result.end(), f.chapter) == result.end())
            result.push_back(f.chapter);
    return result;
}

std::vector<const Formula*> FormulaEngine::byChapter(const std::string& chapter) const {
    std::vector<const Formula*> result;
    for (const auto& f : m_formulas)
        if (f.chapter == chapter) result.push_back(&f);
    return result;
}

std::optional<std::string> FormulaEngine::validate(const Formula& formula) {
    const auto eq = formula.equation.find('=');
    if (eq == std::string::npos || formula.equation.find('=', eq + 1) != std::string::npos)
        return std::string("Formula '") + formula.id + "': equation must contain exactly one '='";

    // Evaluate both sides with every variable = 0.7: catches syntax errors and unknown functions.
    VariableMap vars;
    for (const auto& id : ExpressionEvaluator::identifiers(formula.equation)) vars[id] = 0.7;
    try {
        ExpressionEvaluator::evaluate(formula.equation.substr(0, eq), vars);
        ExpressionEvaluator::evaluate(formula.equation.substr(eq + 1), vars);
    } catch (const std::exception& e) {
        return std::string("Formula '") + formula.id + std::string("': ") + e.what();
    }
    return std::nullopt;
}

} // namespace phy104
