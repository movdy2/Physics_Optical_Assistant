#include "XlsWriter.h"

#include "NumberFormat.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>

namespace phy104 {
namespace {

/// The same contract as the CSV cells: a spreadsheet number must not depend on LC_NUMERIC.
std::string number(double value) {
    return NumberFormat::general(value, 15);
}

bool isBlank(char ch) { return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\f' || ch == '\v'; }

/// The name Excel accepts for one sheet: no : \ / ? * [ ], no leading or trailing apostrophe or
/// white space, at most 31 characters, and never empty.
std::string safeSheetName(const std::string& requested) {
    std::string name = requested;
    for (char& ch : name)
        if (ch == ':' || ch == '\\' || ch == '/' || ch == '?' || ch == '*' || ch == '[' || ch == ']') ch = '_';
    const auto atEdge = [](char ch) { return isBlank(ch) || ch == '\''; };
    std::size_t first = 0, last = name.size();
    while (first < last && atEdge(name[first])) ++first;
    while (last > first && atEdge(name[last - 1])) --last;
    name = name.substr(first, last - first);
    if (name.size() > 31) name.resize(31);
    while (!name.empty() && atEdge(name.back())) name.pop_back();   // the cut can leave one behind
    return name.empty() ? "Sheet" : name;
}

/// A sheet name that no other sheet of the workbook uses. Excel compares names case-insensitively
/// and refuses to open a workbook that has two sheets with the same name.
std::string uniqueSheetName(const std::string& requested, std::set<std::string>& used) {
    const auto key = [](std::string name) {
        for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return name;
    };
    const std::string base = safeSheetName(requested);
    if (used.insert(key(base)).second) return base;
    for (int n = 2;; ++n) {
        const std::string suffix = " (" + std::to_string(n) + ")";
        const std::string name = base.substr(0, 31 - suffix.size()) + suffix;
        if (used.insert(key(name)).second) return name;
    }
}

std::string sheetXml(const SpreadsheetSheet& sheet, const std::string& name) {
    std::size_t columns = 0;
    for (const auto& row : sheet.rows) columns = std::max(columns, row.size());
    columns = std::max<std::size_t>(columns, 1);

    std::string xml = std::string("<Worksheet ss:Name=\"") + XlsWriter::xmlEscape(name) + "\"><Table ss:ExpandedColumnCount=\"" +
                      std::to_string(columns) + std::string("\" ss:ExpandedRowCount=\"") + std::to_string(sheet.rows.size()) + "\" x:FullColumns=\"1\" x:FullRows=\"1\">";
    for (const auto& row : sheet.rows) {
        xml += "<Row>";
        for (const SpreadsheetCell& cell : row) {
            const std::string style = cell.bold ? " ss:StyleID=\"Header\"" : "";
            if (const auto* text = std::get_if<std::string>(&cell.value)) {
                xml += std::string("<Cell") + style + "><Data ss:Type=\"String\" xml:space=\"preserve\">" +
                       XlsWriter::xmlEscape(*text) + "</Data></Cell>";
            } else if (const auto* value = std::get_if<double>(&cell.value)) {
                if (std::isfinite(*value)) {
                    xml += std::string("<Cell") + style + std::string("><Data ss:Type=\"Number\">") + number(*value) + "</Data></Cell>";
                } else {
                    xml += std::string("<Cell") + style + "><Data ss:Type=\"String\">n/a</Data></Cell>";
                }
            } else {
                xml += "<Cell/>";
            }
        }
        xml += "</Row>";
    }
    xml += "</Table></Worksheet>";
    return xml;
}

} // namespace

std::string XlsWriter::xmlEscape(const std::string& text) {
    std::string escaped;
    escaped.reserve(text.size());
    for (const unsigned char ch : text) {
        switch (ch) {
        case '&': escaped += "&amp;"; break;
        case '<': escaped += "&lt;"; break;
        case '>': escaped += "&gt;"; break;
        case '"': escaped += "&quot;"; break;
        default:
            // XML 1.0 cannot contain most C0 control characters.
            if (ch >= 0x20 || ch == '\t' || ch == '\n' || ch == '\r') escaped.push_back(static_cast<char>(ch));
            break;
        }
    }
    return escaped;
}

std::vector<std::uint8_t> XlsWriter::build(const std::vector<SpreadsheetSheet>& sheets) {
    std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<?mso-application progid=\"Excel.Sheet\"?>\n"
                      "<Workbook xmlns=\"urn:schemas-microsoft-com:office:spreadsheet\" "
                      "xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                      "xmlns:x=\"urn:schemas-microsoft-com:office:excel\" "
                      "xmlns:ss=\"urn:schemas-microsoft-com:office:spreadsheet\" "
                      "xmlns:html=\"http://www.w3.org/TR/REC-html40\">"
                      "<DocumentProperties xmlns=\"urn:schemas-microsoft-com:office:office\">"
                      "<Author>PHY104 Optical Assistant</Author><Version>1.0</Version></DocumentProperties>"
                      "<Styles>"
                      "<Style ss:ID=\"Default\" ss:Name=\"Normal\"><Alignment ss:Vertical=\"Bottom\"/>"
                      "<Font ss:FontName=\"Calibri\" ss:Size=\"11\"/><Interior/><NumberFormat/><Protection/></Style>"
                      "<Style ss:ID=\"Header\"><Font ss:Bold=\"1\"/><Interior ss:Color=\"#F2C879\" ss:Pattern=\"Solid\"/>"
                      "<Alignment ss:Vertical=\"Center\" ss:WrapText=\"1\"/></Style>"
                      "</Styles>";

    const std::vector<SpreadsheetSheet> fallback{{"Empty", {{SpreadsheetCell("Nothing selected")}}}};
    const auto& outputSheets = sheets.empty() ? fallback : sheets;
    std::set<std::string> used;
    for (const SpreadsheetSheet& sheet : outputSheets) xml += sheetXml(sheet, uniqueSheetName(sheet.name, used));
    xml += "</Workbook>";

    return {xml.begin(), xml.end()};
}

} // namespace phy104
