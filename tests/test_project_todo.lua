#!/usr/bin/env lua
-- Keep docs/PHY104_PROJECT_TODO.md as a list of open work: completed checkboxes belong in Git history.
--
-- Usage: lua tests/test_project_todo.lua [--root DIR]

local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    source = source:gsub("\\", "/")
    return source:match("^(.*)/[^/]*$") or "."
end

local root = script_directory() .. "/.."
local arguments = { ... }
for index = 1, #arguments do
    if arguments[index] == "--root" and arguments[index + 1] then root = arguments[index + 1] end
end

local path = root .. "/docs/PHY104_PROJECT_TODO.md"
local file, message = io.open(path, "rb")
if not file then
    io.stderr:write("cannot read ", path, ": ", tostring(message), "\n")
    os.exit(1)
end
local text = setfenv and file:read("*a") or file:read("a")
file:close()
if not text then
    io.stderr:write("could not read ", path, "\n")
    os.exit(1)
end

local open_items, checked_items = 0, {}
for line in (text .. "\n"):gmatch("([^\n]*)\n") do
    if line:match("^%s*%-%s*%[[xX]%]") then
        checked_items[#checked_items + 1] = line
    elseif line:match("^%s*%-%s*%[%s%]") then
        open_items = open_items + 1
    end
end

if #checked_items > 0 then
    for _, line in ipairs(checked_items) do io.stderr:write("completed work must be removed, not checked off: ", line, "\n") end
    os.exit(1)
end
if open_items == 0 then
    io.stderr:write("the project to-do list has no open checklist items; remove fully closed sections\n")
    os.exit(1)
end
io.write("Project to-do list contains only open checklist items (", open_items, ")\n")
