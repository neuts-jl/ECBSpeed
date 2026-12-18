# DHT — DHT11 / DHT22 / DHT20 / AHTxx Temperature & Humidity Sensors
# Lua Module Guide

The `dht` module reads temperature and humidity from the common low-cost sensor families, with a single, identical API:

- **1-Wire sensors** — DHT11, DHT21, DHT22 and their clones (AM2301, AM2302, AM2305, AM2306, AM2320 in single-wire mode). The protocol is bit-banged directly, **without any DHT library**, the same approach used by the `hcsr04` module for its ultrasonic pulses.
- **I2C sensors** — DHT20, AHT10, AHT20, AHT21, driven over the `Wire` bus with a small built-in driver (no external library either).

## Overview

Use `dht.new(pin_or_sda, type, [scl])` to create a sensor object, then call methods on it either with `:` syntax or by passing the object as the first argument (`dht.read(obj, ...)`). Each object keeps its own pin(s), sensor type, and last successful reading, so you can drive several sensors independently in the same script.

## Supported Sensors

| Constant | Bus | Protocol used | Min. interval between real reads |
|---|---|---|---|
| `dht.DHT11` | 1-Wire | DHT11 frame (value `11`) | 1 s |
| `dht.DHT22` | 1-Wire | DHT22 frame (value `22`) | 2 s |
| `dht.DHT21`, `dht.AM2301`, `dht.AM2302`, `dht.AM2305`, `dht.AM2306`, `dht.AM2320` | 1-Wire | aliases of `dht.DHT22` (value `22`) | 2 s |
| `dht.DHT20` | I2C (address `0x38`) | DHT20/AHT20 protocol (value `20`) | 1 s |
| `dht.AHT10`, `dht.AHT20`, `dht.AHT21` | I2C (address `0x38`) | aliases of `dht.DHT20` (value `20`) | 1 s |

The aliases are plain synonyms: the module does not distinguish between them, they only make scripts more readable.

> **AHT10 note.** The AHT10 is driven with the DHT20/AHT20 sequence. Modules that are already calibrated at power-up work; the AHT10's own initialization command is not sent. If an AHT10 does not initialize, treat it as unsupported.

## How It Works

**1-Wire (DHT11 / DHT22 family)**

1. The master (this module) pulls the data line low to signal the start of a reading, then releases it.
2. The sensor responds with a fixed handshake pulse, then sends 40 bits (5 bytes: humidity high/low, temperature high/low, checksum) by varying how long it holds the line high for each bit.
3. The module decodes those 40 bits per the DHT11 or DHT22 encoding (they differ slightly) and validates the checksum.

**I2C (DHT20 / AHTxx family)**

1. At `dht.new()` the module starts the I2C bus (400 kHz) on the given pins, waits 100 ms, reads the status byte and, if the sensor is not calibrated, sends the register initialization sequence.
2. For each reading it sends the measure command (`0xAC 0x33 0x00`), waits 80 ms, reads 7 bytes and rejects the frame if the sensor still reports "busy".
3. Humidity and temperature are converted from the 20-bit raw values. (The trailing CRC byte is read but not checked.)

**Caching (both families).** Because every sensor needs to "rest" between real readings, the module caches the last good result and only re-triggers a real measurement once the minimum interval of the table above has elapsed — unless `force` is set.

**A real read is a brief, bounded blocking operation**: roughly 20–25 ms for 1-Wire sensors (dominated by the mandatory start-signal delay) and about 80–90 ms for I2C sensors (measurement time). It is never an indefinite wait. When the cached value is still fresh, no bus activity happens at all and the call returns immediately.

## API Reference

### `dht.new(pin_or_sda, type, [scl])`

Creates a sensor object.

- `pin_or_sda` (integer): for 1-Wire sensors, the GPIO pin connected to the data line (configured as `INPUT_PULLUP`); for I2C sensors, the **SDA** pin.
- `type` (integer, **required**): one of the constants listed above.
- `scl` (integer): the **SCL** pin. **Required** for I2C sensors, ignored for 1-Wire sensors.

**Returns:** a dht object on success, or `false, "reason"` on error:

| Error | Cause |
|---|---|
| `Invalid sensor type specified` | `type` is not one of the supported constants |
| `invalid pin` / `invalid pin (GP23-25 are reserved for the Wi-Fi chip)` | negative pin, or a reserved pin on the Pico W / Pico 2 W (1-Wire sensors) |
| `I2C sensors require both SDA and SCL: dht.new(sda, type, scl)` | an I2C type was given without `scl` |
| `invalid I2C pins (SDA/SCL must belong to the same I2C bus, GP23-25 are reserved)` | Pico only: the SDA/SCL pair is not a valid hardware I2C pair |
| `Maximum number of DHT objects reached` | all 8 slots are in use (close an object first) |
| `DHT20/AHTxx I2C sensor not found at address 0x38 (check wiring and pull-ups)` | nothing answered at address `0x38` |
| `I2C bus initialization failed` | ESP32 only: `Wire` could not start on the requested pins |
| `DHT20/AHTxx I2C initialization failed` | the sensor answered but its status could not be read |

```lua
local indoor = dht.new(4, dht.DHT22)                 -- 1-Wire, data on GPIO 4
local room   = dht.new(21, dht.AHT20, 22)            -- I2C, SDA = 21, SCL = 22 (ESP32)
local picoI2c = dht.new(4, dht.AHT20, 5)             -- I2C0 on a Pico W / Pico 2 W
```

> **I2C pins.** Always pass both `sda` and `scl`. On the **Pico W / Pico 2 W** the pair must be a valid hardware I2C combination: SDA on `0, 4, 8, 12, 16, 20` with SCL on `1, 5, 9, 13, 17, 21` (I2C0), or SDA on `2, 6, 10, 14, 18, 26` with SCL on `3, 7, 11, 15, 19, 27` (I2C1). The module picks `Wire` or `Wire1` accordingly. The bus is started at 400 kHz.

---

### `dht.read(obj, [fahrenheit], [force])` or `obj:read([fahrenheit], [force])`

Reads temperature and humidity together.

- `obj`: dht object returned by `dht.new()`.
- `fahrenheit` (boolean, optional): return temperature in °F instead of °C. Default `false`.
- `force` (boolean, optional): bypass the cached value and re-trigger a real bus read even if the sensor's minimum interval hasn't elapsed. Default `false`.

**Returns:** `true, temperature, humidity` on success, or `false, "DHT read failed (timeout or checksum)"` on failure (no response, a corrupted frame, a bad checksum, or — for I2C — no answer or a busy sensor).

```lua
local ok, tempC, hum = dht.read(sensor)
if ok then
    print(string.format("%.1f C, %.1f %%RH", tempC, hum))
else
    print("read failed:", tempC)
end
```

---

### `dht.readTemperature(obj, [fahrenheit], [force])` or `obj:readTemperature([fahrenheit], [force])`

Same underlying reading as `read()`, but returns only the temperature.

**Returns:** `true, temperature` on success, or `false, "DHT read failed (timeout or checksum)"` on failure.

```lua
local ok, tempF = dht.readTemperature(sensor, true) -- in Fahrenheit
```

---

### `dht.readHumidity(obj, [force])` or `obj:readHumidity([force])`

Same underlying reading as `read()`, but returns only the humidity.

**Returns:** `true, humidity` on success, or `false, "DHT read failed (timeout or checksum)"` on failure.

```lua
local ok, hum = dht.readHumidity(sensor)
```

---

### `dht.close(obj)` or `obj:close()`

Frees the sensor's slot. For a 1-Wire sensor the GPIO pin is set back to `INPUT`; for an I2C sensor the `Wire` bus is left running (it may be shared with other devices). Safe to call more than once. After closing, every other method on this object returns `false, "dht object closed. Call dht.new(...) again."`. Also called automatically when the object is garbage-collected.

```lua
sensor:close()
```

## Full Example

```lua
local sensor = dht.new(4, dht.DHT22)

for i = 1, 5 do
    local ok, tempC, hum = sensor:read()
    if ok then
        print(string.format("Reading %d: %.1f C, %.1f %%RH", i, tempC, hum))
    else
        print(string.format("Reading %d failed: %s", i, tempC))
    end
    sys.delay(2500) -- respects the DHT22 minimum interval (2 s) between two real reads
end
```

Mixing 1-Wire and I2C sensors:

```lua
local outdoor = dht.new(5, dht.DHT11)            -- 1-Wire
local indoor  = dht.new(21, dht.DHT20, 22)       -- I2C (SDA 21, SCL 22)

local okO, tO, hO = outdoor:read()
local okI, tI, hI = indoor:read()
```

## Notes & Tips

- **No external DHT library.** The 1-Wire protocol is bit-banged with `pulseIn()` and the I2C sensors use the standard `Wire` library — nothing to install.
- **Built-in caching, per the sensor's own minimum interval.** Calling `read()`/`readTemperature()`/`readHumidity()` more often than the minimum sampling period (1 s for DHT11 and I2C sensors, 2 s for DHT22 and clones) just returns the last known value instantly, without touching the bus — pass `force = true` to override this and force a fresh read.
- **A failed read is cached too.** The attempt time is recorded even on failure, so a second call within the minimum interval returns the same failure without retrying. Use `force = true` to retry immediately. The last good temperature and humidity values are kept in memory and are not erased by a failure.
- **A real read is brief but still blocking** (~20–25 ms for 1-Wire, ~80–90 ms for I2C) — bounded and predictable, but worth keeping in mind in a tight control loop.
- **Up to 8 objects at once** (`MAX_DHT = 8`), 1-Wire and I2C combined. Pin(s), type, cached reading and timing are stored per object, so sensors don't interfere with each other.
- **I2C address is fixed at `0x38`.** Two I2C sensors of this family on the same bus would conflict; use one per bus.
- **The I2C sensors share the board's `Wire` bus** (`Wire` / `Wire1` on Pico). Other users of that bus — for example an OLED started with `lcd.init({driver = "SSD1306", ...})` — must use the same SDA/SCL pins, because each `dht.new()` on an I2C sensor re-initializes the bus on the pins you give it. On ESP32 the `i2c` module creates its own separate controller and does not conflict.
- **Pico W / Pico 2 W.** 1-Wire sensors work on any valid GPIO (not GP23–25). I2C sensors work on the hardware I2C pin pairs listed above.
- **No CRC check on I2C frames.** The 7th byte (CRC) is read but not verified; only the "busy" flag is checked. The 1-Wire frames are checksum-validated.
- **`tostring(obj)`** returns `"dht (1-Wire, pin=<n>, type=DHT<11|22>)"` or `"dht (I2C, sda=<n>, scl=<n>, type=DHT20/AHTxx)"` while the object is open, or `"dht (closed)"` afterwards. The 1-Wire type is always printed as `DHT11` or `DHT22`, even for aliases such as AM2302.
