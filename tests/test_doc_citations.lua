#!/usr/bin/env lua
-- Regression tests for the symbol/group and commit grammar of tools/verify_doc_citations.lua.
--
-- Usage:
--   test_doc_citations.lua [--root DIR]
--
-- The tool is loaded as a module, as read_sqlite_meta.lua's test loads that reader: both grammars
-- run in-process on Lua 5.1 through 5.4 without shelling out through two different command
-- interpreters. check_document accepts an in-memory file tree, and repository_commits accepts a
-- fake git runner for shallow and malformed responses; the final history check exercises the real
-- git command construction in this checkout.

assert(os.setlocale("C"), "cannot set a stable C locale")

local failure_count, checks = 0, 0
local function check(condition, message)
    checks = checks + 1
    if not condition then
        failure_count = failure_count + 1
        io.write("FAIL: ", message, "\n")
    end
end

local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    return source:match("^(.*)[/\\][^/\\]*$") or "."
end

local arguments = { ... }
local root = script_directory() .. "/.."
for index = 1, #arguments do
    if arguments[index] == "--root" and arguments[index + 1] then root = arguments[index + 1] end
end

local chunk, load_error = loadfile(root .. "/tools/verify_doc_citations.lua")
check(chunk ~= nil, "the citation guard loads: " .. tostring(load_error))
if not chunk then os.exit(1) end
local ok, guard = pcall(chunk, "module")
check(ok and type(guard) == "table", "the citation guard loads as a module: " .. tostring(guard))
if not (ok and type(guard) == "table") then os.exit(1) end
check(guard.SHALLOW_EXIT == 77, "shallow history uses CTest's skip return code 77")
check(type(guard.pairs_in) == "function" and type(guard.check_document) == "function",
      "the symbol-group parser and document checker are available for in-process tests")

-- ------------------------------------------------------------------ symbol groups and line lists

local group = guard.pairs_in(
    "`First`, `Second`, and `Third` (`src/core/Group.h:10, 20, 30`)")
check(#group == 1, "an Oxford-comma group is one citation rather than a last-symbol-only pair")
if #group == 1 then
    local pair = group[1]
    local expected_symbols = { "First", "Second", "Third" }
    local expected_lines = { 10, 20, 30 }
    check(pair.error == nil and #pair.symbols == 3 and #pair.assignments == 3,
          "an ordered three-symbol group has three attributable assignments")
    for index = 1, 3 do
        check(pair.symbols[index] == expected_symbols[index] and
              pair.assignments[index] ~= nil and
              pair.assignments[index].symbol == expected_symbols[index] and
              pair.assignments[index].line == expected_lines[index],
              "group position " .. index .. " maps its symbol to the line at the same position")
    end
end

local shared = guard.pairs_in("`First` & `Second` (`src/core/Group.h:10`)")
check(#shared == 1 and shared[1].error == nil and #shared[1].assignments == 2 and
      shared[1].assignments[1].line == 10 and shared[1].assignments[2].line == 10,
      "several symbols on one cited line are each checked on that line")

local context = guard.pairs_in("`First` (`src/core/Group.h:10, 20`)")
check(#context == 1 and context[1].error == nil and #context[1].lines == 2 and
      #context[1].assignments == 1 and context[1].assignments[1].line == 10,
      "one symbol with context lines keeps one name check and retains every line for ranging")

local connectors = {
    { "`First`, `Second` (`src/core/Group.h:1, 2`)", 2 },
    { "`First` and `Second` (`src/core/Group.h:1, 2`)", 2 },
    { "`First` or `Second` (`src/core/Group.h:1, 2`)", 2 },
    { "`First`, and `Second` (`src/core/Group.h:1, 2`)", 2 },
    { "`First`,\r\n`Second`, and\r\n`Third`\r\n(`src/core/Group.h:1, 2, 3`)", 3 },
}
for index, case in ipairs(connectors) do
    local parsed = guard.pairs_in(case[1])
    check(#parsed == 1 and parsed[1].error == nil and #parsed[1].assignments == case[2],
          "group connector and whitespace form " .. index .. " parses completely")
end

local qualified = guard.pairs_in(
    "`Example::First` and `Example::Second` (`src/core/Group.h:1, 2`)")
check(#qualified == 1 and qualified[1].symbols[1] == "Example::First" and
      qualified[1].symbols[2] == "Example::Second",
      "C++ scope qualifiers remain part of each cited symbol")

local separate_prose = guard.pairs_in(
    "`First` differs from `Second` (`src/core/Group.h:2`)")
check(#separate_prose == 1 and #separate_prose[1].symbols == 1 and
      separate_prose[1].symbols[1] == "Second",
      "arbitrary prose between code spans does not turn them into a group")

local not_pairs = {
    "`QSettings` (`PHY104/PHY104OpticalAssistant`)",
    "``First`` (`src/core/Group.h:1`)",
    "`123` (`src/core/Group.h:1`)",
    "`First` (`path:word`)",
}
for _, text in ipairs(not_pairs) do
    check(#guard.pairs_in(text) == 0, "non-citation code span stays out of the pair grammar: " .. text)
end

local mismatch = guard.pairs_in("`First` and `Second` (`src/core/Group.h:1, 2, 3`)")
check(#mismatch == 1 and mismatch[1].error ~= nil and #mismatch[1].assignments == 0,
      "an unattributable symbol/line count mismatch is retained as an explicit error")

for _, inner in ipairs({
    "src/core/Group.h:1,", "src/core/Group.h:1,   ", ":1,,2", ":1, two", ":1 2",
}) do
    local malformed = guard.pairs_in("`First` (`" .. inner .. "`)")
    check(#malformed == 1 and malformed[1].error ~= nil,
          "a malformed line list fails closed instead of silently dropping numbers: " .. inner)
end

-- Exercise the actual path, range, inheritance and name checks against an in-memory tree. The
-- comment-only line is deliberate: the old checker accepted a stale second line when the last
-- symbol appeared in a comment on the first line.
local fixture_files = {
    ["src/core/Group.h"] = table.concat({
        "struct First {};",                   -- 1
        "struct Second {};",                  -- 2
        "struct Third {};",                   -- 3
        "struct Unrelated {};",               -- 4
        "// First Second Third",              -- 5
        "Example::QualifiedFirst first;",      -- 6
        "Example::QualifiedSecond second;",    -- 7
    }, "\n") .. "\n",
    ["src/core/Stale.h"] =
        "struct First {}; // mentions Second only here\nstruct Unrelated {};\n",
    ["src/core/Other.h"] = "struct Other {};\n",
    ["Group.h"] = "struct First {};\n",
}
local function check_fixture(body)
    local failures = {}
    local state = { checked = 0 }
    guard.check_document(".", "docs/fixture.md", body, true, failures, state, {
        exists = function(target) return fixture_files[target] ~= nil end,
        read = function(target) return fixture_files[target] end,
    })
    return failures, state
end
local function failure_mentions(failures, fragment)
    for _, failure in ipairs(failures) do
        if failure:find(fragment, 1, true) then return true end
    end
    return false
end

local failures, state = check_fixture(
    "`First`, `Second` and `Third` (`src/core/Group.h:1, 2, 3`)")
check(#failures == 0 and state.checked == 4,
      "a valid ordered group passes one path check and all three individual name checks")

failures, state = check_fixture(
    "`First`, `Second` and `Third` (`src/core/Group.h:1, 3, 2`)")
check(#failures == 2 and failure_mentions(failures, "`Second` cited at src/core/Group.h:3") and
      failure_mentions(failures, "`Third` cited at src/core/Group.h:2"),
      "swapped group lines report both symbols against their own wrong lines")

failures, state = check_fixture("`First` and `Second` (`src/core/Stale.h:1, 2`)")
check(#failures == 1 and failure_mentions(failures, "`Second` cited at src/core/Stale.h:2"),
      "a symbol in a first-line comment cannot hide its stale second-line citation")

failures, state = check_fixture("`First`, `Second` and `Third` (`src/core/Group.h:5`)")
check(#failures == 0 and state.checked == 4,
      "a genuinely shared line is checked for every symbol in the group")
failures, state = check_fixture("`First` and `Second` (`src/core/Group.h:1`)")
check(#failures == 1 and failure_mentions(failures, "`Second` cited at src/core/Group.h:1"),
      "a shared-line claim fails when one of its symbols is absent")

failures, state = check_fixture("`First` (`src/core/Group.h:1, 3`)")
check(#failures == 0 and state.checked == 2,
      "one symbol with an in-range context line passes without inventing a second symbol")
failures, state = check_fixture("`First` (`src/core/Group.h:1, 99`)")
check(#failures == 1 and failure_mentions(failures, "src/core/Group.h:99 is past the end"),
      "an out-of-range context line is still rejected")

failures, state = check_fixture("`First`, `Second` and `Third` (`src/core/Group.h:1, 2`)")
check(#failures == 1 and state.checked == 1 and
      failure_mentions(failures, "3 symbols but lists 2 cited lines"),
      "a symbol/line count mismatch fails explicitly rather than checking only one symbol")
failures, state = check_fixture("`First` and `Second` (`Missing.h:1, 2, 3`)")
check(#failures == 1 and failure_mentions(failures, "2 symbols but lists 3 cited lines"),
      "a group grammar error is not hidden by an unresolved example path")
failures, state = check_fixture("`First` (`src/core/Group.h:1,`)")
check(#failures == 1 and failure_mentions(failures, "trailing comma"),
      "the document checker reports a malformed line list diagnostic")

failures, state = check_fixture(
    "`src/core/Group.h:1` names the file.\n`First` and `Second` (`:1, 2`), then `Third` (`:3`).")
check(#failures == 0 and state.checked == 4,
      "an inherited-line group and a later bare pair resolve the last named file")
failures, state = check_fixture(
    "`src/core/Group.h:1`; `src/core/Other.h:1`; `Other` (`:1`).")
check(#failures == 0 and state.checked == 3,
      "a later explicit path changes the file inherited by subsequent bare pairs")
failures, state = check_fixture("`src/core/Group.h:1`; `Second` (`:99`).")
check(#failures == 1 and failure_mentions(failures, "src/core/Group.h:99 is past the end"),
      "an inherited bare-line citation cannot hide a line past end of file")
failures, state = check_fixture("`First` (`Group.h:99`).")
check(#failures == 1 and failure_mentions(failures, "Group.h:99 is past the end"),
      "a bare filename's first cited line is range-checked too")
failures, state = check_fixture("`First` (`Group.h:1, 99`).")
check(#failures == 1 and failure_mentions(failures, "Group.h:99 is past the end"),
      "a bare filename's additional cited lines are range-checked")

failures, state = check_fixture("`First` (`src/core/Group.h:0`).")
check(#failures == 1 and failure_mentions(failures, "src/core/Group.h:0 is before line 1"),
      "line zero on an explicit path fails cleanly instead of indexing a nil Lua line")
failures, state = check_fixture("`src/core/Group.h:1`; `First` (`:0`).")
check(#failures == 1 and failure_mentions(failures, "src/core/Group.h:0 is before line 1"),
      "line zero on an inherited pair fails cleanly")

failures, state = check_fixture(
    "`Example::QualifiedFirst` and `Example::QualifiedSecond` (`src/core/Group.h:6, 7`)")
check(#failures == 0 and state.checked == 3,
      "qualified C++ symbols are checked individually on their cited lines")
failures, state = check_fixture(
    "`Example::QualifiedFirst` and `Example::QualifiedSecond` (`src/core/Group.h:7, 6`)")
check(#failures == 2, "qualified symbols cannot hide swapped group lines")

-- ------------------------------------------------------------------ the explicit code-span grammar

local numeric_full = "055338772cc64217b151a8cfbf9d239f7d543f18"
local help_full = "e7beb05" .. string.rep("0", 33)
local accepted = guard.commit_citations(
    "Shipped in `e7beb05`, retouched by `0553387`, released at `" .. numeric_full .. "`.")
check(#accepted == 3, "short, all-numeric and full commit IDs are all recognised")
check(#accepted == 3 and accepted[1].hash == "e7beb05" and accepted[2].hash == "0553387" and
      accepted[3].hash == numeric_full, "commit citations retain their spelling and reading order")
check(#guard.commit_citations("`1234567`") == 1,
      "an all-numeric seven-character citation is not silently exempted")

local ignored = {
    "`abc123`",                                                   -- below Git's conventional 7
    "`" .. string.rep("a", 41) .. "`",                         -- longer than a SHA-1
    "`" .. string.rep("a", 64) .. "`",                         -- a bare SHA-256, not a commit ID
    "`actions/cache@0057852bfaa89a56745cba8c7296529d2fc39830`", -- another repository's pin
    "`sha256 d85b70a6`",                                         -- a qualified digest
    "`invalid:deadbee`",                                         -- an explicitly fictional example
    "`0x50485943`",                                               -- a qualified integer
    "`ABCDEF1`",                                                  -- Git IDs are lowercase
    "plain decimal 1346918723",                                  -- a decimal constant, not code-span hex
    "``deadbeef``",                                               -- not a single-backtick citation
}
for _, line in ipairs(ignored) do
    check(#guard.commit_citations(line) == 0, "non-citation stays out of the commit grammar: " .. line)
end

-- ------------------------------------------------------------------ prefix resolution

local commits = { numeric_full, help_full }
local resolved, reason = guard.resolve_commit_citation("0553387", commits)
check(resolved == numeric_full and reason == nil, "the all-numeric short ID resolves to its full commit")
resolved, reason = guard.resolve_commit_citation(numeric_full, commits)
check(resolved == numeric_full and reason == nil, "a full ID resolves to itself")
resolved, reason = guard.resolve_commit_citation("deadbee", commits)
check(resolved == nil and reason == "unknown", "an absent ID is reported as unknown")
resolved, reason = guard.resolve_commit_citation("e7beb05", {})
check(resolved == nil and reason == "unknown", "an incomplete history cannot validate an ID")

local sibling_a = "abc1234" .. string.rep("0", 33)
local sibling_b = "abc1234" .. string.rep("1", 33)
resolved, reason = guard.resolve_commit_citation("abc1234", { sibling_a, sibling_b })
check(resolved == nil and reason == "ambiguous", "a short ID shared by two commits is rejected as ambiguous")
resolved, reason = guard.resolve_commit_citation("abc1234", { sibling_a })
check(resolved == sibling_a and reason == nil, "the same prefix resolves when it is unique")

-- ------------------------------------------------------------------ shallow and malformed git responses

local calls = 0
local repository, repository_error = guard.repository_commits(".", function(command)
    calls = calls + 1
    check(command == "rev-parse --is-shallow-repository", "shallow probe is the first git command")
    return "true\n"
end)
check(repository ~= nil and repository.shallow and calls == 1,
      "shallow history stops before rev-list can produce a misleading partial answer")

repository, repository_error = guard.repository_commits(".", function(command)
    if command == "rev-parse --is-shallow-repository" then return "false\n" end
    if command == "rev-list --all" then
        return numeric_full .. "\r\n" .. help_full .. "\r\n"
    end
    return nil
end)
check(repository ~= nil and not repository.shallow and #repository.commits == 2,
      "a complete history parses every reachable commit, including CRLF output")
check(repository ~= nil and guard.resolve_commit_citation("e7beb05", repository.commits) == help_full,
      "a parsed repository resolves a cited prefix")

local bad_responses = {
    { shallow = nil, listing = nil },
    { shallow = "not-a-repository\n", listing = nil },
    { shallow = "false\n", listing = nil },
    { shallow = "false\n", listing = "" },
    { shallow = "false\n", listing = "not-a-commit-hash\n" },
    { shallow = "false\n", listing = "e7beb05\n" },
}
for index, response in ipairs(bad_responses) do
    local bad, bad_error = guard.repository_commits(".", function(command)
        if command == "rev-parse --is-shallow-repository" then return response.shallow end
        return response.listing
    end)
    check(bad == nil and type(bad_error) == "string" and #bad_error > 0,
          "malformed git response " .. index .. " fails closed with a diagnostic")
end

-- Exercise the real shell quoting too. On Windows this is normally the shallow branch; the Linux Qt 6
-- job fetches full history and resolves a real all-numeric citation as well.
local real, real_error = guard.repository_commits(root)
check(real ~= nil, "the real repository answers the history probe: " .. tostring(real_error))
if real and not real.shallow then
    check(guard.resolve_commit_citation("0553387", real.commits) == numeric_full,
          "complete local history contains the real all-numeric commit citation")
end

if failure_count > 0 then
    io.write(failure_count, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
io.write("Documentation citation guard holds (", checks, " checks)\n")
