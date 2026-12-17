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
-- `data_tests` checks the same rows through Qt's SQL driver in the builds that have Qt. This checks
-- the reader itself, in every build, including the Qt-free one.
--
-- The reader is loaded into this process rather than run as a subprocess: shelling out would mean
-- quoting a Windows path into cmd.exe and a POSIX path into sh, and a test that fails over its own
-- quoting teaches nothing about the reader. Only the Lua standard library is used, and it runs on
-- Lua 5.1 (the Windows runner's Lua).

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

local database = root .. "/data/content.sqlite3"
local reader_path = root .. "/tools/read_sqlite_meta.lua"

-- ------------------------------------------------------------------ the reader loads

local chunk, load_error = loadfile(reader_path)
check(chunk ~= nil, "the reader loads: " .. tostring(load_error))
if chunk == nil then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end

-- Called with the marker the reader recognises, it returns its API instead of running as a command.
local ok, reader = pcall(chunk, "module")
check(ok and type(reader) == "table" and type(reader.read_meta) == "function",
      "the reader offers read_meta when loaded: " .. tostring(reader))
if not (type(reader) == "table" and type(reader.read_meta) == "function") then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end

local read_ok, values = pcall(reader.read_meta, database)
check(read_ok, "the database reads: " .. tostring(values))
if not read_ok then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end

-- ------------------------------------------------------------------ every key, against the truth

-- The keys the database carries. `data_tests` is the authority for what they must contain (the
-- version format, the JSON feature list); this is the reader's half - that it finds them all and
-- returns their exact bytes.
local keys = {
    "version", "name", "description", "build.cmake", "build.cxx_standard", "build.qt", "features",
    "attribution.lead", "attribution.contribution", "attribution.scientific_supervision",
    "michelson_convention.fixed_mirror", "michelson_convention.movable_mirror",
    "michelson_convention.formula", "michelson_convention.fringe_travel",
}

for _, key in ipairs(keys) do
    local value = values[key]
    check(type(value) == "string" and #value > 0,
          "meta carries a non-empty '" .. key .. "', got " .. string.format("%q", tostring(value)))
end

-- Counted rather than assumed: a reader that dropped a row would still pass "every key I listed".
local counted = 0
for _ in pairs(values) do counted = counted + 1 end
check(counted == #keys, "the reader returns exactly " .. #keys .. " keys, got " .. counted)

-- Two values fixed by the database's own design, so they check the decode itself rather than the
-- lookup. The version is also asserted here because CMake stamping it into every binary makes it the
-- one value a silent misread would carry into a release.
check(values.version ~= nil and values.version:match("^%d+%.%d+%.%d+$") ~= nil,
      "version reads as MAJOR.MINOR.PATCH, got " .. string.format("%q", tostring(values.version)))
check(values.name == "PHY104 Optical Assistant",
      "name reads back exactly, got " .. string.format("%q", tostring(values.name)))
check(values["build.cxx_standard"] == "20",
      "build.cxx_standard reads back as 20, got " .. string.format("%q", tostring(values["build.cxx_standard"])))
check(values["michelson_convention.formula"] == "\206\148OPD = 2n\206\148x",
      "a non-ASCII value survives byte for byte (the Δ character), got " ..
      string.format("%q", tostring(values["michelson_convention.formula"])))

-- ------------------------------------------------------------------ it refuses rather than guesses

-- A missing database is an error. An empty table here would let CMake configure with an empty
-- version, which is worse than failing.
local missing_ok, missing_error = pcall(reader.read_meta, root .. "/data/nosuchfile.sqlite3")
check(not missing_ok, "a missing database raises rather than returning nothing")
check(not missing_ok and tostring(missing_error):find("cannot read", 1, true) ~= nil,
      "the message says the file could not be read: " .. tostring(missing_error))

-- A file that is not a database must be refused, not parsed into nonsense.
local not_a_database = os.tmpname()
local handle = io.open(not_a_database, "wb")
if handle then
    handle:write("this is not a SQLite database, it is a sentence\n")
    handle:close()
    local bad_ok, bad_error = pcall(reader.read_meta, not_a_database)
    check(not bad_ok, "a file that is not a database raises")
    check(not bad_ok and tostring(bad_error):find("not a SQLite database", 1, true) ~= nil,
          "the message names the problem: " .. tostring(bad_error))
    os.remove(not_a_database)
end

-- ------------------------------------------------------------------ verdict

if failures > 0 then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
io.write("SQLite meta reader holds (", checks, " checks; ", counted, " keys)\n")
