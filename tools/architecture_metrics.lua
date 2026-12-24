#!/usr/bin/env lua
-- Recompute the source and experiment-page constructor counts in docs/ARCHITECTURE.md.
--
-- Usage: lua tools/architecture_metrics.lua
-- Requires Git for the tracked-file list and only the Lua standard library otherwise. It reads
-- current working-tree contents, matching the original helper's measurement semantics.

assert(os.setlocale("C"), "cannot set a stable C locale")

local is_windows = package.config:sub(1, 1) == "\\"

local function read_stream(handle)
    if setfenv then return handle:read("*a") end -- Lua 5.1
    return handle:read("a")
end

local function normalize_newlines(text)
    local normalized = text:gsub("\r\n", "\n")
    normalized = normalized:gsub("\r", "\n")
    return normalized
end

local function source_root()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    source = source:gsub("\\", "/")
    local directory = source:match("^(.*)/[^/]*$") or "."
    if directory == "" then directory = "." end
    return directory .. "/.."
end

local ROOT = source_root()
local M = {}

function M.line_count(text)
    text = normalize_newlines(text)
    local _, count = text:gsub("\n", "")
    return count
end

local function blank_range(output, text, first, last)
    for index = first, last do
        if text:sub(index, index) ~= "\n" then output[index] = " " end
    end
end

local function raw_string_opener(text, index)
    local prefixes = { "u8R\"", "uR\"", "UR\"", "LR\"", "R\"" }
    for _, prefix in ipairs(prefixes) do
        if text:sub(index, index + #prefix - 1) == prefix then
            local delimiter_start = index + #prefix
            local cursor = delimiter_start
            while cursor <= #text do
                local byte = text:byte(cursor)
                if byte == 40 then -- opening parenthesis
                    local delimiter_length = cursor - delimiter_start
                    if delimiter_length <= 16 then
                        local delimiter = text:sub(delimiter_start, cursor - 1)
                        return cursor + 1, ")" .. delimiter .. '"', cursor
                    end
                    return nil
                end
                if byte == 32 or byte == 9 or byte == 10 or byte == 13 or
                   byte == 41 or byte == 92 or cursor - delimiter_start >= 16 then
                    return nil
                end
                cursor = cursor + 1
            end
            return nil
        end
    end
    return nil
end

function M.mask_cpp(text)
    text = normalize_newlines(text)
    local output = {}
    for index = 1, #text do output[index] = text:sub(index, index) end

    local index = 1
    local state = "code"
    local quote = nil
    local raw_terminator = nil

    while index <= #text do
        if state == "code" then
            local raw_content_start, terminator, opener_end = raw_string_opener(text, index)
            if raw_content_start then
                blank_range(output, text, index, opener_end)
                index = raw_content_start
                raw_terminator = terminator
                state = "raw"
            elseif text:sub(index, index + 1) == "//" then
                blank_range(output, text, index, index + 1)
                index = index + 2
                state = "line-comment"
            elseif text:sub(index, index + 1) == "/*" then
                blank_range(output, text, index, index + 1)
                index = index + 2
                state = "block-comment"
            elseif text:sub(index, index) == '"' or text:sub(index, index) == "'" then
                quote = text:sub(index, index)
                output[index] = " "
                index = index + 1
                state = "quoted"
            else
                index = index + 1
            end
        elseif state == "line-comment" then
            if text:sub(index, index) == "\n" then
                state = "code"
                index = index + 1
            else
                output[index] = " "
                index = index + 1
            end
        elseif state == "block-comment" then
            if text:sub(index, index + 1) == "*/" then
                blank_range(output, text, index, index + 1)
                index = index + 2
                state = "code"
            else
                if text:sub(index, index) ~= "\n" then output[index] = " " end
                index = index + 1
            end
        elseif state == "quoted" then
            local character = text:sub(index, index)
            if character == "\\" then
                output[index] = " "
                index = index + 1
                if index <= #text then
                    if text:sub(index, index) ~= "\n" then output[index] = " " end
                    index = index + 1
                end
            elseif character == quote then
                output[index] = " "
                index = index + 1
                state = "code"
            else
                if character ~= "\n" then output[index] = " " end
                index = index + 1
            end
        else -- raw string
            local terminator_end = index + #raw_terminator - 1
            if text:sub(index, terminator_end) == raw_terminator then
                blank_range(output, text, index, terminator_end)
                index = terminator_end + 1
                state = "code"
                raw_terminator = nil
            else
                if text:sub(index, index) ~= "\n" then output[index] = " " end
                index = index + 1
            end
        end
    end

    return table.concat(output)
end

local function find_constructor(masked, class_name)
    local needle = class_name .. "::" .. class_name
    local search_from = 1
    while true do
        local first, last = masked:find(needle, search_from, true)
        if not first then return nil end
        local preceding = first > 1 and masked:sub(first - 1, first - 1) or ""
        if first == 1 or not preceding:match("[%w_]") then
            local tail = masked:sub(last + 1)
            local _, parenthesis_end = tail:find("^%s*%(")
            if parenthesis_end then return last + parenthesis_end end
        end
        search_from = last + 1
    end
end

local function count_newlines_before(text, position)
    local _, count = text:sub(1, position - 1):gsub("\n", "")
    return count
end

local function count_nonblank_lines(text, first_line, last_line)
    local count, line_number, start = 0, 0, 1
    while start <= #text do
        local newline = text:find("\n", start, true)
        local finish = newline and newline - 1 or #text
        local line = text:sub(start, finish)
        if line_number >= first_line and line_number <= last_line and line:match("%S") then
            count = count + 1
        end
        if not newline then break end
        start = newline + 1
        line_number = line_number + 1
    end
    return count
end

function M.constructor_lines_from_text(text, class_name, path)
    path = path or "<memory>"
    local masked = M.mask_cpp(text)
    local match_end = find_constructor(masked, class_name)
    if not match_end then
        error("constructor not found: " .. class_name .. " in " .. path, 0)
    end

    local opening
    for position = match_end + 1, #masked do
        if masked:sub(position, position) == "{" then
            opening = position
            break
        end
    end
    if not opening then
        error("constructor body not found: " .. class_name .. " in " .. path, 0)
    end

    local depth, closing = 0, nil
    for position = opening, #masked do
        local character = masked:sub(position, position)
        if character == "{" then
            depth = depth + 1
        elseif character == "}" then
            depth = depth - 1
            if depth == 0 then
                closing = position
                break
            end
        end
    end
    if not closing then
        error("unbalanced constructor body: " .. class_name .. " in " .. path, 0)
    end

    local first_line = count_newlines_before(masked, opening)
    local last_line = count_newlines_before(masked, closing)
    return count_nonblank_lines(masked, first_line, last_line)
end

local function join(root, relative)
    root = root or ""
    root = root:gsub("[/\\]+$", "")
    if root == "" then return relative end
    return root .. "/" .. relative
end

local function read_text(root, relative)
    local path = join(root, relative)
    local file, message = io.open(path, "rb")
    if not file then error("cannot read " .. path .. ": " .. tostring(message), 0) end
    local text, read_error = read_stream(file)
    file:close()
    if not text then error("cannot read " .. path .. ": " .. tostring(read_error or "read failed"), 0) end
    return normalize_newlines(text)
end

local function shell_quote(value)
    if is_windows then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

local function path_exists(path)
    local file = io.open(path, "rb")
    if file then file:close(); return true end
    -- `git ls-files` also returns a path intentionally deleted in the unstaged worktree. Keep the
    -- measurement aligned with the source tree that will exist after commit, without treating an
    -- unreadable-but-present file as a deletion.
    local command = is_windows
        and ("if exist " .. shell_quote(path) .. " (exit 0) else (exit 1)")
        or ("test -e " .. shell_quote(path))
    local ok = os.execute(command)
    return ok == true or ok == 0
end

local function git_ls_files(root, directory)
    local marker = "__PHY104_ARCHITECTURE_METRICS_OK_7A21__"
    local command
    if is_windows then
        local native_root = root:gsub("/", "\\")
        command = "git -C \"" .. native_root:gsub('"', '""') .. "\" ls-files -- \"" ..
                  directory:gsub('"', '""') .. "\" 2>nul && echo " .. marker
    else
        command = "git -C " .. shell_quote(root) .. " ls-files -- " .. shell_quote(directory) ..
                  " 2>/dev/null && printf '%s\\n' " .. marker
    end
    local pipe, message = io.popen(command, "r")
    if not pipe then return nil, "cannot run git ls-files: " .. tostring(message) end
    local output = read_stream(pipe) or ""
    pipe:close()
    output = normalize_newlines(output)

    local marker_start
    local search_from = 1
    while true do
        local first = output:find(marker .. "\n", search_from, true)
        if not first then break end
        marker_start = first
        search_from = first + 1
    end
    if not marker_start or marker_start + #marker ~= #output then
        return nil, "git ls-files failed for " .. directory .. " under " .. root
    end
    return output:sub(1, marker_start - 1)
end

local function split_lines(text)
    local lines, first = {}, 1
    while true do
        local newline = text:find("\n", first, true)
        if not newline then
            lines[#lines + 1] = text:sub(first)
            return lines
        end
        lines[#lines + 1] = text:sub(first, newline - 1)
        first = newline + 1
    end
end

function M.tracked_sources(root, directory, git_runner)
    local output, message = (git_runner or git_ls_files)(root or ROOT, directory)
    if output == nil then error(message or ("git ls-files failed for " .. directory), 0) end
    local paths = {}
    for _, path in ipairs(split_lines(normalize_newlines(output))) do
        if path ~= "" then paths[#paths + 1] = path end
    end
    return paths
end

local DIRECTORIES = { "src/core", "src/data", "src/ui" }
local FAMILY_A = {
    { "src/ui/ExperimentPages.cpp", "RefractionPage" },
    { "src/ui/ExperimentPages.cpp", "LensesPage" },
    { "src/ui/ExperimentPages.cpp", "PrismsPage" },
    { "src/ui/ExperimentPages.cpp", "WavePage" },
    { "src/ui/ThickLensPage.cpp", "ThickLensPage" },
}
local FAMILY_B = {
    { "src/ui/ModelExperimentPages.cpp", "NewtonRingsPage" },
    { "src/ui/ModelExperimentPages.cpp", "MichelsonPage" },
    { "src/ui/ModelExperimentPages.cpp", "ThinFilmPage" },
    { "src/ui/ModelExperimentPages.cpp", "GratingPage" },
    { "src/ui/ModelExperimentPages.cpp", "SingleSlitPage" },
    { "src/ui/ModelExperimentPages.cpp", "PolarizationPage" },
    { "src/ui/ModelExperimentPages.cpp", "BrewsterPage" },
}

local function family_metrics(root, label, definitions)
    local family = { label = label, pages = {}, total = 0 }
    for _, definition in ipairs(definitions) do
        local lines = M.constructor_lines_from_text(read_text(root, definition[1]), definition[2], definition[1])
        family.pages[#family.pages + 1] = { name = definition[2], lines = lines }
        family.total = family.total + lines
    end
    family.average = family.total / #family.pages
    return family
end

function M.measure(root, git_runner)
    root = root or ROOT
    local report = { directories = {}, families = {} }
    for _, directory in ipairs(DIRECTORIES) do
        local sources, forms, lines = 0, 0, 0
        for _, path in ipairs(M.tracked_sources(root, directory, git_runner)) do
            local extension = path:match("%.([^./\\]+)$")
            if path_exists(join(root, path)) then
                if extension == "cpp" or extension == "h" or extension == "hpp" then
                    sources = sources + 1
                    lines = lines + M.line_count(read_text(root, path))
                elseif extension == "ui" then
                    forms = forms + 1
                end
            end
        end
        report.directories[#report.directories + 1] = {
            directory = directory, lines = lines, sources = sources, forms = forms,
        }
    end
    report.families[1] = family_metrics(root, "ExperimentPage family", FAMILY_A)
    report.families[2] = family_metrics(root, "ModelPage family", FAMILY_B)
    return report
end

local function print_report(report)
    io.write("Tracked source counts (working-tree contents):\n")
    for _, directory in ipairs(report.directories) do
        io.write(string.format("  %s: %d lines, %d sources, %d .ui\n", directory.directory,
                               directory.lines, directory.sources, directory.forms))
    end

    io.write("\nConstructor-body source lines (blank/comment-only lines excluded):\n")
    for _, family in ipairs(report.families) do
        io.write(string.format("  %s: %d pages, %d constructor lines, %.1f per page\n", family.label,
                               #family.pages, family.total, family.average))
        for _, page in ipairs(family.pages) do
            io.write(string.format("  %s: %d\n", page.name, page.lines))
        end
    end
end

function M.main(root)
    local ok, report = pcall(M.measure, root or ROOT)
    if not ok then
        io.stderr:write("architecture_metrics: ", tostring(report), "\n")
        return 1
    end
    print_report(report)
    return 0
end

local module_arguments = { ... }
if module_arguments[1] == "module" then return M end
os.exit(M.main(ROOT))
