# SPI — Hardware SPI Driver
# Lua Module Guide

The `spi` module gives Lua scripts direct access to a hardware SPI bus: pin configuration, transaction settings, and single-word or bulk data transfer. It's the lower-level counterpart to modules like `max7219`, which manage their own SPI bus internally — use `spi` when you need to talk to a custom SPI device yourself.

## Overview

There's a single shared SPI bus per script (no objects to create). Configure it once with `spi.begin({...})`, wrap each group of transfers in `spi.beginTransaction()` / `spi.endTransaction()`, and call `spi.transfer*()` in between. Call `spi.end()` when you're done with the bus.

## API Reference

### `spi.help()`

Returns the module's help text as a string.

**Returns:** string.

```lua
print(spi.help())
```

---

### `spi.begin({[sclk], [miso], [mosi], [ss], [bus_num]})`

Initializes the hardware SPI bus. Must be called before any transaction or transfer function. Calling it again re-creates the bus (any previous instance is released first).

- `sclk` (integer, optional): clock pin. Default `-1` (use the platform default).
- `miso` (integer, optional): MISO (data in) pin. Default `-1`.
- `mosi` (integer, optional): MOSI (data out) pin. Default `-1`.
- `ss` (integer, optional): slave-select pin. Default `-1`.
- `bus_num` (integer, optional): SPI bus number (e.g. `HSPI`/`VSPI` on ESP32). Default `HSPI`.

All fields are optional; pass an empty table (or omit the argument) to use platform defaults for every pin.

**Returns:** `true` on success, or `false, "Failed to allocate SPI instance"` if the bus couldn't be created.

```lua
spi.begin({ sclk = 18, miso = 19, mosi = 23, ss = 5 })
```

---

### `spi.end()`

Releases the SPI bus. Safe to call even if `spi.begin()` was never called.

**Returns:** `true`.

```lua
spi.end()
```

---

### `spi.beginTransaction([freq], [bitOrder], [dataMode])`

Starts an SPI transaction with the given settings. Requires `spi.begin()` to have been called first.

- `freq` (integer, optional): clock frequency in Hz. Default `1000000` (1 MHz).
- `bitOrder` (integer, optional): `SPI_MSBFIRST` or `SPI_LSBFIRST`. Default `SPI_MSBFIRST`.
- `dataMode` (integer, optional): `SPI_MODE0`..`SPI_MODE3`. Default `SPI_MODE0`.

**Returns:** `true` on success, or `false, "SPI bus not initialized. Call spi.begin({...}) first."` if the bus isn't ready.

```lua
spi.beginTransaction(4000000, SPI_MSBFIRST, SPI_MODE0)
```

---

### `spi.endTransaction()`

Ends the current SPI transaction. Requires `spi.begin()` to have been called first.

**Returns:** `true` on success, or `false, "SPI bus not initialized. Call spi.begin({...}) first."` otherwise.

```lua
spi.endTransaction()
```

---

### `spi.transfer(data)`

Transfers a single byte and returns the byte received back.

- `data` (integer, 0–255): byte to send.

**Returns:** `true, received_byte` on success, or `false, "SPI bus not initialized..."` if the bus isn't ready.

```lua
local ok, response = spi.transfer(0x9F)
```

---

### `spi.transfer16(data)`

Transfers a 16-bit word and returns the word received back.

- `data` (integer, 0–65535): word to send.

**Returns:** `true, received_word` on success, or `false, "SPI bus not initialized..."` otherwise.

```lua
local ok, response = spi.transfer16(0xABCD)
```

---

### `spi.transfer32(data)`

Transfers a 32-bit word and returns the word received back.

- `data` (integer): 32-bit value to send.

**Returns:** `true, received_word` on success, or `false, "SPI bus not initialized..."` otherwise.

```lua
local ok, response = spi.transfer32(0x12345678)
```

---

### `spi.transferBytes(write_bytes, [read_count])`

Transfers a buffer of bytes and returns whatever comes back on the bus, binary-safe.

- `write_bytes` (string): bytes to send.
- `read_count` (integer, optional): number of bytes to read back. Default: same length as `write_bytes`. If `read_count` is longer than `write_bytes`, the extra outgoing bytes sent are zero-padded.

**Returns:** `true, received_bytes` (a binary-safe string of length `read_count`) on success. If both `write_bytes` is empty and the effective length is `0`, returns `true, ""` immediately. Returns `false, "Out of memory for SPI transfer"` if the internal buffers couldn't be allocated, or `false, "SPI bus not initialized..."` if the bus isn't ready.

```lua
local ok, resp = spi.transferBytes("\x9F\x00\x00\x00", 4) -- e.g. flash JEDEC ID read
```

## Full Example

```lua
spi.begin({ sclk = 18, miso = 19, mosi = 23, ss = 5 })

gpio.mode(5, gpio.OUTPUT)   -- manual chip-select, spi.* doesn't drive CS itself
gpio.write(5, gpio.LOW)

spi.beginTransaction(1000000, SPI_MSBFIRST, SPI_MODE0)
local ok, id_bytes = spi.transferBytes("\x9F\x00\x00\x00", 4)
spi.endTransaction()

gpio.write(5, gpio.HIGH)

if ok then
    for i = 1, #id_bytes do
        print(string.format("byte %d: 0x%02X", i, id_bytes:byte(i)))
    end
end

spi.end()
```

## Notes & Tips

- **Single shared bus.** Only one SPI bus configuration exists at a time; calling `spi.begin({...})` again tears down and replaces the previous one.
- **You manage chip-select yourself.** Unlike `max7219` (which drives its own CS pin per object), the `spi` module doesn't touch a slave-select pin during transfers — toggle it manually with `gpio.write(...)` around your transaction, as in the example.
- **Always `begin()` before transacting.** Every transaction/transfer function checks that `spi.begin({...})` succeeded first, and returns `false, "SPI bus not initialized..."` otherwise.
- **`transferBytes` is binary-safe** in both directions — embedded `\0` bytes are preserved in the returned string.
- **`read_count` defaults to the length of `write_bytes`.** Pass it explicitly when you need to read more (or fewer) bytes than you're writing, as in the flash-ID example above.
