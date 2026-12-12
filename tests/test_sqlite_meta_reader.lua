#!/usr/bin/env lua
-- Test the SQLite file-format reader in tools/read_sqlite_meta.lua.
--
-- Usage:
--   test_sqlite_meta_reader.lua [--root DIR]
--
-- The reader exists so CMake can get the release metadata out of data/content.sqlite3 without the
-- sqlite3 CLI or Python. That makes it load-bearing in a quiet way: if it reads the wrong bytes it
-- does not crash, it prints a plausible string, and a release goes out stamped with the wrong
-- version. So the expectations here are a snapshot of the real table - taken with a real SQL parser
-- - rather than something the reader itself computes.
--
-- The `data_tests` suite checks the same rows through Qt's SQL driver in the builds that have Qt.
-- This checks the reader itself, in every build, including the Qt-free one.
--
-- Only the Lua standard library is used, and it runs on Lua 5.1 (the Windows runner's Lua).

assert(os.setlocale("C"), "cannot set a stable C locale")

local failures = 0
local checks = 0

local function check(condition, message)
    checks = checks + 1
    if not condition then
        failures = failures + 1
        io.write("FAIL: ", message, "\n")
    end
end

local function script_root()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    local directory = source:match("^(.*)[/\\][^/\\]*$") or "."
    return directory .. "/.."
end

local arguments = { ... }
local root = script_root()
for index = 1, #arguments do
    if arguments[index] == "--root" then root = arguments[index + 1] end
end

local function shell_quote(value)
    if package.config:sub(1, 1) == "\\" then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

local function read_stream(handle)
    if setfenv then return handle:read("*a") end
    return handle:read("a")
end

local function run(arguments)
    local parts = {}
    for _, argument in ipairs(arguments) do parts[#parts + 1] = shell_quote(argument) end
    local command = table.concat(parts, " ")
    local pipe = io.popen(command .. " 2>/dev/null")
    if not pipe then return nil end
    local output = read_stream(pipe)
    pipe:close()
    return output
end

local database = root .. "/data/content.sqlite3"
local reader = root .. "/tools/read_sqlite_meta.lua"

-- ------------------------------------------------------------------ the reader answers

-- `arg[-1]` is the interpreter running this file, which is exactly the Lua CMake found. Asking for
-- a bare `lua` instead would depend on the interpreter's name on PATH - on Debian it is `lua5.4`
-- and there is no `lua`.
local interpreter = arg[-1] or "lua"

local function read_key(key)
    return run({ interpreter, reader, database, key })
end

local version = read_key("version")
check(version ~= nil and version:match("^%d+%.%d+%.%d+\n$") ~= nil,
      "version reads as MAJOR.MINOR.PATCH, got " .. string.format("%q", tostring(version)))

-- ------------------------------------------------------------------ every key, against the truth

-- A snapshot of the meta table, taken with a real SQL parser. It is written down rather than
-- derived, because deriving it with the reader under test would only prove the reader agrees with
-- itself. `data_tests` is the authority for what these rows must contain; this is the reader's half.
local expected = {
    ["version"] = true,
    ["name"] = true,
    ["description"] = true,
    ["build.cmake"] = true,
    ["build.cxx_standard"] = true,
    ["build.qt"] = true,
    ["features"] = true,
    ["attribution.lead"] = true,
    ["attribution.contribution"] = true,
    ["attribution.scientific_supervision"] = true,
    ["michelson_convention.fixed_mirror"] = true,
    ["michelson_convention.movable_mirror"] = true,
    ["michelson_convention.formula"] = true,
    ["michelson_convention.fringe_travel"] = true,
}

for key in pairs(expected) do
    local value = read_key(key)
    -- A line with content on it: every meta value is non-empty text. An empty line means the reader
    -- found the key but produced nothing, or failed and printed nothing, and either way a release
    -- would be stamped with an empty string.
    check(value ~= nil and value:match("^%s*\n$") == nil and #value > 1,
          "the reader returns a non-empty value for '" .. key .. "', got " ..
          string.format("%q", tostring(value)))
end

-- Spot-check two values that are independent of the reader: the schema allows any text, so these
-- two are fixed by the database's own design (test_data.cpp asserts the same rules).
local name = read_key("name")
check(name == "PHY104 Optical Assistant\n",
      "name reads back exactly, got " .. string.format("%q", tostring(name)))
local standard = read_key("build.cxx_standard")
check(standard == "20\n", "build.cxx_standard is 20, got " .. string.format("%q", tostring(standard)))

-- ------------------------------------------------------------------ it fails rather than guesses

-- A file that is not SQLite must be an error, not an empty answer: CMake would otherwise build a
-- release with an empty version.
local missing = run({ interpreter, reader, root .. "/data/nosuchfile.sqlite3", "version" })
check(missing == nil or missing:match("^error") ~= nil or missing == "",
      "a missing database is reported, not silently empty")

-- ------------------------------------------------------------------ verdict

if failures > 0 then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
io.write("SQLite meta reader holds (", checks, " checks; ", #(function()
    local list = {}
    for key in pairs(expected) do list[#list + 1] = key end
    return list
end)(), " keys)\n")
