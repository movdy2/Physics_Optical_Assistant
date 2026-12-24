#include "Units.h"

#include <map>
#include <numbers>

namespace phy104::Units {
namespace {

/// The factor for one unit, or nullopt when the unit is unknown. An empty unit is a real unit
/// (dimensionless) and gives 1; telling "dimensionless" from "unreadable" is the caller's job.
std::optional<double> convert(const std::string& unitIn) {
    std::string unit = unitIn;
    const auto b = unit.find_first_not_of(" \t");
    if (b == std::string::npos) return 1.0;
    unit = unit.substr(b, unit.find_last_not_of(" \t") - b + 1);
    if (unit == "integer" || unit == "order" || unit == "slits") return 1.0;
    if (unit == "°" || unit == "deg") return std::numbers::pi / 180.0;
    if (unit == "rad") return 1.0;
    // These two customary units need a scale that cannot be obtained from a prefix on an SI base.
    // A line count is dimensionless, so 1 line/cm = 100 m⁻¹; 1 mol/L = 1000 mol/m³.
    if (unit == "lines/cm") return 100.0;
    if (unit == "mol/L") return 1000.0;

    // Every entry is an SI unit that is also spelled without a prefix, so a bare one means 1. Mass is
    // deliberately absent: its SI unit is the kilogram, so "g" is not the base and "kg" is not a
    // prefixed base. Laid out that way, this table made the SI unit of mass convert to 1000.
    static const char* bases[] = {"Hz", "W/m²", "W/m2", "mol/m³", "mol/m3", "m", "s",
                                  "W", "V", "J", "N", "T", "F", "H", "C", "A", "K"};

    // Compounds whose SI value is exactly 1. They are spelled out rather than parsed so that an
    // unknown spelling stays nullopt: this table is a list of what is understood, not a laxity.
    // Without them the database's own "1/m" and "m/s" fell back to a factor of 1, which is right for
    // a bare SI compound and therefore invisible. "1/cm" is the one that was visibly wrong: the same
    // optical power written "2.5 1/m" gave a 0.4 m focal length and "0.025 1/cm" gave 40 m, because
    // the prefix could not attach to anything behind the "1/".
    // D (dioptre) is deliberately absent from free-text conversion: it is also the debye, so the
    // general converter keeps rejecting it. SolverEngine handles D only for variables declared as
    // optical power; Equation Lab uses this table and therefore rejects plain D. See docs/LESSONS.md.
    static const char* siCompounds[] = {"1/m", "F/m", "H/m", "V/m", "J·s", "J*s", "m/s", "N/m", "N·m", "N*m",
                                        "V·A", "W·s", "J/K"};
    for (const char* compound : siCompounds)
        if (unit == compound) return 1.0;
    // Both spellings of the micro sign: U+00B5 MICRO SIGN, which every label in this project uses, and
    // U+03BC GREEK SMALL LETTER MU, which the on-screen keypad inserts. They are indistinguishable on
    // screen, and one of them silently reading as 1 turns 500 µm into 500 m.
    static const std::map<std::string, double> prefix = {{"p", 1e-12}, {"n", 1e-9}, {"µ", 1e-6}, {"u", 1e-6}, {"μ", 1e-6}, {"m", 1e-3}, {"c", 1e-2},
                                                          {"k", 1e3}, {"M", 1e6}, {"G", 1e9}, {"T", 1e12}};
    // The prefix in front of `base`, if that is what `unit` is. Prefixes are one character or, for the
    // two mu spellings, two bytes, so this compares whole strings and never a single byte.
    const auto prefixed = [&](const std::string& unitText, const std::string& base) -> std::optional<double> {
        if (unitText.size() <= base.size() || unitText.compare(unitText.size() - base.size(), base.size(), base) != 0)
            return std::nullopt;
        const auto it = prefix.find(unitText.substr(0, unitText.size() - base.size()));
        if (it == prefix.end()) return std::nullopt;
        return it->second;
    };

    // Only reciprocal lengths are supported here: 1/cm means 100 m⁻¹. Do not recurse into
    // arbitrary units (or nested reciprocals); that also bounds the work for user-supplied text.
    if (unit.compare(0, 2, "1/") == 0) {
        const std::string denominator = unit.substr(2);
        if (denominator == "m") return 1.0;
        if (const auto factor = prefixed(denominator, "m")) return 1.0 / *factor;
        return std::nullopt;
    }

    // Mass: the SI unit is the kilogram and it is the one base whose own name carries a prefix, so it
    // takes its own case. A bare "g" is a thousandth of a kilogram; "mg" is a thousandth of that.
    constexpr double kGram = 1e-3;
    if (unit == "kg") return 1.0;
    if (unit == "g") return kGram;
    if (unit.size() > 1 && unit.back() == 'g')
        if (const auto factor = prefixed(unit, "g")) return *factor * kGram;

    // A prefix on a compound applies to its numerator: km/s, pF/m and kV/m are the familiar
    // spellings, not new dimensions. Reciprocal length is handled above (its prefix follows "1/"),
    // so accepting "k1/m" here would only invent a spelling nobody writes.
    for (const char* compound : siCompounds) {
        if (std::string(compound) == "1/m") continue;
        if (const auto factor = prefixed(unit, compound)) return factor;
    }

    for (const char* base : bases)
        if (unit == base) return 1.0;
    for (const char* base : bases)
        if (const auto factor = prefixed(unit, base)) return factor;
    return std::nullopt;
}

} // namespace

std::optional<double> toSI(const std::string& unit) { return convert(unit); }

std::vector<std::string> choicesFor(const std::string& unit) {
    // Keep the declared spelling first: SolverPage selects it when a formula opens, and a formula
    // written against W/m2 does not have its label silently changed to W/m² (or the reverse).
    if (unit == "m") return {"m", "cm", "mm", "µm", "nm", "km"};
    if (unit == "deg") return {"deg", "rad"};
    if (unit == "°") return {"°", "deg", "rad"};
    if (unit == "rad") return {"rad", "deg"};
    if (unit == "D") return {"D", "1/m", "1/cm"};
    if (unit == "1/m") return {"1/m", "1/cm", "1/mm"};
    if (unit == "m/s") return {"m/s", "km/s", "cm/s", "mm/s"};
    if (unit == "Hz") return {"Hz", "kHz", "MHz", "GHz", "THz"};
    if (unit == "T") return {"T", "mT", "µT", "nT"};
    if (unit == "F/m") return {"F/m", "mF/m", "µF/m", "nF/m", "pF/m"};
    if (unit == "H/m") return {"H/m", "mH/m", "µH/m", "nH/m"};
    if (unit == "V/m") return {"V/m", "mV/m", "kV/m", "MV/m"};
    if (unit == "W/m²") return {"W/m²", "kW/m²", "mW/m²", "µW/m²", "nW/m²"};
    if (unit == "W/m2") return {"W/m2", "kW/m2", "mW/m2", "µW/m2", "nW/m2"};
    return {};
}

} // namespace phy104::Units
