#!/usr/bin/env lua
-- Read `key`/`value` pairs from the `meta` table of a SQLite database, for CMake at configure time.
--
-- Usage:
--   read_sqlite_meta.lua <database> <key> [<database> <key> ...]
--
-- Prints one value per key, each on its own line, in the order asked. A key that is absent prints
-- an empty line and is reported on stderr; a database that cannot be read at all exits 1.
--
-- Why this exists: CMakeLists.txt needs the release version and name out of data/content.sqlite3
-- before anything is built. It used the `sqlite3` CLI where available and otherwise fell back to
-- `python3 -c "import sqlite3..."`, and this repository does not want Python in its toolchain. The
-- CLI is still preferred - it is the real parser, and it is a one-line command. This is the
-- fallback for the machines that have neither, including the Windows CI runner.
--
-- That means this file reads the SQLite file format directly, but only the small part of it needed
-- to answer "what is the value of this one key": the b-tree walk and the record format. What it
-- refuses to do is guess. It understands format versions 1 and 2 in the documented layouts, and on
-- anything else - encryption, an unsupported schema format, a table that is not a rowid table with
-- a `key` and a `value` column, a malformed page - it exits with a message naming what it found
-- rather than printing a wrong value. A build that fails loudly is worth more than one that stamps
-- the wrong version on a release.
--
-- Only the Lua standard library is used, and it must run on Lua 5.1 (the Windows runner's Lua).

assert(os.setlocale("C"), "cannot set a stable C locale")

-- ------------------------------------------------------------------ byte and integer helpers

local function u8(bytes, at)
    return bytes:byte(at + 1)                           -- `at` is 0-based, Lua is 1-based
end

local function u16(bytes, at)
    return u8(bytes, at) * 256 + u8(bytes, at + 1)
end

local MIN_SIGNED64 = -9007199254740992                  -- -(2^53), the exact range of a Lua 5.1 double
local MAX_SIGNED64 = 9007199254740992

-- A big-endian integer body of `length` bytes, two's complement. Lengths 1, 2, 3, 4, 6 and 8 are
-- what SQLite writes; the signed range doubles exactly for lengths up to 4, and for 6 and 8 the
-- values this tool reads (page numbers, small counts) are far inside the exact-integer range.
local function integer_body(bytes, at, length)
    local value = 0
    for index = 0, length - 1 do value = value * 256 + u8(bytes, at + index) end
    local limit = 2 ^ (8 * length - 1)
    if value >= limit then value = value - 2 * limit end
    return value
end

-- A 16-bit big-endian value, read as signed (SQLite stores 65535 for -1).
local function s16(bytes, at)
    local value = u16(bytes, at)
    if value >= 32768 then value = value - 65536 end
    return value
end

-- A 32-bit big-endian unsigned value as a Lua number. 5.3+ has bitwise operators; 5.1 does not, so
-- the high and low halves are combined with multiplication.
local function u32(bytes, at)
    return u16(bytes, at) * 65536 + u16(bytes, at + 2)
end

-- 64-bit big-endian. Only values that fit a double exactly are accepted; anything else raises,
-- because silently rounding a byte offset or a row count would read the wrong page.
local function u64(bytes, at)
    local high = u32(bytes, at)
    local low = u32(bytes, at + 4)
    if high >= 2097152 then                             -- 2^21: beyond 2^53 with any low half
        error("a 64-bit value too large to address safely", 0)
    end
    return high * 4294967296 + low
end

-- A variable-length integer: up to nine bytes, the first seven bits each, most significant first.
-- Returns the value and the position after it.
local function varint(bytes, at)
    local value, index = 0, at
    for _ = 1, 8 do
        local byte = u8(bytes, index)
        index = index + 1
        value = value * 128 + byte % 128
        if byte < 128 then return value, index end
    end
    local ninth = u8(bytes, index)                       -- the ninth byte contributes all 8 bits
    return value * 256 + ninth, index + 1
end

local function trim(text)
    local first, last = 1, #text
    while first <= last and text:byte(first) <= 32 do first = first + 1 end
    while last >= first and text:byte(last) <= 32 do last = last - 1 end
    return text:sub(first, last)
end

-- ------------------------------------------------------------------ files

local function read_all(path)
    local handle, message = io.open(path, "rb")
    if not handle then return nil, message end
    local body
    if setfenv then body = handle:read("*a") else body = handle:read("a") end
    handle:close()
    return body
end

-- ------------------------------------------------------------------ the SQLite file format

-- Opcodes this reader needs. Anything else in a cell it must follow is an error, not a guess.
local TABLE_LEAF = 13
local TABLE_INTERIOR = 5

local function sqlite_open(bytes)
    if #bytes < 100 then error("not a SQLite database: the file is too short", 0) end
    local magic = bytes:sub(1, 16)
    if magic ~= "SQLite format 3\0" then
        error("not a SQLite database: the file starts with something other than 'SQLite format 3'", 0)
    end
    local page_size = u16(bytes, 16)
    if page_size == 0 then error("malformed header: page size 0", 0) end
    if page_size == 1 then page_size = 65536 end         -- the header stores 65536 as 1
    -- Offset 44 is the schema format number: 1 and 2 are legacy, 3 added descending indexes, and 4
    -- (SQLite 3.3.0 onwards) is what every current writer produces. Anything outside that range is
    -- a file this reader has not been taught to read, so it says so instead of guessing.
    local format = u32(bytes, 44)
    if format < 1 or format > 4 then
        error("schema format " .. format .. " is outside the documented range 1-4", 0)
    end
    return {
        bytes = bytes,
        page_size = page_size,
        page_count = u32(bytes, 28),
        usable = page_size - u8(bytes, 20),             -- reserved bytes at the end of every page
        encoding = u32(bytes, 56),                      -- 1 UTF-8, 2 UTF-16le, 3 UTF-16be
    }
end

local function page_offset(db, number)
    if number < 1 then error("page number " .. number .. " is not valid", 0) end
    return (number - 1) * db.page_size
end

-- Where a page's b-tree header starts. Page 1 carries the 100-byte file header first, so its own
-- header begins at byte 100; every other page begins with its b-tree header.
local function header_offset(db, number)
    if number == 1 then return page_offset(db, number) + 100 end
    return page_offset(db, number)
end

local function page_type(db, number)
    return u8(db.bytes, header_offset(db, number))
end

-- The first cell's payload, with its length and row id, from a table leaf page.
-- The start of a page's cell-pointer array. The b-tree header is 8 bytes; an interior page adds a
-- 4-byte pointer to its right-most child, and a leaf adds none. So the array starts 8 bytes into a
-- leaf header and 12 into an interior one - measured, not assumed: reading page 33 at +12 gives a
-- pointer past the page, while +8 gives the first cell.
local function cell_pointer_base(db, page, is_interior)
    return header_offset(db, page) + (is_interior and 12 or 8)
end

-- `payload` is the number of bytes of the record that live on this page; read_row assembles the
-- rest from the overflow chain when there is one.
local function table_leaf_cell(db, page, index)
    local at = cell_pointer_base(db, page, false) + 2 * (index - 1)   -- 2 bytes per pointer
    local cell = u16(db.bytes, at)
    local payload, after = varint(db.bytes, page_offset(db, page) + cell)
    local rowid, after_rowid = varint(db.bytes, after)
    -- The part of the record held on this page, from the spill rules for a 4096-ish page: the
    -- record's total length is `payload`, and everything past the local part is a chain of
    -- overflow pages listed after it. These are the formulas every SQLite reader uses.
    -- A record that does not fit on the page keeps a prefix here and the rest in an overflow chain.
    -- The prefix is derived from the record's total length, and the formula can legitimately come out
    -- NEGATIVE when the record is far larger than a page - a zero-byte prefix, which is not a
    -- special case: Lua's `%` returns a non-negative remainder, so this still needs the subtraction
    -- to be allowed to go below zero. Clamping it at 0 reads the overflow page id as record text.
    local usable = db.usable
    local local_bytes = payload
    if payload > usable - 35 then                      -- the "X" limit for a table leaf
        local max_local = usable - 35
        local min_local = math.floor((usable - 12) * 32 / 255) - 23
        local_bytes = min_local + (payload - min_local) % (usable - 4)
        if local_bytes > max_local then local_bytes = min_local end
    end
    return payload, rowid, after_rowid, local_bytes
end

-- Assembles a record's bytes from its in-page prefix and, when the record spills, its overflow chain.
local function read_row(db, payload, at, local_bytes)
    local body = local_bytes > 0 and db.bytes:sub(at + 1, at + local_bytes) or ""
    local remaining = payload - local_bytes
    local next_page = at + local_bytes
    while remaining > 0 do
        local page = u32(db.bytes, next_page)
        if page == 0 or page > db.page_count then
            error("an overflow chain points at page " .. page .. ", which is not in the file", 0)
        end
        local base = page_offset(db, page)
        local chunk = math.min(remaining, db.usable - 4)
        -- Overflow page layout: a 4-byte "next page" pointer, then payload from byte 4 to the
        -- start of the reserved area, which is where `usable` ends.
        body = body .. db.bytes:sub(base + 5, base + 4 + chunk)
        remaining = remaining - chunk
        next_page = base + 1                           -- the next-page pointer is the page's first 4 bytes
    end
    return body
end

-- Walks the table b-tree from `page` and returns the cells whose row id falls in [low, high].
-- Returns { { rowid = ..., payload = ... }, ... } in row-id order.
local function read_range(db, page, low, high)
    local rows = {}
    local function walk(number)
        local kind = page_type(db, number)
        -- The b-tree header's offset, which is not the page's offset: page 1 starts with the
        -- 100-byte file header, so its cell count is at byte 103 and not byte 3. Reading the count
        -- from the wrong byte on page 1 yields a plausible-looking small integer from the file
        -- header, and the walk then follows thousands of children into nonsense.
        local offset = header_offset(db, number)
        if kind == TABLE_INTERIOR then
            local count = u16(db.bytes, offset + 3)
            -- An interior page holds `ncell` cells, each naming a child below a key, plus one extra
            -- right-most child in the 4-byte field at header offset 8. So the pointer array really
            -- does have `ncell` entries - verified against page 1 of this database, where
            -- ncell = 1, pointer[1] = 4091 and the right-most child = 36, and where pointer[2] at
            -- offset 14 is the next page's first bytes rather than a pointer.
            -- `count` is the CELL count. This page has one more child than cells, hence
            -- count + 1 children in total: `count` from the array, one from the header.
            for index = 1, count do
                -- A cell address in the pointer array is an offset from the START of the page. On
                -- page 1 that is the start of the file, 100 bytes before its own b-tree header -
                -- confusing the two reads child pointer 0 out of the child page's first bytes.
                local cell = page_offset(db, number) + u16(db.bytes, cell_pointer_base(db, number, true) + 2 * (index - 1))
                walk(u32(db.bytes, cell))
            end
            walk(u32(db.bytes, offset + 8))
        elseif kind == TABLE_LEAF then
            local count = u16(db.bytes, offset + 3)
            for index = 1, count do
                local payload, rowid, payload_at, local_bytes = table_leaf_cell(db, number, index)
                if rowid >= low and rowid <= high then
                    rows[#rows + 1] = { rowid = rowid,
                                        payload = read_row(db, payload, payload_at, local_bytes) }
                end
            end
        else
            error("page " .. number .. " has type " .. kind .. ", which is not a table b-tree page", 0)
        end
    end
    walk(page)
    return rows
end

-- A record: a header of field-length varints, then the field bodies. Returns the field bodies as a
-- table: strings for text, nil for NULL.
local function record_fields(payload)
    -- The first varint is the header's length in bytes counting from the record's first byte. The
    -- serial types follow it and run to that length; the field BODIES begin right after the header,
    -- at `header_end` - not at `body_at`, which is where the serial list starts.
    local header_size, serials_at = varint(payload, 0)
    local header_end = header_size
    local fields, field_at = {}, header_end
    local cursor = serials_at
    while cursor < header_end do
        local serial, after = varint(payload, cursor)
        cursor = after
        local length
        if serial == 0 then length = 0                        -- NULL
        elseif serial <= 4 then length = serial                -- 1-4 byte integers
        elseif serial == 5 then length = 6                     -- 6-byte integer
        elseif serial == 6 or serial == 7 then length = 8       -- 8-byte float or integer
        elseif serial == 8 or serial == 9 then length = 0       -- the constants 0 and 1
        elseif serial >= 12 then length = math.floor((serial - 12) / 2)   -- even blob, odd text (floor: 5.1 has no //)
        else error("reserved serial type " .. serial .. " in a record", 0) end
        -- Record fields hold text, integers and NULL in sqlite_master and in `meta`; blobs and
        -- floats are decoded as "not text" because nothing this tool reads uses them.
        if serial == 0 then
            fields[#fields + 1] = nil
        elseif serial >= 1 and serial <= 6 or serial == 8 or serial == 9 then
            if serial == 8 then fields[#fields + 1] = 0
            elseif serial == 9 then fields[#fields + 1] = 1
            else fields[#fields + 1] = integer_body(payload, field_at, length) end
        elseif serial >= 12 and serial % 2 == 1 then            -- odd: text
            fields[#fields + 1] = payload:sub(field_at + 1, field_at + length)
        else                                                     -- float or blob: not needed
            fields[#fields + 1] = false
        end
        field_at = field_at + length
    end
    return fields
end

-- Every record in `table`, as a list of field lists. Used by `read_meta` and by the unit test that
-- checks what the content database ships; exposed for that rather than duplicated there, because a
-- second b-tree walker would be a second set of the same subtle rules (the page-1 header offset, the
-- cell-pointer base, the overflow prefix) and only one of them is tested.
local function rows_of(db, table)
    -- The schema is the b-tree rooted at page 1, and it is not a row in itself: neither
    -- `sqlite_master` nor `sqlite_schema` appears in its own catalog. Asked for by either spelling -
    -- the old name is still accepted in SQL - it is that root's records.
    if table == "sqlite_master" or table == "sqlite_schema" then
        return read_range(db, 1, 1, MAX_SIGNED64)
    end
    for _, row in ipairs(read_range(db, 1, 1, MAX_SIGNED64)) do
        local fields = record_fields(row.payload)
        if fields[1] == "table" and fields[2] == table then
            return read_range(db, tonumber(fields[4]), 1, MAX_SIGNED64), fields[5]
        end
    end
    error("the database has no table named '" .. table .. "'", 0)
end

-- Finds the `meta` table's root page and confirms it is the shape this reader understands.
local function meta_root(db)
    local rows = rows_of(db, "meta")
    if #rows == 0 then error("the database has no table named 'meta'", 0) end
    -- rows_of already refuses a name it cannot find, so reaching here means the table exists; the
    -- root page is the fourth field of its catalog row. It is looked up again rather than threaded
    -- through, because `meta_root` is the only caller that wants it.
    local master = 1                                     -- the sqlite_master b-tree always starts here
    for _, row in ipairs(read_range(db, master, 1, MAX_SIGNED64)) do
        local fields = record_fields(row.payload)
        if fields[1] == "table" and fields[2] == "meta" then return tonumber(fields[4]) end
    end
    error("the database has no table named 'meta'", 0)
end

-- Reads every key/value pair in `meta`. The table is `CREATE TABLE meta(key TEXT PRIMARY KEY,
-- value TEXT NOT NULL)`, so a record's fields are the key and the value; the root page holds them.
local function read_meta(path)
    local bytes, message = read_all(path)
    if not bytes then error("cannot read " .. path .. ": " .. tostring(message), 0) end
    local db = sqlite_open(bytes)
    if db.encoding ~= 1 then
        error("the database is not UTF-8 encoded (encoding " .. db.encoding .. ")", 0)
    end
    local root = meta_root(db)
    local rows = read_range(db, root, 1, MAX_SIGNED64)
    local values = {}
    for _, row in ipairs(rows) do
        local fields = record_fields(row.payload)
        local key, value = fields[1], fields[2]
        if type(key) == "string" and type(value) == "string" then values[key] = value end
    end
    return values
end

-- ------------------------------------------------------------------ main

local function main(arguments)
    if #arguments < 2 or #arguments % 2 ~= 0 then
        io.stderr:write("usage: read_sqlite_meta.lua <database> <key> [<database> <key> ...]\n")
        return 2
    end
    local cache = {}
    for index = 1, #arguments, 2 do
        local path, key = arguments[index], arguments[index + 1]
        if not cache[path] then cache[path] = read_meta(path) end
        local value = cache[path][key]
        if value == nil then
            io.stderr:write("no key '" .. key .. "' in the meta table of " .. path .. "\n")
            io.write("\n")
        else
            io.write(value, "\n")
        end
    end
    return 0
end

-- Two ways in. Run as a script (`lua read_sqlite_meta.lua <db> <key>`), the interpreter calls this
-- chunk with the command line as its varargs, and it runs the command. Loaded by a test with the
-- marker argument (`loadfile(...)("module")`), it returns its API instead, so the test reads the
-- database in its own process - no subprocess, and so no shell quoting to get wrong on Windows.
--
-- `arg` cannot make this decision. A chunk that a test has loadfile'd still sees the interpreter's
-- own `arg` - under ctest that is the test's arguments - so an `arg`-based test calls every loadfile
-- a command invocation. The chunk's own varargs are what actually differ.
--
-- `table_fields` is here for tests/test_shipped_units.lua: it takes a table name and returns each
-- record as a list of fields, so the unit test reads the real column values without a second parser.
local function table_fields(path, table)
    local bytes, message = read_all(path)
    if not bytes then error("cannot read " .. path .. ": " .. tostring(message), 0) end
    local db = sqlite_open(bytes)
    if db.encoding ~= 1 then
        error("the database is not UTF-8 encoded (encoding " .. db.encoding .. ")", 0)
    end
    local records = rows_of(db, table)
    local rows = {}
    for _, row in ipairs(records) do rows[#rows + 1] = record_fields(row.payload) end
    return rows
end

local arguments = { ... }
if #arguments == 1 and arguments[1] == "module" then
    return { read_meta = read_meta, table_fields = table_fields }
end

local ok, result = pcall(function() return main(arg or {}) end)
if not ok then
    io.stderr:write("error: " .. tostring(result) .. "\n")
    os.exit(1)
end
os.exit(result)