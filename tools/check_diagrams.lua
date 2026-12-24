#!/usr/bin/env lua
-- Check that the diagrams of tools/make_diagrams.lua are the ones tracked in assets/diagrams.
--
-- Usage: lua tools/check_diagrams.lua <generated-directory>
--
-- The directory must hold the SVG files the generator writes. Each file has to be well-formed XML
-- with the accessible metadata the application relies on, and it has to be byte-for-byte the file
-- that is tracked, so that a change to the generator is always committed together with its output.
--
-- Only the Lua standard library is used (Lua 5.3 or newer).

assert(os.setlocale("C"), "cannot set a stable C locale")   -- byte order and ASCII case rules
local is_windows = package.config:sub(1, 1) == "\\"

local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    return source:match("^(.*)[/\\][^/\\]*$") or "."
end

local function shell_quote(value)
    if is_windows then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

local function fail(message)
    io.stderr:write("error: " .. message .. "\n")
    os.exit(1)
end

-- The *.svg files of a directory, by name, sorted.
local function svg_files(directory)
    local command
    if is_windows then
        command = "dir /b /a-d " .. shell_quote(directory .. "\\*.svg") .. " 2>nul"
    else
        command = "find " .. shell_quote(directory) .. " -maxdepth 1 -type f -name '*.svg' 2>/dev/null"
    end
    local pipe = io.popen(command, "r")
    if not pipe then fail("cannot list " .. directory) end
    local names = {}
    for line in pipe:lines() do
        local name = line:gsub("\\", "/"):match("([^/]+)$")
        if name then names[#names + 1] = name end
    end
    pipe:close()
    table.sort(names)
    return names
end

local function read_bytes(path)
    local file = io.open(path, "rb")
    if not file then return nil end
    local data = file:read("a") or ""
    file:close()
    return data
end

-- A small XML scanner. It tells whether a document is well formed (one root element, tags that
-- match, quoted attributes) and returns the root element with its attributes and direct children.
-- Entities and namespaces are left alone, which is all an SVG needs here.
local function parse_xml(text)
    local pos, length = 1, #text
    local stack, root = {}, nil

    local function malformed(message)
        error(("%s at byte %d"):format(message, pos), 0)
    end

    local function skip_space()
        local _, stop = text:find("^[ \t\r\n]*", pos)
        pos = stop + 1
    end

    local function parse_name()
        local first, last = text:find("^[%a_:][%w%.%-:]*", pos)
        if not first then malformed("expected an element or attribute name") end
        pos = last + 1
        return text:sub(first, last)
    end

    local function parse_attributes()
        local attributes = {}
        while true do
            local before = pos
            skip_space()
            local c = text:sub(pos, pos)
            if c == "" or c == ">" or (c == "/" and text:sub(pos + 1, pos + 1) == ">") then
                return attributes
            end
            if pos == before then malformed("expected whitespace before an attribute") end
            local name = parse_name()
            if attributes[name] then malformed("attribute " .. name .. " appears twice") end
            skip_space()
            if text:sub(pos, pos) ~= "=" then malformed("expected '=' after attribute " .. name) end
            pos = pos + 1
            skip_space()
            local quote = text:sub(pos, pos)
            if quote ~= '"' and quote ~= "'" then malformed("attribute " .. name .. " is not quoted") end
            local close = text:find(quote, pos + 1, true)
            if not close then malformed("unterminated value of attribute " .. name) end
            local value = text:sub(pos + 1, close - 1)
            if value:find("<", 1, true) then malformed("'<' in the value of attribute " .. name) end
            attributes[name] = value
            pos = close + 1
        end
    end

    while true do
        local open = text:find("<", pos, true)
        if not open then
            if not text:sub(pos):match("^[ \t\r\n]*$") then malformed("text after the root element") end
            break
        end
        if #stack == 0 and not text:sub(pos, open - 1):match("^[ \t\r\n]*$") then
            malformed("text outside the root element")
        end
        pos = open
        if text:sub(pos, pos + 3) == "<!--" then
            local close = text:find("-->", pos + 4, true)
            if not close then malformed("unterminated comment") end
            pos = close + 3
        elseif text:sub(pos, pos + 8) == "<![CDATA[" then
            local close = text:find("]]>", pos + 9, true)
            if not close then malformed("unterminated CDATA section") end
            pos = close + 3
        elseif text:sub(pos, pos + 1) == "<?" then
            local close = text:find("?>", pos + 2, true)
            if not close then malformed("unterminated processing instruction") end
            pos = close + 2
        elseif text:sub(pos, pos + 1) == "<!" then
            local close = text:find(">", pos + 2, true)
            if not close then malformed("unterminated declaration") end
            pos = close + 1
        elseif text:sub(pos + 1, pos + 1) == "/" then
            pos = pos + 2
            local name = parse_name()
            skip_space()
            if text:sub(pos, pos) ~= ">" then malformed("expected '>' to close </" .. name .. ">") end
            pos = pos + 1
            local element = table.remove(stack)
            if not element then malformed("</" .. name .. "> without an open element") end
            if element.name ~= name then
                malformed("</" .. name .. "> closes <" .. element.name .. ">")
            end
        else
            pos = pos + 1
            local name = parse_name()
            local attributes = parse_attributes()
            local empty = text:sub(pos, pos + 1) == "/>"
            pos = pos + (empty and 2 or 1)   -- parse_attributes stopped at '>' or '/>'
            local element = { name = name, attributes = attributes, children = {} }
            if #stack == 0 then
                if root then malformed("more than one root element") end
                root = element
            else
                stack[#stack].children[#stack[#stack].children + 1] = element
            end
            if not empty then stack[#stack + 1] = element end
        end
    end
    if #stack > 0 then malformed("<" .. stack[#stack].name .. "> is not closed") end
    if not root then malformed("no root element") end
    return root
end

local SVG_NAMESPACE = "http://www.w3.org/2000/svg"
local GENERATED_COUNT = 14   -- every tracked diagram is generated

local generated = arg and arg[1]
if not generated then
    io.stderr:write("usage: lua tools/check_diagrams.lua <generated-directory>\n")
    os.exit(2)
end

local assets = script_directory() .. "/../assets/diagrams"
local outputs = svg_files(generated)
local managed = {}
for _, name in ipairs(svg_files(assets)) do managed[#managed + 1] = name end

local same_names = #outputs == #managed
for i = 1, math.min(#outputs, #managed) do
    if outputs[i] ~= managed[i] then same_names = false end
end
if #outputs ~= GENERATED_COUNT or not same_names then
    fail(("Expected %d Lua outputs matching generator-managed diagrams"):format(GENERATED_COUNT))
end

for index, name in ipairs(outputs) do
    local output, asset = generated .. "/" .. name, assets .. "/" .. name
    local data = read_bytes(output)
    if not data then fail(output .. " cannot be read") end
    local ok, root = pcall(parse_xml, data)
    if not ok then fail(output .. " is not well-formed XML: " .. tostring(root)) end
    if root.name ~= "svg" or root.attributes.xmlns ~= SVG_NAMESPACE then
        fail(output .. " is missing accessible SVG metadata")
    end
    local title, description
    for _, child in ipairs(root.children) do
        if not title and child.name == "title" then title = child end
        if not description and child.name == "desc" then description = child end
    end
    if not title or not description or title.attributes.id ~= "diagram-title"
        or description.attributes.id ~= "diagram-description" or root.attributes.role ~= "img" then
        fail(output .. " is missing accessible SVG metadata")
    end
    if root.attributes["shape-rendering"] ~= "geometricPrecision" or not root.attributes.viewBox then
        fail(output .. " is missing high-quality rendering settings")
    end
    if data:find("DejaVu", 1, true) then
        fail(output .. " still references DejaVu font fallback instead of Inter / JetBrains Mono")
    end
    if data ~= read_bytes(asset) then
        fail("assets/diagrams/" .. name .. " is stale; regenerate with tools/make_diagrams.lua")
    end
end

io.write(("Validated %d reproducible SVG diagrams\n"):format(#outputs))
