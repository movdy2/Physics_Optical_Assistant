#!/usr/bin/env lua
-- Check the Arabic catalog sources against the shared glossary (docs/ARABIC_GLOSSARY.md).
--
-- The glossary is the one place where the project decides how a physics term is written in
-- Arabic. This script reads its tables and holds assets/i18n/src/ar-*.json to them:
--
--   * a form in the "Avoid" column must not appear in any translation, and
--   * a term in the "Arabic" column must still be used by at least one translation, so the
--     glossary cannot silently drift away from the catalog.
--
-- Usage:
--     lua tools/i18n/check_glossary.lua           check and print a summary
--     lua tools/i18n/check_glossary.lua --quiet   print problems only
--
-- Only the Lua standard library is used (Lua 5.3 or newer). The application build does not run
-- this script; the CTest i18n_glossary_terms does when a Lua interpreter is found.

assert(os.setlocale("C"), "cannot set a stable C locale")

-- ----------------------------------------------------------------------------- paths
local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    return source:match("^(.*)[/\\][^/\\]*$") or "."
end

local root = script_directory():gsub("[/\\]+$", "") .. "/../.."
local glossary_path = root .. "/docs/ARABIC_GLOSSARY.md"
local source_directory = root .. "/assets/i18n/src"
local source_names = { "ar-ui.json", "ar-content.json", "ar-lessons.json", "ar-core.json" }

local quiet = false
for _, a in ipairs(arg or {}) do
    if a == "--quiet" then
        quiet = true
    elseif a == "--help" or a == "-h" then
        print("Usage: lua tools/i18n/check_glossary.lua [--quiet]")
        os.exit(0)
    else
        io.stderr:write("unknown argument: " .. a .. "\n")
        os.exit(2)
    end
end

-- ----------------------------------------------------------------------------- Arabic text
-- Words are compared without diacritics and with the alef, taa marbuta and alef maqsura
-- spellings folded, so "السماكة" and "السماكه" are one word. The definite article and one
-- proclitic (و ب ك ل ف) are optional on either side, so "بالموشور" is the word "موشور".
local MARKS = { [0x0640] = true, [0x064B] = true, [0x064C] = true, [0x064D] = true, [0x064E] = true,
                [0x064F] = true, [0x0650] = true, [0x0651] = true, [0x0652] = true, [0x0653] = true,
                [0x0654] = true, [0x0655] = true, [0x0670] = true, [0x061C] = true, [0x200E] = true,
                [0x200F] = true }
local FOLD = { [0x0623] = 0x0627, [0x0625] = 0x0627, [0x0622] = 0x0627, [0x0671] = 0x0627,
               [0x0629] = 0x0647, [0x0649] = 0x064A }
local PROCLITIC = { [0x0648] = true, [0x0628] = true, [0x0643] = true, [0x0644] = true, [0x0641] = true }
local ALEF, LAM = 0x0627, 0x0644
local ALEF_TEXT = utf8.char(ALEF)
local ARABIC_COMMA = utf8.char(0x060C)

local function is_arabic_letter(cp)
    return (cp >= 0x0621 and cp <= 0x064A) or (cp >= 0x0671 and cp <= 0x06D3)
end

local function tail(cs, from)
    local out = {}
    for i = from, #cs do out[#out + 1] = cs[i] end
    return out
end

local function text_of(cs)
    return utf8.char(table.unpack(cs))
end

-- Every spelling a word is compared by: itself, without the article, without a proclitic, and
-- without both. Two words are the same when their spellings overlap.
local function spellings(cs)
    local out = { text_of(cs) }
    local body = cs
    if #cs >= 4 and cs[1] == ALEF and cs[2] == LAM then body = tail(cs, 3)
    elseif #cs >= 4 and cs[1] == LAM and cs[2] == LAM then body = tail(cs, 3) end
    if body ~= cs then out[#out + 1] = text_of(body) end
    if #body >= 4 and PROCLITIC[body[1]] then
        local stripped = tail(body, 2)
        out[#out + 1] = text_of(stripped)
        if #stripped >= 4 and stripped[1] == ALEF and stripped[2] == LAM then
            out[#out + 1] = text_of(tail(stripped, 3))
        end
    end
    return out
end

-- The words of a text: every run of Arabic letters, marks removed, as a list of spellings.
local function words(text)
    local out, current = {}, {}
    local function flush()
        if #current > 0 then
            local folded = {}
            for i, cp in ipairs(current) do folded[i] = FOLD[cp] or cp end
            out[#out + 1] = spellings(folded)
            current = {}
        end
    end
    local ok, err = pcall(function()
        for _, cp in utf8.codes(text) do
            if MARKS[cp] then -- a mark never ends a word
            elseif is_arabic_letter(cp) then current[#current + 1] = cp
            else flush() end
        end
    end)
    if not ok then error("not valid UTF-8: " .. tostring(err), 0) end
    flush()
    return out
end

-- The accusative ending "ًا" leaves an alef once the tanween is removed, so a word also matches
-- the same word plus one trailing alef ("منشورًا" is "منشور").
local function same_word(a, b)
    for _, x in ipairs(a) do
        for _, y in ipairs(b) do
            if x == y or x == y .. ALEF_TEXT or y == x .. ALEF_TEXT then return true end
        end
    end
    return false
end

-- Index of the first position where the phrase (a list of words) occurs, or nil.
local function find_phrase(haystack, phrase)
    if #phrase == 0 or #phrase > #haystack then return nil end
    for i = 1, #haystack - #phrase + 1 do
        local match = true
        for j = 1, #phrase do
            if not same_word(haystack[i + j - 1], phrase[j]) then
                match = false
                break
            end
        end
        if match then return i end
    end
    return nil
end

-- ----------------------------------------------------------------------------- input
local problems = {}
local function problem(message)
    problems[#problems + 1] = message
end

local function read_file(path)
    local file = io.open(path, "rb")
    if not file then return nil end
    local text = file:read("a")
    file:close()
    return text
end

local function trim(s)
    return (s:gsub("^%s+", ""):gsub("%s+$", ""))
end

local function unescape(s)
    return (s:gsub("\\(.)", function(c)
        if c == "n" then return "\n" elseif c == "t" then return "\t" else return c end
    end))
end

-- One translation per line, the format the sources keep and build_catalog.lua reads.
local entries = {}
for _, name in ipairs(source_names) do
    local path = source_directory .. "/" .. name
    local text = read_file(path)
    if not text then
        problem("cannot read " .. path)
    else
        local line_number = 0
        for line in text:gmatch("[^\n]+") do
            line_number = line_number + 1
            if line ~= "{" and line ~= "}" and trim(line) ~= "" then
                local key, value = line:match('^  "(.-)": "(.-)",?$')
                if key then
                    local ok, parsed = pcall(words, unescape(value))
                    if ok then
                        entries[#entries + 1] = { source = name, line = line_number, key = unescape(key),
                                                  value = unescape(value), words = parsed }
                    else
                        problem(name .. ":" .. line_number .. ": " .. tostring(parsed))
                    end
                else
                    problem(name .. ":" .. line_number .. ": not a \"key\": \"value\" line: " .. line:sub(1, 80))
                end
            end
        end
    end
end

-- The checked tables are the ones headed "English | Arabic | Avoid | Notes".
local terms = {}
local glossary = read_file(glossary_path)
if not glossary then
    problem("cannot read " .. glossary_path)
else
    local line_number, in_table = 0, false
    for line in glossary:gmatch("[^\n]+") do
        line_number = line_number + 1
        local cells = {}
        for cell in line:gmatch("[^|]+") do cells[#cells + 1] = trim(cell) end
        if line:match("^%s*|") then
            if cells[1] == "English" and cells[2] == "Arabic" and cells[3] == "Avoid" then
                in_table = true
            elseif in_table and not cells[1]:match("^-+$") then
                local english, arabic, avoid = cells[1], cells[2] or "", cells[3] or ""
                if english == "" or arabic == "" then
                    problem("ARABIC_GLOSSARY.md:" .. line_number .. ": a row needs an English and an Arabic term")
                else
                    local term = { line = line_number, english = english, arabic = arabic,
                                   banned = {}, banned_words = {}, words = words(arabic) }
                    -- The Arabic comma is two bytes; a byte set would cut Arabic words in half.
                    for form in avoid:gsub(ARABIC_COMMA, ","):gmatch("[^,]+") do
                        form = trim(form)
                        if form ~= "" then
                            term.banned[#term.banned + 1] = form
                            term.banned_words[#term.banned_words + 1] = words(form)
                        end
                    end
                    terms[#terms + 1] = term
                end
            end
        else
            in_table = false
        end
    end
end

-- ----------------------------------------------------------------------------- checks
local by_english = {}
for _, term in ipairs(terms) do
    local key = term.english:lower()
    if by_english[key] and by_english[key].arabic ~= term.arabic then
        problem(string.format("ARABIC_GLOSSARY.md:%d: \"%s\" is listed as both \"%s\" and \"%s\"",
                              term.line, term.english, by_english[key].arabic, term.arabic))
    end
    by_english[key] = term
end

local with_banned = 0
for _, term in ipairs(terms) do
    if #term.banned > 0 then with_banned = with_banned + 1 end
    local used = 0
    for _, entry in ipairs(entries) do
        if find_phrase(entry.words, term.words) then used = used + 1 end
        for i, banned in ipairs(term.banned_words) do
            if #banned > 0 and find_phrase(entry.words, banned) then
                problem(string.format("banned form \"%s\" (use \"%s\") in %s:%d\n    %s\n    => %s",
                                      term.banned[i], term.arabic, entry.source, entry.line,
                                      entry.key:sub(1, 100), entry.value:gsub("\n", "\\n"):sub(1, 100)))
            end
        end
    end
    if used == 0 then
        problem(string.format("ARABIC_GLOSSARY.md:%d: \"%s\" is not used by any translation (looked for \"%s\")",
                              term.line, term.arabic, term.english))
    end
end

if #problems > 0 then
    for _, message in ipairs(problems) do io.stderr:write("glossary: " .. message .. "\n") end
    io.stderr:write(string.format("glossary: %d problem(s); %d terms, %d translations scanned\n",
                                  #problems, #terms, #entries))
    os.exit(1)
end

if not quiet then
    print(string.format("glossary ok: %d terms (%d with a banned form), %d translations scanned",
                        #terms, with_banned, #entries))
end
