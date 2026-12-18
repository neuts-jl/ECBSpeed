# FILE — Stream-based file operations
# Lua Module Guide

Stream-based file operations on mounted filesystems (LittleFS, SD). Provides a `file` object with standard read/write/seek semantics, plus binary-safe I/O.

## Overview

Use `file.open(path, [mode])` to open a stream, then call methods on the returned object with `:` syntax. The file is automatically closed when the object is garbage-collected, but you should call `f:close()` explicitly when done to release the handle and flush pending writes.

Files are resolved through the **active mount table** — the same one used by `fs.mount()`. The module picks the correct underlying filesystem (LittleFS, SD, etc.) based on the path prefix.

---

## `file.open(path, [mode])`

Opens a file and returns a file handle object.

- `path` (string): path to the file. Normalized automatically (`\` → `/`, resolved against the active mount).
- `mode` (string, optional): open mode. Default `"r"`.
  - `"r"` — read only (default).
  - `"w"` — write, truncates/creates.
  - `"a"` — append, creates if missing.
  - `"r+"`, `"w+"`, `"a+"` — accepted; the `w` / `a` character determines the underlying open mode.

```lua
local f = file.open("/config.txt")
local g = file.open("/log.txt", "a")
local h = file.open("/data.bin", "w")
```

**Returns:** a file handle object on success, or `false, "reason"` on failure.

Failure reasons include:
- `"no mounted filesystem for path"` — no mount matches the path.
- `"failed to open file"` — the file could not be opened (missing, or is a directory).

---

## `f:close()` or `file.close(f)`

Flushes and closes the file handle. After this, the object is marked closed and any subsequent `f:read`, `f:write`, etc. will raise a Lua error.

```lua
f:close()
```

**Returns:** `true` on success, or `false, "file is already closed"` if it was already closed.

---

## `f:read([bytes])` or `file.read(f[bytes])`

Reads data from the current position.

- No argument: reads from the current position to the **end of file**.
- `bytes` (integer): reads up to `bytes` bytes.

Reading returns a **binary-safe** Lua string (embedded `\0` preserved).

```lua
local all    = f:read()        -- read everything from current position
local chunk  = file:read(f,64) -- read up to 64 bytes
```

**Returns:**
- A string with the data read.
- `nil` if at or beyond end of file (or if the underlying read returned 0 bytes).
- `""` (empty string) if `bytes` was explicitly `0`.

**Errors:** raises a Lua error (`"attempt to use a closed file handle"`) if the handle is closed or invalid. Also raises `"out of memory"` if the allocation for the read buffer fails.

---

## `f:write(data)` or `file.write(f,data)`

Writes a binary/text buffer to the file at the current position.

- `data` (string): the data to write. Binary-safe.

```lua
f:write("hello\n")
f:write("\x00\x01\x02")   -- binary bytes are preserved
```

**Returns:** the number of bytes actually written (integer). Returns `0` immediately if `data` is empty.

---

## `f:seek(whence, [offset])` or `file.seek(f, whence, [offset])`

Moves the file position.

- `whence` (string): one of `"set"`, `"cur"`, `"end"`. Default `"cur"`.
  - `"set"` — offset from the beginning of the file.
  - `"cur"` — offset from the current position.
  - `"end"` — offset from the end of the file (usually with a negative `offset`).
- `offset` (integer, optional): byte offset. Default `0`.

```lua
f:seek("set", 0)      -- rewind to start
f:seek("cur", 10)     -- skip 10 bytes forward
f:seek("end", -4)     -- 4 bytes before end
```

**Returns:** the new absolute byte position (integer) on success, or `nil` on failure.

**Errors:** raises a Lua error if `whence` is not one of the accepted strings.

---

## `f:tell()` or `file.tell(f)`

Returns the current byte offset from the beginning of the file.

```lua
local pos = f:tell()
```

**Returns:** integer.

---

## `f:size()` or `file.size(f)`

Returns the total size of the file in bytes (independent of the current position).

```lua
local total = f:size()
```

**Returns:** integer.

---

## `f:flush()`or  `file.flush(f)`

Forces any buffered write data out to the underlying flash/SD storage. Useful before powering off, or after writing critical data.

```lua
f:write("important")
f:flush()
```

**Returns:** `true` on success, or `false, "cannot flush closed file"` if the handle is already closed.

---

## `f:isOpen()`

Checks whether the handle is still open.

```lua
if f:isOpen() then
    f:write("still usable")
end
```

**Returns:** boolean.

---

## Full Example

```lua
-- Write a small config file, then read it back
local f = file.open("/config.txt", "w")
if not f then
    print("Could not open file for writing")
    return
end

f:write("name=ecbspeed\n")
f:write("version=1.0\n")
f:flush()
f:close()

-- Read it back
local g = file.open("/config.txt", "r")
if g then
    local content = g:read()          -- read everything
    print("File size:", g:size())
    print("Content:\n" .. content)
    g:close()
end
```

## Notes & Tips

- **Always close your files.** The `__gc` metamethod closes open handles during garbage collection, but relying on the GC can delay flushes and keep handles open longer than needed.
- **Paths go through the mount table.** `file.open` uses the same resolution logic as `fs.*` — the active mount determines which physical filesystem is used (LittleFS, SD, …).
- **`"w"` truncates.** Opening an existing file with `"w"` empties it before writing. Use `"a"` to append.
- **`"r+"`, `"w+"`, `"a+"` are simplified.** The current implementation only checks for `w` or `a` in the mode string; a `"w+"` behaves like `"w"`, and `"r+"` behaves like `"r"` (read-only). If you need true read-write on the same handle, open the file twice (once read, once write/append) or reopen with the appropriate mode between phases.
- **Binary-safe.** `read` and `write` preserve embedded null bytes. Store arbitrary bytes freely.
- **`read()` returns `nil` at EOF.** Idiomatic loop:
  ```lua
  while true do
      local chunk = f:read(256)
      if not chunk then break end
      -- process chunk
  end
  ```
- **`read(0)` returns `""`**, not `nil`. Distinguish "requested zero bytes" from "end of file".
- **Flush before reboot.** `sys.reboot()` does not flush open file handles. Call `f:flush()` (or `f:close()`) first if you need the data persisted.
- **`tostring(f)`** returns `"file (<name>)"` while open, and `"file (closed)"` once closed — handy for logging.