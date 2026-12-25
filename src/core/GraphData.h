#pragma once
#include "ExperimentReports.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace phy104 {

/// One plottable series extracted from a DataSeries table: points plus aligned
/// per-point 1σ uncertainties (0 = no bar for that point).
struct XySeries {
    std::vector<std::pair<double, double>> points;
    std::vector<double> xUncertainties;
    std::vector<double> yUncertainties;
};

/// Finds the 1σ column belonging to `valueColumn` (e.g. "σ θ₂ (°)" for "θ₂ (°)", or
/// "σ(y) (mm)" for "measured y (mm)"). Matching is by quantity name, ignoring the unit
/// suffix; returns std::nullopt when no sigma column matches.
std::optional<int> uncertaintyColumnFor(const std::vector<std::string>& headers, int valueColumn);

/// Extracts (x, y) points from `series` using the given column indexes (-1 = no sigma).
/// Rows whose x or y is missing or non-finite are skipped. Sigma values are clamped to
/// >= 0; a missing or non-finite sigma becomes 0 (no bar).
XySeries extractSeries(const DataSeries& series, int xColumn, int yColumn,
                       int xSigmaColumn = -1, int ySigmaColumn = -1);

/// Parses custom-entered points: one "x y" point per line, values separated by
/// whitespace, commas or semicolons. Blank lines and '#' comments are skipped.
/// On success returns true and fills `points`; on the first malformed line returns
/// false and sets `error` to a human-readable message with the 1-based line number.
bool parseCustomPoints(const std::string& text, std::vector<std::pair<double, double>>& points,
                       std::string& error);

} // namespace phy104
