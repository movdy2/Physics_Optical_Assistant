#!/usr/bin/env lua
-- Check that every `path:line` citation in the docs still resolves.
--
-- The to-do list and the architecture notes cite the source by file and line, and those
-- numbers drift every time the file above them changes. A stale citation is worse than no
-- citation: it reads as verified and sends the next reader to a line that no longer says what
-- the doc claims. This checks the two things that can be checked mechanically:
--
--   * the file exists;
--   * the line number is inside it;
--   * (with --name) the line actually mentions the symbol the sentence names.
--
-- It cannot check that the sentence is true - only that the line is there to be read.
--
-- Usage:
--   verify_doc_citations.lua [--root DIR] [--name] [FILE...]
--
-- With no FILE, every tracked *.md is checked. Exit status is 1 when a citation fails.
--
-- The --name mode catches `Symbol` (`path:42`) pairs and asserts the symbol appears on that
-- line, which is the failure this repository has actually shipped twice: a citation that was
-- correct when written and pointed three lines off by the time it was read. A pair that cites a
-- list - `WaveExperiments.h:103, 107` - pairs the symbol with the first number only and ranges the
-- rest: a sentence may name several symbols for one group, so which number belongs to which symbol
-- is not in the text. Written that way the list is at least no longer skipped (it used to parse as
-- nothing, and two numbers in docs/PROJECT_TODO.md drifted three and four lines while it passed).
--
-- Only the Lua standard library is used, and it runs on Lua 5.1 through 5.4: the Windows CI runner
-- installs 5.1 from its package manager, so `goto` is avoided and the few 5.2+ io forms are shimmed
-- (see read_stream). The citation grammar is spelled out in Lua rather than
-- handed to a regex engine because it is small - a repository path with one of a fixed set of
-- prefixes and extensions, then an optional :line - and reading it here keeps the tool free of any
-- dependency on grep, sed or the host's locale.
--
-- Document text is read as bytes and split on the newline character alone, the way the Python
-- tool's str.split('\n') did, because the line numbers in the docs were written against that.

assert(os.setlocale("C"), "cannot set a stable C locale")   -- byte order and format rules
local is_windows = package.config:sub(1, 1) == "\\"

-- ------------------------------------------------------------------ filesystem and output

local function shell_quote(value)
    if is_windows then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

-- Reads a whole file. "a" is the 5.2+ form; 5.1 spells it "*a". Written out so the tool runs on
-- the 5.1 that the Windows CI runner's package manager installs, where LuaU patterns differ too.
local function read_stream(handle)
    if setfenv then return handle:read("*a") end          -- Lua 5.1
    return handle:read("a")
end

local function read_all(path)
    -- Binary mode on purpose: no newline translation, so a CRLF document keeps the numbering its
    -- citations were written against.
    local file, error_message = io.open(path, "rb")
    if not file then return nil, error_message end
    local body = read_stream(file)
    file:close()
    return body
end

local function write_stdout(message) io.write(message, "\n") end
local function write_stderr(message) io.stderr:write(message, "\n") end

local function path_exists(path)
    local file = io.open(path, "rb")
    if file then file:close() return true end
    -- A directory may open as a file on one platform and not another; ask the shell once.
    if is_windows then
        local ok = os.execute("if exist " .. shell_quote(path) .. " (exit 0) else (exit 1)")
        return ok == true or ok == 0
    end
    local ok = os.execute("test -e " .. shell_quote(path))
    return ok == true or ok == 0
end

local function join(base, relative)
    -- The docs always use POSIX separators and git hands them back that way on every platform, so
    -- the strings stay POSIX and only the filesystem calls see the host's own convention.
    if base == nil or base == "" or base == "." then return relative end
    if base:sub(-1) == "/" then return base .. relative end
    return base .. "/" .. relative
end

local function split_lines(body)
    -- Python's str.split('\n'): a trailing newline yields one final empty element, which keeps the
    -- line count identical to the tool this replaced.
    local lines = {}
    local first = 1
    while true do
        local newline = body:find("\n", first, true)
        if not newline then
            lines[#lines + 1] = body:sub(first)
            return lines
        end
        lines[#lines + 1] = body:sub(first, newline - 1)
        first = newline + 1
    end
end

-- ------------------------------------------------------------------ arguments
--
-- The option set and the `--root=DIR` form are what argparse accepted, so a caller that already
-- invoked the Python tool keeps working against this one unchanged.

local USAGE = [[
Check that every `path:line` citation in the docs still resolves.

Usage: verify_doc_citations.lua [--root DIR] [--name] [FILE...]

  --root DIR   repository root the cited paths are relative to (default: .)
  --name       also require the cited symbol to appear on the cited line
  FILE...      documents to check (default: every tracked *.md)]]

local function parse_arguments(arguments)
    local options = { files = {}, root = ".", name = false }
    local index = 1
    while index <= #arguments do
        local argument = arguments[index]
        if argument == "--name" then
            options.name = true
        elseif argument == "--root" then
            index = index + 1
            if arguments[index] == nil then error("--root needs a directory", 0) end
            options.root = arguments[index]
        elseif argument:sub(1, 7) == "--root=" then
            options.root = argument:sub(8)
        elseif argument == "--help" or argument == "-h" then
            options.help = true
        elseif argument:sub(1, 1) == "-" and argument ~= "-" then
            error("unrecognised option: " .. argument, 0)
        else
            options.files[#options.files + 1] = argument
        end
        index = index + 1
    end
    return options
end

-- ------------------------------------------------------------------ character classes

-- `\w` in the pattern the Python tool used.
local function is_word_byte(byte)
    return (byte >= 48 and byte <= 57) or (byte >= 65 and byte <= 90) or (byte >= 97 and byte <= 122) or byte == 95
end

-- `[\w./-]`, the bytes a repository path may continue with.
local function is_path_byte(byte)
    return is_word_byte(byte) or byte == 46 or byte == 47 or byte == 45      -- '.' '/' '-'
end

-- `\s` in the ASCII sense argparse and the old regex used.
local function is_space_byte(byte)
    return byte == 32 or (byte ~= nil and byte >= 9 and byte <= 13)
end

-- Strips leading and trailing whitespace. Not `gsub("^%s+")`: Lua 5.1's %s does not match a
-- carriage return, so the same line would render differently on Windows than on Linux.
local function trim(text)
    local first, last = 1, #text
    while first <= last and is_space_byte(text:byte(first)) do first = first + 1 end
    while last >= first and is_space_byte(text:byte(last)) do last = last - 1 end
    return text:sub(first, last)
end

-- `.github` is here because it holds the workflows this file's own §13 cites. It was absent until
-- 2026-12-13, so every `path:.github/workflows/...` citation was silently not checked at all - the
-- same failure mode this tool exists to prevent, in the tool itself. A prefix may contain a dot, so
-- the scan below takes the word before the slash rather than a run of [A-Za-z0-9_].
local CITATION_PREFIXES = { src = true, tests = true, tools = true, packaging = true, docs = true,
                            assets = true, [".github"] = true }
local CITATION_EXTENSIONS = { cpp = true, h = true, txt = true, py = true, lua = true, md = true,
                              cmake = true, json = true, sql = true, ui = true, yml = true, yaml = true }

-- ------------------------------------------------------------------ the citation grammar

-- A run of ASCII digits from `at`; returns the run and the position after it. Written out rather
-- than `text:match("^%d+", at)` because whether `^` anchors at the init position or at the start of
-- the string changed between Lua versions, and this tool must behave the same on all of them.
local function digits_at(text, at)
    local stop = at
    while stop <= #text do
        local byte = text:byte(stop)
        if byte < 48 or byte > 57 then break end
        stop = stop + 1
    end
    if stop == at then return nil, at end
    return text:sub(at, stop - 1), stop
end

-- A run of [A-Za-z0-9_] from `at`; returns the run and the position after it.
local function word_at(text, at)
    local stop = at
    while stop <= #text and is_word_byte(text:byte(stop)) do stop = stop + 1 end
    return text:sub(at, stop - 1), stop
end

-- `((?:src|tests|tools|packaging|docs|assets)/[\w./-]+\.(?:cpp|h|...))(?::(\d+))?` at `at`.
-- Returns path, line (or nil), and the position after the match, or nil when it does not match.
-- A prefix is the token before the first slash: word bytes plus '.', so `.github` is one token.
local function prefix_at(text, at)
    local stop = at
    while stop <= #text do
        local byte = text:byte(stop)
        if not is_word_byte(byte) and byte ~= 46 then break end          -- 46 = '.'
        stop = stop + 1
    end
    return text:sub(at, stop - 1), stop
end

local function citation_at(text, at)
    local prefix, after_prefix = prefix_at(text, at)
    if not CITATION_PREFIXES[prefix] then return nil end
    if text:byte(after_prefix) ~= 47 then return nil end                 -- '/'
    -- The pattern's [\w./-]+ is greedy, and the extension it keeps is the last `.word` in the run.
    -- Walking back from the end of the run picks exactly that, and requiring the extension to end
    -- the run is the same thing as the regex failing to backtrack past it.
    local stop = after_prefix
    while stop <= #text and is_path_byte(text:byte(stop)) do stop = stop + 1 end
    local run = text:sub(after_prefix + 1, stop - 1)
    local dot = run:match("^.*()%.")
    if not dot then return nil end
    local extension, extension_stop = word_at(run, dot + 1)
    if not CITATION_EXTENSIONS[extension] or extension_stop - 1 ~= #run then return nil end
    local path = prefix .. "/" .. run
    local finish = after_prefix + #run
    local line
    if text:byte(finish + 1) == 58 then                                  -- ':'
        local digits, after_digits = digits_at(text, finish + 2)
        if digits then line = tonumber(digits) finish = after_digits - 1 end
    end
    return path, line, finish
end

-- Every citation in `text`, in reading order: { path = ..., line = ... | nil, start = offset }.
local function citations(text)
    local results = {}
    local position = 1
    while position <= #text do
        -- A citation can only begin at a prefix word, so jump between prefix occurrences instead of
        -- testing every byte.
        local next_at = nil
        for prefix in pairs(CITATION_PREFIXES) do
            local from = position
            while true do
                local at = text:find(prefix, from, true)
                if not at then break end
                local before_ok = at == 1 or not is_word_byte(text:byte(at - 1))
                local path = at
                if before_ok then
                    local cited, line, finish = citation_at(text, at)
                    if cited then
                        -- Keep the earliest match so document order is preserved.
                        if next_at == nil or at < next_at.at then
                            next_at = { at = at, path = cited, line = line, finish = finish }
                        end
                        break
                    end
                end
                from = at + 1
            end
        end
        if not next_at then break end
        results[#results + 1] = { path = next_at.path, line = next_at.line, start = next_at.at }
        position = next_at.finish + 1
    end
    return results
end

-- `\`([A-Za-z_]\w*)`\s*\(`(?::(\d+)|([^`:]+):(\d+))`\)`, as { symbol, bare_line, path, line, start }.
local function pair_at(text, opening)
    local after_tick = opening + 1
    local first = text:byte(after_tick)
    local symbol, after_symbol = word_at(text, after_tick)
    -- [A-Za-z_]: a word byte, but not a digit.
    local starts_ok = symbol ~= "" and first ~= nil and is_word_byte(first) and not (first >= 48 and first <= 57)
    if not starts_ok or text:byte(after_symbol) ~= 96 then return nil end          -- closing '`'
    local cursor = after_symbol + 1
    while is_space_byte(text:byte(cursor)) do cursor = cursor + 1 end
    if text:byte(cursor) ~= 40 or text:byte(cursor + 1) ~= 96 then return nil end    -- '(`'
    local inner_end = text:find("`", cursor + 2, true)
    if not inner_end or text:byte(inner_end + 1) ~= 41 then return nil end           -- ')'
    local inner = text:sub(cursor + 2, inner_end - 1)
    -- `WaveExperiments.h:103, 107` cites two lines of one file. The list is split off first: the
    -- first number is the one paired with the symbol (a sentence may name several symbols for the
    -- group, so which belongs to which line cannot be read off the text), and the rest are only
    -- ranged, which is unambiguous. Without this the whole string fails to parse and the citation is
    -- silently not checked at all - which is how the two stale numbers in docs/PROJECT_TODO.md lived.
    local more_lines
    local head, first, tail = inner:match("^(.-):(%d+)%s*,%s*(%d[%d,%s]*)$")
    if head then
        -- The first number stays paired with the symbol; every number in the list is ranged.
        inner = head .. ":" .. first
        more_lines = {}
        for number in tail:gmatch("%d+") do more_lines[#more_lines + 1] = tonumber(number) end
    end
    local bare = inner:match("^:(%d+)$")
    local path, line = inner:match("^([^`:]+):(%d+)$")
    if not bare and not path then return nil end
    return { start = opening, symbol = symbol, finish = inner_end + 1,
             bare_line = bare and tonumber(bare) or nil,
             path = path, line = line and tonumber(line) or nil, more_lines = more_lines }
end

-- Every `Sym` (`path:42`) or `Sym` (`:42`) in reading order. Written as a scan rather than a regex
-- because Lua patterns cannot express the alternation, and without `goto` so Lua 5.1 runs it.
local function pairs_in(text)
    local results = {}
    local position = 1
    while true do
        local opening = text:find("`", position, true)
        if not opening then return results end
        local pair = pair_at(text, opening)
        if pair then
            results[#results + 1] = pair
            position = pair.finish + 1
        else
            position = opening + 1
        end
    end
end

-- ------------------------------------------------------------------ the check

local DELETED_WORDS = { "deleted", "removed", "gone", "no longer", "used to" }

-- Removes every literal occurrence of `needle` from `text`. Used to take the citation out of a
-- sentence before looking for the history words, so a file named `Gone.cpp` cannot excuse its own
-- absence - only prose that says the file was deleted can.
local function strip_literal(text, needle)
    if needle == nil or needle == "" then return text end
    local output, position = {}, 1
    while true do
        local at, after = text:find(needle, position, true)
        if not at then break end
        output[#output + 1] = text:sub(position, at - 1)
        position = after + 1
    end
    output[#output + 1] = text:sub(position)
    return table.concat(output, " ")
end

local function mentions_deleted_word(text)
    for _, phrase in ipairs(DELETED_WORDS) do
        local from = 1
        while true do
            local at = text:find(phrase, from, true)
            if not at then break end
            -- `\b(phrase)\b`: the boundary is a word byte on both sides of the whole phrase.
            local before = at > 1 and is_word_byte(text:byte(at - 1)) or false
            local after_byte = text:byte(at + #phrase)
            local after = after_byte ~= nil and is_word_byte(after_byte) or false
            if not before and not after then return true end
            from = at + 1
        end
    end
    return false
end

-- The per-file work, split out so a file that cannot be read can be reported and skipped without a
-- `goto` - this script must run under Lua 5.1, which is what the Windows CI runner's package
-- manager installs, and that version has no goto.
local function check_document(root, path, body, check_names, failures, state)
    local lines = split_lines(body)
    -- Line by line for the path and range checks, so the reported line is the reader's.
    for number, text in ipairs(lines) do
        for _, citation in ipairs(citations(text)) do
            state.checked = state.checked + 1
            if not path_exists(join(root, citation.path)) then
                -- A history document may name a file it says was deleted; that is a fact about
                -- the past, not a broken reference. Only the words on the same line decide it,
                -- and the citation itself is not one of those words: the Python tool searched
                -- the raw line, so a missing `src/Gone.cpp` passed because "Gone" is on its
                -- own list, and any citation of a missing file whose name contains "removed",
                -- "deleted", "gone", "no longer" or "used to" was reported as resolving.
                if not mentions_deleted_word(strip_literal(text, citation.path)) then
                    failures[#failures + 1] = path .. ":" .. number .. ": no such file: " .. citation.path
                end
            elseif citation.line then
                local target = read_all(join(root, citation.path))
                if target then
                    local total = #split_lines(target)
                    if citation.line > total then
                        failures[#failures + 1] = path .. ":" .. number .. ": " .. citation.path .. ":" ..
                            citation.line .. " is past the end (" .. total .. " lines)"
                    end
                end
            end
        end
    end
    if not check_names then return end
    -- A `Sym` (`:42`) pair means "line 42 of the file the prose named last" - either a
    -- `path:99` citation or the target of an earlier pair. Walk the text in document order so
    -- that "named last" means what a reader would take it to mean.
    local named = {}
    for _, citation in ipairs(citations(body)) do
        if citation.line then named[#named + 1] = { start = citation.start, path = citation.path } end
    end
    local pairs_list = pairs_in(body)
    for _, pair in ipairs(pairs_list) do
        if pair.path then named[#named + 1] = { start = pair.start, path = pair.path } end
    end
    table.sort(named, function(left, right) return left.start < right.start end)
    -- Every line in a `path:103, 107` list, so a number past the end of the file is reported even
    -- though only the first one is symbol-checked.
    for _, pair in ipairs(pairs_list) do
        if pair.path and pair.more_lines then
            local resolved = read_all(join(root, pair.path))
            if resolved then
                local total = #split_lines(resolved)
                for _, extra in ipairs(pair.more_lines) do
                    if extra > total then
                        failures[#failures + 1] = path .. ": " .. pair.path .. ":" .. extra ..
                            " is past the end (" .. total .. " lines)"
                    end
                end
            end
        end
    end
    for _, pair in ipairs(pairs_list) do
        local target, line = pair.path, pair.line or pair.bare_line
        if pair.bare_line then
            target = nil
            for _, candidate in ipairs(named) do
                if candidate.start < pair.start then target = candidate.path end
            end
        end
        -- A bare pair with nothing above it has no file to inherit, and a missing target was
        -- already reported by the path check; both leave this pair alone.
        if target ~= nil and path_exists(join(root, target)) then
            local resolved = read_all(join(root, target))
            if resolved then
                local target_lines = split_lines(resolved)
                if line <= #target_lines then
                    state.checked = state.checked + 1
                    if not target_lines[line]:find(pair.symbol, 1, true) then
                        local shown = trim(target_lines[line]):sub(1, 60)
                        failures[#failures + 1] = path .. ": `" .. pair.symbol .. "` cited at " ..
                            target .. ":" .. line .. ", but that line reads \"" .. shown .. "\""
                    end
                end
            end
        end
    end
end

local function check(root, files, check_names)
    local failures = {}
    local state = { checked = 0 }
    for _, path in ipairs(files) do
        local body, read_error = read_all(join(root, path))
        if not body then
            failures[#failures + 1] = path .. ": cannot read (" .. tostring(read_error) .. ")"
        else
            check_document(root, path, body, check_names, failures, state)
        end
    end
    return state.checked, failures
end

-- ------------------------------------------------------------------ main

-- Runs `git ls-files '*.md'` in `root`. The command is built twice on purpose: `cd DIR && git` is a
-- POSIX-shell line, so on Windows - where io.popen goes through cmd.exe - it has to be `cd /d DIR`
-- with the directory in double quotes and a forward-slash spelling git accepts, because a backslash
-- path and a quoted `*.md` are both mangled by the shell that cmd.exe hands the line to. Getting
-- this wrong is not loud: it prints "The system cannot find the path specified", returns nothing,
-- and the caller reports "not a git checkout".
local function git_ls_markdown(root)
    local command
    if is_windows then
        local native = root:gsub("/", "\\")
        command = "cd /d " .. '"' .. native:gsub('"', '""') .. '"' .. " && git ls-files *.md"
    else
        command = "cd " .. shell_quote(root) .. " && git ls-files '*.md' 2>/dev/null"
    end
    local pipe = io.popen(command)
    if not pipe then return nil end
    local output = read_stream(pipe)
    pipe:close()
    return output
end

local function tracked_markdown(root)
    local output = git_ls_markdown(root)
    if not output then return end
    if output == "" then
        -- Empty can mean either "no tracked markdown" or "the command did not run". Ask git
        -- directly before concluding anything: reporting "not a checkout" for a real one sends the
        -- next reader after the wrong problem.
        local probe = is_windows and 'git -C "' .. root:gsub("/", "\\"):gsub('"', '""') .. '" rev-parse --is-inside-work-tree'
            or "git -C " .. shell_quote(root) .. " rev-parse --is-inside-work-tree 2>/dev/null"
        local handle = io.popen(probe)
        local inside = handle and read_stream(handle)
        if handle then handle:close() end
        if inside and trim(inside) == "true" then
            io.stderr:write("git ls-files found no *.md under " .. root .. ", but git says it is a work tree\n")
        end
    end
    local files = {}
    -- trim() as well as the empty check: a checkout with CRLF endings would hand back "docs/X.md\r",
    -- a name that does not exist, and every document would then be reported unreadable.
    for _, line in ipairs(split_lines((output or ""):gsub("\n$", ""))) do
        local name = trim(line)
        if name ~= "" then files[#files + 1] = name end
    end
    return files
end

local function main(arguments)
    local options = parse_arguments(arguments)
    if options.help then
        write_stdout(USAGE)
        return 0
    end
    local files = options.files
    if #files == 0 then files = tracked_markdown(options.root) end
    if #files == 0 then
        -- Checked nothing is not the same as found nothing: outside a git checkout there are no
        -- tracked docs to read, and passing there would hide the guard exactly where it is missing.
        write_stderr("No documents to check: is this a git checkout? (git ls-files returned nothing)")
        return 1
    end
    local checked, failures = check(options.root, files, options.name)
    for _, failure in ipairs(failures) do write_stderr("  " .. failure) end
    if #failures > 0 then
        write_stderr(#failures .. " of " .. checked .. " citation(s) do not resolve")
        return 1
    end
    write_stdout("Citations resolve (" .. checked .. " checked)")
    return 0
end

local ok, result = pcall(function() return main(arg or {}) end)
if not ok then
    write_stderr("error: " .. tostring(result))
    os.exit(2)
end
os.exit(result)
