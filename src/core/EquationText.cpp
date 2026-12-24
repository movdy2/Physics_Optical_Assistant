#include "EquationText.h"

#include "ParseDepth.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace phy104::EquationText {
namespace {

const std::set<std::string> kFunctions = {"sin", "cos", "tan", "sec", "csc", "cot", "asin", "acos", "atan", "sqrt", "abs", "ln", "log",
                                           "sinh", "cosh", "tanh", "exp", "floor", "ceil", "round", "sgn"};
const std::set<std::string> kGreek = {"alpha", "beta", "gamma", "delta", "epsilon", "theta", "lambda", "mu", "pi", "phi", "rho",
                                       "sigma", "tau", "omega", "nu", "eta", "kappa", "psi", "zeta", "xi", "chi", "Delta", "Omega", "Sigma", "Phi", "Theta", "Lambda", "Gamma", "Xi", "Psi", "Pi"};

bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

// =============================================================================== LaTeX -> expression
// The converter produces a list of items; adjacent operands are joined with an implicit '*'.
struct Item { std::string text; bool operandEnd = false; bool operandStart = false; };

class FromLatex {
public:
    explicit FromLatex(const std::string& s, int depth = 0, std::size_t sourceBase = 0,
                       std::vector<std::size_t> sourceOffsets = {})
        : m_s(s), m_depth(depth), m_sourceBase(sourceBase), m_sourceOffsets(std::move(sourceOffsets)) {}

    std::string run() {
        const std::string out = sequence(false);
        if (m_i < m_s.size()) fail("Unexpected '}' in the LaTeX");
        return out;
    }

private:
    const std::string& m_s;
    std::size_t m_i = 0;
    int m_depth = 0;
    std::size_t m_sourceBase = 0;
    std::vector<std::size_t> m_sourceOffsets; // child parsers map cleaned bytes back to the original source

    std::size_t sourceOffset(std::size_t local) const {
        if (!m_sourceOffsets.empty()) return m_sourceOffsets[std::min(local, m_sourceOffsets.size() - 1)];
        return m_sourceBase + local;
    }
    [[noreturn]] void fail(const std::string& message, std::size_t local = std::string::npos) const {
        throw ParseError(message, sourceOffset(local == std::string::npos ? m_i : local));
    }

    bool atEnd() const { return m_i >= m_s.size(); }
    void skipSpaces() { while (!atEnd() && std::isspace(static_cast<unsigned char>(m_s[m_i]))) ++m_i; }

    static std::string join(const std::vector<Item>& items) {
        std::string out;
        for (std::size_t k = 0; k < items.size(); ++k) {
            if (k > 0 && items[k - 1].operandEnd && items[k].operandStart) out += "*";
            out += items[k].text;
        }
        return out;
    }

    std::string group() {                                   // {...}
        skipSpaces();
        if (atEnd()) fail("Missing argument in the LaTeX");
        if (m_s[m_i] != '{') return atom().text;            // single token argument: x^2, \frac12 is not supported
        ++m_i;
        const std::string inner = sequence(true);
        if (atEnd() || m_s[m_i] != '}') fail("Missing '}' in the LaTeX");
        ++m_i;
        return inner;
    }

    std::string commandName() {
        std::size_t start = m_i;
        while (!atEnd() && isAlpha(m_s[m_i])) ++m_i;
        if (m_i == start && !atEnd()) ++m_i;
        return m_s.substr(start, m_i - start);
    }

    /// One operand: number, identifier (with subscript / prime), \command, group or bracket.
    Item atom() {
        skipSpaces();
        if (atEnd()) fail("Unexpected end of the LaTeX");
        const char c = m_s[m_i];
        if (isDigit(c) || c == '.') {
            std::size_t start = m_i;
            while (!atEnd() && (isDigit(m_s[m_i]) || m_s[m_i] == '.')) ++m_i;
            return {m_s.substr(start, m_i - start), true, true};
        }
        if (isAlpha(c)) { ++m_i; return identifier(std::string(1, c)); }
        if (c == '{') {
            std::string grouped{"("};
            grouped += group();
            grouped += ')';
            return {std::move(grouped), true, true};
        }
        if (c == '\\') { ++m_i; return command(); }
        fail(std::string("Unexpected '") + c + "' in the LaTeX");
    }

    Item identifier(std::string name) {                     // after the base letters: _sub and primes
        for (;;) {
            if (!atEnd() && m_s[m_i] == '_') {
                ++m_i;
                std::string sub = group();
                std::string flat;
                for (char ch : sub) if (std::isalnum(static_cast<unsigned char>(ch))) flat += ch;
                name += std::string("_") + flat;
            } else if (!atEnd() && m_s[m_i] == '\'') {
                ++m_i;
                name += "p";                                // s' -> sp
            } else break;
        }
        return {name, true, true};
    }

    Item command() {
        const std::size_t commandStart = m_i == 0 ? 0 : m_i - 1; // include the leading backslash
        const std::string name = commandName();
        if (name == "frac" || name == "dfrac") {
            const std::string a = group(), b = group();
            return {std::string("((") + a + std::string(")/(") + b + "))", true, true};
        }
        if (name == "sqrt") {
            skipSpaces();
            if (!atEnd() && m_s[m_i] == '[') {                       // \sqrt[n]{x} = x^(1/n)
                ++m_i;
                std::string n;
                while (!atEnd() && m_s[m_i] != ']') n += m_s[m_i++];
                if (atEnd()) fail("Missing ']' in the LaTeX");
                ++m_i;
                return {std::string("((") + group() + std::string(")^(1/") + n + "))", true, true};
            }
            return {std::string("sqrt(") + group() + ")", true, true};
        }
        if (name == "left" || name == "right") {
            skipSpaces();
            if (atEnd()) fail(std::string("Missing bracket after \\") + name);
            const char b = m_s[m_i++];
            const bool open = name == "left";
            if (b == '(' || b == '[') return {"(", !open, open};
            if (b == ')' || b == ']') return {")", true, false};
            if (b == '.') return {"", false, false};
            fail(std::string("Unsupported bracket after \\") + name, m_i - 1);
        }
        if (name == "cdot" || name == "times") return {"*", false, false};
        if (name == "div") return {"/", false, false};
        if (name == "operatorname") {                                  // \operatorname{sinh} -> the function name
            const std::string fn = group();
            if (!kFunctions.count(fn)) fail(std::string("Unsupported function ") + fn, commandStart);
            return {fn, false, true};
        }
        if (name == "," || name == ";" || name == " " || name == "!" || name == "quad" || name == "qquad") return {"", false, false};
        if (name == "pi") return {"pi", true, true};
        if (name == "circ") return {"", false, false};
        if (kGreek.count(name)) return identifier(name);
        if (name == "arcsin" || name == "arccos" || name == "arctan") return {std::string("a") + name.substr(3), false, true};
        if (kFunctions.count(name)) return {name, false, true};
        fail(std::string("Unsupported LaTeX command \\") + name, commandStart);
    }

    std::string sequence(bool untilBrace) {
        // Groups, \frac, exponents and bracketed function arguments all recurse through here.
        if (m_depth >= kMaxParseDepth) fail("LaTeX is nested too deeply (limit 64)");
        const ParseDepthGuard guard(m_depth, "LaTeX");
        std::vector<Item> items;
        for (;;) {
            skipSpaces();
            if (atEnd()) break;
            if (m_s[m_i] == '}') { if (untilBrace) break; fail("Unexpected '}' in the LaTeX"); }
            const char c = m_s[m_i];
            if (c == '+' || c == '-' || c == '=' || c == '/' || c == '*') { items.push_back({std::string(1, c), false, false}); ++m_i; continue; }
            if (c == '(' || c == '[') { items.push_back({"(", false, true}); ++m_i; continue; }
            if (c == ')' || c == ']') { items.push_back({")", true, false}); ++m_i; continue; }
            if (c == '^') {                                                   // exponent applies to the previous operand
                const std::size_t powerStart = m_i++;
                if (items.empty()) fail("'^' needs something before it", powerStart);
                skipSpaces();
                if (m_s.compare(m_i, 8, "{\\circ}") == 0 || m_s.compare(m_i, 5, "\\circ") == 0) {   // 30^{\circ} = 30 degrees
                    m_i += m_s.compare(m_i, 8, "{\\circ}") == 0 ? 8 : 5;
                    items.push_back({"*(pi/180)", true, false});
                    continue;
                }
                const std::string e = group();
                items.push_back({std::string("^(") + e + ")", true, false});
                continue;
            }
            if (c == '_') fail("Subscript '_' must follow a letter");
            Item a = atom();
            // a function with an exponent: \sin^2\theta -> (sin(theta))^(2)
            if (kFunctions.count(a.text) && !a.operandEnd) {
                skipSpaces();
                std::string power;
                if (!atEnd() && m_s[m_i] == '^') { ++m_i; power = group(); }
                skipSpaces();
                std::string arg;
                if (!atEnd() && (m_s[m_i] == '(' || (m_s[m_i] == '\\' && m_s.compare(m_i, 5, "\\left") == 0))) {
                    // bracketed argument: let the main loop read it, wrap afterwards
                    std::size_t depth = 0, begin = m_i;
                    std::vector<Item> inner;
                    do {
                        skipSpaces();
                        if (m_s.compare(m_i, 5, "\\left") == 0) { m_i += 5; skipSpaces(); }
                        if (m_s.compare(m_i, 6, "\\right") == 0) { m_i += 6; skipSpaces(); }
                        const char ch = m_s[m_i];
                        if (ch == '(') ++depth;
                        if (ch == ')') --depth;
                        ++m_i;
                    } while (depth > 0 && !atEnd());
                    if (depth != 0) fail("Unbalanced brackets in the LaTeX");
                    std::string raw = m_s.substr(begin, m_i - begin);
                    std::string cleaned;
                    std::vector<std::size_t> cleanedOffsets;
                    for (std::size_t k = 0; k < raw.size();) {
                        if (raw.compare(k, 5, "\\left") == 0) k += 5;
                        else if (raw.compare(k, 6, "\\right") == 0) k += 6;
                        else {
                            cleaned += raw[k];
                            cleanedOffsets.push_back(sourceOffset(begin + k));
                            ++k;
                        }
                    }
                    cleanedOffsets.push_back(sourceOffset(m_i));
                    FromLatex sub(cleaned, m_depth, 0, std::move(cleanedOffsets)); // retain original source locations
                    arg = sub.run();                                          // includes the brackets
                } else {
                    Item operand = atom();
                    arg = std::string("(") + operand.text + ")";
                }
                const std::string call = a.text + arg;
                items.push_back({power.empty() ? call : std::string("(") + call + std::string(")^(") + power + ")", true, true});
                continue;
            }
            items.push_back(a);
        }
        return join(items);
    }
};

// =============================================================================== expression -> LaTeX
struct Piece { std::string latex; bool simple = false; };         // simple: a single symbol / number (no brackets needed)

class ToLatex {
public:
    explicit ToLatex(const std::string& s) : m_s(s) {}

    std::string run() {
        std::string out = expr();
        skip();
        if (m_i < m_s.size() && m_s[m_i] == '=') {
            ++m_i;
            out += std::string(" = ") + expr();
            skip();
        }
        if (m_i < m_s.size()) throw std::runtime_error(std::string("Unexpected '") + m_s[m_i] + "'");
        return out;
    }

private:
    const std::string& m_s;
    std::size_t m_i = 0;
    int m_depth = 0;

    void skip() { while (m_i < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[m_i]))) ++m_i; }
    bool accept(char c) { skip(); if (m_i < m_s.size() && m_s[m_i] == c) { ++m_i; return true; } return false; }

    std::string expr() {
        std::string out = term().latex;
        for (;;) {
            if (accept('+')) out += std::string(" + ") + term().latex;
            else if (accept('-')) out += std::string(" - ") + term().latex;
            else return out;
        }
    }

    Piece term() {
        Piece acc = factor();
        for (;;) {
            if (accept('*')) {
                Piece f = factor();
                const bool numbers = isDigit(acc.latex.back()) && isDigit(f.latex.front());
                acc = {acc.latex + (numbers ? " \\times " : " ") + f.latex, false};
            } else if (accept('/')) {
                Piece f = factor();
                acc = {std::string("\\frac{") + acc.latex + std::string("}{") + f.latex + "}", false};
            } else return acc;
        }
    }

    Piece factor() {
        // Every recursive cycle of the grammar (parentheses, function arguments, sign chains and
        // a^b^c) passes through here, so one counter bounds the whole recursion.
        const ParseDepthGuard guard(m_depth, "Expression");
        if (accept('-')) { Piece p = factor(); return {std::string("-") + p.latex, false}; }
        if (accept('+')) return factor();
        return power();
    }

    Piece power() {
        Piece base = primary();
        if (accept('^')) {
            Piece e = factor();
            return {(base.simple ? base.latex : std::string("\\left(") + base.latex + "\\right)") + std::string("^{") + e.latex + "}", false};
        }
        return base;
    }

    static std::string identifierLatex(const std::string& id) {
        auto greek = [](const std::string& s) { return kGreek.count(s) ? std::string("\\") + s : s; };
        // theta1 -> \theta_{1}, n1 -> n_{1}, n_a -> n_{a}, lambda0 -> \lambda_{0}, Emax -> E_{max}
        for (const auto& g : kGreek) {
            if (id.compare(0, g.size(), g) == 0) {
                std::string rest = id.substr(g.size());
                if (!rest.empty() && rest[0] == '_') rest.erase(0, 1);
                return std::string("\\") + g + (rest.empty() ? "" : std::string("_{") + rest + "}");
            }
        }
        const auto us = id.find('_');
        if (us != std::string::npos) return greek(id.substr(0, us)) + std::string("_{") + id.substr(us + 1) + "}";
        if (id.size() > 1) return id.substr(0, 1) + std::string("_{") + id.substr(1) + "}";
        return id;
    }

    Piece primary() {
        skip();
        if (m_i >= m_s.size()) throw std::runtime_error("Unexpected end of the expression");
        const char c = m_s[m_i];
        if (c == '(') {
            ++m_i;
            std::string inner = expr();
            if (!accept(')')) throw std::runtime_error("Missing ')'");
            return {std::string("\\left(") + inner + "\\right)", false};
        }
        if (isDigit(c) || c == '.') {
            const std::size_t start = m_i;
            while (m_i < m_s.size() && (isDigit(m_s[m_i]) || m_s[m_i] == '.')) ++m_i;
            // Scientific notation ("6e-07", "1.5E3"): solver substitutions use exponents
            // for very small or large SI values. Normalize the exponent for stable math text,
            // and reject incomplete exponents rather than letting the trailing 'e' parse as a
            // separate primary and obscure the input error with a missing ')'.
            const std::size_t mantissaEnd = m_i;
            if (m_i < m_s.size() && (m_s[m_i] == 'e' || m_s[m_i] == 'E')) {
                ++m_i;
                bool negativeExponent = false;
                if (m_i < m_s.size() && (m_s[m_i] == '+' || m_s[m_i] == '-')) {
                    negativeExponent = m_s[m_i] == '-';
                    ++m_i;
                }
                const std::size_t exponentStart = m_i;
                while (m_i < m_s.size() && isDigit(m_s[m_i])) ++m_i;
                if (m_i == exponentStart)
                    throw std::runtime_error("Missing digits in scientific exponent");

                std::string exponent = m_s.substr(exponentStart, m_i - exponentStart);
                const std::size_t firstNonZero = exponent.find_first_not_of('0');
                exponent = firstNonZero == std::string::npos ? "0" : exponent.substr(firstNonZero);
                if (negativeExponent && exponent != "0") exponent.insert(exponent.begin(), '-');
                const std::string mantissa = m_s.substr(start, mantissaEnd - start);
                return {mantissa + " \\times 10^{" + exponent + "}", false};
            }
            return {m_s.substr(start, m_i - start), true};
        }
        if (isAlpha(c) || c == '_') {
            std::size_t start = m_i;
            while (m_i < m_s.size() && (std::isalnum(static_cast<unsigned char>(m_s[m_i])) || m_s[m_i] == '_')) ++m_i;
            std::string name = m_s.substr(start, m_i - start);
            skip();
            if (m_i < m_s.size() && m_s[m_i] == '(' && kFunctions.count(name)) {
                ++m_i;
                std::string arg = expr();
                if (!accept(')')) throw std::runtime_error(std::string("Missing ')' after ") + name);
                if (name == "sqrt") return {std::string("\\sqrt{") + arg + "}", false};
                if (name == "abs") return {std::string("\\left|") + arg + "\\right|", false};
                const std::string cmd = (name[0] == 'a' && name.size() == 4) ? std::string("\\arc") + name.substr(1) : std::string("\\") + name;
                return {cmd + std::string("\\left(") + arg + "\\right)", false};
            }
            if (name == "pi") return {"\\pi", true};
            if (name == "e") return {"e", true};
            return {identifierLatex(name), true};
        }
        throw std::runtime_error(std::string("Unexpected '") + c + "'");
    }
};

} // namespace

std::string latexToExpression(const std::string& latex) {
    if (latex.find_first_not_of(" \t\n") == std::string::npos) throw ParseError("Empty equation", 0);
    return FromLatex(latex).run();
}

std::string expressionToLatex(const std::string& expression) {
    if (expression.find_first_not_of(" \t\n") == std::string::npos) throw std::runtime_error("Empty equation");
    return ToLatex(expression).run();
}

} // namespace phy104::EquationText
