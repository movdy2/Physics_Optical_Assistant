#pragma once
#include <optional>
#include <string>
#include <vector>

namespace phy104::Units {

/// Factor that converts a value written in `unit` to SI: "nm" -> 1e-9, "mm" -> 1e-3, "µm" -> 1e-6, "deg" or "°" -> π/180,
/// "kHz" -> 1e3. Reciprocal lengths such as "1/cm" are supported; other reciprocal forms and
/// nested reciprocals are not. An empty unit is dimensionless (1). Unknown units give nullopt.
/// Free-text "D" is deliberately unknown because it can mean either dioptre or debye; free-text
/// optical power uses "1/m" or "1/cm" instead.
///
/// Both spellings of the micro sign are accepted: U+00B5 MICRO SIGN (what this project's own labels use) and
/// U+03BC GREEK SMALL LETTER MU (what the on-screen keypad inserts, and what `μ₀` ships as). They are
/// indistinguishable on screen, and a unit that silently fell back to 1 would turn 500 µm into 500 m.
std::optional<double> toSI(const std::string& unit);

/// Display/input choices for a formula variable's declared unit, with the declared spelling first.
/// Every choice belongs to the same quantity and converts with toSI, except the optics-only `D`
/// (dioptre), which SolverEngine accepts only for a variable whose declared unit is also `D`.
/// An empty vector means the unit has no alternate choices in the Formula Solver.
std::vector<std::string> choicesFor(const std::string& unit);

} // namespace phy104::Units
