#include "ExpressionEvaluator.h"

#include "ParseDepth.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>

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

constexpr double kInf = std::numeric_limits<double>::infinity();

// Half an ulp for a correctly rounded binary operation, including the subnormal floor.
double roundingError(double value) {
    if (!std::isfinite(value)) return kInf;
    return 0.5 * (std::numeric_limits<double>::epsilon() * std::fabs(value) +
                  std::numeric_limits<double>::denorm_min());
}

// libm does not promise correctly rounded transcendentals. Allow eight ulps, in addition to the
// uncertainty propagated from the argument. This is an error estimate, not directed-rounding proof.
double functionError(double value) {
    return 8.0 * roundingError(value);
}

/// A value, its first two derivatives, and an absolute error estimate for the value.
struct Taylor {
    double value = 0.0;
    double first = 0.0;
    double second = 0.0;
    double roundoff = 0.0;

    Taylor() = default;
    Taylor(double v) : value(v) {}
    Taylor(double v, double d1, double d2, double error)
        : value(v), first(d1), second(d2), roundoff(error) {}
};

Taylor operator+(const Taylor& a, const Taylor& b) {
    const double v = a.value + b.value;
    return {v, a.first + b.first, a.second + b.second,
            a.roundoff + b.roundoff + roundingError(v)};
}
Taylor operator-(const Taylor& a) {
    return {-a.value, -a.first, -a.second, a.roundoff};
}
Taylor operator-(const Taylor& a, const Taylor& b) { return a + (-b); }
Taylor operator*(const Taylor& a, const Taylor& b) {
    const double v = a.value * b.value;
    return {v,
            a.first * b.value + a.value * b.first,
            a.second * b.value + 2.0 * a.first * b.first + a.value * b.second,
            std::fabs(b.value) * a.roundoff + std::fabs(a.value) * b.roundoff +
                a.roundoff * b.roundoff + roundingError(v)};
}
Taylor operator/(const Taylor& a, const Taylor& b) {
    const double v = a.value / b.value;
    const double denominator = std::fabs(b.value) - b.roundoff;
    const double error = denominator > 0.0
                             ? (a.roundoff + std::fabs(v) * b.roundoff) / denominator + roundingError(v)
                             : kInf;
    const double first = (a.first - v * b.first) / b.value;
    const double second = (a.second - 2.0 * first * b.first - v * b.second) / b.value;
    return {v, first, second, error};
}
Taylor& operator+=(Taylor& a, const Taylor& b) { return a = a + b; }
Taylor& operator-=(Taylor& a, const Taylor& b) { return a = a - b; }
Taylor& operator*=(Taylor& a, const Taylor& b) { return a = a * b; }
Taylor& operator/=(Taylor& a, const Taylor& b) { return a = a / b; }

Taylor chain(const Taylor& x, double value, double d1, double d2) {
    const double error = std::fabs(d1) * x.roundoff + std::fabs(d2) * x.roundoff * x.roundoff +
                         functionError(value);
    return {value, d1 * x.first, d1 * x.second + d2 * x.first * x.first, error};
}

template<typename T> struct Scalar;

template<> struct Scalar<double> {
    static double value(double x) { return x; }
    static double constant(double x) { return x; }
    static double pow(double a, double b) { return std::pow(a, b); }
    static double sin(double x) { return std::sin(x); }
    static double cos(double x) { return std::cos(x); }
    static double tan(double x) { return std::tan(x); }
    static double asin(double x) { return std::asin(x); }
    static double acos(double x) { return std::acos(x); }
    static double atan(double x) { return std::atan(x); }
    static double sqrt(double x) { return std::sqrt(x); }
    static double abs(double x) { return std::fabs(x); }
    static double ln(double x) { return std::log(x); }
    static double log10(double x) { return std::log10(x); }
    static double sinh(double x) { return std::sinh(x); }
    static double cosh(double x) { return std::cosh(x); }
    static double tanh(double x) { return std::tanh(x); }
    static double exp(double x) { return std::exp(x); }
    static double floor(double x) { return std::floor(x); }
    static double ceil(double x) { return std::ceil(x); }
    static double round(double x) { return std::round(x); }
};

template<> struct Scalar<Taylor> {
    static double value(const Taylor& x) { return x.value; }
    static Taylor constant(double x) { return Taylor(x); }
    static Taylor variable(double x, bool differentiated) {
        return differentiated ? Taylor(x, 1.0, 0.0, 0.0) : Taylor(x);
    }
    static Taylor pow(const Taylor& a, const Taylor& b) {
        const double v = std::pow(a.value, b.value);
        const bool constantExponent = b.first == 0.0 && b.second == 0.0 && b.roundoff == 0.0;
        if (a.value <= 0.0 && !constantExponent)
            return {v, std::numeric_limits<double>::quiet_NaN(),
                    std::numeric_limits<double>::quiet_NaN(), kInf};

        double da = 0.0, daa = 0.0;
        if (b.value == 1.0) {
            da = 1.0;
        } else if (b.value != 0.0) {
            da = a.value == 0.0 ? (b.value > 1.0 ? 0.0 : kInf)
                                : b.value * std::pow(a.value, b.value - 1.0);
        }
        if (b.value == 2.0) {
            daa = 2.0;
        } else if (b.value != 0.0 && b.value != 1.0) {
            daa = a.value == 0.0 ? (b.value > 2.0 ? 0.0 : kInf)
                                 : b.value * (b.value - 1.0) * std::pow(a.value, b.value - 2.0);
        }
        double db = 0.0, dab = 0.0, dbb = 0.0;
        if (!constantExponent && a.value > 0.0) {
            const double logA = std::log(a.value);
            db = v * logA;
            dbb = db * logA;
            dab = std::pow(a.value, b.value - 1.0) * (1.0 + b.value * logA);
        }
        const double error = std::fabs(da) * a.roundoff + std::fabs(db) * b.roundoff +
                             std::fabs(daa) * a.roundoff * a.roundoff +
                             2.0 * std::fabs(dab) * a.roundoff * b.roundoff +
                             std::fabs(dbb) * b.roundoff * b.roundoff + functionError(v);
        return {v,
                da * a.first + db * b.first,
                da * a.second + db * b.second + daa * a.first * a.first +
                    2.0 * dab * a.first * b.first + dbb * b.first * b.first,
                error};
    }
    static Taylor sin(const Taylor& x) {
        return chain(x, std::sin(x.value), std::cos(x.value), -std::sin(x.value));
    }
    static Taylor cos(const Taylor& x) {
        return chain(x, std::cos(x.value), -std::sin(x.value), -std::cos(x.value));
    }
    static Taylor tan(const Taylor& x) {
        const double v = std::tan(x.value);
        const double slope = 1.0 + v * v;
        return chain(x, v, slope, 2.0 * v * slope);
    }
    static Taylor asin(const Taylor& x) {
        const double v = std::asin(x.value);
        const double rest = 1.0 - x.value * x.value;
        const double d1 = 1.0 / std::sqrt(rest);
        const double d2 = x.value / (rest * std::sqrt(rest));
        return std::fabs(x.value) + x.roundoff >= 1.0
                   ? Taylor(v, d1 * x.first, d1 * x.second + d2 * x.first * x.first, kInf)
                   : chain(x, v, d1, d2);
    }
    static Taylor acos(const Taylor& x) {
        const double v = std::acos(x.value);
        const double rest = 1.0 - x.value * x.value;
        const double d1 = -1.0 / std::sqrt(rest);
        const double d2 = -x.value / (rest * std::sqrt(rest));
        return std::fabs(x.value) + x.roundoff >= 1.0
                   ? Taylor(v, d1 * x.first, d1 * x.second + d2 * x.first * x.first, kInf)
                   : chain(x, v, d1, d2);
    }
    static Taylor atan(const Taylor& x) {
        const double rest = 1.0 + x.value * x.value;
        return chain(x, std::atan(x.value), 1.0 / rest, -2.0 * x.value / (rest * rest));
    }
    static Taylor sqrt(const Taylor& x) {
        const double v = std::sqrt(x.value);
        const double d1 = 0.5 / v;
        const double d2 = -0.25 / (v * x.value);
        return x.value - x.roundoff <= 0.0
                   ? Taylor(v, d1 * x.first, d1 * x.second + d2 * x.first * x.first, kInf)
                   : chain(x, v, d1, d2);
    }
    static Taylor abs(const Taylor& x) {
        if (x.value > 0.0) return {x.value, x.first, x.second, x.roundoff};
        if (x.value < 0.0) return {-x.value, -x.first, -x.second, x.roundoff};
        return {0.0, 0.0, 0.0, x.roundoff};
    }
    static Taylor ln(const Taylor& x) {
        const double v = std::log(x.value);
        const double d1 = 1.0 / x.value;
        const double d2 = -d1 * d1;
        return x.value - x.roundoff <= 0.0
                   ? Taylor(v, d1 * x.first, d1 * x.second + d2 * x.first * x.first, kInf)
                   : chain(x, v, d1, d2);
    }
    static Taylor log10(const Taylor& x) {
        const double d1 = 1.0 / (x.value * std::numbers::ln10);
        const double d2 = -1.0 / (x.value * x.value * std::numbers::ln10);
        return x.value - x.roundoff <= 0.0
                   ? Taylor(std::log10(x.value), d1 * x.first, d1 * x.second + d2 * x.first * x.first, kInf)
                   : chain(x, std::log10(x.value), d1, d2);
    }
    static Taylor sinh(const Taylor& x) {
        return chain(x, std::sinh(x.value), std::cosh(x.value), std::sinh(x.value));
    }
    static Taylor cosh(const Taylor& x) {
        return chain(x, std::cosh(x.value), std::sinh(x.value), std::cosh(x.value));
    }
    static Taylor tanh(const Taylor& x) {
        const double v = std::tanh(x.value);
        const double d1 = 1.0 - v * v;
        return chain(x, v, d1, -2.0 * v * d1);
    }
    static Taylor exp(const Taylor& x) {
        const double v = std::exp(x.value);
        return chain(x, v, v, v);
    }
    static Taylor stepped(const Taylor& x, double v, double boundaryDistance) {
        const bool crossesJump = x.roundoff > 0.0 && x.roundoff >= boundaryDistance;
        return {v, 0.0, 0.0, x.roundoff + (crossesJump ? 1.0 : 0.0)};
    }
    static Taylor floor(const Taylor& x) {
        const double v = std::floor(x.value);
        return stepped(x, v, std::fabs(x.value - std::round(x.value)));
    }
    static Taylor ceil(const Taylor& x) {
        const double v = std::ceil(x.value);
        return stepped(x, v, std::fabs(x.value - std::round(x.value)));
    }
    static Taylor round(const Taylor& x) {
        const double v = std::round(x.value);
        const double fraction = x.value - std::floor(x.value);
        return stepped(x, v, std::fabs(fraction - 0.5));
    }
};

// Grammar:
//   expr    = term    { ('+'|'-') term }
//   term    = unary   { ('*'|'/') unary }
//   unary   = '-' unary | power
//   power   = primary [ '^' unary ]
//   primary = number | name | name '(' expr ')' | '(' expr ')'
// T is double for ordinary evaluation and Taylor for opt-in root polishing; both share the grammar.
template<typename T>
class Parser {
public:
    Parser(const std::string& text, const VariableMap& vars, AngleUnit unit,
           const std::string* unknown = nullptr)
        : m_text(text), m_vars(vars), m_unit(unit), m_unknown(unknown) {}

    T parse() {
        const T value = parseExpression();
        skipSpaces();
        if (m_pos != m_text.size())
            throw std::runtime_error(std::string("Unexpected character '") + m_text[m_pos] + "'");
        return value;
    }

private:
    const std::string& m_text;
    const VariableMap& m_vars;
    AngleUnit m_unit;
    const std::string* m_unknown;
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

    T parseExpression() {
        T value = parseTerm();
        for (;;) {
            if (accept('+')) value += parseTerm();
            else if (accept('-')) value -= parseTerm();
            else return value;
        }
    }
    T parseTerm() {
        T value = parseUnary();
        for (;;) {
            if (accept('*')) value *= parseUnary();
            else if (accept('/')) {
                const T d = parseUnary();
                if (Scalar<T>::value(d) == 0.0) throw std::runtime_error("Division by zero");
                value /= d;
            } else return value;
        }
    }
    T parseUnary() {
        // Every recursive cycle of the grammar (parentheses, function arguments, sign chains and
        // a^b^c) passes through here, so one counter bounds the whole recursion.
        const ParseDepthGuard guard(m_depth, "Expression");
        if (accept('-')) return -parseUnary();
        if (accept('+')) return parseUnary();
        return parsePower();
    }
    T parsePower() {
        const T base = parsePrimary();
        if (accept('^')) return Scalar<T>::pow(base, parseUnary());
        return base;
    }
    T parsePrimary() {
        skipSpaces();
        if (m_pos >= m_text.size()) throw std::runtime_error("Unexpected end of expression");
        const char c = m_text[m_pos];
        if (c == '(') {
            ++m_pos;
            const T v = parseExpression();
            if (!accept(')')) throw std::runtime_error("Missing ')'");
            return v;
        }
        if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
            char* end = nullptr;
            const double v = std::strtod(m_text.c_str() + m_pos, &end);
            m_pos = static_cast<std::size_t>(end - m_text.c_str());
            return Scalar<T>::constant(v);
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
                const T arg = parseExpression();
                if (!accept(')')) throw std::runtime_error(std::string("Missing ')' after ") + function);
                return callFunction(function, arg);
            }
            return lookup(m_name);
        }
        throw std::runtime_error(std::string("Unexpected character '") + c + "'");
    }

    T lookup(const std::string& name) const {
        const auto it = m_vars.find(name);                 // user variables win
        if (it != m_vars.end()) {
            if constexpr (std::is_same_v<T, double>) {
                return it->second;                        // no derivative bookkeeping on the hot path
            } else {
                return Scalar<T>::variable(it->second, m_unknown && name == *m_unknown);
            }
        }
        if (const BuiltIn* b = findBuiltIn(name)) return Scalar<T>::constant(b->value);
        throw std::runtime_error("Unknown variable '" + name + "'");
    }

    // ---- trigonometry in degrees: exact for multiples of 90 (sin(180) = 0, not 1.2e-16) ----
    static T sinDeg(const T& x) {
        const double input = Scalar<T>::value(x);
        double r = std::fmod(input, 360.0);
        if (r < 0) r += 360.0;
        if constexpr (std::is_same_v<T, double>) {
            if (r == 0.0 || r == 180.0) return 0.0;
            if (r == 90.0)  return 1.0;
            if (r == 270.0) return -1.0;
            return std::sin(r * std::numbers::pi / 180.0);
        } else {
            const double c = std::numbers::pi / 180.0;
            double exact = 0.0, cosine = 0.0;
            bool multiple = true;
            if (r == 0.0)       { exact = 0.0;  cosine = 1.0; }
            else if (r == 90.0)  { exact = 1.0;  cosine = 0.0; }
            else if (r == 180.0) { exact = 0.0;  cosine = -1.0; }
            else if (r == 270.0) { exact = -1.0; cosine = 0.0; }
            else multiple = false;
            if (multiple) {
                const double d1 = c * cosine;
                const double d2 = -c * c * exact;
                return {exact, d1 * x.first, d1 * x.second + d2 * x.first * x.first,
                        std::fabs(d1) * x.roundoff + std::fabs(d2) * x.roundoff * x.roundoff};
            }
            Taylor reduced = x;
            reduced.value = r;                    // fmod is exact; the angle is periodic
            return Scalar<Taylor>::sin(reduced * Taylor(std::numbers::pi) / Taylor(180.0));
        }
    }
    static T cosDeg(const T& d) { return sinDeg(d + T(90.0)); }
    static T tanDeg(const T& x) {
        const double input = Scalar<T>::value(x);
        double r = std::fmod(input, 180.0);
        if (r < 0) r += 180.0;
        if (r == 90.0) throw std::runtime_error("tan is undefined (division by zero)");   // 90° + k·180°
        if constexpr (std::is_same_v<T, double>) {
            return std::tan(r * std::numbers::pi / 180.0);
        } else {
            Taylor reduced = x;
            reduced.value = r;
            return Scalar<Taylor>::tan(reduced * Taylor(std::numbers::pi) / Taylor(180.0));
        }
    }
    static T toDeg(const T& rad) { return rad * T(180.0) / T(std::numbers::pi); }

    // ---- math domain guards: throw on NaN/div-by-zero instead of silently returning NaN ----
    static T guardSecCsc(const T& denom, const char* fn) {
        if (std::fabs(Scalar<T>::value(denom)) < 1e-15)
            throw std::runtime_error(std::string(fn) + " is undefined (division by zero)");
        return denom;
    }
    static T guardAsinAcos(const T& x, const char* fn) {
        const double value = Scalar<T>::value(x);
        if (value < -1.0 || value > 1.0)
            throw std::runtime_error(std::string(fn) + " requires argument in [-1, 1], got " + std::to_string(value));
        return x;
    }
    static T guardSqrt(const T& x) {
        const double value = Scalar<T>::value(x);
        if (value < 0.0)
            throw std::runtime_error("sqrt requires a non-negative argument, got " + std::to_string(value));
        return x;
    }
    static T guardLog(const T& x) {
        const double value = Scalar<T>::value(x);
        if (value <= 0.0)
            throw std::runtime_error("ln requires a positive argument, got " + std::to_string(value));
        return x;
    }

    T applyFunction(const std::string& f, const T& x) const {
        const bool deg = m_unit == AngleUnit::Degrees;
        if (f == "sin")  return deg ? sinDeg(x) : Scalar<T>::sin(x);
        if (f == "cos")  return deg ? cosDeg(x) : Scalar<T>::cos(x);
        if (f == "tan")  return deg ? tanDeg(x) : Scalar<T>::tan(x);
        if (f == "sec")  return T(1.0) / guardSecCsc((deg ? cosDeg(x) : Scalar<T>::cos(x)), "sec");
        if (f == "csc")  return T(1.0) / guardSecCsc((deg ? sinDeg(x) : Scalar<T>::sin(x)), "csc");
        if (f == "cot") {
            if (deg) {
                // cos/sin keeps the exact values at multiples of 90°
                const T s = sinDeg(x), c = cosDeg(x);
                if (std::fabs(Scalar<T>::value(s)) < 1e-15)
                    throw std::runtime_error("cot is undefined (division by zero)");
                return c / s;
            }
            const T t = Scalar<T>::tan(x);
            if (std::fabs(Scalar<T>::value(t)) < 1e-15)
                throw std::runtime_error("cot is undefined (division by zero)");
            return T(1.0) / t;
        }
        if (f == "asin") {
            const T v = Scalar<T>::asin(guardAsinAcos(x, "asin"));
            return deg ? toDeg(v) : v;
        }
        if (f == "acos") {
            const T v = Scalar<T>::acos(guardAsinAcos(x, "acos"));
            return deg ? toDeg(v) : v;
        }
        if (f == "atan") {
            const T v = Scalar<T>::atan(x);
            return deg ? toDeg(v) : v;
        }
        if (f == "sqrt") return Scalar<T>::sqrt(guardSqrt(x));
        if (f == "abs")  return Scalar<T>::abs(x);
        if (f == "ln")   return Scalar<T>::ln(guardLog(x));
        if (f == "log")  return Scalar<T>::log10(guardLog(x));
        if (f == "sinh") return Scalar<T>::sinh(x);
        if (f == "cosh") return Scalar<T>::cosh(x);
        if (f == "tanh") return Scalar<T>::tanh(x);
        if (f == "exp")  return Scalar<T>::exp(x);
        if (f == "floor") return Scalar<T>::floor(x);
        if (f == "ceil") return Scalar<T>::ceil(x);
        if (f == "round") return Scalar<T>::round(x);
        if (f == "sgn") {
            const double value = Scalar<T>::value(x);
            if constexpr (std::is_same_v<T, double>) {
                return value > 0 ? 1.0 : (value < 0 ? -1.0 : 0.0);
            } else {
                const double result = value > 0 ? 1.0 : (value < 0 ? -1.0 : 0.0);
                return Scalar<Taylor>::stepped(x, result, std::fabs(value));
            }
        }
        throw std::runtime_error("Unknown function '" + f + "'");
    }

    /// No function hands back a NaN or an infinity: a pole (tan 90°), an argument outside the
    /// domain (sin of infinity) and an overflow (exp 1000) all raise a readable error instead.
    T callFunction(const std::string& f, const T& x) const {
        const T result = applyFunction(f, x);
        if (!std::isfinite(Scalar<T>::value(result)))
            throw std::runtime_error(f + " is not finite for this argument");
        return result;
    }
};

} // namespace

double ExpressionEvaluator::evaluate(const std::string& expression, const VariableMap& variables,
                                     AngleUnit angleUnit) {
    const std::string clean = normalize(expression);
    if (clean.find_first_not_of(" \t") == std::string::npos)
        throw std::runtime_error("Empty expression");
    Parser<double> parser(clean, variables, angleUnit);
    return parser.parse();
}

ExpressionEvaluator::DerivativeEvaluation
ExpressionEvaluator::evaluateWithDerivatives(const std::string& expression, const VariableMap& variables,
                                             const std::string& unknown, AngleUnit angleUnit) {
    const std::string clean = normalize(expression);
    if (clean.find_first_not_of(" \t") == std::string::npos)
        throw std::runtime_error("Empty expression");
    Parser<Taylor> parser(clean, variables, angleUnit, &unknown);
    const Taylor value = parser.parse();
    return {value.value, value.first, value.second, value.roundoff};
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
