# I2C — Hardware I2C Driver
# Lua Module Guide

The `i2c` module gives Lua scripts direct access to a hardware I2C (TWI) bus: pin/bus configuration, clock speed, and register-style read/write transactions. It's the lower-level counterpart to sensor/device-specific modules — use `i2c` when you need to talk to a custom I2C device yourself.

## Overview

There's a single shared I2C bus per script (no objects to create). Configure it once with `i2c.begin({...})`, then for each transaction: `i2c.beginTransmission(address)`, one or more `i2c.write(...)`, and `i2c.endTransmission()` to send it. To read back, use `i2c.requestFrom(address, count)` followed by `i2c.read()` / `i2c.readBytes(count)`. Call `i2c.end()` when you're done with the bus.

Both ESP32 (two independent hardware controllers) and RP2040/RP2350 boards — including Pico W and Pico 2 W (Pico W2) — are supported via `bus_num`.

## API Reference

### `i2c.help()`

Returns the module's help text as a string.

**Returns:** string.

```lua
print(i2c.help())
```

---

### `i2c.begin({[sda], [scl], [bus_num], [freq]})`

Initializes the hardware I2C bus. Must be called before any transmission or transfer function. Calling it again re-creates the bus (any previous instance is released first).

- `sda` (integer, optional): SDA (data) pin. Default `-1` (use the platform default).
- `scl` (integer, optional): SCL (clock) pin. Default `-1` (use the platform default).
- `bus_num` (integer, optional): I2C bus number — `0` selects the first hardware controller (`Wire`/`i2c0`), `1` selects the second (`Wire1`/`i2c1`). Default `0`.
- `freq` (integer, optional): clock frequency in Hz (e.g. `100000` for standard mode, `400000` for fast mode). Default `0` (platform default, generally 100 kHz).

All fields are optional; pass an empty table (or omit the argument) to use platform defaults for everything.

**Returns:** `true` on success, or `false, "Failed to allocate I2C instance"` / `false, "Failed to initialize I2C bus"` if the bus couldn't be created (ESP32 only — RP2040/RP2350 buses are pre-allocated and always succeed).

```lua
i2c.begin({ sda = 21, scl = 22, freq = 400000 })
```

---

### `i2c.end()`

Releases the I2C bus. Safe to call even if `i2c.begin()` was never called.

**Returns:** `true`.

```lua
i2c.end()
```

---

### `i2c.setClock(freq)`

Changes the I2C clock frequency on an already-initialized bus. Requires `i2c.begin()` to have been called first.

- `freq` (integer): clock frequency in Hz.

**Returns:** `true` on success, or `false, "I2C bus not initialized. Call i2c.begin({...}) first."` if the bus isn't ready.

```lua
i2c.setClock(400000)
```

---

### `i2c.beginTransmission(address)`

Starts a write transaction to the device at `address`. Requires `i2c.begin()` to have been called first.

- `address` (integer, 0–127): 7-bit I2C device address.

**Returns:** `true` on success, or `false, "I2C bus not initialized..."` otherwise.

```lua
i2c.beginTransmission(0x76)
```

---

### `i2c.write(data)`

Queues one or more bytes to be sent on the next `i2c.endTransmission()`. Requires an open transaction (`i2c.beginTransmission()`).

- `data` (integer 0–255, or string): a single byte, or a binary-safe string of several bytes.

**Returns:** `true, bytes_written` on success, or `false, "I2C bus not initialized..."` otherwise.

```lua
i2c.write(0xD0)              -- register address
i2c.write("\x01\x02\x03")    -- or several bytes at once
```

---

### `i2c.endTransmission([stop])`

Sends the queued bytes and ends the transaction.

- `stop` (boolean, optional): send a stop condition (release the bus) when `true`, or a repeated start when `false`. Default `true`.

**Returns:** `true, error_code` on success. `error_code` is `0` on success, `1` if data was too long for the internal buffer, `2` if the address was NACKed, `3` if data was NACKed, `4` for another error, `5` on timeout. Returns `false, "I2C bus not initialized..."` if the bus isn't ready.

```lua
i2c.beginTransmission(0x76)
i2c.write(0xD0)
local ok, err = i2c.endTransmission(false) -- repeated start, no stop
if err ~= 0 then print("I2C error", err) end
```

---

### `i2c.requestFrom(address, quantity, [stop])`

Requests `quantity` bytes from the device at `address` and buffers them internally for `i2c.read()` / `i2c.readBytes()`.

- `address` (integer, 0–127): 7-bit I2C device address.
- `quantity` (integer): number of bytes to request.
- `stop` (boolean, optional): send a stop condition after the request. Default `true`.

**Returns:** `true, bytes_received` on success, or `false, "I2C bus not initialized..."` otherwise.

```lua
i2c.requestFrom(0x76, 3)
```

---

### `i2c.available()`

Returns how many received bytes are still waiting to be read (from the last `i2c.requestFrom()`).

**Returns:** `true, count` on success, or `false, "I2C bus not initialized..."` otherwise.

```lua
local ok, n = i2c.available()
```

---

### `i2c.read()`

Reads and consumes the next buffered byte.

**Returns:** `true, byte` on success, or `false, "No data available to read"` if nothing is buffered, or `false, "I2C bus not initialized..."` if the bus isn't ready.

```lua
local ok, b = i2c.read()
```

---

### `i2c.readBytes(count)`

Reads and consumes up to `count` buffered bytes as a binary-safe string. Stops early if fewer bytes are available.

- `count` (integer): maximum number of bytes to read.

**Returns:** `true, received_bytes` on success (a string, possibly shorter than `count`), or `false, "Out of memory for I2C read"` / `false, "I2C bus not initialized..."` on error.

```lua
i2c.requestFrom(0x76, 3)
local ok, data = i2c.readBytes(3)
```

---

### `i2c.scan()`

Probes every 7-bit address (1–126) on the bus and reports which ones acknowledge. Useful for discovering connected devices.

**Returns:** `true, addresses` on success, where `addresses` is a table (array) of integer addresses that responded. Returns `false, "I2C bus not initialized..."` if the bus isn't ready.

```lua
local ok, found = i2c.scan()
if ok then
    for i, addr in ipairs(found) do
        print(string.format("device %d: 0x%02X", i, addr))
    end
end
```

## Full Example

```lua
i2c.begin({ sda = 21, scl = 22, freq = 400000 })

local ok, found = i2c.scan()
if ok then
    for _, addr in ipairs(found) do
        print(string.format("found device at 0x%02X", addr))
    end
end

-- Read a 3-byte register block (e.g. a BMP280-style sensor) starting at 0xF7
i2c.beginTransmission(0x76)
i2c.write(0xF7)
i2c.endTransmission(false) -- repeated start, keep the bus

i2c.requestFrom(0x76, 3)
local rok, data = i2c.readBytes(3)

if rok then
    for i = 1, #data do
        print(string.format("byte %d: 0x%02X", i, data:byte(i)))
    end
end

i2c.end()
```

## Notes & Tips

- **Single shared bus.** Only one I2C bus configuration exists at a time; calling `i2c.begin({...})` again tears down and replaces the previous one.
- **Two hardware buses on both platforms.** `bus_num = 0` / `1` selects between the two independent I2C controllers on ESP32 (`Wire` / `Wire1`, freely instantiable) and on RP2040/RP2350 boards including Pico W and Pico 2 W (`Wire` / `Wire1`, mapped to `i2c0` / `i2c1`).
- **Transaction pattern.** Writes go through `beginTransmission()` → one or more `write()` → `endTransmission()`. Reads go through `requestFrom()` → `available()` / `read()` / `readBytes()`. This matches the underlying Arduino `Wire` API closely.
- **`endTransmission()`'s return code matters.** `0` means success; anything else (especially `2`, address NACK) usually means the device isn't present or wired correctly — check it before trusting a subsequent read.
- **`readBytes` is binary-safe** — embedded `\0` bytes are preserved in the returned string, and it returns fewer bytes than requested if the device sent less.
- **`i2c.scan()` is a diagnostic tool**, not something to run in a hot loop — it briefly attempts a transaction on every possible address.
- **Always `begin()` before transacting.** Every function past `begin`/`end` checks that `i2c.begin({...})` succeeded first, and returns `false, "I2C bus not initialized..."` otherwise.
