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

bool spreadsheetFormulaLike(const std::string& value) {
    // Spreadsheet programs may evaluate a cell whose first non-whitespace character is one of
    // these operators. Numeric measurements bypass this string path and remain numeric cells.
    const auto first = std::find_if_not(value.begin(), value.end(), [](char raw) {
        const auto c = static_cast<unsigned char>(raw);
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
    });
    return first != value.end() && (*first == '=' || *first == '+' || *first == '-' || *first == '@');
}

std::string csvField(const std::string& value) {
    // CSV quoting alone does not stop Excel-like programs from evaluating formulas. Prefix an
    // apostrophe for text cells only; numeric samples use NumberFormat directly below.
    const std::string safe = spreadsheetFormulaLike(value) ? "'" + value : value;
    if (safe.find_first_of(",\"\r\n") == std::string::npos) return safe;
    std::string out = "\"";
    for (char c : safe) { if (c == '"') out += '"'; out += c; }
    return out + "\"";
}

std::string csvMetadataValue(const std::string& value) {
    // Metadata is a one-record comment line, not a multi-line CSV cell. Make control characters
    // visible and reversible, and escape backslashes first so a literal "\\n" stays distinct.
    std::string escaped;
    escaped.reserve(value.size());
    for (char c : value) {
        switch (c) {
        case '\\': escaped += "\\\\"; break;
        case '\r': escaped += "\\r"; break;
        case '\n': escaped += "\\n"; break;
        case '\t': escaped += "\\t"; break;
        default: escaped += c; break;
        }
    }
    return escaped;
}

void appendCsvMetadata(std::string& out, const std::string& key, const std::string& value) {
    // Quote the complete comment record when it contains a CSV delimiter or quote, not just its
    // value (RFC 4180 recognizes quotes only at the start of a field). This keeps metadata in one
    // cell for ordinary CSV readers while retaining the familiar leading '# ' marker.
    out += csvField("# " + csvMetadataValue(key) + ": " + csvMetadataValue(value));
    out.push_back('\n');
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
    if (!series.name.empty()) appendCsvMetadata(out, "PHY104 series", series.name);
    if (!series.description.empty()) appendCsvMetadata(out, "Description", series.description);
    if (!series.note.empty()) appendCsvMetadata(out, "Note", series.note);
    for (const auto& [name, value] : series.analysis) appendCsvMetadata(out, name, value);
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
