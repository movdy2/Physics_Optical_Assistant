#pragma once
#include <map>
#include <string>
#include <vector>

namespace phy104 {

using VariableMap = std::map<std::string, double>;

/// Unit used by sin/cos/tan/... (inputs) and asin/acos/atan (outputs).
enum class AngleUnit { Radians, Degrees };

/// Recursive-descent parser for math text such as "1+1+1+2-4/24" or "sqrt(abs(-16))+cos(0)".
/// Supports + - * / ^ ( ), numbers (3e8), variables, constants (pi, e) and the functions
/// sin cos tan sec csc cot asin acos atan sqrt abs ln log.
/// ANGLES: trigonometric functions use RADIANS by default (the formula solver converts degree
/// variables itself). The free calculator passes AngleUnit::Degrees for DEG mode.
/// Built-in length units: nm um mm cm km  ->  "550*nm" works.
/// Throws std::runtime_error with a readable message on bad input.
class ExpressionEvaluator {
public:
    /// One piece of an expression, as the parser sees it.
    enum class TokenKind {
        Name,      // a variable or built-in name: "x", "pi", "nm"
        Function,  // a name followed by "(": "sin(x)" - "sin" is the call, never a variable
        Number,    // a numeric literal, read by the same strtod call the parser uses
        Other      // any other single character, spaces included
    };
    struct Token {
        TokenKind kind = TokenKind::Other;
        std::string text;
    };

    static double evaluate(const std::string& expression, const VariableMap& variables = {},
                           AngleUnit angleUnit = AngleUnit::Radians);

    /// Value, first two derivatives with respect to `unknown`, and a conservative estimate of the
    /// absolute floating-point evaluation error in `value`. Derivatives or `roundoff` can be
    /// non-finite at a derivative singularity (for example sqrt(0)); callers must check them.
    /// Intended for numerical root polishing, not the calculator's evaluation hot path.
    struct DerivativeEvaluation {
        double value = 0.0;
        double first = 0.0;
        double second = 0.0;
        double roundoff = 0.0;
    };
    static DerivativeEvaluation evaluateWithDerivatives(const std::string& expression,
                                                        const VariableMap& variables,
                                                        const std::string& unknown,
                                                        AngleUnit angleUnit = AngleUnit::Radians);

    /// Splits an expression the way the parser does, without evaluating it. Numbers end where
    /// strtod stops ("2e3" is one number, "2n" is 2 followed by the name n), and a name is a
    /// Function when the next non-space character is "(".
    static std::vector<Token> tokenize(const std::string& expression);

    /// Variable names used in an expression, in order of first appearance. Names the evaluator
    /// resolves on its own are left out: function names, the constants "pi" and "e" and the
    /// unit suffixes "nm", "um", "mm", "cm" and "km".
    static std::vector<std::string> identifiers(const std::string& expression);

    static bool isFunctionName(const std::string& name);

    /// True for the names evaluate() resolves without a variable: "pi", "e" and the unit suffixes.
    static bool isBuiltInName(const std::string& name);

    /// Converts keyboard symbols (× ÷ − π √ [ ] { }) into plain ASCII.
    static std::string normalize(std::string text);
};

} // namespace phy104
