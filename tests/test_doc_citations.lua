#!/usr/bin/env lua
-- Regression tests for the commit-citation half of tools/verify_doc_citations.lua.
--
-- Usage:
--   test_doc_citations.lua [--root DIR]
--
-- The tool is loaded as a module, as read_sqlite_meta.lua's test loads that reader: the grammar and
-- resolver run in-process on Lua 5.1 through 5.4 without shelling out through two different command
-- interpreters. repository_commits also accepts a fake git runner, which pins shallow and malformed
-- responses; the final check exercises the real git command construction in this checkout.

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

if failures > 0 then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
io.write("Documentation commit-citation guard holds (", checks, " checks)\n")
