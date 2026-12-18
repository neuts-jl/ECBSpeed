# FS — Filesystem management for mounted volumes
# Lua Module Guide

Filesystem management for mounted volumes (LittleFS internal flash, SD card). Provides mount/unmount, file I/O helpers, directory listing, and disk-space queries.

## Overview

The `fs` module works on top of a **mount table**. Each call that takes a `path` resolves it against the longest-matching mount point to determine which physical filesystem (LittleFS or SD) to use. If no mount covers the path, the call fails.

Two families of functions:

- **`fs.*`** — high-level helpers that operate on whole files (read, write, copy, list, etc.) in a single call. Best for config files and small scripts.
- **`file.*`** — streaming API for fine-grained, binary-safe I/O with explicit handles. See the FILE module guide.

Paths are normalized automatically: a leading `/` is added if missing.

---

## `fs.mount(type, [point], [cs], [sck], [miso], [mosi])`

Mounts a volume and registers it in the mount table.

- `type` (string): `"internal"` (LittleFS) or `"sd"` (SD card via SPI, ESP32 only).
- `point` (string, optional): mount path. Default `"/"`.
- `cs` (integer, optional): CS pin for the SD card. Default `5`. Ignored for `"internal"`.
- `sck`, `miso`, `mosi` (integers, optional): SPI pins for the SD card. Default: the board's default SPI pins (18/19/23 on ESP32-WROOM).

```lua
fs.mount("internal")                    -- mount LittleFS at /
fs.mount("sd", "/sd", 5)                -- mount SD at /sd with CS pin 5, default SPI pins
fs.mount("sd", "/sd", 10, 6, 2, 7)      -- custom SPI pins (e.g. ESP32-C6 board)
```

**Returns:** `true` on success, or `false, "reason"` on failure.

Mounting a path that already exists **replaces** the existing entry rather than adding a new one. Up to 4 mounts are supported.

---

## `fs.unmount([point])`

Unmounts a volume and removes it from the mount table.

- `point` (string, optional): mount path. Default `"/"`.

```lua
fs.unmount("/sd")
fs.unmount()
```

**Returns:** `true` on success, or `false, "Mount point not found"`.

---

## `fs.format(type)`

Formats a volume. Only `"internal"` (LittleFS) is supported.

- `type` (string): `"internal"` or `"sd"` (`"sd"` returns an error).

```lua
fs.format("internal")
```

**Returns:** `true` on success, or `false, "reason"`.

⚠️ **Destructive.** All data on the volume is erased.

---

## `fs.showList()`

Prints the list of mounted filesystems to the console, with used/total bytes for each.

```lua
fs.showList()
```

**Returns:** `true` on success.

---

## `fs.list()`

Returns a table describing every mounted filesystem.

Each entry has:

| Field  | Type    | Description                        |
|--------|---------|------------------------------------|
| `path` | string  | Mount point (e.g. `"/"`, `"/sd"`)  |
| `type` | string  | `"internal"` or `"sd"`             |
| `total`| integer | Total size in bytes                |
| `used` | integer | Used size in bytes                 |
| `free` | integer | Free size in bytes                 |

```lua
local vols = fs.list()
for i, v in ipairs(vols) do
    print(v.path, v.type, v.free .. "/" .. v.total)
end
```

**Returns:** a table (array) of mount descriptors.

---

## `fs.showDir([path], [hidden], [long])`

Prints the contents of a directory to the console, with size and `[DIR]`/`[FILE]` markers (long format), or as a compact list of names (short format).

- `path` (string, optional): directory to list. Default `"/"`.
- `hidden` (boolean, optional): default `false`. Like on Linux, files and directories whose name starts with a dot (`.`) are **hidden** and not listed unless `hidden` is `true`.
- `long` (boolean, optional): default `true`. `false` prints only the names, several per line, directories suffixed with `/`.

```lua
fs.showDir("/")
fs.showDir("/scripts")
fs.showDir("/", true)           -- also shows .hidden files
fs.showDir("/", false, false)    -- short format
```

**Returns:** `true` on success, or `false, "reason"` on failure (including `"boolean expected"` when `hidden` or `long` is not a boolean).

---

## `fs.dir([path], [hidden])`

Returns a table describing the contents of a directory.

- `path` (string, optional): directory to list. Default `"/"`.
- `hidden` (boolean, optional): default `false`. Entries whose name starts with a dot (`.`) are hidden unless `hidden` is `true`.

Each entry has:

| Field    | Type    | Description                    |
|----------|---------|--------------------------------|
| `name`   | string  | File or directory name         |
| `size`   | integer | Size in bytes (0 for dirs)     |
| `isDir` | boolean | `true` if the entry is a dir   |

```lua
local files = fs.dir("/scripts")
for i, f in ipairs(files) do
    print(f.isDir and "[D]" or "[F]", f.name, f.size)
end

local all = fs.dir("/", true)   -- includes .hidden entries
```

**Returns:** a table (array) of entry descriptors, or `false, "reason"` on failure.

---

## `fs.read(path)`

Reads the **entire** contents of a text file into a string.

- `path` (string): file to read.

```lua
local cfg = fs.read("/config.txt")
print(cfg)
```

**Returns:** the file's content as a string, or `false, "reason"` on failure.

Failure reasons: `"Filesystem not found"`, `"File does not exist"`, `"Cannot open file"`, `"Path is a directory"`.

> For binary-safe reads or large files, use the `file` module instead.

---

## `fs.write(path, txt, [mode])`

Writes a string to a file.

- `path` (string): target file path.
- `txt` (string): content to write.
- `mode` (string, optional): `"w"` (default, truncate) or `"a"` (append).

```lua
fs.write("/config.txt", "name=ecbspeed\n")
fs.write("/log.txt", "new line\n", "a")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

Failure reasons include `"Path is a directory"`, `"Failed to open file for writing"`, `"Failed to write data"`.

---

## `fs.readTable(path)`

Loads a Lua table from a file written as Lua source (`return { ... }`). The file is executed in an **empty environment**: it can only contain data, it cannot call any function.

- `path` (string): file to load.

```lua
local cfg = fs.readTable("/.wifi.cfg")
if cfg then print(cfg.ssid, cfg.pass) end
```

**Returns:** the table, or `false, "reason"` on failure (same reasons as `fs.read`, plus a Lua syntax/runtime error message or `"Invalid config file"` if the file does not return a table).

---

## `fs.writeTable(path, tbl)`

Saves a table to a file as Lua source (`return { ... }`), readable back with `fs.readTable`.

- `path` (string): target file (overwritten).
- `tbl` (table): supported values are strings, numbers, booleans and nested tables. Functions, userdata, NaN/infinite numbers and circular tables (depth > 16) are refused.

```lua
fs.writeTable("/.wifi.cfg", { ssid = "MaBox", pass = "secret" })
```

The file then contains:

```lua
return {
  pass = "secret",
  ssid = "MaBox",
}
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `fs.rename(src, dest)`

Renames or moves a file **within the same filesystem**.

- `src` (string): source path.
- `dest` (string): destination path.

```lua
fs.rename("/old.txt", "/new.txt")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

Failure reasons: `"Source and destination paths required"`, `"Invalid filesystem path"`, `"Cannot rename across different filesystems"`, `"Source file does not exist"`, `"Destination file already exists"`, `"Rename failed"`.

---

## `fs.copy(src, dest)`

Copies a file (binary-safe, chunked in 512-byte blocks). Works **across filesystems** (LittleFS → SD, etc.).

- `src` (string): source file.
- `dest` (string): destination file.

```lua
fs.copy("/config.txt", "/sd/backup/config.txt")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

On write error, the partially-written destination is removed. Failure reasons: `"Source file does not exist"`, `"Source is a directory or cannot be opened"`, `"Cannot create destination file"`, `"Write error during copy"`.

---

## `fs.mkdir(path)`

Creates a directory.

- `path` (string): directory path.

```lua
fs.mkdir("/scripts")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `fs.rmdir(path)`

Removes an **empty** directory.

- `path` (string): directory path.

```lua
fs.rmdir("/scripts")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `fs.remove(path)`

Deletes a file.

- `path` (string): file path.

```lua
fs.remove("/old.log")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `fs.exists(path)`

Checks whether a file or directory exists.

- `path` (string): path to check.

```lua
if fs.exists("/config.txt") then
    print("Config found")
end
```

**Returns:** `true` or `false` (never fails — returns `false` if no filesystem matches).

---

## `fs.run(path)`

Executes a Lua script file, as if it were run from the console. Precompiled bytecode (`.luac`, see `fs.compile`) is accepted too.

- `path` (string): path to the `.lua` or `.luac` file. Without an extension, `path.luac` is used if it exists, otherwise `path.lua`.

```lua
fs.run("/scripts/startup.lua")
```

**Returns:** `true` on success, or raises a Lua error on script failure (respecting the current `sys.setBreakError` setting).

Failure reasons before execution: `"Path required"`, `"File does not exist"`, `"Cannot open file"`, `"Path is a directory"`, `"File is empty"`.

---

## `fs.compile(src [, dst [, strip]])`

Compiles a Lua source file into precompiled bytecode, without running it. The result is run with `fs.run(dst)`.

- `src` (string): the `.lua` source file.
- `dst` (string, optional): output file. Default: `src` with `.luac` instead of `.lua`.
- `strip` (boolean, optional, default `true`): remove debug info. The file is smaller, but errors no longer give line numbers or variable names.

```lua
fs.compile("/linky.lua")        -- writes /linky.luac
fs.run("/linky.luac")
```

A syntax error is reported before anything is written. The bytecode only loads on the same firmware (Lua version and architecture): recompile after a firmware update, and do not copy it to another board type. Compiling needs as much RAM as loading the source, so do it right after a reboot for large scripts.

**Returns:** `true`, or `false, "reason"` (`"Source path required"`, `"File does not exist"`, `"File is empty (0 bytes)"`, a Lua syntax error, `"Failed to write bytecode (no space left?)"`).

---

## `fs.edit(path)`

Opens the built-in interactive text editor on a file. Blocks until the user exits the editor.

- `path` (string): file to edit. The file is created if it does not exist (depending on the editor's behavior).

```lua
fs.edit("/config.txt")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `fs.info([path])`

Returns metadata for a path.

**If `path` is `/`** (or resolves to the mount root): returns a **volume** descriptor:

| Field  | Type    | Description           |
|--------|---------|-----------------------|
| `type` | string  | `"fs"`                |
| `total`| integer | Total size in bytes   |
| `used` | integer | Used size in bytes    |
| `free` | integer | Free size in bytes    |

**Otherwise**, returns a **file/directory** descriptor:

| Field    | Type    | Description                             |
|----------|---------|-----------------------------------------|
| `exists` | boolean | Always `true` on success                |
| `name`   | string  | Base name                               |
| `path`   | string  | Normalized full path                    |
| `type`   | string  | `"file"` or `"dir"`                     |
| `size`   | integer | Size in bytes (files only)              |
| `mtime`  | integer | Last-write time (files only, UNIX time) |

```lua
local info = fs.info("/config.txt")
print(info.type, info.size, info.mtime)

local vol = fs.info("/")
print(vol.free, "/", vol.total)
```

**Returns:** a table, or `false, "reason"` if the path does not exist or the filesystem cannot be resolved.

---

## `fs.freeSpace([path])`

Returns free space in bytes for the filesystem containing `path`.

- `path` (string, optional): any path on the target volume. Default `"/"`.

```lua
local free = fs.freeSpace("/sd")
print("Free on SD:", free, "bytes")
```

**Returns:** integer (bytes), or `false, "Filesystem not found"`.

---

## `fs.hasSpace(size, [path])`

Checks whether at least `size` bytes are free on the filesystem containing `path`.

- `size` (integer): required number of bytes. Must be `>= 0`.
- `path` (string, optional): path on the target volume. Default `"/"`.

```lua
if fs.hasSpace(100000, "/") then
    fs.write("/big.txt", bigData)
else
    print("Not enough space")
end
```

**Returns:** boolean, or `false, "reason"` on invalid arguments (`"Invalid size parameter"`, `"Filesystem not found"`).

---

## Full Example

```lua
-- Mount both volumes
fs.mount("internal", "/")
fs.mount("sd", "/sd", 5)

-- Show what's available
fs.showList()
fs.showDir("/")

-- Write, read, and copy a config file across filesystems
if fs.hasSpace(1024, "/") then
    fs.write("/config.txt", "mode=demo\nversion=1\n")
    local content = fs.read("/config.txt")
    print("Config content:\n" .. content)

    if fs.exists("/sd") then
        fs.copy("/config.txt", "/sd/config.bak")
        print("Backup written to SD")
    end
end

-- Directory listing as a table
local items = fs.dir("/")
for _, it in ipairs(items) do
    print(it.isDir and "[DIR]" or "[FILE]", it.name, it.size)
end

-- Metadata
local info = fs.info("/config.txt")
if info then
    print("Size:", info.size, "Last write:", info.mtime)
end

-- Free space
print("Free internal:", fs.freeSpace("/"), "bytes")
```

## Notes & Tips

- **Mounting is required.** Every `fs.*` call (except `mount`) needs at least one mounted filesystem covering the target path; otherwise it returns `"Filesystem not found"`.
- **The longest prefix wins.** If both `/` and `/sd` are mounted, `/sd/foo.txt` resolves to the SD card, and `/bar.txt` to the internal flash.
- **`fs.mount` is idempotent per path.** Remounting the same `point` replaces the existing entry (updates FS, CS pin, flags).
- **Max 4 mounts.** `MAX_MOUNTS = 4`. Trying to add a 5th returns `false`.
- **`fs.copy` is cross-volume.** `fs.rename` is not — use `copy` then `remove` for cross-volume moves.
- **`fs.write` vs `file.write`.** `fs.write` writes the whole string in one call and closes the file. `file.write` lets you stream and control flushes with the handle.
- **`fs.read` is text-oriented.** It uses `readString()` and is fine for typical configs. For binary data or embedded NULs, use `file.open` + `f:read`.
- **`fs.run` raises on failure.** The error follows `sys.setBreakError` semantics — with breaking enabled (default in console), the error stops the caller; with it disabled, the error is printed and `false, "reason"` is returned.
- **`fs.format("internal")` uses the watchdog safely.** It temporarily removes itself from the watchdog task list to survive the long operation. Do not power-cycle the board during a format.
- **SD init tries 20 MHz then falls back to 4 MHz.** Some cards only work at lower SPI speeds; the module handles the retry automatically.
- **`fs.info("/")` is a volume query.** It returns the `"fs"`-typed descriptor, not a directory descriptor. Use `fs.info("/subdir")` for a directory.
- **`fs.exists` is cheap and safe.** It never throws and returns `false` on any resolution failure — good for existence checks in scripts.