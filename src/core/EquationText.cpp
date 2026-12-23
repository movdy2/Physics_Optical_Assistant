#include "EquationText.h"

#include "FunctionNames.h"
#include "ParseDepth.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace phy104::EquationText {
namespace {

// The shared function table (FunctionNames.h): the LaTeX converter accepts exactly the calls
// the expression evaluator accepts.
bool isFunctionName(const std::string& name) {
    return std::find(kFunctionNames.begin(), kFunctionNames.end(), name) != kFunctionNames.end();
}

const std::set<std::string> kGreek = {
    "alpha", "beta", "gamma", "delta", "epsilon", "theta", "lambda", "mu", "pi", "phi", "rho",
    "sigma", "tau", "omega", "nu", "eta", "kappa", "psi", "zeta", "xi", "chi",
    "Delta", "Omega", "Sigma", "Phi", "Theta", "Lambda", "Gamma", "Xi", "Psi", "Pi",
    "Alpha", "Beta", "Epsilon", "Zeta", "Eta", "Iota", "Kappa", "Mu", "Nu",
    "Omicron", "Rho", "Tau", "Upsilon", "Chi", "iota", "omicron", "upsilon",
    "varepsilon", "vartheta", "varpi", "varrho", "varsigma", "varphi"
};

bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isAlnum(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; }

struct Utf8Greek {
    const char* bytes;
    const char* name;
};

// Covers all lowercase/uppercase Greek symbols (including the 20 shifted uppercase Greek keys on
// ScientificKeyboard and micro sign U+00B5).
constexpr Utf8Greek kUtf8Greek[] = {
    {"\xCE\x91", "Alpha"},   {"\xCE\x92", "Beta"},    {"\xCE\x93", "Gamma"},   {"\xCE\x94", "Delta"},
    {"\xCE\x95", "Epsilon"}, {"\xCE\x96", "Zeta"},    {"\xCE\x97", "Eta"},     {"\xCE\x98", "Theta"},
    {"\xCE\x99", "Iota"},    {"\xCE\x9A", "Kappa"},   {"\xCE\x9B", "Lambda"},  {"\xCE\x9C", "Mu"},
    {"\xCE\x9D", "Nu"},      {"\xCE\x9E", "Xi"},      {"\xCE\x9F", "Omicron"}, {"\xCE\xA0", "Pi"},
    {"\xCE\xA1", "Rho"},     {"\xCE\xA3", "Sigma"},   {"\xCE\xA4", "Tau"},     {"\xCE\xA5", "Upsilon"},
    {"\xCE\xA6", "Phi"},     {"\xCE\xA7", "Chi"},     {"\xCE\xA8", "Psi"},     {"\xCE\xA9", "Omega"},
    {"\xCE\xB1", "alpha"},   {"\xCE\xB2", "beta"},    {"\xCE\xB3", "gamma"},   {"\xCE\xB4", "delta"},
    {"\xCE\xB5", "epsilon"}, {"\xCE\xB6", "zeta"},    {"\xCE\xB7", "eta"},     {"\xCE\xB8", "theta"},
    {"\xCE\xB9", "iota"},    {"\xCE\xBA", "kappa"},   {"\xCE\xBB", "lambda"},  {"\xCE\xBC", "mu"},
    {"\xC2\xB5", "mu"},      {"\xCE\xBD", "nu"},      {"\xCE\xBE", "xi"},      {"\xCE\xBF", "omicron"},
    {"\xCF\x80", "pi"},      {"\xCF\x81", "rho"},     {"\xCF\x82", "sigma"},   {"\xCF\x83", "sigma"},
    {"\xCF\x84", "tau"},     {"\xCF\x85", "upsilon"}, {"\xCF\x86", "phi"},     {"\xCF\x87", "chi"},
    {"\xCF\x88", "psi"},     {"\xCF\x89", "omega"},   {"\xCF\x91", "theta"},   {"\xCF\x95", "phi"},
    {"\xCF\xB5", "epsilon"}, {"\xE2\x88\x86", "Delta"}
};

const char* matchUtf8Greek(const std::string& s, std::size_t pos, std::size_t* len) {
    for (const auto& entry : kUtf8Greek) {
        const std::size_t n = std::char_traits<char>::length(entry.bytes);
        if (s.compare(pos, n, entry.bytes) == 0) {
            if (len) *len = n;
            return entry.name;
        }
    }
    return nullptr;
}

std::string sliceUtf8Char(const std::string& s, std::size_t pos) {
    if (pos >= s.size()) return {};
    const auto lead = static_cast<unsigned char>(s[pos]);
    std::size_t len = 1;
    if ((lead & 0xE0U) == 0xC0U) len = 2;
    else if ((lead & 0xF0U) == 0xE0U) len = 3;
    else if ((lead & 0xF8U) == 0xF0U) len = 4;
    return s.substr(pos, std::min(len, s.size() - pos));
}

// =============================================================================== LaTeX -> expression
class FromLatex {
public:
    explicit FromLatex(const std::string& s) : m_s(s) {}

    std::string run() {
        std::string lhs = parseExpr(Stop::TopLhs);
        skipIgnorable();
        std::size_t eqLen = 0;
        if (matchEquality(&eqLen)) {
            m_i += eqLen;
            std::string rhs = parseExpr(Stop::TopRhs);
            skipIgnorable();
            if (!atEnd()) unexpectedCurrent();
            return lhs + "=" + rhs;
        }
        if (!atEnd()) unexpectedCurrent();
        return lhs;
    }

private:
    enum class Stop {
        TopLhs,
        TopRhs,
        Brace,          // { ... }
        Paren,          // ( ... )
        Bracket,        // [ ... ]
        EscBrace,       // \{ ... \}
        Bar,            // | ... |
        LeftParen,      // \left( ... \right) or \right.
        LeftBracket,    // \left[ ... \right] or \right.
        LeftEscBrace,   // \left\{ ... \right\} or \right.
        LeftBar,        // \left| ... \right| or \right.
        LeftDot         // \left. ... \right<any>
    };

    const std::string& m_s;
    std::size_t m_i = 0;
    int m_depth = 0;

    [[noreturn]] void fail(const std::string& message, std::size_t pos = std::string::npos) const {
        throw ParseError(message, pos == std::string::npos ? m_i : pos);
    }

    void enterDepth() {
        if (m_depth >= kMaxParseDepth) fail("LaTeX is nested too deeply (limit 64)");
    }

    bool atEnd() const { return m_i >= m_s.size(); }

    void skipSpaces() {
        while (!atEnd() && std::isspace(static_cast<unsigned char>(m_s[m_i])) != 0) ++m_i;
    }

    // Skips whitespace and purely typographic spacing macros (\, \; \: \! \  \quad \qquad \displaystyle).
    void skipIgnorable() {
        for (;;) {
            skipSpaces();
            if (atEnd() || m_s[m_i] != '\\') return;
            const std::size_t afterSlash = m_i + 1;
            if (afterSlash >= m_s.size()) return;
            const char ch = m_s[afterSlash];
            if (ch == ',' || ch == ';' || ch == ':' || ch == '!' || ch == ' ') {
                m_i = afterSlash + 1;
                continue;
            }
            if (isAlpha(ch)) {
                std::size_t end = afterSlash;
                while (end < m_s.size() && isAlpha(m_s[end])) ++end;
                const std::string cmd = m_s.substr(afterSlash, end - afterSlash);
                if (cmd == "quad" || cmd == "qquad" || cmd == "displaystyle" || cmd == "textstyle") {
                    m_i = end;
                    continue;
                }
            }
            return;
        }
    }

    bool matchEquality(std::size_t* len) const {
        if (atEnd()) return false;
        if (m_s[m_i] == '=') {
            if (len) *len = 1;
            return true;
        }
        if (m_s.compare(m_i, 3, "\xE2\x89\x88") == 0) { // UTF-8 '≈'
            if (len) *len = 3;
            return true;
        }
        if (m_s.compare(m_i, 7, "\\approx") == 0 && (m_i + 7 >= m_s.size() || !isAlpha(m_s[m_i + 7]))) {
            if (len) *len = 7;
            return true;
        }
        return false;
    }

    bool matchCommandKeyword(const char* kw, std::size_t* totalLen = nullptr) const {
        const std::size_t kwLen = std::char_traits<char>::length(kw);
        if (m_i + 1 + kwLen > m_s.size() || m_s[m_i] != '\\') return false;
        if (m_s.compare(m_i + 1, kwLen, kw) != 0) return false;
        if (m_i + 1 + kwLen < m_s.size() && isAlpha(m_s[m_i + 1 + kwLen])) return false;
        if (totalLen) *totalLen = 1 + kwLen;
        return true;
    }

    bool isStopToken(Stop stop) const {
        if (atEnd()) return true;
        const char c = m_s[m_i];
        if (c == '}') return true;
        if (c == ')' || c == ']') return true;
        if (c == '|' && stop == Stop::Bar) return true;
        if (m_s.compare(m_i, 2, "\\}") == 0) return true;
        if (matchCommandKeyword("right")) return true;
        std::size_t eqLen = 0;
        if (matchEquality(&eqLen)) return true;
        return false;
    }

    [[noreturn]] void unexpectedCurrent() const {
        if (atEnd()) fail("Unexpected end of the LaTeX");
        const char c = m_s[m_i];
        if (c == '}') fail("Unexpected '}' in the LaTeX");
        if (c == ')' || c == ']') fail("Unbalanced brackets in the LaTeX");
        if (m_s.compare(m_i, 2, "\\}") == 0) fail("Unbalanced brackets in the LaTeX");
        if (matchCommandKeyword("right")) fail("Unbalanced brackets in the LaTeX");
        if (m_s.compare(m_i, 7, "\\approx") == 0 && (m_i + 7 >= m_s.size() || !isAlpha(m_s[m_i + 7])))
            fail("Unexpected '=' in the LaTeX");
        fail(std::string("Unexpected '") + sliceUtf8Char(m_s, m_i) + "' in the LaTeX");
    }

    bool matchPlusOrMinus(char* op, std::size_t* len) const {
        if (atEnd()) return false;
        if (m_s[m_i] == '+' || m_s[m_i] == '-') {
            *op = m_s[m_i];
            *len = 1;
            return true;
        }
        if (m_s.compare(m_i, 3, "\xE2\x88\x92") == 0) { // UTF-8 '−' (U+2212)
            *op = '-';
            *len = 3;
            return true;
        }
        return false;
    }

    bool matchMulOrDiv(char* op, std::size_t* len) const {
        if (atEnd()) return false;
        if (m_s[m_i] == '*' || m_s[m_i] == '/') {
            *op = m_s[m_i];
            *len = 1;
            return true;
        }
        if (m_s.compare(m_i, 2, "\xC3\x97") == 0 || m_s.compare(m_i, 2, "\xC2\xB7") == 0) { // '×' or '·'
            *op = '*';
            *len = 2;
            return true;
        }
        if (m_s.compare(m_i, 2, "\xC3\xB7") == 0) { // '÷'
            *op = '/';
            *len = 2;
            return true;
        }
        std::size_t cmdLen = 0;
        if (matchCommandKeyword("cdot", &cmdLen) || matchCommandKeyword("times", &cmdLen)) {
            *op = '*';
            *len = cmdLen;
            return true;
        }
        if (matchCommandKeyword("div", &cmdLen)) {
            *op = '/';
            *len = cmdLen;
            return true;
        }
        return false;
    }

    // True when the upcoming token can start an implicitly multiplied factor inside `stop`.
    bool canStartImplicitFactor(Stop stop) const {
        if (atEnd() || isStopToken(stop)) return false;
        char op = 0;
        std::size_t opLen = 0;
        if (matchPlusOrMinus(&op, &opLen) || matchMulOrDiv(&op, &opLen)) return false;
        const char c = m_s[m_i];
        if (c == '^' || c == '_' || c == '\'') return false;
        if (isDigit(c) || c == '.' || isAlpha(c)) return true;
        if (c == '(' || c == '[' || c == '{') return true;
        if (c == '|') return stop != Stop::Bar;
        if (c == '\\') return true;
        std::size_t greekLen = 0;
        if (matchUtf8Greek(m_s, m_i, &greekLen) != nullptr) return true;
        return false;
    }

    std::string parseExpr(Stop stop) {
        enterDepth();
        const ParseDepthGuard guard(m_depth, "LaTeX");

        skipIgnorable();
        if (atEnd()) {
            if (stop == Stop::TopLhs || stop == Stop::TopRhs) fail("Unexpected end of the LaTeX");
            if (stop == Stop::Brace) fail("Missing '}' in the LaTeX");
            if (stop == Stop::Bracket) fail("Missing ']' in the LaTeX");
            fail("Unbalanced brackets in the LaTeX");
        }
        if (isStopToken(stop)) {
            if (stop == Stop::Bar && m_s[m_i] == '|') {
                std::size_t afterBar = m_i + 1;
                while (afterBar < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[afterBar])) != 0) ++afterBar;
                if (afterBar >= m_s.size() || m_s[afterBar] == ')' || m_s[afterBar] == ']' ||
                    m_s[afterBar] == '}' || m_s[afterBar] == '=') {
                    fail("Missing argument in the LaTeX");
                }
                // Otherwise '|' at the start of an operand opens a nested |...| (e.g. ||x| - 1|).
            } else {
                // An empty delimiter pair — {}, (), [], \left(\right), =x — has a missing operand
                // when the closing token actually matches `stop`, and an unbalanced/unexpected token otherwise.
                if (matchesClosingFor(stop)) {
                    if (stop == Stop::TopLhs) unexpectedCurrent();
                    fail("Missing argument in the LaTeX");
                }
                unexpectedCurrent();
            }
        }

        std::string out = parseTerm(stop);
        for (;;) {
            skipIgnorable();
            char op = 0;
            std::size_t opLen = 0;
            if (!matchPlusOrMinus(&op, &opLen)) break;
            m_i += opLen;
            skipIgnorable();
            if (atEnd()) fail("Unexpected end of the LaTeX");
            if (isStopToken(stop)) unexpectedCurrent();
            out += op;
            out += parseTerm(stop);
        }
        return out;
    }

    bool matchesClosingFor(Stop stop) const {
        if (atEnd()) return false;
        switch (stop) {
        case Stop::TopLhs: {
            std::size_t eqLen = 0;
            return matchEquality(&eqLen);
        }
        case Stop::TopRhs:
            return false;
        case Stop::Brace:
            return m_s[m_i] == '}';
        case Stop::Paren:
            return m_s[m_i] == ')';
        case Stop::Bracket:
            return m_s[m_i] == ']';
        case Stop::EscBrace:
            return m_s.compare(m_i, 2, "\\}") == 0;
        case Stop::Bar:
            return m_s[m_i] == '|';
        case Stop::LeftParen:
        case Stop::LeftBracket:
        case Stop::LeftEscBrace:
        case Stop::LeftBar:
        case Stop::LeftDot:
            return matchCommandKeyword("right");
        }
        return false;
    }

    std::string parseTerm(Stop stop) {
        std::string out = parseSignedFactor(stop);
        for (;;) {
            skipIgnorable();
            char op = 0;
            std::size_t opLen = 0;
            if (matchMulOrDiv(&op, &opLen)) {
                m_i += opLen;
                skipIgnorable();
                if (atEnd()) fail("Unexpected end of the LaTeX");
                if (isStopToken(stop)) unexpectedCurrent();
                out += op;
                out += parseSignedFactor(stop);
            } else if (canStartImplicitFactor(stop)) {
                out += '*';
                out += parsePowerFactor(stop);
            } else {
                break;
            }
        }
        return out;
    }

    std::string parseSignedFactor(Stop stop) {
        skipIgnorable();
        char op = 0;
        std::size_t opLen = 0;
        if (matchPlusOrMinus(&op, &opLen)) {
            enterDepth();
            const ParseDepthGuard guard(m_depth, "LaTeX");
            m_i += opLen;
            skipIgnorable();
            if (atEnd()) fail("Unexpected end of the LaTeX");
            if (isStopToken(stop)) unexpectedCurrent();
            const std::string inner = parseSignedFactor(stop);
            return op == '-' ? std::string("-") + inner : inner;
        }
        return parsePowerFactor(stop);
    }

    // Matches postfix ^{\circ}, ^\circ, ^{ \circ } or UTF-8 '°', advancing m_i when present.
    bool consumeDegreeSuffix() {
        skipIgnorable();
        if (atEnd()) return false;
        if (m_s.compare(m_i, 2, "\xC2\xB0") == 0) { // UTF-8 '°'
            m_i += 2;
            return true;
        }
        if (m_s[m_i] != '^') return false;
        std::size_t probe = m_i + 1;
        while (probe < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[probe])) != 0) ++probe;
        if (probe < m_s.size() && m_s.compare(probe, 5, "\\circ") == 0 &&
            (probe + 5 >= m_s.size() || !isAlpha(m_s[probe + 5]))) {
            m_i = probe + 5;
            return true;
        }
        if (probe < m_s.size() && m_s[probe] == '{') {
            ++probe;
            while (probe < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[probe])) != 0) ++probe;
            if (probe < m_s.size() && m_s.compare(probe, 5, "\\circ") == 0 &&
                (probe + 5 >= m_s.size() || !isAlpha(m_s[probe + 5]))) {
                probe += 5;
                while (probe < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[probe])) != 0) ++probe;
                if (probe < m_s.size() && m_s[probe] == '}') {
                    m_i = probe + 1;
                    return true;
                }
            }
        }
        return false;
    }

    std::string parsePowerFactor(Stop stop) {
        std::string base = parsePrimary(stop);
        if (consumeDegreeSuffix()) {
            base = std::string("(") + base + "*(pi/180))";
        }
        skipIgnorable();
        if (!atEnd() && m_s[m_i] == '^') {
            enterDepth();
            const ParseDepthGuard guard(m_depth, "LaTeX");
            ++m_i;
            const std::string exponent = parseGroupArgument();
            return base + std::string("^(") + exponent + ")";
        }
        return base;
    }

    // Parses either a braced {expr} argument or a single atomic token (e.g. x^2, \frac{a}{b}).
    std::string parseGroupArgument() {
        skipIgnorable();
        if (atEnd()) fail("Missing argument in the LaTeX");
        if (m_s[m_i] == '{') {
            ++m_i;
            skipIgnorable();
            if (!atEnd() && m_s[m_i] == '}') fail("Missing argument in the LaTeX");
            std::string inner = parseExpr(Stop::Brace);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != '}') fail("Missing '}' in the LaTeX");
            ++m_i;
            return inner;
        }
        if (isStopToken(Stop::TopRhs)) fail("Missing argument in the LaTeX");
        char op = 0;
        std::size_t opLen = 0;
        if (matchPlusOrMinus(&op, &opLen) || matchMulOrDiv(&op, &opLen) || m_s[m_i] == '^' || m_s[m_i] == '_') {
            unexpectedCurrent();
        }
        return parsePrimary(Stop::TopRhs);
    }

    // Parses a subscript token after '_', flattening descriptive commands (\max, \text{film}, \infty, Greek).
    std::string parseSubscriptToken() {
        skipIgnorable();
        if (atEnd()) fail("Missing argument in the LaTeX");
        if (m_s[m_i] == '{') {
            ++m_i;
            std::string flat = flattenSubscriptBraces();
            if (flat.empty()) fail("Missing argument in the LaTeX");
            return flat;
        }
        if (isAlnum(m_s[m_i])) {
            const char ch = m_s[m_i++];
            return std::string(1, ch);
        }
        std::size_t greekLen = 0;
        if (const char* g = matchUtf8Greek(m_s, m_i, &greekLen)) {
            m_i += greekLen;
            return g;
        }
        if (m_s[m_i] == '\\') {
            ++m_i;
            const std::string cmd = readCommandName();
            if (cmd == "infty") return "inf";
            if (cmd == "max" || cmd == "min" || kGreek.count(cmd) != 0) return cmd;
            if (cmd == "text" || cmd == "mathrm" || cmd == "mathbf") {
                const std::string label = readPlainBraceLabel();
                if (label.empty()) fail("Missing argument in the LaTeX");
                return label;
            }
            fail(std::string("Unsupported LaTeX command \\") + cmd);
        }
        fail("Missing argument in the LaTeX");
    }

    std::string flattenSubscriptBraces() {
        std::string flat;
        int braceDepth = 1;
        while (!atEnd() && braceDepth > 0) {
            const char ch = m_s[m_i];
            if (ch == '{') {
                ++braceDepth;
                ++m_i;
            } else if (ch == '}') {
                --braceDepth;
                ++m_i;
            } else if (isAlnum(ch)) {
                flat += ch;
                ++m_i;
            } else if (ch == '\\') {
                ++m_i;
                const std::string cmd = readCommandName();
                if (cmd == "infty") flat += "inf";
                else if (isAlpha(cmd.empty() ? '\0' : cmd[0])) {
                    if (cmd != "text" && cmd != "mathrm" && cmd != "mathbf") flat += cmd;
                }
            } else {
                std::size_t greekLen = 0;
                if (const char* g = matchUtf8Greek(m_s, m_i, &greekLen)) {
                    flat += g;
                    m_i += greekLen;
                } else {
                    ++m_i;
                }
            }
        }
        if (braceDepth != 0) fail("Missing '}' in the LaTeX");
        return flat;
    }

    std::string readPlainBraceLabel() {
        skipIgnorable();
        if (atEnd() || m_s[m_i] != '{') fail("Missing argument in the LaTeX");
        ++m_i;
        std::string out;
        bool pendingUnderscore = false;
        while (!atEnd() && m_s[m_i] != '}') {
            const char ch = m_s[m_i];
            if (isAlnum(ch)) {
                if (pendingUnderscore && !out.empty()) out += '_';
                pendingUnderscore = false;
                out += ch;
                ++m_i;
            } else if (std::isspace(static_cast<unsigned char>(ch)) != 0 || ch == '_' || ch == '-') {
                pendingUnderscore = true;
                ++m_i;
            } else {
                std::size_t greekLen = 0;
                if (const char* g = matchUtf8Greek(m_s, m_i, &greekLen)) {
                    if (pendingUnderscore && !out.empty()) out += '_';
                    pendingUnderscore = false;
                    out += g;
                    m_i += greekLen;
                } else {
                    ++m_i;
                }
            }
        }
        if (atEnd() || m_s[m_i] != '}') fail("Missing '}' in the LaTeX");
        ++m_i;
        return out;
    }

    std::string finishIdentifier(std::string name) {
        for (;;) {
            if (!atEnd() && m_s[m_i] == '_') {
                ++m_i;
                name += std::string("_") + parseSubscriptToken();
            } else if (!atEnd() && m_s[m_i] == '\'') {
                ++m_i;
                name += "p"; // s' -> sp
            } else {
                break;
            }
        }
        return name;
    }

    // \Delta y -> Delta_y, \Delta OPD -> Delta_OPD, \Delta\theta_m -> Delta_theta_m,
    // while standalone \Delta = ... or \Delta_1 stays Delta / Delta_1.
    std::string parseDeltaIdentifier() {
        const std::size_t saved = m_i;
        skipSpaces();
        if (!atEnd()) {
            if (m_s.compare(m_i, 3, "OPD") == 0 && (m_i + 3 >= m_s.size() || !isAlpha(m_s[m_i + 3]))) {
                m_i += 3;
                return finishIdentifier("Delta_OPD");
            }
            if (m_s.compare(m_i, 2, "NA") == 0 && (m_i + 2 >= m_s.size() || !isAlpha(m_s[m_i + 2]))) {
                m_i += 2;
                return finishIdentifier("Delta_NA");
            }
            if (isAlpha(m_s[m_i])) {
                const char ch = m_s[m_i++];
                return finishIdentifier(std::string("Delta_") + ch);
            }
            std::size_t greekLen = 0;
            if (const char* g = matchUtf8Greek(m_s, m_i, &greekLen)) {
                if (std::string(g) != "pi") {
                    m_i += greekLen;
                    return finishIdentifier(std::string("Delta_") + g);
                }
            }
            if (m_s[m_i] == '\\') {
                const std::size_t slashPos = m_i++;
                const std::string nextCmd = readCommandName();
                if (nextCmd != "pi" && kGreek.count(nextCmd) != 0) {
                    return finishIdentifier(std::string("Delta_") + nextCmd);
                }
                if (nextCmd == "text" || nextCmd == "mathrm" || nextCmd == "mathbf") {
                    const std::string label = readPlainBraceLabel();
                    if (label.empty()) fail("Missing argument in the LaTeX");
                    return finishIdentifier(std::string("Delta_") + label);
                }
                m_i = slashPos;
            }
        }
        m_i = saved;
        return finishIdentifier("Delta");
    }

    std::string readCommandName() {
        const std::size_t start = m_i;
        while (!atEnd() && isAlpha(m_s[m_i])) ++m_i;
        if (m_i == start && !atEnd()) ++m_i;
        return m_s.substr(start, m_i - start);
    }

    void consumeRightDelimiter(Stop expected) {
        skipIgnorable();
        std::size_t rightLen = 0;
        if (!matchCommandKeyword("right", &rightLen)) fail("Unbalanced brackets in the LaTeX");
        const std::size_t rightStart = m_i;
        m_i += rightLen;
        skipSpaces();
        if (atEnd()) fail("Unexpected end of the LaTeX");
        if (m_s[m_i] == '.') {
            ++m_i;
            return;
        }
        if (m_s.compare(m_i, 2, "\\}") == 0) {
            if (expected != Stop::LeftEscBrace && expected != Stop::LeftDot)
                fail("Unbalanced brackets in the LaTeX", rightStart);
            m_i += 2;
            return;
        }
        const char ch = m_s[m_i++];
        if (ch == ')') {
            if (expected != Stop::LeftParen && expected != Stop::LeftDot)
                fail("Unbalanced brackets in the LaTeX", rightStart);
            return;
        }
        if (ch == ']') {
            if (expected != Stop::LeftBracket && expected != Stop::LeftDot)
                fail("Unbalanced brackets in the LaTeX", rightStart);
            return;
        }
        if (ch == '|') {
            if (expected != Stop::LeftBar && expected != Stop::LeftDot)
                fail("Unbalanced brackets in the LaTeX", rightStart);
            return;
        }
        fail("Unbalanced brackets in the LaTeX", m_i - 1);
    }

    std::string parseLeftDelimiter() {
        skipSpaces();
        if (atEnd()) fail("Unexpected end of the LaTeX");
        if (m_s.compare(m_i, 2, "\\{") == 0) {
            m_i += 2;
            const std::string inner = parseExpr(Stop::LeftEscBrace);
            consumeRightDelimiter(Stop::LeftEscBrace);
            return std::string("(") + inner + ")";
        }
        const char open = m_s[m_i++];
        if (open == '(') {
            const std::string inner = parseExpr(Stop::LeftParen);
            consumeRightDelimiter(Stop::LeftParen);
            return std::string("(") + inner + ")";
        }
        if (open == '[') {
            const std::string inner = parseExpr(Stop::LeftBracket);
            consumeRightDelimiter(Stop::LeftBracket);
            return std::string("(") + inner + ")";
        }
        if (open == '|') {
            const std::string inner = parseExpr(Stop::LeftBar);
            consumeRightDelimiter(Stop::LeftBar);
            return std::string("abs(") + inner + ")";
        }
        if (open == '.') {
            const std::string inner = parseExpr(Stop::LeftDot);
            consumeRightDelimiter(Stop::LeftDot);
            return std::string("(") + inner + ")";
        }
        fail("Unbalanced brackets in the LaTeX", m_i - 1);
    }

    std::string parseFunctionCall(std::string fn, Stop stop) {
        skipIgnorable();
        std::string power;
        if (!atEnd() && m_s[m_i] == '^') {
            enterDepth();
            const ParseDepthGuard guard(m_depth, "LaTeX");
            ++m_i;
            power = parseGroupArgument();
            if (power == "-1" && (fn == "sin" || fn == "cos" || fn == "tan")) {
                fn = std::string("a") + fn;
                power.clear();
            }
        }
        skipIgnorable();
        if (atEnd() || isStopToken(stop)) fail("Missing argument in the LaTeX");

        std::string call;
        if (m_s[m_i] == '(') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Paren);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != ')') fail("Unbalanced brackets in the LaTeX");
            ++m_i;
            call = fn + "(" + inner + ")";
        } else if (m_s[m_i] == '[') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Bracket);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != ']') fail("Unbalanced brackets in the LaTeX");
            ++m_i;
            call = fn + "(" + inner + ")";
        } else if (m_s.compare(m_i, 2, "\\{") == 0) {
            m_i += 2;
            const std::string inner = parseExpr(Stop::EscBrace);
            skipIgnorable();
            if (m_s.compare(m_i, 2, "\\}") != 0) fail("Unbalanced brackets in the LaTeX");
            m_i += 2;
            call = fn + "(" + inner + ")";
        } else if (matchCommandKeyword("left")) {
            std::size_t leftLen = 0;
            matchCommandKeyword("left", &leftLen);
            const std::size_t saved = m_i;
            m_i += leftLen;
            skipSpaces();
            if (!atEnd() && m_s[m_i] == '|') {
                m_i = saved + leftLen;
                const std::string absExpr = parseLeftDelimiter();
                call = fn + "(" + absExpr + ")";
            } else {
                m_i = saved + leftLen;
                const std::string bracketed = parseLeftDelimiter(); // "(inner)"
                call = fn + bracketed;
            }
        } else {
            const std::string arg = parsePowerFactor(stop);
            call = fn + "(" + arg + ")";
        }

        if (!power.empty()) {
            return std::string("(") + call + std::string(")^(") + power + ")";
        }
        return call;
    }

    std::string parsePrimary(Stop stop) {
        skipIgnorable();
        if (atEnd()) fail("Unexpected end of the LaTeX");
        const char c = m_s[m_i];

        if (isDigit(c) || c == '.') {
            const std::size_t start = m_i;
            std::size_t digits = 0;
            std::size_t dots = 0;
            while (!atEnd() && (isDigit(m_s[m_i]) || m_s[m_i] == '.')) {
                if (m_s[m_i] == '.') {
                    if (dots > 0) fail("Unexpected '.' in the LaTeX", m_i);
                    ++dots;
                } else {
                    ++digits;
                }
                ++m_i;
            }
            if (digits == 0) fail("Unexpected '.' in the LaTeX", start);
            return m_s.substr(start, m_i - start);
        }

        if (isAlpha(c)) {
            if (m_s.compare(m_i, 2, "NA") == 0 && (m_i + 2 >= m_s.size() || !isAlpha(m_s[m_i + 2]))) {
                m_i += 2;
                return finishIdentifier("NA");
            }
            if (m_s.compare(m_i, 3, "OPD") == 0 && (m_i + 3 >= m_s.size() || !isAlpha(m_s[m_i + 3]))) {
                m_i += 3;
                return finishIdentifier("OPD");
            }
            ++m_i;
            return finishIdentifier(std::string(1, c));
        }

        std::size_t greekLen = 0;
        if (const char* g = matchUtf8Greek(m_s, m_i, &greekLen)) {
            m_i += greekLen;
            if (std::string(g) == "pi") return "pi";
            if (std::string(g) == "Delta") return parseDeltaIdentifier();
            return finishIdentifier(g);
        }

        if (c == '{') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Brace);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != '}') fail("Missing '}' in the LaTeX");
            ++m_i;
            return std::string("(") + inner + ")";
        }

        if (c == '(') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Paren);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != ')') fail("Unbalanced brackets in the LaTeX");
            ++m_i;
            return std::string("(") + inner + ")";
        }

        if (c == '[') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Bracket);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != ']') fail("Unbalanced brackets in the LaTeX");
            ++m_i;
            return std::string("(") + inner + ")";
        }

        if (c == '|') {
            ++m_i;
            const std::string inner = parseExpr(Stop::Bar);
            skipIgnorable();
            if (atEnd() || m_s[m_i] != '|') fail("Unbalanced brackets in the LaTeX");
            ++m_i;
            return std::string("abs(") + inner + ")";
        }

        if (c == '\\') {
            const std::size_t commandStart = m_i++;
            if (atEnd()) fail("Unexpected end of the LaTeX", commandStart);
            if (m_s[m_i] == '{') {
                ++m_i;
                const std::string inner = parseExpr(Stop::EscBrace);
                skipIgnorable();
                if (m_s.compare(m_i, 2, "\\}") != 0) fail("Unbalanced brackets in the LaTeX");
                m_i += 2;
                return std::string("(") + inner + ")";
            }
            if (m_s[m_i] == '}') {
                fail("Unbalanced brackets in the LaTeX", commandStart);
            }
            const std::string name = readCommandName();
            if (name == "frac" || name == "dfrac" || name == "tfrac") {
                const std::string a = parseGroupArgument();
                const std::string b = parseGroupArgument();
                return std::string("((") + a + std::string(")/(") + b + "))";
            }
            if (name == "sqrt") {
                skipIgnorable();
                if (!atEnd() && m_s[m_i] == '[') {
                    ++m_i;
                    skipIgnorable();
                    if (!atEnd() && m_s[m_i] == ']') fail("Missing argument in the LaTeX");
                    const std::string n = parseExpr(Stop::Bracket);
                    skipIgnorable();
                    if (atEnd() || m_s[m_i] != ']') fail("Missing ']' in the LaTeX");
                    ++m_i;
                    const std::string radicand = parseGroupArgument();
                    return std::string("((") + radicand + std::string(")^(1/(") + n + ")))";
                }
                return std::string("sqrt(") + parseGroupArgument() + ")";
            }
            if (name == "left") {
                return parseLeftDelimiter();
            }
            if (name == "right") {
                fail("Unbalanced brackets in the LaTeX", commandStart);
            }
            if (name == "operatorname") {
                const std::string fn = readPlainBraceLabel();
                if (!isFunctionName(fn))
                    fail(std::string("Unsupported LaTeX command \\") + name, commandStart);
                return parseFunctionCall(fn, stop);
            }
            if (name == "text" || name == "mathrm" || name == "mathbf") {
                const std::string label = readPlainBraceLabel();
                if (label.empty()) fail("Missing argument in the LaTeX", commandStart);
                return finishIdentifier(label);
            }
            if (name == "vec" || name == "hat" || name == "bar" || name == "overline" || name == "tilde") {
                skipIgnorable();
                if (atEnd()) fail("Missing argument in the LaTeX");
                if (m_s[m_i] == '{') {
                    ++m_i;
                    skipIgnorable();
                    if (!atEnd() && m_s[m_i] == '}') fail("Missing argument in the LaTeX");
                    const std::string inner = parsePrimary(Stop::Brace);
                    skipIgnorable();
                    if (atEnd() || m_s[m_i] != '}') fail("Missing '}' in the LaTeX");
                    ++m_i;
                    return finishIdentifier(inner);
                }
                return finishIdentifier(parsePrimary(stop));
            }
            if (name == "pi" || name == "varpi") return "pi";
            if (name == "Delta") return parseDeltaIdentifier();
            if (kGreek.count(name) != 0) return finishIdentifier(name);
            if (name == "arcsin" || name == "arccos" || name == "arctan") {
                return parseFunctionCall(std::string("a") + name.substr(3), stop);
            }
            if (isFunctionName(name)) {
                return parseFunctionCall(name, stop);
            }
            fail(std::string("Unsupported LaTeX command \\") + name, commandStart);
        }

        unexpectedCurrent();
    }
};

// =============================================================================== expression -> LaTeX
struct Piece { std::string latex; bool simple = false; }; // simple: a single symbol / number (no brackets needed)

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

    void skip() { while (m_i < m_s.size() && std::isspace(static_cast<unsigned char>(m_s[m_i])) != 0) ++m_i; }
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

    static std::string greekCommandOrText(const std::string& s) {
        if (s == "Alpha") return "A";
        if (s == "Beta") return "B";
        if (s == "Epsilon") return "E";
        if (s == "Zeta") return "Z";
        if (s == "Eta") return "H";
        if (s == "Iota") return "I";
        if (s == "Kappa") return "K";
        if (s == "Mu") return "M";
        if (s == "Nu") return "N";
        if (s == "Omicron") return "O";
        if (s == "Rho") return "P";
        if (s == "Tau") return "T";
        if (s == "Upsilon") return "\\Upsilon";
        if (s == "Chi") return "X";
        return kGreek.count(s) != 0 ? std::string("\\") + s : s;
    }

    static std::string identifierLatex(const std::string& id) {
        if (id == "NA" || id == "OPD") return id;
        if (id.compare(0, 6, "Delta_") == 0 && id.size() > 6) {
            const std::string rest = id.substr(6);
            const bool numericSub = std::all_of(rest.begin(), rest.end(), isDigit);
            if (numericSub) return std::string("\\Delta_{") + rest + "}";
            const std::string target = identifierLatex(rest);
            return std::string("\\Delta") + (!target.empty() && target[0] == '\\' ? "" : " ") + target;
        }
        // theta1 -> \theta_{1}, n1 -> n_{1}, n_a -> n_{a}, lambda0 -> \lambda_{0}, Emax -> E_{max}
        // Sort longest-first by checking exact/underscore or digit/underscore suffixes so "eta"
        // does not steal identifiers that merely begin with those letters.
        const std::string* bestGreek = nullptr;
        for (const auto& g : kGreek) {
            if (id.compare(0, g.size(), g) == 0 && (!bestGreek || g.size() > bestGreek->size())) {
                bestGreek = &g;
            }
        }
        if (bestGreek) {
            std::string rest = id.substr(bestGreek->size());
            if (!rest.empty() && rest[0] == '_') rest.erase(0, 1);
            const std::string head = greekCommandOrText(*bestGreek);
            return head + (rest.empty() ? "" : std::string("_{") + rest + "}");
        }
        const auto us = id.find('_');
        if (us != std::string::npos) {
            return greekCommandOrText(id.substr(0, us)) + std::string("_{") + id.substr(us + 1) + "}";
        }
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
            std::size_t digits = 0;
            std::size_t dots = 0;
            while (m_i < m_s.size() && (isDigit(m_s[m_i]) || m_s[m_i] == '.')) {
                // Same rule as the LaTeX reader: "1.2.3" and a bare "." are not numbers, and
                // passing them through would print LaTeX no reader accepts either.
                if (m_s[m_i] == '.') {
                    if (dots > 0) throw std::runtime_error("Unexpected '.' in the expression");
                    ++dots;
                } else {
                    ++digits;
                }
                ++m_i;
            }
            if (digits == 0) throw std::runtime_error("Unexpected '.' in the expression");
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
            while (m_i < m_s.size() && (isAlnum(m_s[m_i]) || m_s[m_i] == '_')) ++m_i;
            std::string name = m_s.substr(start, m_i - start);
            skip();
            if (m_i < m_s.size() && m_s[m_i] == '(' && isFunctionName(name)) {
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
    if (latex.find_first_not_of(" \t\r\n") == std::string::npos) throw ParseError("Empty equation", 0);
    return FromLatex(latex).run();
}

std::string expressionToLatex(const std::string& expression) {
    if (expression.find_first_not_of(" \t\r\n") == std::string::npos) throw std::runtime_error("Empty equation");
    return ToLatex(expression).run();
}

} // namespace phy104::EquationText
