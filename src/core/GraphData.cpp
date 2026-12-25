#include "GraphData.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace phy104 {
namespace {

constexpr const char* kSigmaPrefix = "σ"; // U+03C3 in UTF-8

std::string trimmed(const std::string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

/// "measured y (mm)" -> "measured y"; "sin θ₁" -> "sin θ₁".
std::string namePart(const std::string& header) {
    if (!header.empty() && header.back() == ')') {
        const auto open = header.rfind(" (");
        if (open != std::string::npos) return header.substr(0, open);
    }
    return header;
}

bool isWordBoundaryBefore(const std::string& s, std::size_t pos) {
    if (pos == 0) return true;
    const char c = s[pos - 1];
    return c == ' ' || c == '(' || c == '_';
}

bool isWordBoundaryAfter(const std::string& s, std::size_t pos) {
    if (pos >= s.size()) return true;
    const char c = s[pos];
    return c == ' ' || c == ')' || c == '(' || c == ',';
}

/// True when `token` occurs in `text` as a standalone word ("y" in "measured y (mm)").
bool containsWord(const std::string& text, const std::string& token) {
    if (token.empty()) return false;
    for (std::size_t pos = text.find(token); pos != std::string::npos; pos = text.find(token, pos + 1)) {
        if (isWordBoundaryBefore(text, pos) && isWordBoundaryAfter(text, pos + token.size())) return true;
    }
    return false;
}

double cellOr(const std::vector<double>& row, int column) {
    if (column < 0 || static_cast<std::size_t>(column) >= row.size()) return kNaN;
    return row[static_cast<std::size_t>(column)];
}

double sigmaOrZero(const std::vector<double>& row, int column) {
    const double v = cellOr(row, column);
    if (!std::isfinite(v) || v < 0.0) return 0.0;
    return v;
}

bool parseNumber(const std::string& token, double& value) {
    try {
        std::size_t consumed = 0;
        value = std::stod(token, &consumed);
        return consumed == token.size() && std::isfinite(value);
    } catch (...) {
        return false;
    }
}

} // namespace

std::optional<int> uncertaintyColumnFor(const std::vector<std::string>& headers, int valueColumn) {
    if (valueColumn < 0 || static_cast<std::size_t>(valueColumn) >= headers.size()) return std::nullopt;
    const std::string& value = headers[static_cast<std::size_t>(valueColumn)];
    const std::string valueName = namePart(value);

    for (int i = 0; i < static_cast<int>(headers.size()); ++i) {
        if (i == valueColumn) continue;
        const std::string& candidate = headers[static_cast<std::size_t>(i)];
        const std::string prefix = kSigmaPrefix;
        if (candidate.rfind(prefix, 0) != 0) continue;
        const std::string rest = trimmed(candidate.substr(prefix.size()));
        if (rest.empty()) continue;

        if (rest == value) return i;                       // "σ θ₂ (°)" for "θ₂ (°)"
        const std::string restName = namePart(rest);
        if (restName == valueName) return i;               // same quantity, other unit text
        if (!restName.empty() && restName.front() == '(') {
            // "σ(y) (mm)": the quantity is the token in parentheses.
            const auto close = restName.find(')');
            if (close != std::string::npos) {
                const std::string token = restName.substr(1, close - 1);
                if (token == valueName || containsWord(valueName, token)) return i;
            }
        }
        // "σ sin θ" reserved for the value "sin θ (+ unit)": rest is a prefix of the name.
        if (valueName.size() > restName.size() && valueName.rfind(restName, 0) == 0 &&
            valueName[restName.size()] == ' ')
            return i;
    }
    return std::nullopt;
}

XySeries extractSeries(const DataSeries& series, int xColumn, int yColumn,
                       int xSigmaColumn, int ySigmaColumn) {
    XySeries out;
    for (const auto& row : series.rows) {
        const double x = cellOr(row, xColumn);
        const double y = cellOr(row, yColumn);
        if (!std::isfinite(x) || !std::isfinite(y)) continue;
        out.points.emplace_back(x, y);
        out.xUncertainties.push_back(sigmaOrZero(row, xSigmaColumn));
        out.yUncertainties.push_back(sigmaOrZero(row, ySigmaColumn));
    }
    return out;
}

bool parseCustomPoints(const std::string& text, std::vector<std::pair<double, double>>& points,
                       std::string& error) {
    points.clear();
    error.clear();
    std::istringstream input(text);
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        const auto comment = line.find('#');
        if (comment != std::string::npos) line.erase(comment);
        std::string spaced;
        spaced.reserve(line.size() + 1);
        for (char c : line) spaced += (c == ',' || c == ';' || c == '\t') ? ' ' : c;
        std::istringstream tokens(spaced);
        std::vector<std::string> parts;
        for (std::string part; tokens >> part;) parts.push_back(part);
        if (parts.empty()) continue;
        double x = 0.0, y = 0.0;
        if (parts.size() != 2 || !parseNumber(parts[0], x) || !parseNumber(parts[1], y)) {
            error = "Line " + std::to_string(lineNumber) + ": expected two numbers (x y).";
            points.clear();
            return false;
        }
        points.emplace_back(x, y);
    }
    return true;
}

} // namespace phy104
