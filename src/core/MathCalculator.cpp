#include "MathCalculator.h"

#include "NumberFormat.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace phy104 {

std::string MathCalculator::formatResult(double value) {
    if (value == 0.0) return "0";                      // also removes "-0"
    // Ten significant digits, without printf's LC_NUMERIC: the calculator's own answer is parsed
    // again by the "use this result" path, so a comma-decimal locale would feed it "1,5".
    return NumberFormat::general(value, 10);
}

CalcEntry MathCalculator::evaluate(const std::string& expression) {
    CalcEntry entry;
    entry.expression = expression;
    try {
        const double value = ExpressionEvaluator::evaluate(expression, {{"Ans", m_ans}}, m_unit);
        if (!std::isfinite(value)) throw std::runtime_error("Math error (result is not a real number)");
        entry.result = formatResult(value);
        entry.ok = true;
        m_ans = value;
    } catch (const std::exception& e) {
        const std::string message = e.what();
        // " · " keeps the two halves apart: the interface translates each one on its own, so
        // whatever the evaluator quotes from the typed expression stays verbatim.
        entry.error = message.rfind("Math error", 0) == 0 ? message : "Math error · " + message;
    }
    m_history.push_back(entry);
    trim();
    return entry;
}

void MathCalculator::setHistoryLimit(std::size_t limit) {
    m_limit = std::max<std::size_t>(1, limit);
    trim();
}

void MathCalculator::clearHistory() {
    clearHistoryEntries();
    m_ans = 0.0;
}

void MathCalculator::clearHistoryEntries() {
    m_history.clear();
}

void MathCalculator::trim() {
    while (m_history.size() > m_limit) m_history.pop_front();
}

} // namespace phy104
