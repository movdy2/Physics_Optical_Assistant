// Layering guard: the build implies these boundaries, this test enforces them.
//
// docs/ARCHITECTURE.md records which boundaries the build actually checks. These four it
// does not: phy104_ui inherits Qt6::Sql through phy104_data (which links it PUBLIC), so a
// stray #include <QSqlQuery> in the UI would compile and link; nothing stops src/core from
// including a Qt or data/ header; nothing stops src/data from including a ui/ header, which
// is the one direction that inverts the stack; and nothing stops a page from deciding what
// "the answer" is by writing Report::headline itself. The undefined-symbol error the TODO
// assumed would catch the first does not happen.
//
// A source-level check is the right tool here because it can name the offending file and
// line. A link failure cannot: it reports a mangled symbol three minutes into a build.
//
// No Qt on purpose — this runs in the PHY104_BUILD_GUI=OFF job, so the boundary is checked
// on every push rather than only when the GUI is built.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

int g_failures = 0;
int g_checked = 0;

void fail(const fs::path& file, int line, const std::string& what) {
    ++g_failures;
    std::printf("FAIL: %s:%d  %s\n", file.string().c_str(), line, what.c_str());
}

/// Every tracked source under `dir`, recursively.
std::vector<fs::path> sourcesUnder(const fs::path& dir) {
    std::vector<fs::path> found;
    if (!fs::exists(dir)) return found;
    for (const auto& entry : fs::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file()) continue;
        const auto ext = entry.path().extension();
        if (ext == ".cpp" || ext == ".h" || ext == ".hpp") found.push_back(entry.path());
    }
    return found;
}

/// Reads a file and calls `each` with (line number, line text) for every line, so a failure
/// can point at the exact place instead of at the file.
template <typename Each>
void forEachLine(const fs::path& file, Each&& each) {
    std::ifstream in(file);
    if (!in) {
        std::printf("FAIL: cannot open %s\n", file.string().c_str());
        ++g_failures;
        return;
    }
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        ++g_checked;
        each(number, line);
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: %s <source-root>\n", argv[0]);
        return 2;
    }
    const fs::path root = argv[1];

    // ---- the UI must not touch the database ----
    // `QSql*` is the type name and `sqlite3_*(` the C API. The UI may legitimately mention
    // the file name ("user_data.sqlite3") in a dialog or a backup name, so the pattern is
    // anchored on the API, not on the substring "sqlite".
    const std::regex sqlApi(R"(\bQSql(Database|Query|Error|Record|Field)\b|\bsqlite3_[a-z]+\s*\()");

    for (const auto& file : sourcesUnder(root / "src" / "ui")) {
        forEachLine(file, [&](int line, const std::string& text) {
            if (std::regex_search(text, sqlApi))
                fail(file, line, "the UI names a SQL type or call; reach the store through a src/data interface");
        });
    }

    // ---- the domain layer must not depend on Qt, the UI or the stores ----
    for (const auto& file : sourcesUnder(root / "src" / "core")) {
        forEachLine(file, [&](int line, const std::string& text) {
            if (text.find("#include <Q") != std::string::npos)
                fail(file, line, "src/core must build without Qt; move this to src/data or src/ui");
            if (text.find("#include \"data/") != std::string::npos)
                fail(file, line, "src/core must not depend on src/data");
            if (text.find("#include \"ui/") != std::string::npos)
                fail(file, line, "src/core must not depend on src/ui");
        });
    }

    // ---- the stores must not reach back into the UI ----
    // src/core ← src/data ← src/ui is the documented stack, and phy104_data links phy104_core
    // but never phy104_ui. So `#include "ui/MainWindow.h"` does fail to compile today — but
    // `#include "../ui/MainWindow.h"` does not, because a relative path needs no include
    // directory at all. This is the one direction that inverts the stack, and the linker cannot
    // see it, so the guard has to.
    //
    // A widget type is a second sign of the same inversion: a store that declares one has to
    // include a Qt6::Widgets header to name it.
    const std::regex widgetType(R"(\bQ(Widget|Dialog|MainWindow|PushButton|Label|ComboBox)\b)");
    // Any `#include` whose path reaches a ui/ directory: `ui/X.h`, `../ui/X.h`, `data/../ui/X.h`.
    // The path may hold no `..` at all and still be wrong, so the directory is what is matched.
    const std::regex uiHeader(R"(#\s*include\s*[<\"][^\">]*\bui/)");
    for (const auto& file : sourcesUnder(root / "src" / "data")) {
        forEachLine(file, [&](int line, const std::string& text) {
            // Only an include line can invert the stack; a comment naming ui/ is documentation.
            if (std::regex_search(text, uiHeader))
                fail(file, line, "src/data includes a src/ui header; the stack is core <- data <- ui");
            const auto comment = text.find("//");
            const std::string code = comment == std::string::npos ? text : text.substr(0, comment);
            if (std::regex_search(code, widgetType))
                fail(file, line, "src/data names a widget type; widgets belong to src/ui");
        });
    }

    // ---- the answer belongs to the core, not the page ----
    // `Report::headline` is the one-line result ("θ₂ = 48.5904°"). The core report functions
    // own it; a page may relabel its chart and canvas but must not choose the answer. This
    // guards against a page writing it, which used to be invisible: the registers still filled
    // and the canvas still drew, so only the dashboard and the report came out blank.
    //
    // Two writes in src/ui are legitimate and are why this is not a plain `headline =` search:
    //   - `ReportSection section; section.headline = localized(...)` in ReportPage, which fills
    //     a presentational DTO from a snapshot — it copies the answer, it does not invent one;
    //   - local `QString headline` variables in DashboardPage.
    // So: require the receiver to be exactly `.headline`/`->headline`, and ignore a receiver
    // whose variable is declared `ReportSection` in the same file. Comments are stripped
    // first, so a line that merely documents the rule does not trip it.
    const std::regex headlineWrite(R"((\.|->)\s*headline\s*(\+?=))");
    const std::regex reportSectionVar(R"((ReportSection)\s+([A-Za-z_][A-Za-z0-9_]*)\s*[;=])");
    for (const auto& file : sourcesUnder(root / "src" / "ui")) {
        // Variables of type ReportSection in this file: writing their headline is a copy.
        std::set<std::string> dtoNames;
        forEachLine(file, [&](int, const std::string& text) {
            for (auto it = std::sregex_iterator(text.begin(), text.end(), reportSectionVar);
                 it != std::sregex_iterator(); ++it)
                dtoNames.insert((*it)[2].str());
        });
        forEachLine(file, [&](int line, const std::string& text) {
            // Strip // comments so documentation of the rule is not mistaken for a violation.
            const auto comment = text.rfind("//");
            const std::string code = comment == std::string::npos ? text : text.substr(0, comment);
            if (!std::regex_search(code, headlineWrite)) return;
            for (const auto& name : dtoNames) {
                const std::regex dtoWrite("\\b" + name + R"(\s*(\.|->)\s*headline)");
                if (std::regex_search(code, dtoWrite)) return;      // a copy into the report DTO
            }
            fail(file, line, "a page writes Report::headline; the core report function owns the answer");
        });
    }

    if (g_failures == 0) std::printf("Layering holds (%d lines checked).\n", g_checked);
    else std::printf("%d layering violation(s).\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
