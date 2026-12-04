#include "NumberFormat.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace phy104::NumberFormat {
namespace {

// |value| = |mantissa| × 10^exponent with 1 ≤ |mantissa| < 10 for every finite, non-zero value.
// Returns false for 0 and for inf/NaN, which never reach the int cast.
bool normalize(double value, double& mantissa, int& exponent) {
    if (!std::isfinite(value) || value == 0.0) return false;
    exponent = static_cast<int>(std::floor(std::log10(std::fabs(value))));         // −324 … 308: inside int
    mantissa = value / std::pow(10.0, exponent);
    if (exponent >= -300) return true;                                             // 10^exponent is a normal double
    // Below 1e-300, 10^exponent is subnormal or zero and the division loses the mantissa.
    // Scale with frexp instead: |value| = fraction · 2ᵉ with fraction in [0.5, 1).
    int binaryExponent = 0;
    const double fraction = std::frexp(std::fabs(value), &binaryExponent);
    const double powerOfTen = binaryExponent * std::log10(2.0);                    // |value| = fraction · 10^powerOfTen
    exponent = static_cast<int>(std::floor(std::log10(fraction) + powerOfTen));
    mantissa = std::copysign(fraction * std::pow(10.0, powerOfTen - exponent), value);   // 1 ≤ |mantissa| < 10
    return true;
}

} // namespace

std::string fixed(double value, int decimals) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.*f", decimals, value == 0.0 ? 0.0 : value);   // no "-0.0000"
    std::string text = buffer;
    if (text.rfind("-0.", 0) == 0 && text.find_first_not_of("-0.") == std::string::npos) text.erase(0, 1);
    return text;
}

std::string signedFixed(double value, int decimals) {
    const std::string text = fixed(value, decimals);
    return (text[0] == '-') ? text : std::string("+") + text;
}

std::string general(double value, int digits) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.*g", digits, value == 0.0 ? 0.0 : value);
    return buffer;
}

std::string scientific(double value, int decimals) {
    double mantissa = 0.0;
    int exponent = 0;
    if (!normalize(value, mantissa, exponent)) return fixed(value, decimals);      // "0.0000", "inf", "-inf", "nan"
    if (std::fabs(std::stod(fixed(mantissa, decimals))) >= 10.0) { mantissa /= 10.0; ++exponent; }   // 9.9996 -> 10.000
    return fixed(mantissa, decimals) + std::string(" × 10") + superscriptInt(exponent);
}

std::string superscriptInt(int value) {
    static const char* digits[] = {"⁰", "¹", "²", "³", "⁴", "⁵", "⁶", "⁷", "⁸", "⁹"};
    // Negate in unsigned arithmetic: std::abs(INT_MIN) is undefined.
    const unsigned int magnitude = value < 0 ? 0u - static_cast<unsigned int>(value) : static_cast<unsigned int>(value);
    std::string out = value < 0 ? "⁻" : "";
    for (char ch : std::to_string(magnitude)) out += digits[ch - '0'];
    return out;
}

std::string scientificCompact(double value) {
    double mantissa = 0.0;
    int exponent = 0;
    if (!normalize(value, mantissa, exponent)) return general(value, 6);          // "0", "inf", "-inf", "nan"
    if (std::fabs(mantissa) >= 9.99995) { mantissa /= 10.0; ++exponent; }
    if (exponent == 0) return general(mantissa, 6);
    const std::string m = general(mantissa, 6);
    return (m == "1" ? std::string() : m + "×") + std::string("10") + superscriptInt(exponent);
}

} // namespace phy104::NumberFormat
