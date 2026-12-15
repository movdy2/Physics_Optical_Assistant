#include "LatexFormatter.h"

#include "NumberFormat.h"

#include <cstdlib>

namespace phy104::LatexFormatter {

std::string number(double value) {
    // Six significant digits, as an ostringstream with setprecision(6) gave — but without its
    // locale. A stream would render 1.5 as "1,5" under a comma-decimal LC_NUMERIC, and that
    // reaches the page as $1,5$, which TeX sets as two numbers separated by a comma.
    const std::string text = NumberFormat::general(value, 6);

    const auto e = text.find('e');
    if (e == std::string::npos) return text;
    const std::string mantissa = text.substr(0, e);
    const int exponent = std::atoi(text.c_str() + e + 1);       // handles "e-07" and "e+20"
    return mantissa + std::string("\\times10^{") + std::to_string(exponent) + "}";
}

std::string unit(const std::string& u) {
    if (u.empty()) return "";
    if (u == "deg" || u == "°") return "^{\\circ}";
    return std::string("\\,\\text{") + u + "}";
}

std::string answer(const std::string& symbolLatex, double value, const std::string& unitText) {
    return symbolLatex + std::string("=") + number(value) + unit(unitText);
}

} // namespace phy104::LatexFormatter
