# SYS — Console output and system management
# Lua Module Guide

Console output and system management: printing, date/time, memory, tracing, chip information, and module loading.

## Global functions

These are registered as **globals** (not on the `sys` table), because they extend the base Lua environment.

### `print(v1, v2, ..., ["nocr"])`

Prints values separated by tabs. Adds a newline at the end unless the last argument is the literal string `"nocr"`.

- Tables are pretty-printed recursively with indentation.
- Other values are converted via `tostring()`.

```lua
print("hello")
print("a", "b", "c")             -- a	b	c
print("no newline here", "nocr") -- stays on the same line
print({ foo = 1, bar = { 2, 3 } })
```

**Returns:** nothing.

---

### `cls()`

Clears the console screen (sends ANSI escape `\033[2J\033[H`).

```lua
cls()
```

**Returns:** nothing.

---

### `help([query])`

Shows help text.

- No argument: prints the **first line** of every registered module (title listing).
- `query` matches a module name exactly: prints that module's full help.
- Otherwise: prints every help line from every module that **contains** `query` (case-insensitive), sorted alphabetically.

```lua
help()          -- list of module titles
help("gpio")    -- full gpio help
help("read")    -- every line mentioning "read"
```

**Returns:** nothing.

---

### `require(modname)`

Loads a module. Follows Lua's standard `require` semantics with a custom loader:

1. Checks `package.loaded[modname]` — returns the cached value if present.
2. If `modname` matches a C module name, calls its register function, caches the resulting global (or `true` if none), and returns it.
3. Otherwise loads `/path/to/modname.lua` from a mounted filesystem (LittleFS or SD), where `.` in the module name maps to `/` in the path. The module name is passed to the chunk as its first argument (`...`).

```lua
local mymod = require("foo.bar")   -- loads /foo/bar.lua
require("gpio")                    -- built-in C module
```

**Returns:** the module's return value, or `true` if the module returned nothing.

**Errors** (raised as Lua errors):

- `module 'foo.bar' not found (/foo/bar.lua)` — no such file on any mounted filesystem.
- `cannot open module 'foo.bar' (/foo/bar.lua)` — the file exists but is a directory, cannot be opened, or is **empty**.
- Any syntax or runtime error from the module itself.

---

### `trace([level,] msg, ...)`

Prints `msg` to the console **only when the current trace level allows it** (see `sys.setTrace` / `sys.getTrace`, or the "Trace" menu in the IDE).

- `level` (integer, optional): severity of the message. Defaults to `4` (`INFO`) when the first argument is not an integer.
- Remaining arguments are converted with `tostring()` and joined with tabs, like `print`.

```lua
trace("value = ", someVar)          -- INFO message
trace(2, "sensor read failed")      -- ERROR message
trace(6, "raw bytes:", b1, b2)      -- DEBUG message
```

Pitfall: if the **first argument is an integer**, it is always taken as the level. To trace a number as the first item, convert it first: `trace("n=", n)` or `trace(tostring(n))`.

**Returns:** nothing.

---

## Trace levels

Used by `trace()`, `sys.setTrace()`, `sys.getTrace()` and `sys.getTraceStr()`. Native modules use the same levels for their own `TRACE(...)` messages.

| Value | Name    |
|-------|---------|
| 0     | OFF     |
| 1     | FATAL   |
| 2     | ERROR   |
| 3     | WARN    |
| 4     | INFO    |
| 5     | USER    |
| 6     | DEBUG   |
| 7     | VERBOSE |

`0` disables all trace output. The default level is `OFF`. A higher level shows more messages (it includes every lower level).

---

## `sys.reboot()`

Restarts the board. Logs `"System restarting..."` at `INFO` level (so it is only visible if the trace level is `4` or more), flushes serial output, waits 1 second, then restarts (`ESP.restart()` on ESP32, `rp2040.reboot()` on RP2040/RP2350).

```lua
sys.reboot()
```

**Returns:** nothing (the board restarts).

---

## `sys.millis()`

Returns the number of milliseconds since the board booted.

```lua
local now = sys.millis()
print("Boot time:", now, "ms")
```

**Returns:** integer (milliseconds).

---

## `sys.delay(ms)`

Pauses execution for `ms` milliseconds. During the wait, the firmware keeps running the scheduler (`runTasks()`), so tasks created with `task.add` continue to fire. The wait is interrupted by **Ctrl-Break** (`Ctrl+B` or the IDE Stop button): it raises a `"Breaked"` error.

- `ms` (integer): delay in milliseconds. Must be `>= 0`.
- `0` returns immediately.

```lua
sys.delay(500)   -- wait half a second
```

**Returns:** `true` on success, or `false, "reason"` on invalid input (`"invalid milliseconds argument"`, `"delay cannot be negative"`).

---

## `sys.setBreakError(enable)`

Sets whether runtime errors raised by native APIs cause a **blocking error** (halting the script) in console mode.

- `enable` (boolean): `true` to block on error, `false` to continue (API returns `false, "message"`).

Default at boot: `false`.

```lua
sys.setBreakError(false)
```

**Returns:** `true` on success, or `false, "boolean expected"`.

---

## `sys.getBreakError()`

Returns the current blocking-error status.

```lua
local blocking = sys.getBreakError()
```

**Returns:** boolean.

---

## `sys.setTrace(level)`

Sets the trace level (see [Trace levels](#trace-levels)). Applies to `trace()` calls from Lua and to native modules.

- `level` (integer): `0` (OFF) to `7` (VERBOSE). A non-integer value (including a float or a boolean) is rejected.

```lua
sys.setTrace(4)   -- INFO and more severe
sys.setTrace(0)   -- silence everything
```

**Returns:** `true` on success, or `false, "reason"`:

- `"integer expected"`
- `"trace level out of range (0-7)"`

Note: this function used to take a boolean. Existing scripts calling `sys.setTrace(true)` now get `false, "integer expected"`.

---

## `sys.getTrace()`

Returns the current trace level as an integer (`0`–`7`).

```lua
if sys.getTrace() >= 6 then print("debug tracing is on") end
```

**Returns:** integer.

---

## `sys.getTraceStr()`

Returns the current trace level as a string: `"OFF"`, `"FATAL"`, `"ERROR"`, `"WARN"`, `"INFO"`, `"USER"`, `"DEBUG"` or `"VERBOSE"`.

```lua
print("Trace level:", sys.getTraceStr())
```

**Returns:** string.

---

## `sys.freemem()`

Returns the free heap memory in bytes.

```lua
print("Free RAM: " .. sys.freemem() .. " bytes")
```

**Returns:** integer (bytes).

---

## `sys.date([fmt|tbl], [ts])`

Gets or sets the system date.

**Forms:**

- `sys.date()` — returns the current date as `"YYYY-MM-DD"`.
- `sys.date(fmt)` — returns the current date formatted with `strftime`-style `fmt` (e.g. `"%d/%m/%Y"`).
- `sys.date(fmt, ts)` — formats the UNIX timestamp `ts` using `fmt`.
- `sys.date("*t")` — returns a table with fields: `year`, `month`, `day`, `hour`, `min`, `sec`, `wday`, `yday`.
- `sys.date({year=Y, month=M, day=D})` — sets the system date. Missing fields keep their current value.

```lua
print(sys.date())                     -- 2026-09-10
print(sys.date("%d/%m/%Y"))           -- 10/09/2026
local t = sys.date("*t")
print(t.year, t.month, t.day)

sys.date({year = 2026, month = 9, day = 10})
```

**Returns:** a formatted string, a `*t` table, or `true` on successful set (or `false, "failed to set system date"` on failure).

---

## `sys.time([fmt|tbl])`

Gets or sets the system time.

**Forms:**

- `sys.time()` — returns the current UNIX timestamp in seconds.
- `sys.time(fmt)` — returns the current time formatted with `strftime`-style `fmt` (e.g. `"%H:%M:%S"`).
- `sys.time({hour=H, min=M, sec=S})` — sets the system time. Missing fields keep their current value.

```lua
print(sys.time())              -- 1757462400 (example)
print(sys.time("%H:%M:%S"))    -- 14:32:07

sys.time({hour = 8, min = 30, sec = 0})
```

**Returns:** an integer (UNIX timestamp), a formatted string, or `true` on successful set (or `false, "failed to set system time"` on failure).

---

## `sys.isESP32()`

Returns whether the firmware is running on an ESP32-family chip.

```lua
if sys.isESP32() then
    print("Running on ESP32")
else
    print("Running on RP2040/RP2350")
end
```

**Returns:** boolean.

---

## `sys.getChipModel()`

Returns the chip model name.

- On ESP32: the value reported by the SDK (e.g. `"ESP32-D0WDQ6"`, `"ESP32-C6"`).
- On RP2040/RP2350: a fixed string identifying the family (currently `"RP2350"` — this module does not distinguish RP2040 from RP2350 at runtime).

```lua
print(sys.getChipModel())
```

**Returns:** string.

---

## `sys.getChipRevision()`

Returns the chip's silicon revision number.

- On ESP32: the value reported by the SDK.
- On RP2040/RP2350: always `0`. The Arduino API of this core does not expose the chip revision; the real value would require a low-level SDK call (`rp2040_chip_version()` / `rp2350_chip_version()`, from `pico/platform.h`) that this module does not currently make.

```lua
print(sys.getChipRevision())
```

**Returns:** integer.

---

## `sys.getChipCores()`

Returns the number of CPU cores.

- On ESP32: the value reported by the SDK (1 or 2, depending on the variant).
- On RP2040/RP2350: always `2` (both families are dual-core).

```lua
print(sys.getChipCores(), "core(s)")
```

**Returns:** integer.

---

## `sys.getCpuFreqMHz()`

Returns the current CPU clock frequency in MHz.

- On ESP32: the value reported by the SDK, which reflects the actual runtime frequency.
- On RP2040/RP2350: the frequency the firmware was **compiled** for (`F_CPU`), not necessarily the live clock if it was changed at runtime.

```lua
print(sys.getCpuFreqMHz(), "MHz")
```

**Returns:** integer.

---

## `sys.getFlashChipSize()`

Returns the total flash memory size in bytes.

- On ESP32: the value reported by the SDK.
- On RP2040/RP2350: the board's compile-time flash size (`PICO_FLASH_SIZE_BYTES`) — the physical flash capacity, not the size of any single partition (sketch or filesystem) within it.

```lua
print(sys.getFlashChipSize() / 1024 / 1024, "MB")
```

**Returns:** integer (bytes).

---

## `sys.getTemperature()`

Returns the internal chip temperature in degrees Celsius.

- On ESP32: uses `temperatureRead()` (on-die sensor; approximate, not calibrated, and it reads the silicon, not the ambient air).
- On RP2040/RP2350: uses `analogReadTemp()` (on-die sensor, approximate).

```lua
print(string.format("%.1f C", sys.getTemperature()))
```

**Returns:** number (float, °C).

---

## Full Example

```lua
-- Console banner
cls()
print("=== Demo start ===")
print("Free memory:", sys.freemem(), "bytes")
print("Chip:", sys.getChipModel(), "rev", sys.getChipRevision(),
      "-", sys.getChipCores(), "core(s) @", sys.getCpuFreqMHz(), "MHz")

-- Show the current date and time
print("Date:", sys.date(), " Time:", sys.time("%H:%M:%S"))

-- Show INFO messages and above
sys.setTrace(4)
print("Trace level:", sys.getTraceStr())   -- INFO

-- A periodic task every 500 ms (see the task module)
local tick_id = task.add(function()
    trace(6, "tick")   -- DEBUG level: hidden while the level is 4
end, 500)

-- A string task every 2 seconds
task.add("print('periodic message')", 2000)

-- Wait a bit (scheduler keeps running during the delay)
sys.delay(5000)

-- Clean up
task.remove(tick_id)
task.removeUserTasks()
print("=== Demo end ===")
```

## Notes & Tips

- **Tasks live in the `task` module.** Scheduling functions are no longer part of `sys`; see [`task`](task.md). `sys.delay` still runs the scheduler while it waits.
- **`sys.delay` is cooperative.** Unlike a hard `delay()`, it keeps running other scheduled tasks during the wait.
- **`print` adds a newline by default** (unless `"nocr"` is passed as the last argument). `trace` has its own output path and levels, and is not affected by `"nocr"`.
- **`trace` is filtered by level.** Calling it costs almost nothing when the level is too low for the message (the default level is `OFF`).
- **Native modules trace too.** Messages such as `"break on error is ..."`, `"trace level set to ..."`, `"task ID=... added."` or `"System restarting..."` are `INFO` messages: you see them only with `sys.setTrace(4)` or higher.
- **Module loading order.** `require("gpio")` will register `gpio` even if the firmware did not do so at boot, because C modules are looked up on demand.
- **`.lua` path mapping.** `require("foo.bar.baz")` loads `/foo/bar/baz.lua`. Files must exist on a mounted filesystem (LittleFS or SD) and must not be empty.
- **`package.loaded` is honored.** A second `require` of the same module returns the cached value without re-executing it.
- **`help()` reads live module help.** If you add a new C module, its `help` string is picked up automatically by `help()` and by the IDE's keyword completion (`buildModuleKeywordsJson`).
- **`sys.date` / `sys.time` setters use local time.** They build a `struct tm` from the current local time, override the given fields, and call `settimeofday()`. Always ensure the base date is correct before setting only the time (or vice versa).
- **Platform info functions are best-effort on RP2040/RP2350.** Unlike ESP32, where `getChipModel`/`getChipRevision`/`getChipCores`/`getCpuFreqMHz`/`getFlashChipSize` all query the SDK live, several of these return fixed or compile-time values on RP2040/RP2350 (see each function's reference above) — don't rely on them to detect the exact chip variant or a runtime-changed clock speed on that platform.
