#!/usr/bin/env lua
-- Every unit string data/content.sqlite3 ships must be one the C++ table understands.
--
-- Usage:
--   test_shipped_units.lua [--root DIR]
--
-- Why this exists. `phy104::Units::toSI` returns nothing for a spelling the table does not know.
-- Callers used to replace that with `value_or(1.0)`, which is right for a bare SI spelling and
-- therefore made "the table does not know this word" invisible: nothing crashed, no number looked
-- wrong, and the reported value was just the typed one. Seven of the fourteen shipped strings fell
-- back before this was found, `1/m` among them, and `P = 0.025 1/cm` in Equation Lab reported a 40 m
-- focal length where the answer is 0.4 m. Equation Lab now caches only validated factors, and this
-- guard keeps every shipped spelling inside the converter's vocabulary.
--
-- `tests/test_core.cpp` pins the fourteen strings as a list. This reads them out of the database
-- instead, so a row added later with a spelling the table has never seen fails on the day it lands
-- rather than in a student's report. It does not compile C++, so it carries a mirror of the table
-- (see `bases`, `compounds`, `prefixes`) and checks that mirror against `src/core/Units.cpp`: a
-- spelling added to one side and not the other fails here.
--
-- D (the dioptre) is the one deliberate exception, named in `allowed_missing` rather than skipped
-- quietly. 1 D = 1 m⁻¹ is the optics reading, but D is also the debye, so free-text conversion keeps
-- rejecting it. SolverEngine handles it only for an optical-power variable declared as D; see
-- docs/LESSONS.md for the decision and rationale.
--
-- The database is read through tools/read_sqlite_meta.lua, loaded into this process, so a machine
-- with neither the sqlite3 CLI nor Qt still runs this. No subprocess and only the standard library:
-- it has to run on Lua 5.1, which is what the Windows runner installs.

assert(os.setlocale("C"), "cannot set a stable locale")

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

local function read_file(path)
    local handle, open_error = io.open(path, "rb")
    if not handle then error("cannot read " .. path .. ": " .. tostring(open_error), 0) end
    local bytes = handle:read("*a")
    handle:close()
    return bytes
end

-- ------------------------------------------------------------------ reading the shipped units

local chunk, load_error = loadfile(root .. "/tools/read_sqlite_meta.lua")
check(chunk ~= nil, "the metadata reader loads: " .. tostring(load_error))
if chunk == nil then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end
local ok, reader = pcall(chunk, "module")
check(ok and type(reader) == "table" and type(reader.table_fields) == "function",
      "the reader offers table_fields when loaded: " .. tostring(reader))
if not (type(reader) == "table" and type(reader.table_fields) == "function") then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end

local database = root .. "/data/content.sqlite3"

-- The schema text, so the `unit` column is found by name rather than by position: a reordered table
-- would otherwise read a description as a unit and the test would report nonsense.
local function unit_column(rows, table, schema_text)
    local opening = (schema_text or ""):find("(", 1, true)
    if not opening then return nil end
    local position = 1
    for piece in schema_text:sub(opening + 1):gmatch("[^,]+") do
        local name = piece:match("^%s*([%w_]+)")
        if name then
            local lowered = name:lower()
            if lowered == "unit" then return position end
            if lowered == "primary" or lowered == "foreign" or lowered == "unique" or lowered == "check"
               or lowered == "constraint" then
                -- A table constraint is not a column and does not occupy a position.
            else
                position = position + 1
            end
        end
    end
    return nil
end

local function shipped_units(path)
    local found = {}
    for _, table in ipairs({ "variables", "constants", "formula_unit_overrides" }) do
        local rows_ok, rows = pcall(reader.table_fields, path, table)
        check(rows_ok, "the " .. table .. " table reads: " .. tostring(rows))
        if rows_ok and #rows > 0 then
            -- The column position comes from the schema; the field list itself carries no names.
            local schema_ok, schema_rows = pcall(reader.table_fields, path, "sqlite_master")
            local schema_text
            if schema_ok then
                for _, row in ipairs(schema_rows) do
                    if row[2] == table then schema_text = row[5] end
                end
            end
            local column = unit_column(rows, table, schema_text)
            check(column ~= nil, "the " .. table .. " schema names a unit column")
            if column then
                for _, row in ipairs(rows) do
                    local unit = row[column]
                    if type(unit) == "string" and #unit > 0 then found[unit] = true end
                end
            end
        end
    end
    return found
end

-- ------------------------------------------------------------------ what the C++ table accepts

-- Mirrors `src/core/Units.cpp`, in the source's own order, so the comparison below is exact and names
-- the word that was added or removed.
local bases = { "Hz", "W/m²", "W/m2", "mol/m³", "mol/m3", "m", "s", "W", "V", "J", "N", "T", "F", "H", "C", "A", "K" }
local compounds = { "1/m", "F/m", "H/m", "V/m", "J·s", "J*s", "m/s", "N/m", "N·m", "N*m",
                    "V·A", "W·s", "J/K" }
local explicit_scales = { ["lines/cm"] = 100.0, ["mol/L"] = 1000.0 }
local prefixes = { "p", "n", "µ", "u", "μ", "m", "c", "k", "M", "G", "T" }
local angles = { "°", "deg", "rad", "integer", "order", "slits" }

local function ends_with(text, suffix)
    return #text > #suffix and text:sub(-#suffix) == suffix
end

local function accepted(unit)
    for _, angle in ipairs(angles) do if unit == angle then return true end end
    if explicit_scales[unit] then return true end
    for _, compound in ipairs(compounds) do if unit == compound then return true end end
    -- Only reciprocal lengths are accepted: "1/cm" is 100 m⁻¹.
    if unit:sub(1, 2) == "1/" then
        local denominator = unit:sub(3)
        if denominator == "m" then return true end
        for _, prefix in ipairs(prefixes) do
            if denominator == prefix .. "m" then return true end
        end
        return false
    end
    -- A compound prefix belongs to its numerator: km/s, pF/m and kV/m.
    for _, compound in ipairs(compounds) do
        if compound ~= "1/m" then
            for _, prefix in ipairs(prefixes) do
                if unit == prefix .. compound then return true end
            end
        end
    end
    if unit == "kg" or unit == "g" then return true end
    if ends_with(unit, "g") then
        for _, prefix in ipairs(prefixes) do if unit:sub(1, -2) == prefix then return true end end
    end
    for _, base in ipairs(bases) do if unit == base then return true end end
    for _, base in ipairs(bases) do
        for _, prefix in ipairs(prefixes) do
            if unit == prefix .. base then return true end
        end
    end
    return false
end

-- ------------------------------------------------------------------ the check

local units_ok, units = pcall(shipped_units, database)
check(units_ok, "the shipped units read out of " .. database .. ": " .. tostring(units))
if not units_ok then
    io.write(failures, " of ", checks, " check(s) failed\n")
    os.exit(1)
end

-- Counted rather than assumed: a reader that found no rows would otherwise pass "every unit I found
-- converts", which is the failure mode this whole test exists to make impossible.
local found, names = 0, {}
for unit in pairs(units) do found = found + 1 names[#names + 1] = unit end
table.sort(names)
local expected = 14
check(found == expected, "the database ships " .. expected .. " distinct unit strings, found " .. found ..
      (found > 0 and (" (" .. table.concat(names, ", ") .. ")") or ""))

local allowed_missing = { D = true }
for _, unit in ipairs(names) do
    if allowed_missing[unit] then
        check(not accepted(unit), "'" .. unit .. "' is the deliberate exception and is still absent from the table")
    else
        check(accepted(unit), "the C++ unit table converts the shipped unit '" .. unit .. "'")
    end
end

-- The mirror above and src/core/Units.cpp must agree, or this test drifts from the code it checks.
local source_ok, source = pcall(read_file, root .. "/src/core/Units.cpp")
check(source_ok, "src/core/Units.cpp reads: " .. tostring(source))
if source_ok then
    local function array_entries(name)
        local body = source:match(name .. "%s*%[%]%s*=%s*(%b{})")
        if not body then return nil end
        local list = {}
        for value in body:gmatch('"([^"]*)"') do list[#list + 1] = value end
        return list
    end
    local function same(left, right)
        if left == nil or right == nil or #left ~= #right then return false end
        for index = 1, #left do if left[index] ~= right[index] then return false end end
        return true
    end
    local function describe(list)
        return list and ("{" .. table.concat(list, ", ") .. "}") or "nothing"
    end
    for _, pair in ipairs({ { "bases", bases }, { "siCompounds", compounds } }) do
        local actual = array_entries(pair[1])
        check(same(actual, pair[2]),
              "the mirrored " .. pair[1] .. " matches src/core/Units.cpp: source has " .. describe(actual))
    end
    for unit, factor in pairs(explicit_scales) do
        local expected = string.format('if (unit == "%s") return %.1f;', unit, factor)
        check(source:find(expected, 1, true) ~= nil,
              "the explicit scale for " .. unit .. " matches src/core/Units.cpp")
    end
    -- The prefix map is `std::map<std::string, double>`, not a string array, so its keys are read
    -- from the initializer list in order.
    local prefix_body = source:match("prefix%s*=%s*(%b{})") or ""
    local source_prefixes = {}
    for key in prefix_body:gmatch('{"([^"]*)"') do source_prefixes[#source_prefixes + 1] = key end
    check(same(source_prefixes, prefixes),
          "the mirrored prefix list matches src/core/Units.cpp: source has " .. describe(source_prefixes))
end

-- ------------------------------------------------------------------ translations keep their text
--
-- A translation whose key holds a placeholder has to put the same characters back. The LaTeX
-- errors are the case that bit: their keys are `Unsupported LaTeX command \\%1`, where the backslash
-- is *outside* the capture group - the pattern matches the backslash literally and passes only the
-- command name to %1. A translation written as `أمر LaTeX غير مدعوم: %1` therefore prints without the
-- backslash, and the student sees `أمر LaTeX غير مدعوم: Notes` where the English said `\Notes`. The
-- interface still looks translated, so nothing catches it except a test that compares the two
-- spellings directly.
local translation_rows = reader.table_fields(database, "translations")
check(#translation_rows > 0, "the database has translations to check")
local function literal_prefix(key)
    local place = key:find("%%[1-9]")
    if not place then return "" end
    local before = key:sub(1, place - 1)
    return before:match("\\+$") or ""      -- the run of backslashes right before the placeholder
end
for _, row in ipairs(translation_rows) do
    local key, value = row[1] or "", row[2] or ""
    local literal = literal_prefix(key)
    if #literal > 0 then
        local translated_literal = value:match("\\+%%[1-9]") or ""
        check(#translated_literal >= #literal,
              ("the translation of %q keeps the literal backslash before the placeholder, got %q")
                  :format(key, value))
    end
end

io.write(string.format("%d unit strings in the database, %d checks; %s\n",
                       found, checks, failures == 0 and "all resolve" or (failures .. " failed")))
os.exit(failures == 0 and 0 or 1)
