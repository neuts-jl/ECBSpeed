# BLUETOOTH — Bluetooth SPP Serial stream Operations
# Lua Module Guide

Classic Bluetooth (SPP — Serial Port Profile) as a stream, wrapped in a handle
with the same read/write/available shape as `serial`. BLE is out of scope of
this module.

## Board support at a glance

| Board | `bluetooth` global | Notes |
|---|---|---|
| ESP32 (classic, e.g. WROOM) | Available | One `BluetoothSerial` instance created **per** `bluetooth.open()` call — no built-in limit on concurrent handles. |
| ESP32-C6 | **Not available** | This module is compiled out entirely on C6 (`#if !defined(CONFIG_IDF_TARGET_ESP32C6)`) — the C6 has no classic Bluetooth (BR/EDR) radio, only BLE. `bluetooth` does not exist as a global at all; referencing it raises a normal Lua "attempt to index a nil value" error, not a friendly module error. |
| RP2040 / RP2350 (Pico 2 W) | Available | Backed by the core's single global `SerialBT` instance — **only one Bluetooth SPP stream at a time**, enforced by this module (see `bluetooth.open()` below). |
| Any other architecture | `bluetooth` table exists, but `bluetooth.open()` always fails | Returned error: `"Bluetooth SPP not supported on this architecture"`. |

If you need code that behaves the same on every board ecbspeed targets, guard
with `sys.isESP32()` / check the return of `bluetooth.open()` — don't assume
the global exists.

---

## `bluetooth.open([deviceName])`

Starts the Bluetooth SPP server/stack and returns a handle.

- `deviceName` (string, optional): local Bluetooth broadcast name. Default `"ECBSpeed-BT"`.

**Platform behavior:**
- **ESP32**: creates a new `BluetoothSerial` instance for this call. Nothing prevents opening several handles in a row (each backed by its own instance).
- **RP2040/RP2350**: `deviceName` is applied via `setName()` **before** `begin()` — the core ignores name changes once the stack has started. If a handle is already open on this board, this call returns `false, "Bluetooth SPP already open (single SerialBT instance on this board)"` instead of opening a second one.

```lua
local bt, err = bluetooth.open("ECBSpeed-BT")
if not bt then
    print("Bluetooth unavailable:", err)
    return
end
```

**Returns:** a bluetooth handle object, or `false, "reason"` on failure.

---

## `bluetooth.close(obj)`

Stops the Bluetooth connection tied to `obj` and releases the underlying driver.

On RP2040/RP2350, this also frees the single shared `SerialBT` slot, letting a subsequent `bluetooth.open()` succeed.

```lua
bluetooth.close(bt)
```

**Returns:** `true` on success, or `false, "bluetooth is already closed"`.

---

## `bluetooth.read(obj [, maxBytes])`

Reads currently available bytes (binary-safe), or up to `maxBytes` if given and smaller than what's available. Non-blocking — returns immediately with whatever is already buffered.

```lua
local data = bluetooth.read(bt)        -- everything available
local chunk = bluetooth.read(bt, 32)   -- at most 32 bytes
```

**Returns:** a string (may contain binary data), or `nil` if nothing is available.

---

## `bluetooth.readLine(obj [, timeoutMs])`

Reads until a `\n` byte or until `timeoutMs` elapses (default `1000`). A trailing `\r` right before `\n` is stripped.

```lua
local line = bluetooth.readLine(bt, 2000)
if line then print("Got:", line) end
```

⚠️ **Blocking, not scheduler-aware.** Unlike `sys.delay()`, this loop does **not** call the task scheduler (`runTasks()`) while waiting — it only yields the CPU (`yield()`). Other `sys.addTask()` callbacks will not fire during the wait. Keep `timeoutMs` short in scripts that also rely on background tasks, or poll with `bluetooth.available()` + `bluetooth.read()` instead if that matters to you.

**Returns:** the line (without the newline), or `nil` on timeout with nothing received.

---

## `bluetooth.write(obj, data)`

Writes a binary/text buffer to the Bluetooth stream.

- **RP2040/RP2350**: the underlying `SerialBT.write()` blocks until fully sent, and returns `0` if no client is currently connected (nothing is buffered/queued).
- **ESP32**: behavior follows `BluetoothSerial::write()`.

```lua
bluetooth.write(bt, "hello\n")
```

**Returns:** integer — number of bytes actually written.

---

## `bluetooth.available(obj)`

Returns how many bytes are ready to read right now.

```lua
if bluetooth.available(bt) > 0 then
    print(bluetooth.read(bt))
end
```

**Returns:** integer (bytes).

---

## `bluetooth.connected(obj)`

Checks whether a remote device is actively connected.

- **ESP32**: uses `hasClient()` — a direct, accurate check.
- **RP2040/RP2350**: no `hasClient()` equivalent is exposed by this core's `SerialBT`. This falls back to `availableForWrite() > 0` as a heuristic ("can I write right now"), which is not a strict connection check — treat it as best-effort on this platform.

```lua
if bluetooth.connected(bt) then
    bluetooth.write(bt, "ping\n")
end
```

**Returns:** boolean.

---

## `bluetooth.clear(obj)`

Discards all currently buffered incoming data (drains the RX buffer without processing it).

```lua
bluetooth.clear(bt)
```

**Returns:** `true` on success.

---

## `bluetooth.flush(obj)`

Waits for the outgoing (TX) buffer to be fully sent.

```lua
bluetooth.write(bt, "important\n")
bluetooth.flush(bt)
```

**Returns:** `true` on success, or `false, "cannot flush closed bluetooth stream"`.

---

## `bluetooth.isOpen(obj)`

Checks whether the handle is still open (driver active).

```lua
if bluetooth.isOpen(bt) then
    print("still connected to the driver")
end
```

**Returns:** boolean. Does not error on a closed/invalid handle (unlike most other methods, which raise a Lua error via `attempt to use a closed bluetooth handle`).

---

## Full Example

```lua
local bt, err = bluetooth.open("ECBSpeed-BT")
if not bt then
    print("Bluetooth unavailable:", err)
    return
end

sys.addTask(function()
    if bluetooth.available(bt) > 0 then
        local line = bluetooth.readLine(bt, 50) -- short timeout: stays scheduler-friendly
        if line then
            print("BT >", line)
            bluetooth.write(bt, "echo: " .. line .. "\n")
        end
    end
end, 100)

-- Later, e.g. on shutdown:
-- bluetooth.close(bt)
```

## Notes & Tips

- **Handle-based, like `serial`.** A `bluetooth.open()` result behaves like a userdata object with methods (`bt:read()` works the same as `bluetooth.read(bt)`, since `__index` is set to the methods table).
- **Using a closed handle raises a Lua error**, not a `false, "reason"` return, for every method except `isOpen` (see `check_bt_handle`). Wrap calls in `pcall` if a handle might have been closed elsewhere (e.g. by another task).
- **RP2040/RP2350: one stream at a time.** Design your script around a single long-lived `bluetooth.open()` call for the lifetime of the program on this platform, rather than opening/closing repeatedly in a loop.
- **`readLine` is not scheduler-aware** (see above) — prefer polling with `available()`/`read()` inside a `sys.addTask()` callback if you need other tasks to keep running smoothly.
- **ESP32-C6 has no classic Bluetooth radio.** If your code needs to run unmodified across ESP32, ESP32-C6 and RP2040/RP2350, check `bluetooth ~= nil` before calling into it, or branch on `sys.getChipModel()`.
