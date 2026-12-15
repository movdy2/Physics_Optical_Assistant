#include "DataExport.h"

#include "NumberFormat.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace phy104::DataExport {
namespace {

/// A cell of a CSV or XLS table. It has to be locale-independent: `printf` would write "1,2345"
/// under a comma-decimal locale, and the comma is the CSV field separator, so the value would
/// come back as two cells (or as a quoted string) and every round trip would break.
/// NumberFormat::general is std::to_chars, which is independent of the global locale.
std::string full(double v) {
    return NumberFormat::general(v, 10);
}

std::string csvField(const std::string& s) {
    if (s.find_first_of(",\"\r\n") == std::string::npos) return s;   // a bare carriage return ends a record as well
    std::string out = "\"";
    for (char c : s) { if (c == '"') out += '"'; out += c; }
    return out + "\"";
}

std::string seriesPrefix(const DataSeries& s) {
    const auto cut = s.id.find('_');
    std::string base = cut == std::string::npos ? s.id : s.id.substr(0, cut);
    return base.empty() ? "series" : base;
}

/// The snapshots of the session in the order the workbook lists them: the twelve experiments of the
/// app first, in the order of their pages, then every other snapshot the session holds. A name that
/// is not in the list (an experiment added to the app later, say) is exported as well.
std::vector<const Snapshot*> orderedSnapshots(const SessionLog& log) {
    static constexpr std::array<const char*, 12> appExperiments{
        "Refraction & TIR", "Lenses & Mirrors", "Prisms", "Wave Interference", "Polarization (Malus & Brewster)",
        "Single-Slit Diffraction", "Diffraction Grating", "Thin-Film Interference", "Michelson Interferometry",
        "Newton's Rings", "Thick Lens & Aberration", "Spherical Surface Refraction"
    };
    std::vector<const Snapshot*> out;
    for (const char* name : appExperiments)
        if (const Snapshot* snap = log.snapshot(name)) out.push_back(snap);
    for (const auto& [name, snap] : log.snapshots())
        if (std::find(appExperiments.begin(), appExperiments.end(), name) == appExperiments.end()) out.push_back(&snap);
    return out;
}

} // namespace

std::string toCsv(const DataSeries& series) {
    std::string out;
    if (!series.name.empty()) out += std::string("# PHY104 series: ") + series.name + "\n";
    if (!series.description.empty()) out += std::string("# Description: ") + series.description + "\n";
    if (!series.note.empty()) out += std::string("# Note: ") + series.note + "\n";
    for (const auto& [name, value] : series.analysis) out += std::string("# ") + name + std::string(": ") + value + "\n";
    for (std::size_t i = 0; i < series.headers.size(); ++i) {
        if (i) out.push_back(',');
        out += csvField(series.headers[i]);
    }
    out.push_back('\n');
    for (const auto& row : series.rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i) out.push_back(',');
            if (std::isfinite(row[i])) out += full(row[i]);
        }
        out.push_back('\n');
    }
    return out;
}

std::vector<SpreadsheetSheet> workbookSheets(const SessionLog& log, const DataSeries& series, const ExportOptions& opt) {
    std::vector<SpreadsheetSheet> sheets;
    const std::vector<const Snapshot*> snapshots = orderedSnapshots(log);

    if (opt.parameters) {
        SpreadsheetSheet s{"Parameters", {}};
        s.rows.push_back({SpreadsheetCell("Experiment", true), SpreadsheetCell("Parameter", true), SpreadsheetCell("Value", true)});
        for (const Snapshot* snap : snapshots)
            for (const auto& [key, value] : snap->parameters)
                s.rows.push_back({SpreadsheetCell(snap->experiment), SpreadsheetCell(key), SpreadsheetCell(value)});
        sheets.push_back(std::move(s));
    }
    if (opt.steps) {
        SpreadsheetSheet s{"Steps", {}};
        s.rows.push_back({SpreadsheetCell("Experiment", true), SpreadsheetCell("Register", true), SpreadsheetCell("Line", true)});
        for (const Snapshot* snap : snapshots) {
            for (const auto& reg : snap->registers) {
                for (const auto& line : reg.lines) s.rows.push_back({SpreadsheetCell(snap->experiment), SpreadsheetCell(reg.title), SpreadsheetCell(line)});
                if (!reg.resultValue.empty())
                    s.rows.push_back({SpreadsheetCell(snap->experiment), SpreadsheetCell(reg.title), SpreadsheetCell(reg.resultLabel + std::string(" = ") + reg.resultValue)});
                for (const auto& line : reg.extraLines)
                    s.rows.push_back({SpreadsheetCell(snap->experiment), SpreadsheetCell(reg.title), SpreadsheetCell(line)});
            }
        }
        sheets.push_back(std::move(s));
    }
    if (opt.measurements) {
        SpreadsheetSheet s{"Measurements", {}};
        std::vector<SpreadsheetCell> header;
        for (const auto& h : series.headers) header.emplace_back(h, true);
        s.rows.push_back(header);
        for (const auto& row : series.rows) {
            std::vector<SpreadsheetCell> cells;
            for (double v : row) cells.emplace_back(v);
            s.rows.push_back(cells);
        }
        sheets.push_back(std::move(s));
    }
    if (opt.measurements && !series.analysis.empty()) {
        SpreadsheetSheet s{"Analysis", {}};
        s.rows.push_back({SpreadsheetCell("Quantity", true), SpreadsheetCell("Value / method", true)});
        for (const auto& [name, value] : series.analysis)
            s.rows.push_back({SpreadsheetCell(name), SpreadsheetCell(value)});
        sheets.push_back(std::move(s));
    }
    if (opt.notes) {
        SpreadsheetSheet s{"Notes", {}};
        s.rows.push_back({SpreadsheetCell("Session notes", true)});
        std::string line;
        for (char c : log.notes() + "\n") {
            if (c == '\n') { s.rows.push_back({SpreadsheetCell(line)}); line.clear(); } else line += c;
        }
        sheets.push_back(std::move(s));
    }
    return sheets;
}

std::vector<std::uint8_t> buildWorkbook(const SessionLog& log, const DataSeries& series, const ExportOptions& opt) {
    auto sheets = workbookSheets(log, series, opt);
    if (sheets.empty()) sheets.push_back({"Empty", {{SpreadsheetCell("Nothing selected")}}});
    return XlsWriter::build(sheets);
}

std::string describeWorkbook(const SessionLog& log, const DataSeries& series, const ExportOptions& opt) {
    const auto sheets = workbookSheets(log, series, opt);
    const auto bytes = XlsWriter::build(sheets).size();   // once: buildWorkbook() would lay the sheets out a second time
    // "1.5 KB" - a display string, but it is built in src/core, which stays locale-independent so
    // that one rule covers everything this layer prints.
    const std::string size = NumberFormat::fixed(static_cast<double>(bytes) / 1024.0, 1) + " KB";
    return std::to_string(sheets.size()) + std::string(" sheets · ") + std::to_string(series.rows.size()) + std::string(" measurements · ") + size + " estimated";
}

std::string suggestedFileName(const DataSeries& series, const std::string& extension) {
    return std::string("PHY104_") + seriesPrefix(series) + extension;
}

} // namespace phy104::DataExport
