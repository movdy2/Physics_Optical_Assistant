#!/usr/bin/env lua
-- Check that every `path:line` citation in the docs still resolves.
--
-- The to-do list and the architecture notes cite the source by file and line, and those
-- numbers drift every time the file above them changes. A stale citation is worse than no
-- citation: it reads as verified and sends the next reader to a line that no longer says what
-- the doc claims. This checks the properties that can be checked mechanically:
--
--   * the file exists;
--   * the line number is inside it;
--   * (with --name) the line actually mentions the symbol the sentence names;
--   * (with --commits) every backticked bare 7-40 character lowercase hex ID resolves to one
--     commit reachable from the repository's refs.
--
-- It cannot check that the sentence is true - only that the line or commit is there to be read.
--
-- Usage:
--   verify_doc_citations.lua [--root DIR] [--name] [--commits] [FILE...]
--
-- With no FILE, every tracked *.md is checked. Exit status is 1 when a citation fails, or 77 when
-- --commits is requested in a shallow checkout.
--
-- The --name mode catches `Symbol` (`path:42`) pairs and asserts the symbol appears on that
-- line, which is the failure this repository has actually shipped twice: a citation that was
-- correct when written and pointed three lines off by the time it was read. An ordered group such
-- as `First`, `Second` and `Third` (`Example.h:10, 20, 30`) pairs each symbol with the line at the
-- same position. Commas (including an Oxford comma), `and`, `or` and `&` join a group, and C++
-- qualifiers such as `Namespace::symbol` are part of the symbol. Several symbols may share one
-- line; one symbol may cite additional context lines, in which case the first line carries the
-- name check and every line is ranged. Any other symbol/line count mismatch, or a malformed line
-- list, is an error rather than a citation that is only checked partially.
--
-- Only the Lua standard library is used, and it runs on Lua 5.1 through 5.4: the Windows CI runner
-- installs 5.1 from its package manager, so `goto` is avoided and the few 5.2+ io forms are shimmed
-- (see read_stream). The citation grammar is spelled out in Lua rather than
-- handed to a regex engine because it is small - a repository path with one of a fixed set of
-- prefixes and extensions, then an optional :line - and reading it here keeps the tool free of any
-- dependency on grep, sed or the host's locale.
--
-- Commit citations use one deliberately explicit grammar: `e7beb05` or a full 40-character ID in
-- single backticks is a commit in this repository. Qualify every other hexadecimal literal so it
-- is not mistaken for one: `actions/cache@<sha>`, `sha256 <hex>`, `0x50485943`, or
-- `invalid:deadbee` for a fictional example. Write a plain decimal constant without backticks.
-- A shallow checkout cannot prove that an old short ID is absent: --commits therefore returns 77
-- (CTest's skip code) with a diagnostic instead of guessing from incomplete history. The Linux Qt 6
-- CI job fetches full history, so its green run checks every commit citation rather than skipping them.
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

-- Run a read-only git command in `root` and return stdout, or nil if the shell could not start it.
-- Git's own diagnostics stay off stdout; callers validate the exact response they need, so a failed
-- command cannot masquerade as an empty history. Kept beside the filesystem helpers for Lua 5.1,
-- whose cmd.exe needs `cd /d` and a native directory spelling.
local function git_output(root, arguments)
    -- io.popen():close() reports process status differently between Lua 5.1 and 5.2+. A shell
    -- success marker is unambiguous on both: even a git command that printed partial stdout before
    -- failing cannot produce it. Both git commands used here terminate their own output with LF.
    local marker = "__PHY104_GIT_OK_4D2A__"
    local command
    if is_windows then
        local native = root:gsub("/", "\\")
        command = "cd /d \"" .. native:gsub("\"", "\"\"") .. "\" && git " .. arguments ..
                  " 2>nul && echo " .. marker
    else
        command = "cd " .. shell_quote(root) .. " && git " .. arguments ..
                  " 2>/dev/null && printf '%s\\n' " .. marker
    end
    local pipe = io.popen(command, "r")
    if not pipe then return nil end
    local output = read_stream(pipe)
    pipe:close()
    if not output then return nil end
    output = output:gsub("\r\n", "\n")
    return output:match("^(.*)" .. marker .. "\n$")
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

Usage: verify_doc_citations.lua [--root DIR] [--name] [--commits] [FILE...]

  --root DIR   repository root the cited paths are relative to (default: .)
  --name       also require the cited symbol to appear on the cited line
  --commits    also resolve backticked commit IDs against complete reachable history
               (returns 77 when the checkout is shallow, so CTest marks an explicit skip)
  FILE...      documents to check (default: every tracked *.md)]]

local function parse_arguments(arguments)
    local options = { files = {}, root = ".", name = false, commits = false }
    local index = 1
    while index <= #arguments do
        local argument = arguments[index]
        if argument == "--name" then
            options.name = true
        elseif argument == "--commits" then
            options.commits = true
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

-- `.github` is here because it holds the workflows this file's own §13 cites. It was absent from
-- the allowed prefixes, so every `path:.github/workflows/...` citation was silently not checked at all - the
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

-- ------------------------------------------------------------------ commit citations

local SHALLOW_EXIT = 77

-- One physical document line at a time. Pairing opening and closing backticks rather than matching
-- hex anywhere means `actions/cache@<sha>`, `sha256 <hex>` and `invalid:deadbee` stay ordinary code
-- spans, while an all-numeric commit such as `0553387` follows exactly the same rule as `e7beb05`.
local function commit_citations(text)
    local results = {}
    local position = 1
    while position <= #text do
        local opening = text:find("`", position, true)
        if not opening then break end
        local closing = text:find("`", opening + 1, true)
        if not closing then break end
        local token = text:sub(opening + 1, closing - 1)
        if #token >= 7 and #token <= 40 and token:match("^[0-9a-f]+$") then
            results[#results + 1] = { hash = token, start = opening }
        end
        position = closing + 1
    end
    return results
end

-- `commits` comes from `git rev-list --all`, so it contains commits only and describes what a normal
-- full clone can actually show the reader. A dangling object left by a local rebase is not enough.
-- Returns the full hash, or nil plus "unknown" / "ambiguous".
local function resolve_commit_citation(abbreviated, commits)
    local match, matches = nil, 0
    for _, full in ipairs(commits) do
        if full:sub(1, #abbreviated) == abbreviated then
            match = full
            matches = matches + 1
            if matches > 1 then return nil, "ambiguous" end
        end
    end
    if not match then return nil, "unknown" end
    return match
end

-- Read the two facts that make a commit lookup meaningful: whether history is shallow, and every
-- commit reachable from the refs. `runner` is injectable for the Lua 5.1 unit test; production uses
-- the real read-only git commands above.
local function repository_commits(root, runner)
    runner = runner or function(arguments) return git_output(root, arguments) end
    local shallow_answer = runner("rev-parse --is-shallow-repository")
    local shallow = shallow_answer and trim(shallow_answer) or nil
    if shallow == "true" then return { shallow = true, commits = {} } end
    if shallow ~= "false" then
        return nil, "git rev-parse --is-shallow-repository did not identify a git checkout"
    end

    local listing = runner("rev-list --all")
    if not listing then return nil, "could not run git rev-list --all" end
    local commits = {}
    for _, raw_line in ipairs(split_lines(listing)) do
        local line = trim(raw_line)
        if line ~= "" then
            if #line ~= 40 or not line:match("^[0-9a-f]+$") then
                return nil, "unexpected output from git rev-list --all"
            end
            commits[#commits + 1] = line
        end
    end
    if #commits == 0 then return nil, "git rev-list --all returned no commits" end
    return { shallow = false, commits = commits }
end

-- One backticked C++ identifier, optionally qualified (`Namespace::symbol`). Returns the complete
-- spelling and both backtick offsets. Templates and function parameter lists remain outside this
-- deliberately small grammar, just as they were before.
local function symbol_at(text, opening)
    if text:byte(opening) ~= 96 then return nil end                                 -- '`'
    local cursor = opening + 1
    while true do
        local first = text:byte(cursor)
        local part, after_part = word_at(text, cursor)
        -- [A-Za-z_]: a word byte, but not a digit.
        local starts_ok = part ~= "" and first ~= nil and is_word_byte(first) and
                          not (first >= 48 and first <= 57)
        if not starts_ok then return nil end
        cursor = after_part
        if text:sub(cursor, cursor + 1) ~= "::" then break end
        cursor = cursor + 2
    end
    if text:byte(cursor) ~= 96 then return nil end                                  -- closing '`'
    return { symbol = text:sub(opening + 1, cursor - 1), start = opening, finish = cursor }
end

local function skip_spaces(text, cursor)
    while is_space_byte(text:byte(cursor)) do cursor = cursor + 1 end
    return cursor
end

-- A word conjunction must be followed by whitespace. The caller has already established either
-- whitespace or a comma before it, so `candy` and `and` glued to a code span cannot become joins.
local function conjunction_end(text, cursor)
    for _, word in ipairs({ "and", "or" }) do
        local after = cursor + #word
        if text:sub(cursor, after - 1) == word and is_space_byte(text:byte(after)) then
            return after
        end
    end
    return nil
end

-- Parse the join between two symbols in an enumeration. Arbitrary prose is not a join: in
-- "`A` differs from `B` (`file:20`)", only B belongs to the citation.
local function group_symbol_after(text, cursor)
    local after_space = skip_spaces(text, cursor)
    local had_space = after_space > cursor
    local byte = text:byte(after_space)
    local next_at
    if byte == 44 then                                                              -- ','
        next_at = skip_spaces(text, after_space + 1)
        local conjunction = conjunction_end(text, next_at)
        if conjunction then next_at = skip_spaces(text, conjunction) end
    elseif byte == 38 then                                                          -- '&'
        next_at = skip_spaces(text, after_space + 1)
    elseif had_space then
        local conjunction = conjunction_end(text, after_space)
        if not conjunction then return nil end
        next_at = skip_spaces(text, conjunction)
    else
        return nil
    end
    if text:byte(next_at) ~= 96 then return nil end
    return symbol_at(text, next_at)
end

-- Parse the digits after the colon in `path:10, 20`. A colon followed by a digit makes this
-- citation-shaped; malformed commas thereafter must be reported, never skipped by gmatch.
local function citation_lines(inner, colon)
    local cursor = skip_spaces(inner, colon + 1)
    local first = inner:byte(cursor)
    if first == nil or first < 48 or first > 57 then return nil end
    local lines = {}
    while true do
        local digits, after_digits = digits_at(inner, cursor)
        if not digits then return lines, "expected a line number after ','" end
        lines[#lines + 1] = tonumber(digits)
        cursor = skip_spaces(inner, after_digits)
        if cursor > #inner then return lines, nil end
        if inner:byte(cursor) ~= 44 then
            return lines, "expected ',' between cited line numbers"
        end
        cursor = skip_spaces(inner, cursor + 1)
        if cursor > #inner then return lines, "trailing comma after the last cited line" end
    end
end

-- The parenthesized target after a symbol or group. Non-citations such as
-- `QSettings` (`PHY104/PHY104OpticalAssistant`) have no colon followed by a digit and stay prose.
local function target_at(text, opening_paren)
    local inner_end = text:find("`", opening_paren + 2, true)
    if not inner_end or text:byte(inner_end + 1) ~= 41 then return nil end            -- ')'
    local inner = text:sub(opening_paren + 2, inner_end - 1)
    local colon = inner:find(":", 1, true)
    if not colon then return nil end
    local lines, line_error = citation_lines(inner, colon)
    if not lines then return nil end
    local head = trim(inner:sub(1, colon - 1))
    return {
        finish = inner_end + 1,
        path = head ~= "" and head or nil,
        bare = head == "",
        lines = lines,
        error = line_error and ("malformed cited line list `" .. inner .. "`: " .. line_error) or nil,
    }
end

-- One `Sym` (`path:42`) / `Sym` (`:42`) pair, or an ordered enumeration sharing that target. The
-- returned assignments are the exact symbol/line checks that --name may perform.
local function pair_at(text, opening)
    local first = symbol_at(text, opening)
    if not first then return nil end
    local symbols = { first.symbol }
    local cursor = first.finish + 1
    while true do
        local opening_paren = skip_spaces(text, cursor)
        if text:byte(opening_paren) == 40 and text:byte(opening_paren + 1) == 96 then -- '(`'
            local pair = target_at(text, opening_paren)
            if not pair then return nil end
            pair.start = opening
            pair.symbols = symbols
            pair.assignments = {}
            local symbol_count, line_count = #symbols, #pair.lines
            if not pair.error then
                if line_count == 1 then
                    -- One line can define or declare several names; every name is checked there.
                    for _, symbol in ipairs(symbols) do
                        pair.assignments[#pair.assignments + 1] = { symbol = symbol, line = pair.lines[1] }
                    end
                elseif symbol_count == line_count then
                    -- An ordered group maps by position: first symbol to first line, and so on.
                    for index, symbol in ipairs(symbols) do
                        pair.assignments[#pair.assignments + 1] = { symbol = symbol, line = pair.lines[index] }
                    end
                elseif symbol_count == 1 then
                    -- Additional lines for one symbol are context: ranged, but not extra name claims.
                    pair.assignments[1] = { symbol = symbols[1], line = pair.lines[1] }
                else
                    pair.error = "grouped citation names " .. symbol_count .. " symbols but lists " ..
                        line_count .. " cited lines; use one line per symbol in reading order, " ..
                        "one shared line, or separate citations"
                end
            end
            return pair
        end
        local following = group_symbol_after(text, cursor)
        if not following then return nil end
        symbols[#symbols + 1] = following.symbol
        cursor = following.finish + 1
    end
end

-- Every pair or ordered group in reading order. Written as a scan rather than a regex because Lua
-- patterns cannot express the alternation, and without `goto` so Lua 5.1 runs it.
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

-- True when the line-by-line path scan already checks this explicit path's first line. Bare file
-- names and inherited `:line` targets need their range checks in the pair pass below.
local function scanned_citation_path(path)
    local cited, _, finish = citation_at(path, 1)
    return cited ~= nil and finish == #path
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

local function range_problem(target, line, total)
    if line < 1 then return target .. ":" .. line .. " is before line 1" end
    if line > total then
        return target .. ":" .. line .. " is past the end (" .. total .. " lines)"
    end
    return nil
end

-- The per-file work, split out so a file that cannot be read can be reported and skipped without a
-- `goto` - this script must run under Lua 5.1, which is what the Windows CI runner's package
-- manager installs, and that version has no goto. Tests may inject repository-relative exists/read
-- functions so the grammar and checker run in-process without temporary files or a host shell.
local function check_document(root, path, body, check_names, failures, state, file_io)
    file_io = file_io or {}
    local function exists(target)
        if file_io.exists then return file_io.exists(target) end
        return path_exists(join(root, target))
    end
    local cached_lines = {}
    local function lines_for(target)
        local cached = cached_lines[target]
        if cached == nil then
            local contents
            if file_io.read then contents = file_io.read(target)
            else contents = read_all(join(root, target)) end
            cached = contents and split_lines(contents) or false
            cached_lines[target] = cached
        end
        if cached then return cached end
        return nil
    end

    local lines = split_lines(body)
    -- Line by line for the path and range checks, so the reported line is the reader's.
    for number, text in ipairs(lines) do
        for _, citation in ipairs(citations(text)) do
            state.checked = state.checked + 1
            if not exists(citation.path) then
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
                local target_lines = lines_for(citation.path)
                local problem = target_lines and
                    range_problem(citation.path, citation.line, #target_lines) or nil
                if problem then
                    failures[#failures + 1] = path .. ":" .. number .. ": " .. problem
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

    for _, pair in ipairs(pairs_list) do
        if pair.error then failures[#failures + 1] = path .. ": " .. pair.error end
        local target = pair.path
        if pair.bare then
            target = nil
            for _, candidate in ipairs(named) do
                if candidate.start < pair.start then target = candidate.path end
            end
        end
        -- A bare pair with nothing above it has no file to inherit, and a missing target was
        -- already reported by the path check; both leave its target checks alone.
        if target ~= nil and exists(target) then
            local target_lines = lines_for(target)
            if target_lines then
                -- The general scan checked the first line of an explicit repository path. It does
                -- not see bare file names or inherited `:line` lists, so those are ranged here in
                -- full; every additional line of an explicit list is ranged here too.
                local first_to_range = 1
                if pair.path and scanned_citation_path(target) then first_to_range = 2 end
                for index = first_to_range, #pair.lines do
                    local problem = range_problem(target, pair.lines[index], #target_lines)
                    if problem then failures[#failures + 1] = path .. ": " .. problem end
                end
                for _, assignment in ipairs(pair.assignments) do
                    local line = assignment.line
                    if line >= 1 and line <= #target_lines then
                        state.checked = state.checked + 1
                        if not target_lines[line]:find(assignment.symbol, 1, true) then
                            local shown = trim(target_lines[line]):sub(1, 60)
                            failures[#failures + 1] = path .. ": `" .. assignment.symbol .. "` cited at " ..
                                target .. ":" .. line .. ", but that line reads \"" .. shown .. "\""
                        end
                    end
                end
            end
        end
    end
end

local function check(root, files, check_names, check_commits)
    local failures = {}
    local state = { checked = 0, commits_checked = 0, unique_commits = 0 }
    local cited_commits = {}
    for _, path in ipairs(files) do
        local body, read_error = read_all(join(root, path))
        if not body then
            failures[#failures + 1] = path .. ": cannot read (" .. tostring(read_error) .. ")"
        else
            check_document(root, path, body, check_names, failures, state)
            if check_commits then
                for number, line in ipairs(split_lines(body)) do
                    for _, citation in ipairs(commit_citations(line)) do
                        cited_commits[#cited_commits + 1] = {
                            hash = citation.hash, path = path, line = number,
                        }
                    end
                end
            end
        end
    end

    local shallow = false
    if check_commits then
        -- Explicitly asking for commit checks and finding none is a failed guard, not a successful
        -- check of zero things: that is how a too-narrow grammar hid stale citations before.
        if #cited_commits == 0 then
            failures[#failures + 1] = "no backticked 7-40 character commit citations found"
        else
            local repository, repository_error = repository_commits(root)
            if not repository then
                failures[#failures + 1] = "cannot check commit citations: " .. repository_error
            elseif repository.shallow then
                shallow = true
            else
                local unique = {}
                for _, citation in ipairs(cited_commits) do
                    state.commits_checked = state.commits_checked + 1
                    local full, reason = resolve_commit_citation(citation.hash, repository.commits)
                    if full and not unique[full] then
                        unique[full] = true
                        state.unique_commits = state.unique_commits + 1
                    end
                    if reason == "unknown" then
                        failures[#failures + 1] = citation.path .. ":" .. citation.line ..
                            ": commit `" .. citation.hash .. "` is not reachable from any ref"
                    elseif reason == "ambiguous" then
                        failures[#failures + 1] = citation.path .. ":" .. citation.line ..
                            ": commit prefix `" .. citation.hash .. "` is ambiguous"
                    end
                end
            end
        end
    end
    return state, failures, shallow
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
    -- a name that does not exist, and every document would then be reported unreadable. The index
    -- also still lists a tracked Markdown file while its deletion is unstaged; skip that worktree
    -- deletion so local validation matches the file set after the change is committed.
    for _, line in ipairs(split_lines((output or ""):gsub("\n$", ""))) do
        local name = trim(line)
        if name ~= "" and path_exists(join(root, name)) then files[#files + 1] = name end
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
    local state, failures, shallow = check(options.root, files, options.name, options.commits)
    for _, failure in ipairs(failures) do write_stderr("  " .. failure) end
    if #failures > 0 then
        local total = state.checked + state.commits_checked
        write_stderr(#failures .. " of " .. total .. " citation check(s) failed")
        return 1
    end
    if shallow then
        write_stderr("Commit citations need complete history, but this checkout is shallow. " ..
                     "Run `git fetch --unshallow` (CTest reports this check as skipped).")
        return SHALLOW_EXIT
    end
    local summary = "Citations resolve (" .. state.checked .. " checked"
    if options.commits then
        summary = summary .. "; " .. state.commits_checked .. " commit citations / " ..
                  state.unique_commits .. " unique commits"
    end
    write_stdout(summary .. ")")
    return 0
end

-- The Lua regression test loads the parser and history resolver without spawning a second Lua or
-- quoting Windows paths through cmd.exe. A normal command-line run has no "module" argument.
local module_arguments = { ... }
if module_arguments[1] == "module" then
    return {
        pairs_in = pairs_in,
        check_document = check_document,
        commit_citations = commit_citations,
        resolve_commit_citation = resolve_commit_citation,
        repository_commits = repository_commits,
        SHALLOW_EXIT = SHALLOW_EXIT,
    }
end

local ok, result = pcall(function() return main(arg or {}) end)
if not ok then
    write_stderr("error: " .. tostring(result))
    os.exit(2)
end
os.exit(result)
