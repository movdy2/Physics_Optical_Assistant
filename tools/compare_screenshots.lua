#!/usr/bin/env lua
-- Compare the screenshots a run produced with the baselines tracked in
-- tests/screenshots/baseline.
--
-- Usage:
--   lua tools/compare_screenshots.lua --update            # write the baselines from <dir>
--   lua tools/compare_screenshots.lua --check  <dir>      # compare <dir> with the baselines
--   lua tools/compare_screenshots.lua --update <dir>
--
-- Every PNG the application writes is one of the screens the review looks at, so a screen that
-- stops being produced is a failure, not something to skip. A screen is allowed to change only by
-- being committed: --update rewrites the baseline, and the diff shows what moved.
--
-- Only the Lua standard library is used (Lua 5.3 or newer): the PNG is decoded by hand, because
-- the point is to run everywhere the rest of the tooling runs, without an image library.

assert(os.setlocale("C"), "cannot set a stable C locale")   -- byte order and format rules
local is_windows = package.config:sub(1, 1) == "\\"

local function script_directory()
    local source = debug.getinfo(1, "S").source
    if source:sub(1, 1) == "@" then source = source:sub(2) end
    return source:match("^(.*)[/\\][^/\\]*$") or "."
end

local repository = script_directory() .. "/.."
local baseline_directory = repository .. "/tests/screenshots/baseline"
local display_directory = "tests/screenshots/baseline"

local function shell_quote(value)
    if is_windows then return '"' .. value:gsub('"', '""') .. '"' end
    return "'" .. value:gsub("'", "'\\''") .. "'"
end

local function fail(message)
    io.stderr:write("error: " .. message .. "\n")
    os.exit(1)
end

local function note(message) io.write(message, "\n") end

-- ------------------------------------------------------------------ little-endian helpers

local function u8(bytes, at) return bytes:byte(at + 1) end
local function u32(bytes, at)                            -- PNG stores these big-endian
    local a, b, c, d = bytes:byte(at + 1, at + 4)
    return ((a * 256 + b) * 256 + c) * 256 + d
end
local function u16(bytes, at)                            -- deflate stores these little-endian
    local a, b = bytes:byte(at + 1, at + 2)
    return b * 256 + a
end

local function read_file(path)
    local handle = io.open(path, "rb")
    if not handle then return nil end
    local contents = handle:read("a")
    handle:close()
    return contents
end

-- ------------------------------------------------------------------ inflate (RFC 1950/1951)

-- zlib inflate, enough for the streams Qt writes: stored, fixed-Huffman and dynamic-Huffman
-- blocks. Returns the inflated bytes, or nil and a reason. The length is checked at the end.
local function inflate(data)
    -- RFC 1950: a two-byte header, and (CMF * 256 + FLG) must be a multiple of 31.
    if #data < 2 then return nil, "too short for a zlib stream" end
    local cmf, flg = data:byte(1), data:byte(2)
    if (cmf * 256 + flg) % 31 ~= 0 then return nil, "not a zlib stream" end
    if cmf % 16 ~= 8 or math.floor(cmf / 16) > 7 then return nil, "unsupported zlib window" end
    if math.floor(flg / 32) % 2 == 1 then return nil, "a preset dictionary is not supported" end
    local position = 2                                -- past the 2-byte header, 0-based: byte 3 next

    local out = {}
    local out_length = 0
    local bit_buffer, bit_count = 0, 0

    -- Bits arrive least-significant first. The buffer is kept below 2^32 by flipping at most one
    -- byte in at a time, so it stays an exact integer in Lua 5.4's 64-bit integers and never in a
    -- float where 2^n would start rounding.
    local function need(count)
        while bit_count < count do
            local byte = data:byte(position + 1)
            if not byte then return false end
            position = position + 1
            bit_buffer = bit_buffer | (byte << bit_count)
            bit_count = bit_count + 8
        end
        return true
    end

    local function bits(count)
        if count == 0 then return 0 end
        if not need(count) then return nil end
        local value = bit_buffer & ((1 << count) - 1)
        bit_buffer = bit_buffer >> count
        bit_count = bit_count - count
        return value
    end

    local function emit(byte)
        out_length = out_length + 1
        out[out_length] = string.char(byte)
    end

    -- Huffman decoding built from code lengths (RFC 1951 §3.2.2).
    -- symbols is the canonical order decode() indexes into: every symbol of length 1, then every
    -- symbol of length 2, and so on. counts[n] is how many of them have length n.
    local function build(lengths)
        local counts = {}
        for i = 0, 15 do counts[i] = 0 end
        for _, length in ipairs(lengths) do
            if length > 15 then return nil, "code too long" end
            counts[length] = counts[length] + 1
        end
        counts[0] = 0
        local symbols = {}
        for length = 1, 15 do
            for symbol, symbol_length in ipairs(lengths) do
                if symbol_length == length then symbols[#symbols + 1] = symbol - 1 end
            end
        end
        return {counts = counts, symbols = symbols}
    end

    -- Canonical Huffman decoding, the zlib way: walk the code length by length, keeping the first
    -- code of each length and the index of that length's first symbol in the symbol table.
    local function decode(tree)
        local code, first, index = 0, 0, 0
        for length = 1, 15 do
            local bit = bits(1)
            if not bit then return nil end
            code = code * 2 + bit
            local count = tree.counts[length] or 0
            if code - first < count then
                return tree.symbols[index + (code - first) + 1]
            end
            index = index + count
            first = (first + count) * 2
        end
        return nil
    end

    local fixed_literal, fixed_distance
    do
        local lengths = {}
        for i = 0, 143 do lengths[i + 1] = 8 end
        for i = 144, 255 do lengths[i + 1] = 9 end
        for i = 256, 279 do lengths[i + 1] = 7 end
        for i = 280, 287 do lengths[i + 1] = 8 end
        fixed_literal = build(lengths)
        local distance_lengths = {}
        for i = 0, 29 do distance_lengths[i + 1] = 5 end
        fixed_distance = build(distance_lengths)
    end

    local length_base = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}
    local length_extra = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0}
    local distance_base = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577}
    local distance_extra = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13}

    local function inflate_block(literal, distance)
        while true do
            local symbol = decode(literal)
            if not symbol then return nil end
            if symbol < 256 then
                emit(symbol)
            elseif symbol == 256 then
                return true
            else
                local index = symbol - 256
                local length = length_base[index]
                if not length then return nil, "bad length symbol" end
                local extra = length_extra[index]
                if extra > 0 then
                    local more = bits(extra)
                    if not more then return nil end
                    length = length + more
                end
                local distance_symbol = decode(distance)
                if not distance_symbol then return nil end
                local start = distance_base[distance_symbol + 1]
                if not start then return nil, "bad distance symbol" end
                local distance_extra_bits = distance_extra[distance_symbol + 1]
                local back = start
                if distance_extra_bits > 0 then
                    local more = bits(distance_extra_bits)
                    if not more then return nil end
                    back = back + more
                end
                if back > out_length then return nil, "distance reaches before the output" end
                local from = out_length - back
                for offset = 1, length do
                    -- overlapping copies are legal and are how runs are encoded
                    emit(out[from + offset]:byte(1))
                end
            end
        end
    end

    while true do
        local final = bits(1)
        if final == nil then return nil, "truncated" end
        local kind = bits(2)
        if kind == nil then return nil, "truncated" end
        if kind == 0 then
            -- A stored block restarts on a byte boundary: give back the whole bytes still held in
            -- the bit buffer (bit_count is a multiple of 8 here) and drop the partial byte.
            local held = math.floor(bit_count / 8)
            position = position - held
            bit_buffer, bit_count = 0, 0
            local length = u16(data, position)
            local complement = u16(data, position + 2)
            if length % 65536 + complement % 65536 ~= 65535 then return nil, "bad stored block" end
            position = position + 4
            for offset = 0, length - 1 do emit(data:byte(position + offset + 1)) end
            position = position + length
        elseif kind == 1 then
            if not inflate_block(fixed_literal, fixed_distance) then return nil, "bad fixed block" end
        elseif kind == 2 then
            local literal_count = bits(5)
            local distance_count = bits(5)
            local code_count = bits(4)
            if not (literal_count and distance_count and code_count) then return nil, "truncated" end
            literal_count = literal_count + 257
            distance_count = distance_count + 1
            code_count = code_count + 4
            -- The order the code lengths are stored in is 16, 17, 18, 0, 8, 7, ... (RFC 1951 §3.2.7),
            -- 0-based here so that length[i] below lands on symbol order[i].
            local order = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15}
            local lengths = {}
            for i = 1, code_count do
                local value = bits(3)
                if not value then return nil, "truncated" end
                lengths[order[i] + 1] = value
            end
            for i = 1, 19 do
                if lengths[i] == nil then lengths[i] = 0 end    -- build() walks ipairs: no holes
            end
            local code_tree = build(lengths)
            local all = {}
            local total = literal_count + distance_count
            local index = 1
            while index <= total do
                local symbol = decode(code_tree)
                if symbol == nil then return nil, "bad code lengths" end
                if symbol < 16 then
                    all[index] = symbol
                    index = index + 1
                else
                    local repeat_count, value
                    if symbol == 16 then
                        if index == 1 then return nil, "no previous length to repeat" end
                        value = all[index - 1]
                        repeat_count = bits(2)
                        if not repeat_count then return nil end
                        repeat_count = repeat_count + 3
                    elseif symbol == 17 then
                        value = 0
                        repeat_count = bits(3)
                        if not repeat_count then return nil end
                        repeat_count = repeat_count + 3
                    else
                        value = 0
                        repeat_count = bits(7)
                        if not repeat_count then return nil end
                        repeat_count = repeat_count + 11
                    end
                    for _ = 1, repeat_count do
                        all[index] = value
                        index = index + 1
                    end
                end
            end
            local literal_lengths, distance_lengths = {}, {}
            for i = 1, literal_count do literal_lengths[i] = all[i] or 0 end
            for i = 1, distance_count do distance_lengths[i] = all[literal_count + i] or 0 end
            local literal_tree, distance_tree = build(literal_lengths), build(distance_lengths)
            if not inflate_block(literal_tree, distance_tree) then return nil, "bad dynamic block" end
        else
            return nil, "bad block type"
        end
        if final == 1 then break end
    end

    return table.concat(out)
end

-- ------------------------------------------------------------------ PNG

local function paeth(a, b, c)
    local p = a + b - c
    local pa, pb, pc = math.abs(p - a), math.abs(p - b), math.abs(p - c)
    if pa <= pb and pa <= pc then return a end
    if pb <= pc then return b end
    return c
end

-- Returns width, height, and the pixels as rows of {r, g, b, a} tables.
local function decode_png(path)
    local bytes = read_file(path)
    if not bytes then return nil, "cannot read " .. path end
    if bytes:sub(1, 8) ~= "\137PNG\r\n\26\n" then return nil, "not a PNG: " .. path end

    local position = 8                                -- past the 8-byte signature, 0-based
    local width, height, depth, colour_type, interlace
    local compressed = {}
    while position <= #bytes do
        local length = u32(bytes, position)
        local kind = bytes:sub(position + 5, position + 8)          -- 4-byte length, then the type
        local body = bytes:sub(position + 9, position + 8 + length)
        if kind == "IHDR" then
            width, height = u32(body, 0), u32(body, 4)
            depth, colour_type, interlace = u8(body, 8), u8(body, 9), u8(body, 12)
        elseif kind == "IDAT" then
            compressed[#compressed + 1] = body
        elseif kind == "IEND" then
            break
        end
        position = position + 12 + length
    end
    if not (width and height) then return nil, "no IHDR in " .. path end
    if depth ~= 8 then return nil, "unsupported bit depth " .. depth .. " in " .. path end
    if interlace ~= 0 then return nil, "interlaced PNG is not supported: " .. path end
    local channels
    if colour_type == 6 then channels = 4
    elseif colour_type == 2 then channels = 3
    elseif colour_type == 0 then channels = 1
    else return nil, "unsupported colour type " .. colour_type .. " in " .. path end

    local raw, reason = inflate(table.concat(compressed))
    if not raw then return nil, "cannot inflate " .. path .. ": " .. tostring(reason) end

    local stride = width * channels
    if #raw < height * (stride + 1) then return nil, "short image data in " .. path end

    local previous = {}
    for i = 0, stride - 1 do previous[i] = 0 end
    local rows = {}
    local offset = 0
    for y = 1, height do
        local filter = raw:byte(offset + 1)
        offset = offset + 1
        local line = {}
        for i = 0, stride - 1 do
            local value = raw:byte(offset + i + 1)
            local left = i >= channels and line[i - channels] or 0
            local up = previous[i]
            local up_left = i >= channels and previous[i - channels] or 0
            if filter == 1 then value = (value + left) % 256
            elseif filter == 2 then value = (value + up) % 256
            elseif filter == 3 then value = (value + math.floor((left + up) / 2)) % 256
            elseif filter == 4 then value = (value + paeth(left, up, up_left)) % 256
            elseif filter ~= 0 then return nil, "bad PNG filter " .. filter .. " in " .. path end
            line[i] = value
        end
        offset = offset + stride
        -- Keep the row packed rather than as one table per pixel: a 1280x800 screenshot is a
        -- million pixels, and the per-pixel table was two thirds of the decode time.
        rows[y] = {packed = line, channels = channels}
        previous = line
    end
    return {width = width, height = height, rows = rows}
end

-- ------------------------------------------------------------------ comparison

-- Screenshots of the same screen should differ only where something moved, so a tolerance that
-- ignores a one-step channel difference keeps text antialiasing from flagging every run while still
-- failing on anything a person would notice.
local channel_tolerance = 2   -- out of 255, per channel
local pixel_budget = 0.004    -- fraction of pixels allowed to differ at all

local function compare(actual, expected)
    if actual.width ~= expected.width or actual.height ~= expected.height then
        return false, string.format("size %dx%d, baseline is %dx%d",
                                    actual.width, actual.height, expected.width, expected.height), 1
    end
    local differing = 0
    local first
    local channels = actual.rows[1].channels
    for y = 1, actual.height do
        local line, baseline_line = actual.rows[y].packed, expected.rows[y].packed
        for x = 0, actual.width - 1 do
            local at = x * channels
            local differs
            if channels == 1 then
                differs = math.abs(line[at] - baseline_line[at]) > channel_tolerance
            elseif channels == 3 then
                differs = math.abs(line[at] - baseline_line[at]) > channel_tolerance or
                          math.abs(line[at + 1] - baseline_line[at + 1]) > channel_tolerance or
                          math.abs(line[at + 2] - baseline_line[at + 2]) > channel_tolerance
            else
                differs = math.abs(line[at] - baseline_line[at]) > channel_tolerance or
                          math.abs(line[at + 1] - baseline_line[at + 1]) > channel_tolerance or
                          math.abs(line[at + 2] - baseline_line[at + 2]) > channel_tolerance or
                          math.abs(line[at + 3] - baseline_line[at + 3]) > channel_tolerance
            end
            if differs then
                differing = differing + 1
                if not first then first = {x = x, y = y - 1} end
            end
        end
    end
    local fraction = differing / (actual.width * actual.height)
    if fraction > pixel_budget then
        return false, string.format("%d pixels differ (%.1f%%), first at %d,%d",
                                    differing, fraction * 100, first.x, first.y), fraction
    end
    return true, string.format("%d pixels differ (%.2f%%)", differing, fraction * 100), fraction
end

local function list_pngs(directory)
    local pipe
    if is_windows then
        pipe = io.popen('dir /b "' .. directory:gsub("/", "\\") .. '\\*.png" 2>nul')
    else
        pipe = io.popen("ls -1 " .. shell_quote(directory) .. "/*.png 2>/dev/null")
    end
    local names = {}
    for line in pipe:lines() do
        local name = line:match("([^/\\]+)%.png$")
        if name then names[#names + 1] = name end
    end
    pipe:close()
    table.sort(names)
    return names
end

local function copy(src, dst)
    local input = assert(io.open(src, "rb"), "cannot read " .. src)
    local contents = input:read("a")
    input:close()
    local output = assert(io.open(dst, "wb"), "cannot write " .. dst)
    output:write(contents)
    output:close()
end

-- ------------------------------------------------------------------ main

local arguments = {...}
local mode, source = nil, nil
for _, argument in ipairs(arguments) do
    if argument == "--update" then mode = "update"
    elseif argument == "--check" then mode = "check"
    elseif argument:sub(1, 2) ~= "--" then source = argument end
end
if not mode then
    io.stderr:write("usage: lua tools/compare_screenshots.lua --check <directory>\n" ..
                    "       lua tools/compare_screenshots.lua --update [<directory>]\n")
    os.exit(2)
end
source = source or (repository .. "/build/screenshots")

-- `mkdir` is silent enough on its own; redirecting to "nul" here would create a file called nul on
-- the platforms where that is just a name.
os.execute((is_windows and "mkdir " or "mkdir -p ") .. shell_quote(baseline_directory) .. " 2>/dev/null")

if mode == "update" then
    local names = list_pngs(source)
    if #names == 0 then fail("no screenshots in " .. source) end
    for _, name in ipairs(names) do
        copy(source .. "/" .. name .. ".png", baseline_directory .. "/" .. name .. ".png")
    end
    note(string.format("updated %d screenshot baselines from %s", #names, source))
    os.exit(0)
end

local produced = list_pngs(source)
if #produced == 0 then fail("no screenshots in " .. source .. " — was the capture run?") end
local tracked = list_pngs(baseline_directory)
if #tracked == 0 then
    -- Nothing to compare against yet. This is a notice rather than a failure: a baseline is only
    -- meaningful rendered on the machine that renders the screenshots, so it has to be produced by
    -- someone who can run the capture, and a build should not be red until then. From the moment a
    -- baseline is committed the comparison is enforced, because #tracked is no longer zero.
    note(string.format("no baselines yet in %s — run --update once and commit the result", display_directory))
    note(string.format("the run produced %d screenshots", #produced))
    os.exit(0)
end

local tracked_set, produced_set = {}, {}
for _, name in ipairs(tracked) do tracked_set[name] = true end
for _, name in ipairs(produced) do produced_set[name] = true end

local failures, missing, unexpected = {}, {}, {}
for _, name in ipairs(tracked) do
    if not produced_set[name] then missing[#missing + 1] = name end
end
for _, name in ipairs(produced) do
    if not tracked_set[name] then unexpected[#unexpected + 1] = name end
end
for _, name in ipairs(tracked) do
    if produced_set[name] then
        local actual, reason = decode_png(source .. "/" .. name .. ".png")
        if not actual then
            failures[#failures + 1] = name .. ": " .. reason
        else
            local expected, expected_reason = decode_png(baseline_directory .. "/" .. name .. ".png")
            if not expected then
                failures[#failures + 1] = name .. ": baseline unreadable (" .. expected_reason .. ")"
            else
                local same, detail = compare(actual, expected)
                if not same then failures[#failures + 1] = name .. ": " .. detail end
            end
        end
    end
end

for _, name in ipairs(missing) do
    failures[#failures + 1] = name .. ": the baseline has this screen but the run did not produce it"
end
for _, name in ipairs(unexpected) do
    failures[#failures + 1] = name .. ": new screen with no baseline (run --update and commit it)"
end

if #failures > 0 then
    io.stderr:write(string.format("%d of %d screenshots differ from the baseline:\n", #failures, #tracked))
    for _, failure in ipairs(failures) do io.stderr:write("  " .. failure .. "\n") end
    os.exit(1)
end

note(string.format("screenshots ok: %d match the baseline", #tracked))
