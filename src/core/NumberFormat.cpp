#include "NumberFormat.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <system_error>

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

/// The one conversion both public functions below use. `printf` honours LC_NUMERIC: under a comma-decimal
/// locale it writes "1,50", which corrupts CSV export and every round trip through parsing.
/// std::to_chars is specified to be independent of the global locale, so it cannot.
///
/// The buffer is sized from the worst case, measured (g++ 12 / libstdc++, x86-64):
///
///   fixed    DBL_MAX prints 309 integer digits, then a point, then `count` decimals:
///            309 + 1 + count. The 352-byte buffer therefore holds count ≤ 42 exactly —
///            measured: 42 fills all 352 bytes, 43 overflows.
///   general  stops growing once every significant digit is printed: 23 characters at
///            1000 digits and at 100000 alike.
///
/// `printf` would have silently truncated the same case into a 64-byte buffer; to_chars
/// reports `value_too_large` instead, so a stack buffer cannot quietly return a short number.
///
/// The count is clamped rather than trusted. Seventeen significant digits is what a double
/// round-trips through; the 42 for `fixed` is what the buffer holds. Below zero is treated as
/// omitted, which is what the C standard says `%.*f` does with a negative precision, and
/// `std::to_chars` leaves implementation-defined. Every caller in the tree passes a literal
/// or a defaulted 2/4, so the clamp is a guard, not a behaviour anyone relies on.
std::string toChars(double value, int count, std::chars_format format) {
    constexpr int kMaxDecimals = 42;      // keeps fixed(DBL_MAX, n) inside the buffer
    constexpr int kMaxDigits = 17;        // 17 significant digits round-trip every double
    count = count < 0 ? 6                                                   // printf's default precision
          : std::min(count, format == std::chars_format::fixed ? kMaxDecimals : kMaxDigits);
    char buffer[352];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, value, format, count);
    if (result.ec != std::errc{}) return std::string();                        // unreachable with this clamp
    return std::string(buffer, result.ptr);
}

} // namespace

std::string fixed(double value, int decimals) {
    std::string text = toChars(value, decimals, std::chars_format::fixed);
    // "-0.0000" is not a sign anyone measured: strip it here rather than in toChars, so general()
    // keeps a real negative zero as "-0" the way a stream did.
    if (text.rfind("-0.", 0) == 0 && text.find_first_not_of("-0.") == std::string::npos) text.erase(0, 1);
    return text;
}

std::string signedFixed(double value, int decimals) {
    const std::string text = fixed(value, decimals);
    return (text[0] == '-') ? text : std::string("+") + text;
}

std::string general(double value, int digits) {
    return toChars(value, digits, std::chars_format::general);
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
