#!/usr/bin/env lua
-- Regression tests for tools/architecture_metrics.lua.
--
-- Usage: lua tests/test_architecture_metrics.lua [--root DIR]
-- Exercises the scanner with synthetic C++ and measures the real tracked source tree without
-- pinning changing source totals to a stale golden value.

assert(os.setlocale("C"), "cannot set a stable C locale")

local failures, checks = 0, 0
local function check(condition, message)
    checks = checks + 1
    if not condition then
        failures = failures + 1
        io.write("FAIL: ", message, "\n")
    end
end

local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    source = source:gsub("\\", "/")
    return source:match("^(.*)/[^/]*$") or "."
end

local root = script_directory() .. "/.."
local arguments = { ... }
for index = 1, #arguments do
    if arguments[index] == "--root" and arguments[index + 1] then root = arguments[index + 1] end
end

local chunk, load_error = loadfile(root .. "/tools/architecture_metrics.lua")
check(chunk ~= nil, "the Lua metrics tool loads: " .. tostring(load_error))
if not chunk then os.exit(1) end
local loaded, metrics = pcall(chunk, "module")
check(loaded and type(metrics) == "table", "the metrics tool loads in test mode: " .. tostring(metrics))
if not (loaded and type(metrics) == "table") then os.exit(1) end

-- The port preserves newline-count semantics, including universal-newline files.
check(metrics.line_count("one\ntwo\n") == 2, "a trailing newline counts as a line delimiter")
check(metrics.line_count("one\ntwo") == 1, "a final unterminated line adds no delimiter")
check(metrics.line_count("one\r\ntwo\r") == 2, "CRLF and lone CR normalize like text-mode reads")

-- Comments, ordinary and character literals, and C++ raw strings must not affect brace matching.
local sample = [==[
void Sample::Sample() {
    const char *text = "string } { // ignored";
    const char quote = '\'';
    const char *raw = u8R"tag({ } /* } // " )tag";
    // comment }
    /* comment { */
    if (enabled) {
        run();
    }
}
]==]
local masked = metrics.mask_cpp(sample)
check(#masked == #sample, "masking preserves byte positions for brace and line indices")
check(metrics.line_count(masked) == metrics.line_count(sample), "masking preserves all newlines")
check(masked:find("Sample::Sample", 1, true) ~= nil, "code identifiers remain visible")
check(masked:find("ignored", 1, true) == nil, "literal and comment contents are blanked")
local sample_ok, sample_lines = pcall(metrics.constructor_lines_from_text, sample, "Sample", "fixture.cpp")
check(sample_ok and sample_lines == 8,
      "nested braces and comment/literal braces yield the expected nonblank constructor lines")

-- Each standard C++ raw-string encoding is recognized, including an empty delimiter.
local raw_prefixes = { "R", "u8R", "uR", "UR", "LR" }
for _, prefix in ipairs(raw_prefixes) do
    local fixture = "void Raw::Raw() { const char *s = " .. prefix .. '\"tag({ })tag\"; }\n'
    local ok, count = pcall(metrics.constructor_lines_from_text, fixture, "Raw", "raw.cpp")
    check(ok and count == 1, "raw-string prefix " .. prefix .. " does not expose its braces")
end
local empty_delimiter = 'void Raw::Raw() { const char *s = R"({ })"; }\n'
local empty_ok, empty_count = pcall(metrics.constructor_lines_from_text, empty_delimiter, "Raw", "raw.cpp")
check(empty_ok and empty_count == 1, "an empty raw-string delimiter is handled")

local decoy = [==[
// Ghost::Ghost() { }
const char *text = "Ghost::Ghost() { }";
void Ghost::Ghost() {
    run();
}
]==]
local decoy_ok, decoy_count = pcall(metrics.constructor_lines_from_text, decoy, "Ghost", "decoy.cpp")
check(decoy_ok and decoy_count == 3, "comment and string lookalikes are not treated as constructors")

local missing_ok, missing_error = pcall(metrics.constructor_lines_from_text,
                                       "void Existing::Existing() {}", "Absent", "fixture.cpp")
check(not missing_ok and tostring(missing_error):find("constructor not found", 1, true) ~= nil,
      "a missing constructor fails with a useful diagnostic")
local body_ok, body_error = pcall(metrics.constructor_lines_from_text,
                                  "void Bodyless::Bodyless();", "Bodyless", "fixture.cpp")
check(not body_ok and tostring(body_error):find("constructor body not found", 1, true) ~= nil,
      "a declaration without a body fails explicitly")
local unbalanced_ok, unbalanced_error = pcall(metrics.constructor_lines_from_text,
                                              "void Broken::Broken() { if (true) {", "Broken", "fixture.cpp")
check(not unbalanced_ok and tostring(unbalanced_error):find("unbalanced constructor body", 1, true) ~= nil,
      "an unbalanced body fails explicitly")

local fake_ok, fake_paths = pcall(metrics.tracked_sources, root, "src/core", function(actual_root, directory)
    check(actual_root == root and directory == "src/core", "tracked-file queries receive the selected root and directory")
    return "src/core/One.cpp\nsrc/core/name with spaces.hpp\n"
end)
check(fake_ok and #fake_paths == 2 and fake_paths[2] == "src/core/name with spaces.hpp",
      "tracked file names are read in order without trimming spaces")
local git_ok, git_error = pcall(metrics.tracked_sources, root, "src/core", function()
    return nil, "simulated git failure"
end)
check(not git_ok and tostring(git_error):find("simulated git failure", 1, true) ~= nil,
      "a failed tracked-file query cannot silently report zero sources")

-- Integration: query Git and read the current checkout exactly as the command-line report does.
local measured_ok, report = pcall(metrics.measure, root)
check(measured_ok, "the current tracked source tree can be measured: " .. tostring(report))
if measured_ok then
    check(#report.directories == 3, "all three documented source layers are reported")
    local expected_directories = { "src/core", "src/data", "src/ui" }
    for index, directory in ipairs(expected_directories) do
        local measured = report.directories[index]
        check(measured.directory == directory and measured.sources > 0 and measured.lines > 0,
              directory .. " has tracked sources and a positive line count")
    end
    check(#report.families == 2, "both experiment-page families are reported")
    local expected_pages = { 5, 7 }
    for index, family in ipairs(report.families) do
        local sum = 0
        for _, page in ipairs(family.pages) do
            check(page.lines > 0, page.name .. " has a measurable constructor")
            sum = sum + page.lines
        end
        check(#family.pages == expected_pages[index] and sum == family.total and
              family.average == family.total / #family.pages,
              family.label .. " totals and per-page average agree with the page list")
    end
end

if failures > 0 then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
io.write("Architecture metrics hold (", checks, " checks)\n")
