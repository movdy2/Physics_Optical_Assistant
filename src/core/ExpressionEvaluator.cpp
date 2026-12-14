#include "ExpressionEvaluator.h"

#include "ParseDepth.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

namespace phy104 {
namespace {

const char* const kFunctions[] = {"sin", "cos", "tan", "sec", "csc", "cot", "asin", "acos", "atan", "sqrt", "abs", "ln", "log",
                                  "sinh", "cosh", "tanh", "exp", "floor", "ceil", "round", "sgn"};

// The names the evaluator resolves without a variable. One table for both Parser::lookup() and
// isBuiltInName(), so the identifier scan cannot drift from what evaluate() accepts.
struct BuiltIn {
    const char* name;
    double value;
};
constexpr BuiltIn kBuiltIns[] = {{"pi", std::numbers::pi}, {"e", std::numbers::e},  {"nm", 1e-9}, {"um", 1e-6},
                                 {"mm", 1e-3},             {"cm", 1e-2},             {"km", 1e3}};

const BuiltIn* findBuiltIn(const std::string& name) {
    for (const BuiltIn& b : kBuiltIns)
        if (name == b.name) return &b;
    return nullptr;
}

// Grammar:
//   expr    = term   { ('+'|'-') term }
//   term    = unary  { ('*'|'/') unary }
//   unary   = '-' unary | power
//   power   = primary [ '^' unary ]
//   primary = number | name | name '(' expr ')' | '(' expr ')'
class Parser {
public:
    Parser(const std::string& text, const VariableMap& vars, AngleUnit unit)
        : m_text(text), m_vars(vars), m_unit(unit) {}

    double parse() {
        const double value = parseExpression();
        skipSpaces();
        if (m_pos != m_text.size())
            throw std::runtime_error(std::string("Unexpected character '") + m_text[m_pos] + "'");
        return value;
    }

private:
    const std::string& m_text;
    const VariableMap& m_vars;
    AngleUnit m_unit;
    std::size_t m_pos = 0;
    int m_depth = 0;
    std::string m_name;                          // scratch for the name just read, reused per call

    void skipSpaces() {
        while (m_pos < m_text.size() && std::isspace(static_cast<unsigned char>(m_text[m_pos]))) ++m_pos;
    }
    bool accept(char c) {
        skipSpaces();
        if (m_pos < m_text.size() && m_text[m_pos] == c) { ++m_pos; return true; }
        return false;
    }

    double parseExpression() {
        double value = parseTerm();
        for (;;) {
            if (accept('+')) value += parseTerm();
            else if (accept('-')) value -= parseTerm();
            else return value;
        }
    }
    double parseTerm() {
        double value = parseUnary();
        for (;;) {
            if (accept('*')) value *= parseUnary();
            else if (accept('/')) {
                const double d = parseUnary();
                if (d == 0.0) throw std::runtime_error("Division by zero");
                value /= d;
            } else return value;
        }
    }
    double parseUnary() {
        // Every recursive cycle of the grammar (parentheses, function arguments, sign chains and
        // a^b^c) passes through here, so one counter bounds the whole recursion.
        const ParseDepthGuard guard(m_depth, "Expression");
        if (accept('-')) return -parseUnary();
        if (accept('+')) return parseUnary();
        return parsePower();
    }
    double parsePower() {
        const double base = parsePrimary();
        if (accept('^')) return std::pow(base, parseUnary());
        return base;
    }
    double parsePrimary() {
        skipSpaces();
        if (m_pos >= m_text.size()) throw std::runtime_error("Unexpected end of expression");
        const char c = m_text[m_pos];

        if (c == '(') {
            ++m_pos;
            const double v = parseExpression();
            if (!accept(')')) throw std::runtime_error("Missing ')'");
            return v;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            char* end = nullptr;
            const double v = std::strtod(m_text.c_str() + m_pos, &end);
            m_pos = static_cast<std::size_t>(end - m_text.c_str());
            return v;
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            const std::size_t start = m_pos;
            while (m_pos < m_text.size() &&
                   (std::isalnum(static_cast<unsigned char>(m_text[m_pos])) || m_text[m_pos] == '_'))
                ++m_pos;
            // `name` reuses one buffer: assigning into it copies the same characters substr() would
            // have allocated, without the allocation, and the string keeps its capacity for the next
            // name. Each evaluation reads a handful of names, so this is the parser's hot path.
            const std::string_view nameText(m_text.data() + start, m_pos - start);
            m_name.assign(nameText);

            if (accept('(')) {                     // function call
                // The name is copied out before the argument is parsed: parsing it runs this same
                // code for any names inside the argument, which would overwrite the scratch buffer
                // and leave callFunction() looking at the innermost name in the expression instead.
                const std::string function(m_name);
                const double arg = parseExpression();
                if (!accept(')')) throw std::runtime_error(std::string("Missing ')' after ") + function);
                return callFunction(function, arg);
            }
            return lookup(m_name);
        }
        throw std::runtime_error(std::string("Unexpected character '") + c + "'");
    }

    double lookup(const std::string& name) const {
        const auto it = m_vars.find(name);                 // user variables win
        if (it != m_vars.end()) return it->second;
        if (const BuiltIn* b = findBuiltIn(name)) return b->value;
        throw std::runtime_error(std::string("Unknown variable '") + name + "'");
    }

    // ---- trigonometry in degrees: exact for multiples of 90 (sin(180) = 0, not 1.2e-16) ----
    static double sinDeg(double d) {
        double r = std::fmod(d, 360.0);
        if (r < 0) r += 360.0;
        if (r == 0.0 || r == 180.0) return 0.0;
        if (r == 90.0)  return 1.0;
        if (r == 270.0) return -1.0;
        return std::sin(r * std::numbers::pi / 180.0);
    }
    static double cosDeg(double d) { return sinDeg(d + 90.0); }
    static double tanDeg(double d) {
        double r = std::fmod(d, 180.0);
        if (r < 0) r += 180.0;
        if (r == 0.0) return 0.0;
        if (r == 90.0) throw std::runtime_error("tan is undefined (division by zero)");   // 90° + k·180°
        return std::tan(r * std::numbers::pi / 180.0);
    }
    static double toDeg(double rad) { return rad * 180.0 / std::numbers::pi; }

    // ---- math domain guards: throw on NaN/div-by-zero instead of silently returning NaN ----
    static double guardSecCsc(double denom, const char* fn) {
        if (std::fabs(denom) < 1e-15) throw std::runtime_error(std::string(fn) + " is undefined (division by zero)");
        return 1.0 / denom;
    }
    static double guardAsinAcos(double x, const char* fn) {
        if (x < -1.0 || x > 1.0) throw std::runtime_error(std::string(fn) + " requires argument in [-1, 1], got " + std::to_string(x));
        return x;
    }
    static double guardSqrt(double x) {
        if (x < 0.0) throw std::runtime_error("sqrt requires a non-negative argument, got " + std::to_string(x));
        return x;
    }
    static double guardLog(double x, const char* fn) {
        if (x <= 0.0) throw std::runtime_error(std::string(fn) + " requires a positive argument, got " + std::to_string(x));
        return x;
    }

    double applyFunction(const std::string& f, double x) const {
        const bool deg = m_unit == AngleUnit::Degrees;
        if (f == "sin")  return deg ? sinDeg(x) : std::sin(x);
        if (f == "cos")  return deg ? cosDeg(x) : std::cos(x);
        if (f == "tan")  return deg ? tanDeg(x) : std::tan(x);
        if (f == "sec")  return guardSecCsc((deg ? cosDeg(x) : std::cos(x)), "sec");
        if (f == "csc")  return guardSecCsc((deg ? sinDeg(x) : std::sin(x)), "csc");
        if (f == "cot") {
            if (deg) {                                  // cos/sin keeps the exact values at multiples of 90°
                const double s = sinDeg(x);
                if (std::fabs(s) < 1e-15) throw std::runtime_error("cot is undefined (division by zero)");
                return cosDeg(x) / s;
            }
            const double t = std::tan(x);
            if (std::fabs(t) < 1e-15) throw std::runtime_error("cot is undefined (division by zero)");
            return 1.0 / t;
        }
        if (f == "asin") return deg ? toDeg(std::asin(guardAsinAcos(x, "asin"))) : std::asin(guardAsinAcos(x, "asin"));
        if (f == "acos") return deg ? toDeg(std::acos(guardAsinAcos(x, "acos"))) : std::acos(guardAsinAcos(x, "acos"));
        if (f == "atan") return deg ? toDeg(std::atan(x)) : std::atan(x);
        if (f == "sqrt") return std::sqrt(guardSqrt(x));
        if (f == "abs")  return std::fabs(x);
        if (f == "ln")   return std::log(guardLog(x, "ln"));
        if (f == "log")  return std::log10(guardLog(x, "log"));
        if (f == "sinh") return std::sinh(x);
        if (f == "cosh") return std::cosh(x);
        if (f == "tanh") return std::tanh(x);
        if (f == "exp")  return std::exp(x);
        if (f == "floor") return std::floor(x);
        if (f == "ceil") return std::ceil(x);
        if (f == "round") return std::round(x);
        if (f == "sgn")  return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0);
        throw std::runtime_error(std::string("Unknown function '") + f + "'");
    }

    /// No function hands back a NaN or an infinity: a pole (tan 90°), an argument outside the
    /// domain (sin of infinity) and an overflow (exp 1000) all raise a readable error instead.
    double callFunction(const std::string& f, double x) const {
        const double result = applyFunction(f, x);
        if (!std::isfinite(result)) throw std::runtime_error(f + " is not finite for this argument");
        return result;
    }
};

} // namespace

double ExpressionEvaluator::evaluate(const std::string& expression, const VariableMap& variables,
                                     AngleUnit angleUnit) {
    const std::string clean = normalize(expression);
    if (clean.find_first_not_of(" \t") == std::string::npos)
        throw std::runtime_error("Empty expression");
    Parser parser(clean, variables, angleUnit);
    return parser.parse();
}

bool ExpressionEvaluator::isFunctionName(const std::string& name) {
    return std::any_of(std::begin(kFunctions), std::end(kFunctions),
                       [&](const char* f) { return name == f; });
}

bool ExpressionEvaluator::isBuiltInName(const std::string& name) {
    return findBuiltIn(name) != nullptr;
}

std::vector<ExpressionEvaluator::Token> ExpressionEvaluator::tokenize(const std::string& expression) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    while (i < expression.size()) {
        const unsigned char c = static_cast<unsigned char>(expression[i]);
        if (std::isdigit(c) || c == '.') {                // the same strtod call Parser::parsePrimary makes
            char* end = nullptr;
            std::strtod(expression.c_str() + i, &end);
            std::size_t j = static_cast<std::size_t>(end - expression.c_str());
            if (j <= i) j = i + 1;                         // a lone "." converts nothing
            tokens.push_back({TokenKind::Number, expression.substr(i, j - i)});
            i = j;
        } else if (std::isalpha(c) || c == '_') {
            std::size_t j = i;
            while (j < expression.size() &&
                   (std::isalnum(static_cast<unsigned char>(expression[j])) || expression[j] == '_'))
                ++j;
            const std::string name = expression.substr(i, j - i);
            std::size_t k = j;
            while (k < expression.size() && std::isspace(static_cast<unsigned char>(expression[k]))) ++k;
            const bool call = k < expression.size() && expression[k] == '(';   // Parser::accept skips spaces too
            tokens.push_back({call ? TokenKind::Function : TokenKind::Name, name});
            i = j;
        } else {
            tokens.push_back({TokenKind::Other, expression.substr(i, 1)});
            ++i;
        }
    }
    return tokens;
}

std::vector<std::string> ExpressionEvaluator::identifiers(const std::string& expression) {
    std::vector<std::string> result;
    // evaluate() normalizes first (π -> pi, √x -> sqrt(x), …), so the scan does the same.
    for (const Token& token : tokenize(normalize(expression))) {
        if (token.kind != TokenKind::Name || isBuiltInName(token.text)) continue;
        if (std::find(result.begin(), result.end(), token.text) == result.end())
            result.push_back(token.text);
    }
    return result;
}

std::string ExpressionEvaluator::normalize(std::string text) {
    // A fast path for the common case: plain ASCII arithmetic, with none of the symbols below in it.
    // Every call used to run nine substring searches over the whole expression even when there was
    // nothing to replace, and the solver calls evaluate() tens of thousands of times per solve.
    // The test is a byte scan rather than find_first_of: these are UTF-8 sequences, and
    // find_first_of compares single bytes, so the lead bytes (0xC3, 0xE2, 0xCF) would match inside
    // ordinary text - 0xE2 turning up in "cos" is enough to send a plain expression down the slow path.
    bool needsRewrite = text.find_first_of("[]{}") != std::string::npos;
    for (const char* seq : {"×", "÷", "−", "π", "√"}) {
        if (text.find(seq) != std::string::npos) { needsRewrite = true; break; }
    }
    if (!needsRewrite) return text;
    const std::pair<const char*, const char*> table[] = {
        {"×", "*"}, {"÷", "/"}, {"−", "-"}, {"π", "pi"}, {"[", "("}, {"]", ")"}, {"{", "("}, {"}", ")"}};
    for (const auto& [from, to] : table) {
        const std::string f = from;
        std::size_t pos = 0;
        while ((pos = text.find(f, pos)) != std::string::npos) {
            text.replace(pos, f.size(), to);
            pos += std::strlen(to);
        }
    }
    // "√(16)" -> "sqrt(16)"   and   "√16" -> "sqrt(16)"
    const std::string root = "√";
    std::size_t pos = 0;
    while ((pos = text.find(root, pos)) != std::string::npos) {
        std::size_t after = pos + root.size();
        if (after < text.size() && text[after] == '(') {
            text.replace(pos, root.size(), "sqrt");
        } else {
            std::size_t end = after;
            while (end < text.size() &&
                   (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '.' || text[end] == '_'))
                ++end;
            text.replace(pos, end - pos, std::string("sqrt(") + text.substr(after, end - after) + ")");
        }
        pos += 4;
    }
    return text;
}

} // namespace phy104
