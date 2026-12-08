#!/usr/bin/env lua
-- Generate the single Arabic catalog (assets/i18n/ar.json) from the per-domain sources.
--
-- Every English string the application shows is translated by one lookup in one catalog. The
-- catalog is generated, never edited by hand; the hand-maintained sources are
--
--     assets/i18n/src/ar-ui.json       interface labels, tooltips, buttons, menus, page titles
--     assets/i18n/src/ar-content.json  strings that come from the bundled content database (data/content.sqlite3): presets, formulas, constants
--     assets/i18n/src/ar-lessons.json  study notes and Study Hub material
--     assets/i18n/src/ar-core.json     messages, notices, diagram labels and report lines from src/core, src/data
--
-- A key belongs to exactly one source file. The generator refuses to merge two sources that
-- define the same key, so a translation can never silently depend on load order again.
--
-- The Arabic wording follows the shared glossary, docs/ARABIC_GLOSSARY.md; the separate
-- tools/i18n/check_glossary.lua holds the sources to it.
--
-- Usage:
--     lua tools/i18n/build_catalog.lua           (re)write assets/i18n/ar.json
--     lua tools/i18n/build_catalog.lua --check   fail when the catalog is stale, a key is defined twice,
--                                                or a key is no longer referenced by any source
--     lua tools/i18n/build_catalog.lua --report  list the source literals that only the word-level
--                                                fallback in LanguageManager would translate
--
-- Only the Lua standard library is used (Lua 5.3 or newer). The application build does not run
-- this script: the generated catalog is checked in, and --check is what keeps it honest.

assert(os.setlocale("C"), "cannot set a stable C locale")   -- byte order and ASCII case rules
local is_windows = package.config:sub(1, 1) == "\\"

-- ----------------------------------------------------------------------------- paths
local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    return source:match("^(.*)[/\\][^/\\]*$") or "."
end

local function current_directory()
    local pipe = io.popen(is_windows and "cd" or "pwd", "r")
    if not pipe then return "." end
    local path = pipe:read("l") or "."
    pipe:close()
    return path
end

-- Collapses "." and ".." and duplicate separators; keeps a leading slash or drive letter.
local function normalize_path(path)
    local prefix = ""
    local drive = path:match("^(%a:)[/\\]")
    if drive then
        prefix, path = drive .. "/", path:sub(3)
    elseif path:sub(1, 1) == "/" then
        prefix, path = "/", path:sub(2)
    elseif path:sub(1, 2) == "\\\\" then
        prefix, path = "\\\\", path:sub(3)
    end
    local parts = {}
    for part in path:gmatch("[^/\\]+") do
        if part == ".." then
            if #parts > 0 and parts[#parts] ~= ".." then
                table.remove(parts)
            elseif prefix == "" then
                parts[#parts + 1] = part
            end
        elseif part ~= "." then
            parts[#parts + 1] = part
        end
    end
    return prefix .. table.concat(parts, "/")
end

local function absolute(path)
    if path:match("^%a:[/\\]") or path:sub(1, 1) == "/" or path:sub(1, 2) == "\\\\" then return path end
    return current_directory() .. "/" .. path
end

local ROOT = normalize_path(absolute(script_directory()) .. "/../..")
local SOURCE_DIR = ROOT .. "/assets/i18n/src"
local CATALOG = ROOT .. "/assets/i18n/ar.json"
local DYNAMIC_KEYS = ROOT .. "/tools/i18n/dynamic_keys.json"
local SOURCES = { "ar-ui.json", "ar-content.json", "ar-lessons.json", "ar-core.json" }

-- Files whose text can reach the user interface. assets/i18n is excluded on purpose: it is the catalog.
local SOURCE_GLOBS = {
    { directory = "src", recursive = true },
    { directory = "assets/diagrams", name = "*.svg" },
    { directory = "assets/themes", name = "*.json" },
    { directory = "assets/styles" },
}

local LITERAL_GLOBS = {
    { directory = "src", recursive = true, name = "*.cpp" },
    { directory = "src", recursive = true, name = "*.h" },
    { directory = "src", recursive = true, name = "*.ui" },
    { directory = "assets/diagrams", name = "*.svg" },
}

local function fail(message)
    error({ catalog = message }, 0)
end

local function shell_quote(value)
    if is_windows then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

-- The bundled course content moved from data/*.json to data/content.sqlite3. The plain-Lua
-- reader cannot parse SQLite, so dump_content_strings.py (a python3 one-shot over the standard
-- library alone) prints every text value of the database, NUL-separated. This is what carries
-- the formula names, chapter titles and study-note lines, which the Arabic catalog translates.
local CONTENT_DB = ROOT .. "/data/content.sqlite3"
local CONTENT_DUMP = ROOT .. "/tools/i18n/dump_content_strings.py"
local function content_text()
    local command
    if is_windows then
        command = 'python3 "' .. CONTENT_DUMP .. '" "' .. CONTENT_DB .. '"'
    else
        command = "python3 " .. shell_quote(CONTENT_DUMP) .. " " .. shell_quote(CONTENT_DB)
    end
    local pipe = io.popen(command, "r")
    if not pipe then fail("cannot run python3; it is required to dump data/content.sqlite3 for the catalog check") end
    local out = pipe:read("a") or ""
    local ok, _, code = pipe:close()
    if not ok then
        fail("tools/i18n/dump_content_strings.py failed (exit " .. tostring(code) .. "); is data/content.sqlite3 readable?")
    end
    if out == "" then fail("data/content.sqlite3 yielded no text; the content database is missing or damaged") end
    return out
end

-- The files of a directory of the repository, relative to its root and sorted by path.
local function list_files(glob)
    local command
    if is_windows then
        command = "cd /d " .. shell_quote(ROOT) .. " && dir /b /a-d" .. (glob.recursive and " /s" or "") ..
                  " " .. shell_quote(glob.directory .. "\\" .. (glob.name or "*")) .. " 2>nul"
    else
        command = "cd " .. shell_quote(ROOT) .. " && find " .. shell_quote(glob.directory)
        if not glob.recursive then command = command .. " -maxdepth 1" end
        command = command .. " -type f"
        if glob.name then command = command .. " -name " .. shell_quote(glob.name) end
        command = command .. " 2>/dev/null"
    end
    local pipe = io.popen(command, "r")
    if not pipe then fail("cannot list the files of " .. glob.directory) end
    local prefix = ROOT:lower() .. "/"
    local directory = glob.directory:lower() .. "/"
    local files = {}
    for line in pipe:lines() do
        line = line:gsub("\\", "/")
        if is_windows then
            -- dir prints a full path (with /s), the path as it was asked for, or a bare name
            local lowered = line:lower()
            if lowered:sub(1, #prefix) == prefix then
                line = line:sub(#prefix + 1)
            elseif lowered:sub(1, #directory) == directory then
                -- already relative to the repository root
            elseif not lowered:match("^%a:/") then
                line = glob.directory .. "/" .. line
            else
                line = nil   -- outside the repository
            end
        end
        if line and line ~= "" then files[#files + 1] = line end
    end
    pipe:close()
    table.sort(files)
    return files
end

local function extension_of(path)
    return path:match("%.([%w]+)$") or ""
end

-- ----------------------------------------------------------------------------- UTF-8
local function utf8_encode(cp)
    if cp < 0x80 then
        return string.char(cp)
    elseif cp < 0x800 then
        return string.char(0xC0 + cp // 0x40, 0x80 + cp % 0x40)
    elseif cp < 0x10000 then
        return string.char(0xE0 + cp // 0x1000, 0x80 + (cp // 0x40) % 0x40, 0x80 + cp % 0x40)
    end
    return string.char(0xF0 + cp // 0x40000, 0x80 + (cp // 0x1000) % 0x40, 0x80 + (cp // 0x40) % 0x40, 0x80 + cp % 0x40)
end

-- The code point at byte i and its length in bytes; nil when the bytes are not valid UTF-8.
local function utf8_decode(text, i)
    local b1 = text:byte(i)
    if not b1 then return nil end
    if b1 < 0x80 then return b1, 1 end
    if b1 < 0xC2 or b1 > 0xF4 then return nil end
    local size = b1 < 0xE0 and 2 or (b1 < 0xF0 and 3 or 4)
    local cp = b1 % ({ [2] = 0x20, [3] = 0x10, [4] = 0x08 })[size]
    for j = 1, size - 1 do
        local b = text:byte(i + j)
        if not b or b < 0x80 or b > 0xBF then return nil end
        cp = cp * 0x40 + (b - 0x80)
    end
    if cp < ({ [2] = 0x80, [3] = 0x800, [4] = 0x10000 })[size] then return nil end   -- overlong
    if cp > 0x10FFFF or (cp >= 0xD800 and cp <= 0xDFFF) then return nil end
    return cp, size
end

local function utf8_codepoints(text)
    local points, i, n = {}, 1, #text
    while i <= n do
        local cp, size = utf8_decode(text, i)
        if cp then
            points[#points + 1] = cp
            i = i + size
        else
            points[#points + 1] = text:byte(i)
            i = i + 1
        end
    end
    return points
end

local function ulen(text)
    if not text:find("[\128-\255]") then return #text end
    local count = 0
    for _ in text:gmatch("[^\128-\191]") do count = count + 1 end
    return count
end

-- Drops bytes that are not valid UTF-8, the way a reader with errors="ignore" does.
local function clean_utf8(data)
    if not data:find("[\128-\255]") then return data end
    local out, i, n = {}, 1, #data
    while i <= n do
        local next_byte = data:find("[\128-\255]", i)
        if not next_byte then
            out[#out + 1] = data:sub(i)
            break
        end
        out[#out + 1] = data:sub(i, next_byte - 1)
        local _, size = utf8_decode(data, next_byte)
        if size then
            out[#out + 1] = data:sub(next_byte, next_byte + size - 1)
            i = next_byte + size
        else
            i = next_byte + 1
        end
    end
    return table.concat(out)
end

local function read_text(path)
    local file = io.open(path, "rb")
    if not file then return nil end
    local data = file:read("a") or ""
    file:close()
    return clean_utf8(data)
end

-- Python's repr() for a string: the quote that needs no escaping, control characters as escapes.
local function repr(value)
    local quote = (value:find("'", 1, true) and not value:find('"', 1, true)) and '"' or "'"
    local escaped = value:gsub("[%c\\'\"]", function(c)
        if c == quote then return "\\" .. c end
        if c == "'" or c == '"' then return c end
        if c == "\\" then return "\\\\" end
        if c == "\n" then return "\\n" end
        if c == "\r" then return "\\r" end
        if c == "\t" then return "\\t" end
        return ("\\x%02x"):format(c:byte())
    end)
    return quote .. escaped .. quote
end

local function sorted_keys(map)
    local keys = {}
    for key in pairs(map) do keys[#keys + 1] = key end
    table.sort(keys)
    return keys
end

local function count_keys(map)
    local count = 0
    for _ in pairs(map) do count = count + 1 end
    return count
end

-- ----------------------------------------------------------------------------- JSON
local ARRAY_MT, OBJECT_MT = {}, {}
local JSON_NULL = setmetatable({}, { __tostring = function() return "null" end })

local function is_array(value) return getmetatable(value) == ARRAY_MT end
local function is_object(value) return getmetatable(value) == OBJECT_MT end

local ESCAPES = { ['"'] = '"', ["\\"] = "\\", ["/"] = "/", b = "\b", f = "\f", n = "\n", r = "\r", t = "\t" }

-- Parses JSON text. Objects become tables with string keys, arrays tables with integer keys.
-- With unique_keys, a key that appears twice in one object is an error.
local function parse_json(text, name, unique_keys)
    local pos, length = 1, #text

    local function fail_at(message)
        local before = text:sub(1, pos - 1)
        local _, newlines = before:gsub("\n", "")
        local line_start = before:match(".*()\n") or 0
        fail(("%s: %s at line %d column %d"):format(name, message, newlines + 1, pos - line_start))
    end

    local function skip_space()
        local _, stop = text:find("^[ \t\r\n]*", pos)
        pos = stop + 1
    end

    local function parse_string()
        pos = pos + 1
        local out = {}
        while true do
            local stop = text:find('["\\\0-\31]', pos)
            if not stop then fail_at("unterminated string") end
            out[#out + 1] = text:sub(pos, stop - 1)
            local c = text:sub(stop, stop)
            if c == '"' then
                pos = stop + 1
                return table.concat(out)
            elseif c == "\\" then
                local escape = text:sub(stop + 1, stop + 1)
                if ESCAPES[escape] then
                    out[#out + 1] = ESCAPES[escape]
                    pos = stop + 2
                elseif escape == "u" then
                    local hex = text:sub(stop + 2, stop + 5)
                    if not hex:match("^%x%x%x%x$") then
                        pos = stop + 2
                        fail_at("invalid \\u escape")
                    end
                    local cp = tonumber(hex, 16)
                    pos = stop + 6
                    if cp >= 0xD800 and cp <= 0xDBFF and text:sub(pos, pos + 1) == "\\u" then
                        local low = text:sub(pos + 2, pos + 5)
                        if low:match("^%x%x%x%x$") then
                            local low_cp = tonumber(low, 16)
                            if low_cp >= 0xDC00 and low_cp <= 0xDFFF then
                                cp = 0x10000 + (cp - 0xD800) * 0x400 + (low_cp - 0xDC00)
                                pos = pos + 6
                            end
                        end
                    end
                    out[#out + 1] = utf8_encode(cp)
                else
                    pos = stop + 1
                    fail_at("invalid escape sequence")
                end
            else
                pos = stop
                fail_at("control character in string")
            end
        end
    end

    local parse_value

    local function parse_object()
        pos = pos + 1
        local object, seen = setmetatable({}, OBJECT_MT), {}
        skip_space()
        if text:sub(pos, pos) == "}" then
            pos = pos + 1
            return object
        end
        while true do
            skip_space()
            if text:sub(pos, pos) ~= '"' then fail_at("expected a string key") end
            local key = parse_string()
            if unique_keys and seen[key] then fail(name .. ": key " .. repr(key) .. " is listed twice") end
            seen[key] = true
            skip_space()
            if text:sub(pos, pos) ~= ":" then fail_at("expected ':'") end
            pos = pos + 1
            object[key] = parse_value()
            skip_space()
            local c = text:sub(pos, pos)
            if c == "," then
                pos = pos + 1
            elseif c == "}" then
                pos = pos + 1
                return object
            else
                fail_at("expected ',' or '}'")
            end
        end
    end

    local function parse_array()
        pos = pos + 1
        local array = setmetatable({}, ARRAY_MT)
        skip_space()
        if text:sub(pos, pos) == "]" then
            pos = pos + 1
            return array
        end
        while true do
            array[#array + 1] = parse_value()
            skip_space()
            local c = text:sub(pos, pos)
            if c == "," then
                pos = pos + 1
            elseif c == "]" then
                pos = pos + 1
                return array
            else
                fail_at("expected ',' or ']'")
            end
        end
    end

    local function parse_number()
        local token = text:match("^%-?%d+%.?%d*[eE][%-+]?%d+", pos)
                   or text:match("^%-?%d+%.%d+", pos)
                   or text:match("^%-?%d+", pos)
        if not token then fail_at("expected a value") end
        pos = pos + #token
        return tonumber(token)
    end

    parse_value = function()
        skip_space()
        local c = text:sub(pos, pos)
        if c == '"' then return parse_string() end
        if c == "{" then return parse_object() end
        if c == "[" then return parse_array() end
        if text:sub(pos, pos + 3) == "true" then pos = pos + 4; return true end
        if text:sub(pos, pos + 4) == "false" then pos = pos + 5; return false end
        if text:sub(pos, pos + 3) == "null" then pos = pos + 4; return JSON_NULL end
        if c:match("[%-%d]") then return parse_number() end
        fail_at("expected a value")
    end

    local value = parse_value()
    skip_space()
    if pos <= length then fail_at("trailing data") end
    return value
end

local ENCODE_ESCAPES = {
    ['"'] = '\\"', ["\\"] = "\\\\", ["\b"] = "\\b", ["\f"] = "\\f",
    ["\n"] = "\\n", ["\r"] = "\\r", ["\t"] = "\\t",
}

local function encode_string(value)
    return '"' .. value:gsub('["\\\0-\31]', function(c)
        return ENCODE_ESCAPES[c] or ("\\u%04x"):format(c:byte())
    end) .. '"'
end

-- ----------------------------------------------------------------------------- build
local function load_source(path)
    local name = path:match("([^/\\]+)$") or path
    local text = read_text(path)
    if not text then fail(name .. ": cannot read the file") end
    local data = parse_json(text, name, true)
    if not is_object(data) then fail(name .. ": expected an object of English -> Arabic strings") end
    for _, key in ipairs(sorted_keys(data)) do
        if key == "" or type(data[key]) ~= "string" then
            fail(name .. ": " .. repr(key) .. " must map a non-empty key to a string")
        end
    end
    return data
end

local function build()
    local catalog, origin = {}, {}
    for _, name in ipairs(SOURCES) do
        local source = load_source(SOURCE_DIR .. "/" .. name)
        for _, key in ipairs(sorted_keys(source)) do
            if catalog[key] ~= nil then
                fail("key " .. repr(key) .. " is defined in both " .. origin[key] .. " and " .. name ..
                     "; keep it in one file")
            end
            catalog[key] = source[key]
            origin[key] = name
        end
    end
    return catalog, origin
end

-- The catalog as it is written: keys in code point order, two spaces of indentation.
local function render(catalog)
    local keys = sorted_keys(catalog)
    if #keys == 0 then return "{}\n" end
    local lines = {}
    for i, key in ipairs(keys) do
        lines[i] = "  " .. encode_string(key) .. ": " .. encode_string(catalog[key])
    end
    return "{\n" .. table.concat(lines, ",\n") .. "\n}\n"
end

-- ----------------------------------------------------------------------------- references
-- What a C++ string literal or a Qt label looks like at run time.
local function normalize(text)
    text = text:gsub("\\u(%x%x%x%x)", function(hex) return utf8_encode(tonumber(hex, 16)) end)
    text = text:gsub('\\"', function() return '"' end)
    text = text:gsub("\\n", function() return "\n" end)
    text = text:gsub("\\t", function() return "\t" end)
    text = text:gsub("&&", function() return "&" end)
    return text
end

-- A C or C++ string literal: a quote, then anything but a quote, a backslash or a newline, or a
-- backslash followed by one character, then the closing quote. Lua patterns have no alternation,
-- so the literal is scanned by hand.
local QUOTE, NEWLINE, BACKSLASH = 34, 10, 92

local function c_string_end(text, first)
    local pos, n = first + 1, #text
    while pos <= n do
        local b = text:byte(pos)
        if b == QUOTE then return pos end
        if b == NEWLINE then return nil end
        if b == BACKSLASH then
            pos = pos + 1
            if pos > n or text:byte(pos) == NEWLINE then return nil end
        end
        pos = pos + 1
    end
    return nil
end

-- The first and last byte of the next C string literal at or after pos.
local function find_c_string(text, pos)
    while true do
        local first = text:find('"', pos, true)
        if not first then return nil end
        local last = c_string_end(text, first)
        if last then return first, last end
        pos = first + 1
    end
end

-- Rewrites "first " "second" as "first second", the way the compiler reads it.
local function join_adjacent_strings(text)
    local out, pos = {}, 1
    while true do
        local first, last = find_c_string(text, pos)
        if not first then
            out[#out + 1] = text:sub(pos)
            return table.concat(out)
        end
        out[#out + 1] = text:sub(pos, first - 1)
        local pieces, cursor = { text:sub(first + 1, last - 1) }, last + 1
        while true do
            local _, gap_end = text:find("^%s*", cursor)
            local next_first, next_last = find_c_string(text, gap_end + 1)
            if not next_first or next_first ~= gap_end + 1 then break end
            pieces[#pieces + 1] = text:sub(next_first + 1, next_last - 1)
            cursor = next_last + 1
        end
        if #pieces > 1 then
            out[#out + 1] = '"' .. table.concat(pieces) .. '"'
        else
            out[#out + 1] = text:sub(first, last)
        end
        pos = cursor
    end
end

local HTML_ENTITIES = {
    amp = "&", lt = "<", gt = ">", quot = '"', apos = "'", nbsp = "\194\160",
    ndash = "\226\128\147", mdash = "\226\128\148", hellip = "\226\128\166", middot = "\194\183",
    times = "\195\151", divide = "\195\183", deg = "\194\176", plusmn = "\194\177",
    micro = "\194\181", para = "\194\182", sect = "\194\167", copy = "\194\169", reg = "\194\174",
    trade = "\226\132\162", bull = "\226\128\162", dagger = "\226\128\160", permil = "\226\128\176",
    lsquo = "\226\128\152", rsquo = "\226\128\153", ldquo = "\226\128\156", rdquo = "\226\128\157",
    larr = "\226\134\144", uarr = "\226\134\145", rarr = "\226\134\146", darr = "\226\134\147",
    harr = "\226\134\148", minus = "\226\136\146", plus = "+", frac12 = "\194\189", frac14 = "\194\188",
    frac34 = "\194\190", sup1 = "\194\185", sup2 = "\194\178", sup3 = "\194\179",
}

-- The XML entities Qt and the SVG view decode before the text is shown.
local function unescape_html(text)
    return (text:gsub("&([#%a][#%w]*);", function(reference)
        if reference:sub(1, 1) ~= "#" then return HTML_ENTITIES[reference] end
        local digits = reference:sub(2)
        local number
        if digits:sub(1, 1):lower() == "x" then
            if digits:sub(2):match("^%x+$") then number = tonumber(digits:sub(2), 16) end
        elseif digits:match("^%d+$") then
            number = tonumber(digits)
        end
        if not number then return nil end
        if number > 0 and number <= 0x10FFFF and not (number >= 0xD800 and number <= 0xDFFF) then
            return utf8_encode(number)
        end
        return "\239\191\189"   -- U+FFFD, like an HTML parser
    end))
end

local function source_text()
    local parts = {}
    for _, glob in ipairs(SOURCE_GLOBS) do
        for _, path in ipairs(list_files(glob)) do
            local text = read_text(ROOT .. "/" .. path)
            if text then
                parts[#parts + 1] = text
                local extension = extension_of(path)
                if extension == "cpp" or extension == "h" then
                    parts[#parts + 1] = join_adjacent_strings(text)   -- a sentence may be split over two literals
                elseif extension == "ui" or extension == "svg" then
                    parts[#parts + 1] = unescape_html(text)           -- Qt and the SVG view show the decoded text
                end
            end
        end
    end
    parts[#parts + 1] = content_text()
    return normalize(table.concat(parts, "\n"))
end

local function split_placeholders(key)
    local pieces, pos = {}, 1
    while true do
        local first, last = key:find("%%[1-9]", pos)
        if not first then
            pieces[#pieces + 1] = key:sub(pos)
            return pieces
        end
        pieces[#pieces + 1] = key:sub(pos, first - 1)
        pos = last + 1
    end
end

-- True when the sources can produce the key: every literal piece around its placeholders exists.
local function referenced(key, text)
    local pieces = {}
    for _, piece in ipairs(split_placeholders(key)) do
        if ulen(piece) >= 2 then pieces[#pieces + 1] = piece end
    end
    if #pieces > 0 then
        for _, piece in ipairs(pieces) do
            if not text:find(normalize(piece), 1, true) then return false end
        end
        return true
    end
    local token = normalize(key)
    local from = 1
    while true do
        local first, last = text:find(token, from, true)
        if not first then return false end
        local before = first > 1 and text:sub(first - 1, first - 1) or ""
        local after = text:sub(last + 1, last + 1)
        if not before:match("[A-Za-z0-9_]") and not after:match("[A-Za-z0-9_]") then return true end
        from = first + 1
    end
end

-- Keys the sources assemble at run time, so that no single literal contains them.
-- tools/i18n/dynamic_keys.json maps each such key to the place that builds it.
local function dynamic_keys()
    local text = read_text(DYNAMIC_KEYS)
    if not text then return {} end
    local listed = parse_json(text, "tools/i18n/dynamic_keys.json", false)
    local set = {}
    if is_object(listed) then
        for key in pairs(listed) do set[key] = true end
    elseif is_array(listed) then
        for _, key in ipairs(listed) do set[key] = true end
    end
    return set
end

-- ----------------------------------------------------------------------------- fallback report
-- The lookup chain of LanguageManager::text() in Arabic, replayed on the literals of the sources,
-- so that the report lists exactly the strings the application leaves to the word-level fallback.

local function in_ranges(cp, ranges)
    for _, range in ipairs(ranges) do
        if cp >= range[1] and cp <= range[2] then return true end
    end
    return false
end

-- QChar::isLetter() for the scripts the catalog uses. Qt tests UTF-16 code units, so a character
-- above U+FFFF (a surrogate pair) is not a letter to it.
local LETTER_RANGES = {
    { 0x41, 0x5A }, { 0x61, 0x7A }, { 0xAA, 0xAA }, { 0xB5, 0xB5 }, { 0xBA, 0xBA },
    { 0xC0, 0xD6 }, { 0xD8, 0xF6 }, { 0xF8, 0x24F },                               -- Latin
    { 0x370, 0x373 }, { 0x376, 0x37D }, { 0x37F, 0x383 }, { 0x386, 0x386 },         -- Greek
    { 0x388, 0x38A }, { 0x38C, 0x38C }, { 0x38E, 0x3A1 }, { 0x3A3, 0x3F5 }, { 0x3F7, 0x481 },
    { 0x48A, 0x52F }, { 0x531, 0x556 }, { 0x559, 0x559 }, { 0x560, 0x588 },         -- Cyrillic, Armenian
    { 0x5D0, 0x5EA }, { 0x5EF, 0x5F4 },                                             -- Hebrew
    { 0x620, 0x64A }, { 0x66E, 0x66F }, { 0x671, 0x6D3 }, { 0x6D5, 0x6D5 },         -- Arabic
    { 0x6E5, 0x6E6 }, { 0x6EE, 0x6EF }, { 0x6FA, 0x6FC }, { 0x6FF, 0x6FF },
    { 0x700, 0x70E }, { 0x712, 0x72F }, { 0x750, 0x77F }, { 0x780, 0x7A5 },         -- Syriac, Thaana, NKo
    { 0x7B1, 0x7EA }, { 0x7F4, 0x7F5 }, { 0x7FA, 0x7FF },
    { 0x1D00, 0x1DBF }, { 0x2071, 0x2071 }, { 0x207F, 0x207F }, { 0x2090, 0x209C }, -- phonetic, sub- and superscripts
    { 0x2102, 0x2102 }, { 0x2107, 0x2107 }, { 0x210A, 0x2113 }, { 0x2115, 0x2115 }, -- letterlike symbols
    { 0x2119, 0x211D }, { 0x2123, 0x2124 }, { 0x2126, 0x2126 }, { 0x2128, 0x2128 },
    { 0x212A, 0x212D }, { 0x212F, 0x2131 }, { 0x2133, 0x213F }, { 0x2145, 0x2149 }, { 0x214E, 0x214E },
    { 0x3005, 0x3006 }, { 0x3031, 0x3035 }, { 0x3041, 0x3096 }, { 0x309D, 0x309F }, -- CJK, kana, hangul
    { 0x30A1, 0x30FA }, { 0x30FC, 0x30FF }, { 0x3105, 0x312F }, { 0x3131, 0x318E },
    { 0x31A0, 0x31BF }, { 0x31F0, 0x31FF }, { 0x3400, 0x4DBF }, { 0x4E00, 0x9FFF },
    { 0xAC00, 0xD7A3 }, { 0xD7B0, 0xD7FF }, { 0xF900, 0xFA6D }, { 0xFA70, 0xFAD9 },
    { 0xFB00, 0xFB4F }, { 0xFB50, 0xFDCF }, { 0xFDF0, 0xFDFC }, { 0xFE76, 0xFEFC },
    { 0xFF21, 0xFF3A }, { 0xFF41, 0xFF5A }, { 0xFF66, 0xFFDC },
}

local function is_letter(cp)
    return cp < 0x10000 and in_ranges(cp, LETTER_RANGES)
end

-- QChar::isSpace(): the Unicode White_Space property.
local SPACE_RANGES = {
    { 0x09, 0x0D }, { 0x20, 0x20 }, { 0x85, 0x85 }, { 0xA0, 0xA0 }, { 0x1680, 0x1680 },
    { 0x2000, 0x200A }, { 0x2028, 0x2029 }, { 0x202F, 0x202F }, { 0x205F, 0x205F }, { 0x3000, 0x3000 },
}

local function is_space(cp)
    return in_ranges(cp, SPACE_RANGES)
end

-- QString::trimmed().
local function trim(text)
    local first, last = 1, #text
    while first <= last do
        local cp, size = utf8_decode(text, first)
        if not cp or not is_space(cp) then break end
        first = first + size
    end
    while last >= first do
        local start = last
        while start > first and text:byte(start) >= 0x80 and text:byte(start) < 0xC0 do start = start - 1 end
        local cp = utf8_decode(text, start)
        if not cp or not is_space(cp) then break end
        last = start - 1
    end
    return text:sub(first, last)
end

-- One code point, case folded. QString::toCaseFolded() turns the sharp s into "ss"; the regular
-- expressions of the lookup chain compare one code point at a time and leave it as it is.
local function fold_code_point(cp, full)
    if cp >= 0x41 and cp <= 0x5A then return cp + 0x20 end
    if cp == 0xB5 then return 0x3BC end                                    -- micro sign
    if cp == 0xDF then return full and "ss" or 0xDF end                    -- sharp s
    if cp >= 0xC0 and cp <= 0xDE and cp ~= 0xD7 then return cp + 0x20 end
    if cp >= 0x391 and cp <= 0x3A9 and cp ~= 0x3A2 then return cp + 0x20 end
    if cp >= 0x410 and cp <= 0x42F then return cp + 0x20 end
    if cp >= 0x400 and cp <= 0x40F then return cp + 0x80 end
    if cp == 0x3C2 then return 0x3C3 end                                   -- final sigma
    if cp == 0x2126 or cp == 0x212A or cp == 0x212B then return cp - 0x1F60 end   -- ohm, kelvin, angstrom
    if cp == 0x17F then return 0x73 end                                    -- long s
    if cp == 0x1E9E then return 0xDF end                                   -- capital sharp s
    return cp
end

local function fold(text, full)
    if not text:find("[\128-\255]") then return text:lower() end   -- ASCII only, and the locale is C
    local out = {}
    for _, cp in ipairs(utf8_codepoints(text)) do
        local folded = fold_code_point(cp, full)
        out[#out + 1] = type(folded) == "string" and folded or utf8_encode(folded)
    end
    return table.concat(out)
end

local function casefold(text) return fold(text, true) end    -- QString::toCaseFolded()
local function simple_fold(text) return fold(text, false) end -- QRegularExpression::CaseInsensitiveOption

local function replace_all(text, plain, replacement)
    local pattern = plain:gsub("[%^%$%(%)%%%.%[%]%*%+%-%?]", "%%%1")
    return (text:gsub(pattern, function() return replacement end))
end

local function split_plain(text, separator)
    local parts, pos = {}, 1
    while true do
        local first, last = text:find(separator, pos, true)
        if not first then
            parts[#parts + 1] = text:sub(pos)
            return parts
        end
        parts[#parts + 1] = text:sub(pos, first - 1)
        pos = last + 1
    end
end

-- One whole-word, case-insensitive replacement: a word is not part of a longer identifier.
-- The fallback words are ASCII, so lowercasing in the C locale is the whole of case folding.
local function replace_word(source, key, value)
    local lowered, needle = source:lower(), key:lower()
    local out, pos = {}, 1
    while true do
        local first, last = lowered:find(needle, pos, true)
        if not first then break end
        local before = first > 1 and lowered:sub(first - 1, first - 1) or ""
        local after = lowered:sub(last + 1, last + 1)
        if not before:match("[A-Za-z0-9_]") and not after:match("[A-Za-z0-9_]") then
            out[#out + 1] = source:sub(pos, first - 1)
            out[#out + 1] = value
            pos = last + 1
        else
            out[#out + 1] = source:sub(pos, first)
            pos = first + 1
        end
    end
    out[#out + 1] = source:sub(pos)
    return table.concat(out)
end

local function catalog_chain(catalog)
    -- Case-insensitive view of the catalog; a folded key with two translations is dropped.
    local folded, ambiguous = {}, {}
    for key, value in pairs(catalog) do
        local key_fold = casefold(key)
        if folded[key_fold] == nil then
            folded[key_fold] = value
        elseif folded[key_fold] ~= value then
            ambiguous[key_fold] = true
        end
    end
    for key_fold in pairs(ambiguous) do folded[key_fold] = nil end

    -- Keys with placeholders, longest first. A key without letters ("%1 (%2)") is a guard that
    -- keeps formula-like text away from the word fallback; it is tried after the " · " parts.
    local patterns = {}
    for _, key in ipairs(sorted_keys(catalog)) do
        if key:find("%%[1-9]") then
            local segments, indexes, position = {}, {}, 1
            while true do
                local first, last = key:find("%%[1-9]", position)
                if not first then
                    segments[#segments + 1] = key:sub(position)
                    break
                end
                segments[#segments + 1] = key:sub(position, first - 1)
                indexes[#indexes + 1] = tonumber(key:sub(last, last))
                position = last + 1
            end
            local generic = true
            for _, cp in ipairs(utf8_codepoints(key)) do
                if is_letter(cp) then
                    generic = false
                    break
                end
            end
            local literals, counts, longest = {}, {}, ""
            for i, segment in ipairs(segments) do
                literals[i] = simple_fold(segment)
                counts[i] = ulen(segment)
                if #literals[i] > #longest then longest = literals[i] end
            end
            patterns[#patterns + 1] = {
                key = key, literals = literals, counts = counts, longest = longest, indexes = indexes,
                translation = catalog[key], generic = generic,
            }
        end
    end
    table.sort(patterns, function(a, b)
        local la, lb = ulen(a.key), ulen(b.key)
        if la ~= lb then return la > lb end
        return a.key < b.key
    end)

    -- The match of "^literal(.+?)literal(.+?)$" on source: every argument takes as little as it can,
    -- never spans a line, and the last literal may end before a newline that ends the string.
    local function match_pattern(pattern, source, folded_source)
        -- every literal piece of the key has to occur in the string, which rules out most keys
        if pattern.longest ~= "" and not folded_source:find(pattern.longest, 1, true) then return nil end
        local literals, counts = pattern.literals, pattern.counts
        local captures = {}
        local function step(index, pos)
            local need = counts[index]
            if need > 0 then
                local stop = pos
                for _ = 1, need do
                    local _, size = utf8_decode(source, stop)
                    if not size then return false end
                    stop = stop + size
                end
                if simple_fold(source:sub(pos, stop - 1)) ~= literals[index] then return false end
                pos = stop
            end
            if index == #literals then
                return pos == #source + 1 or (pos == #source and source:byte(#source) == 10)
            end
            local stop = pos
            while true do
                local cp, size = utf8_decode(source, stop)
                if not size or cp == 10 then break end
                stop = stop + size
                captures[index] = source:sub(pos, stop - 1)
                if step(index + 1, stop) then return true end
            end
            captures[index] = nil
            return false
        end
        return step(1, 1) and captures or nil
    end

    local function by_pattern(source, include_generic)
        local folded_source = simple_fold(source)
        for _, pattern in ipairs(patterns) do
            if include_generic or not pattern.generic then
                local captures = match_pattern(pattern, source, folded_source)
                if captures then
                    local translation, seen, order = pattern.translation, {}, {}
                    for i, number in ipairs(pattern.indexes) do
                        if not seen[number] then
                            seen[number] = captures[i]
                            order[#order + 1] = number
                        end
                    end
                    for _, number in ipairs(order) do
                        translation = replace_all(translation, "%" .. number, seen[number])
                    end
                    return translation
                end
            end
        end
        return nil
    end

    -- The word-level fallback: plain catalog words of at least three letters, longest first.
    local words, values, ambiguous_words = {}, {}, {}
    for _, key in ipairs(sorted_keys(catalog)) do
        local value = catalog[key]
        if ulen(key) >= 3 and key ~= value and not key:find("%%", 1, true) then
            local letters, plain = 0, true
            for _, cp in ipairs(utf8_codepoints(key)) do
                if is_letter(cp) then
                    if cp > 0x7F then
                        plain = false
                        break
                    end
                    letters = letters + 1
                elseif not (is_space(cp) or cp == 0x27 or cp == 0x2D) then
                    plain = false
                    break
                end
            end
            if plain and letters >= 3 then
                local key_fold = casefold(key)
                if words[key_fold] == nil then
                    words[key_fold] = key
                    values[key_fold] = value
                elseif values[key_fold] ~= value then
                    ambiguous_words[key_fold] = true
                end
            end
        end
    end
    local fallback = {}
    for key_fold, key in pairs(words) do
        if not ambiguous_words[key_fold] then fallback[#fallback + 1] = { key = key, value = values[key_fold] } end
    end
    table.sort(fallback, function(a, b)
        if #a.key ~= #b.key then return #a.key > #b.key end
        return a.key < b.key
    end)

    local function by_fallback(source)
        for _, entry in ipairs(fallback) do
            source = replace_word(source, entry.key, entry.value)
        end
        return source
    end

    -- LanguageManager::text(): returns the translation and whether the catalog answered. With
    -- with_fallback the word-level fallback runs on what the catalog did not resolve, as in Arabic.
    local translate_catalog, text
    translate_catalog = function(source, with_fallback)
        -- A Study Hub bullet keeps the sentence as its key; the prefix is decorative.
        local bullet = "\226\128\162  "   -- "•  "
        if source:sub(1, #bullet) == bullet then
            local body = source:sub(#bullet + 1)
            local translated = text(body, with_fallback)
            if translated ~= body then return bullet .. translated, true end
        end
        if catalog[source] then return catalog[source], true end
        local source_fold = casefold(source)
        if folded[source_fold] then return folded[source_fold], true end
        local patterned = by_pattern(source, false)
        if patterned then return patterned, true end
        -- "04 · Wave Interference (Double-Slit)": each part is a sentence of its own.
        for _, separator in ipairs({ "  \194\183  ", " \194\183 " }) do   -- "  ·  " and " · "
            if source:find(separator, 1, true) then
                local parts = split_plain(source, separator)
                if #parts >= 2 and #parts <= 3 then
                    local translated, changed = {}, false
                    for i, part in ipairs(parts) do
                        translated[i] = text(part, with_fallback)
                        if translated[i] ~= part then changed = true end
                    end
                    if changed then return table.concat(translated, separator), true end
                end
            end
        end
        patterned = by_pattern(source, true)
        if patterned then return patterned, true end
        return source, false
    end

    text = function(source, with_fallback)
        if source == "" then return source end
        local translated, resolved = translate_catalog(source, with_fallback)
        if resolved or translated ~= source then return translated end
        -- Status and error labels pad their text with a space; the catalog holds the sentence alone.
        local trimmed = trim(source)
        if #trimmed ~= #source then
            local padded, padded_resolved = translate_catalog(trimmed, with_fallback)
            if padded_resolved or padded ~= trimmed then
                local start = source:find(trimmed, 1, true)
                return source:sub(1, start - 1) .. padded .. source:sub(start + #trimmed)
            end
        end
        if not with_fallback then return source end
        return by_fallback(source)
    end
    return text
end

-- String literals of the sources, by text, with the files they occur in.
local function literals()
    local found = {}
    local function add(text, path)
        local paths = found[text]
        if not paths then
            paths = {}
            found[text] = paths
        end
        paths[path] = true
    end

    local UNESCAPE = { n = "\n", t = "\t" }
    local function unescape(piece)
        return (piece:gsub("\\(.)", function(c) return UNESCAPE[c] or c end))
    end

    for _, glob in ipairs(LITERAL_GLOBS) do
        for _, path in ipairs(list_files(glob)) do
            local text = read_text(ROOT .. "/" .. path)
            if text then
                local extension = extension_of(path)
                if extension == "cpp" or extension == "h" then
                    local pos = 1
                    while true do
                        local first, last = find_c_string(text, pos)
                        if not first then break end
                        local pieces, cursor = { text:sub(first + 1, last - 1) }, last + 1
                        while true do
                            local _, gap_end = text:find("^%s*", cursor)
                            local next_first, next_last = find_c_string(text, gap_end + 1)
                            if not next_first or next_first ~= gap_end + 1 then break end
                            pieces[#pieces + 1] = text:sub(next_first + 1, next_last - 1)
                            cursor = next_last + 1
                        end
                        local joined = {}
                        for i, piece in ipairs(pieces) do joined[i] = unescape(piece) end
                        add(table.concat(joined), path)
                        pos = cursor
                    end
                elseif extension == "ui" then
                    for inner in text:gmatch("<string>(.-)</string>") do add(unescape_html(inner), path) end
                    for _, inner in text:gmatch("<string([^%w_>][^>]*)>(.-)</string>") do
                        add(unescape_html(inner), path)
                    end
                elseif extension == "json" then
                    local function walk(node)
                        if type(node) == "string" then
                            add(node, path)
                        elseif is_array(node) then
                            for _, value in ipairs(node) do walk(value) end
                        elseif is_object(node) then
                            for key, value in pairs(node) do
                                walk(key)
                                walk(value)
                            end
                        end
                    end
                    walk(parse_json(text, path, false))
                elseif extension == "svg" then
                    for inner in text:gmatch("<text>(.-)</text>") do
                        if not inner:find("<tspan", 1, true) then add(unescape_html(inner), path) end
                    end
                    for _, inner in text:gmatch("<text([^%w_>][^>]*)>(.-)</text>") do
                        if not inner:find("<tspan", 1, true) then add(unescape_html(inner), path) end
                    end
                end
            end
        end
    end
    return found
end

local function fallback_only(catalog)
    local text = catalog_chain(catalog)
    local rows = {}
    for literal, paths in pairs(literals()) do
        if ulen(literal) <= 400 and literal:find("[A-Za-z][A-Za-z][A-Za-z]")
            and text(literal, false) == literal and text(literal, true) ~= literal then
            local names = sorted_keys(paths)
            rows[#rows + 1] = { literal = literal, paths = table.concat(names, ", ") }
        end
    end
    table.sort(rows, function(a, b)
        if a.literal ~= b.literal then return a.literal < b.literal end
        return a.paths < b.paths
    end)
    return rows
end

-- ----------------------------------------------------------------------------- entry point
local USAGE = [[
Usage: lua tools/i18n/build_catalog.lua [--check | --report]
  (no option)  (re)write assets/i18n/ar.json
  --check      verify the checked-in catalog instead of writing it
  --report     list literals that only the word-level fallback translates
]]

local function run(mode)
    local catalog, origin = build()

    if mode == "report" then
        local rows = fallback_only(catalog)
        io.write(("%d source literals are not in the catalog and are translated only by the word-level fallback:\n")
            :format(#rows))
        for _, row in ipairs(rows) do
            io.write(("  %s  [%s]\n"):format(repr(row.literal), row.paths))
        end
        return 0
    end

    if mode == "check" then
        local problems = {}
        local current = read_text(CATALOG) or ""
        current = current:gsub("\r\n", "\n")
        if current ~= render(catalog) then
            problems[#problems + 1] = "assets/i18n/ar.json is out of date: run lua tools/i18n/build_catalog.lua"
        end
        local text = source_text()
        local dynamic = dynamic_keys()
        local unknown = {}
        for _, key in ipairs(sorted_keys(dynamic)) do
            if catalog[key] == nil then unknown[#unknown + 1] = repr(key) end
        end
        if #unknown > 0 then
            problems[#problems + 1] = "tools/i18n/dynamic_keys.json lists keys that are not in the catalog: "
                .. table.concat(unknown, ", ")
        end
        local stale = {}
        for _, key in ipairs(sorted_keys(catalog)) do
            if not dynamic[key] and not referenced(key, text) then stale[#stale + 1] = key end
        end
        if #stale > 0 then
            local lines = {}
            for i, key in ipairs(stale) do lines[i] = origin[key] .. ": " .. repr(key) end
            problems[#problems + 1] = ("%d catalog keys are no longer referenced by any source; delete them or, when "
                .. "they are assembled at run time, list them in tools/i18n/dynamic_keys.json:\n  %s")
                :format(#stale, table.concat(lines, "\n  "))
        end
        if #problems > 0 then
            for _, problem in ipairs(problems) do io.stderr:write("error: " .. problem .. "\n") end
            return 1
        end
        local counts = {}
        for _, name in ipairs(SOURCES) do
            local count = 0
            for _, owner in pairs(origin) do
                if owner == name then count = count + 1 end
            end
            counts[#counts + 1] = name .. " " .. count
        end
        io.write(("catalog ok: %d keys (%s)\n"):format(count_keys(catalog), table.concat(counts, ", ")))
        return 0
    end

    local file = assert(io.open(CATALOG, "wb"))
    file:write(render(catalog))
    file:close()
    io.write(("wrote assets/i18n/ar.json: %d keys\n"):format(count_keys(catalog)))
    return 0
end

local check, report = false, false
for _, argument in ipairs(arg or {}) do
    if argument == "--check" then
        check = true
    elseif argument == "--report" then
        report = true
    elseif argument == "--help" or argument == "-h" then
        io.write(USAGE)
        os.exit(0)
    else
        io.stderr:write("usage error: unknown argument " .. argument .. "\n" .. USAGE)
        os.exit(2)
    end
end

local ok, result = pcall(run, report and "report" or (check and "check" or "build"))
if not ok then
    io.stderr:write("error: " .. (type(result) == "table" and result.catalog or tostring(result)) .. "\n")
    os.exit(1)
end
os.exit(result)
