#!/usr/bin/env lua
-- Print one GitHub Actions warning annotation for the compiler warnings in a build log.
--
-- Usage: lua tools/annotate_warnings.lua build.log
--
-- Every line that contains "warning:" is listed once, in the order it first appears. Nothing is
-- printed when the log is missing or holds no warning. Only the Lua standard library is used.

local path = arg and arg[1]
if not path then
    io.stderr:write("usage: lua tools/annotate_warnings.lua <build-log>\n")
    os.exit(2)
end

local file = io.open(path, "rb")
if not file then os.exit(0) end
local log = file:read("a") or ""
file:close()

-- Replaces bytes that are not valid UTF-8 with U+FFFD, so that the annotation stays readable.
local function valid_utf8(data)
    if not data:find("[\128-\255]") then return data end
    local out, i, n = {}, 1, #data
    while i <= n do
        local next_byte = data:find("[\128-\255]", i)
        if not next_byte then
            out[#out + 1] = data:sub(i)
            break
        end
        out[#out + 1] = data:sub(i, next_byte - 1)
        local lead = data:byte(next_byte)
        local size = (lead >= 0xC2 and lead < 0xE0) and 2 or (lead >= 0xE0 and lead < 0xF0) and 3
            or (lead >= 0xF0 and lead <= 0xF4) and 4 or 0
        local code = size > 0 and lead % (size == 2 and 0x20 or (size == 3 and 0x10 or 0x08)) or 0
        for j = 1, size - 1 do
            local continuation = data:byte(next_byte + j)
            if not continuation or continuation < 0x80 or continuation > 0xBF then
                size = 0
                break
            end
            code = code * 0x40 + (continuation - 0x80)
        end
        local shortest = size == 2 and 0x80 or (size == 3 and 0x800 or 0x10000)
        if size > 0 and (code < shortest or code > 0x10FFFF or (code >= 0xD800 and code <= 0xDFFF)) then
            size = 0
        end
        if size > 0 then
            out[#out + 1] = data:sub(next_byte, next_byte + size - 1)
            i = next_byte + size
        else
            out[#out + 1] = "\239\191\189"
            i = next_byte + 1
        end
    end
    return table.concat(out)
end

local seen, warnings = {}, {}
for line in (valid_utf8(log) .. "\n"):gmatch("([^\n]*)\n") do
    if line:find("warning:", 1, true) then
        local trimmed = line:match("^%s*(.-)%s*$")
        if not seen[trimmed] then
            seen[trimmed] = true
            warnings[#warnings + 1] = trimmed
        end
    end
end
if #warnings == 0 then os.exit(0) end

local message = table.concat(warnings, " | ")
message = message:gsub("%%", function() return "%25" end)
message = message:gsub("\r", function() return "%0D" end)
message = message:gsub("\n", function() return "%0A" end)
io.write("::warning title=compiler warnings::" .. message .. "\n")
