#pragma once

#include <array>
#include <string_view>

namespace phy104 {

/// The math function names both parsers recognise. One list on purpose: the expression evaluator
/// and the LaTeX converter must accept exactly the same calls, or a name taught to one parser
/// only would parse in one direction and fail in the other.
inline constexpr std::array<std::string_view, 21> kFunctionNames = {
    "sin", "cos",   "tan", "sec",  "csc", "cot", "asin", "acos", "atan", "sqrt", "abs",
    "ln",  "log",   "sinh", "cosh", "tanh", "exp", "floor", "ceil", "round", "sgn"};

} // namespace phy104
