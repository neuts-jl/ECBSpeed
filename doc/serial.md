# SERIAL — Serial UART stream Operations
# Lua Module Guide

Hardware UART access (and the primary `Serial`/USB console port) as a stream,
with the same handle shape as `bluetooth`: open once, then read/write/close.

## Board support at a glance

| Port number | ESP32 | RP2040 / RP2350 (Pico 2 W) |
|---|---|---|
| `0` (`Serial`) | Always available | Always available |
| `1` (`Serial1`) | Available when the chip has more than one UART (`SOC_UART_NUM > 1`: all ESP32 variants) | Available if the board variant defines `Serial1` (maps to the core's `uart0`) |
| `2` (`Serial2`) | Available when the chip has more than two UARTs (`SOC_UART_NUM > 2`) | Available if the board variant defines `Serial2` (maps to the core's `uart1`) |

If a given port number isn't defined for the current board variant, `serial.open()`
returns `false, "invalid or unsupported UART port number"` — check the return
value rather than assuming a port exists.

---

## `serial.open(uartNum [, baud, rxPin, txPin, format])`

Opens a UART and returns a handle.

- `uartNum` (integer, required): `0` = `Serial`, `1` = `Serial1`, `2` = `Serial2`.
- `baud` (integer, optional): baud rate. Default `115200`.
- `rxPin`, `txPin` (integer, optional): custom pin assignment. **Ignored for `uartNum = 0`** — the primary `Serial` port is started with `Serial.begin(baud)` only, no pin remapping. Pass `-1` to keep the default pin.
- `format` (string, optional): frame format `"<bits><parity><stop>"` — bits `5`-`8`, parity `N`/`E`/`O` (none/even/odd), stop bits `1`/`2`. Default `"8N1"`. Case-insensitive (`"7e1"` works). Also **ignored for `uartNum = 0`**. An invalid string returns `false, "invalid serial format (expected e.g. \"8N1\", \"7E1\")"`.

**Platform behavior for `rxPin`/`txPin` on `uartNum > 0`:**
- **ESP32**: passed together to `begin(baud, config, rxPin, txPin)` when both are given (≥ 0); otherwise `begin(baud, config)` with the board's default pins.
- **RP2040/RP2350**: pins are set individually and **before** `begin()`, via `setRX()`/`setTX()` on the concrete `SerialUART` class (each pin applied only if given, i.e. ≥ 0), then `begin(baud, config)` is called.

```lua
local uart, err = serial.open(1, 9600)              -- Serial1, default pins
local uart2 = serial.open(1, 115200, 16, 17)        -- Serial1, custom RX=16 / TX=17
local tic   = serial.open(1, 1200, 17, 16, "7E1")   -- 7 bits, even parity, 1 stop (Linky TIC)
if not uart then
    print("UART open failed:", err)
end
```

**Returns:** a serial handle object, or `false, "reason"` on failure.

---

## `serial.close(obj)`

Closes the UART.

**`uartNum = 0` (`Serial`) is never actually stopped** — only flushed and marked closed on the Lua side. `Serial1`/`Serial2` (`uartNum > 0`) get a real `.end()` call. This avoids accidentally killing the console/USB port a script might still need.

```lua
serial.close(uart)
```

**Returns:** `true` on success, or `false, "serial port is already closed"`.

---

## `serial.read(obj [, maxBytes])`

Reads currently available bytes (binary-safe), or up to `maxBytes` if given and smaller than what's available. Non-blocking.

```lua
local data = serial.read(uart)
local chunk = serial.read(uart, 64)
```

**Returns:** a string (may contain binary data), or `nil` if nothing is available.

---

## `serial.readLine(obj [, timeoutMs])`

Reads until a `\n` byte or until `timeoutMs` elapses (default `1000`). A trailing `\r` right before `\n` is stripped.

```lua
local line = serial.readLine(uart, 2000)
```

⚠️ **Blocking, not scheduler-aware** — same caveat as `bluetooth.readLine()`: this loop only calls `yield()`, not the task scheduler (`runTasks()`), so other `sys.addTask()` callbacks are paused for up to `timeoutMs`. Prefer short timeouts, or poll with `serial.available()`/`serial.read()` from inside a scheduled task if background tasks must keep running smoothly.

**Returns:** the line (without the newline), or `nil` on timeout with nothing received.

---

## `serial.write(obj, data)`

Writes a binary/text buffer to the UART.

```lua
serial.write(uart, "AT\r\n")
```

**Returns:** integer — number of bytes actually written.

---

## `serial.available(obj)`

Returns how many bytes are ready to read right now.

```lua
if serial.available(uart) > 0 then
    print(serial.read(uart))
end
```

**Returns:** integer (bytes).

---

## `serial.clear(obj)`

Discards all currently buffered incoming data.

```lua
serial.clear(uart)
```

**Returns:** `true` on success.

---

## `serial.flush(obj)`

Waits for the outgoing (TX) buffer to be fully sent.

```lua
serial.write(uart, "important\n")
serial.flush(uart)
```

**Returns:** `true` on success, or `false, "cannot flush closed serial port"`.

---

## `serial.isOpen(obj)`

Checks whether the handle is still open.

```lua
if serial.isOpen(uart) then
    print("port is open")
end
```

**Returns:** boolean. Does not error on a closed/invalid handle (unlike most other methods — see Notes below).

---

## Full Example

```lua
local uart, err = serial.open(1, 9600, 16, 17)
if not uart then
    print("UART open failed:", err)
    return
end

sys.addTask(function()
    if serial.available(uart) > 0 then
        local line = serial.readLine(uart, 50) -- short timeout: stays scheduler-friendly
        if line then
            print("UART >", line)
            serial.write(uart, "ack: " .. line .. "\n")
        end
    end
end, 100)

-- Later:
-- serial.close(uart)
```

## Notes & Tips

- **Handle-based.** A `serial.open()` result behaves like a userdata object with methods (`uart:read()` works the same as `serial.read(uart)`).
- **Using a closed handle raises a Lua error**, not a `false, "reason"` return, for every method except `isOpen`. Wrap in `pcall` if the handle might have been closed elsewhere.
- **`uartNum = 0` (`Serial`) never gets a real `.end()`** — it survives `serial.close()` at the hardware level, only the Lua-side handle is marked closed. Don't rely on it to actually silence the port.
- **Pin remapping differs by platform** for `Serial1`/`Serial2` (see `serial.open()` above) — if you port a script between ESP32 and RP2040/RP2350, double-check the pin numbers make sense for the target board; there's no automatic translation.
- **`readLine` is not scheduler-aware** — same caveat as `bluetooth.readLine()`.
- **Frame format** is set with the optional 5th argument of `serial.open()` (default `"8N1"`). It cannot be changed afterwards: close and reopen the port.
