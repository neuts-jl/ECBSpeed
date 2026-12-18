# GPS — NMEA GPS module driver
# Lua Module Guide

Reads a serial GPS receiver (NEO-6M, NEO-M8N and other NMEA modules) and exposes position, altitude, speed, course, satellite count and precision as a simple Lua table. NMEA sentences are decoded natively with the **TinyGPSPlus** library; you can either poll the last known values with `gps.read()` or register a callback that fires every time a valid sentence has been decoded.

The module owns one UART. It is parsed in the background by the task system (`processGps()`), so no polling loop is needed in your script.

> **Library required.** Building the firmware needs the `TinyGPSPlus` Arduino library (`arduino-cli lib install "TinyGPSPlus"`).

## Wiring

| GPS module | Board |
|---|---|
| `VCC` | 3.3 V (or 5 V, depending on the module) |
| `GND` | GND |
| `TX` | the pin you pass as `rx_pin` |
| `RX` | the pin you pass as `tx_pin` (optional, only needed to configure the module) |

Remember the cross-over: the GPS **TX** goes to the board **RX**.

---

## `gps.setup(rx_pin, tx_pin, [baud], [uart_nr])`

Initializes the UART connected to the GPS module. Calling it again closes the previous UART and starts a new one.

- `rx_pin` (integer): board pin receiving the GPS data (wired to the GPS `TX`).
- `tx_pin` (integer): board pin transmitting to the GPS (wired to the GPS `RX`).
- `baud` (integer, optional): baud rate. Default `9600`, which is the factory setting of most modules.
- `uart_nr` (integer, optional): hardware UART number. Default `2`.

```lua
gps.setup(16, 17)            -- ESP32, UART2, 9600 baud
gps.setup(16, 17, 38400)     -- faster module
gps.setup(1, 0, 9600, 0)     -- Pico: GP1 = RX, GP0 = TX, UART0
```

On ESP32, UART `0` is the USB console: use `1` or `2`. On the Raspberry Pi Pico boards, `uart_nr = 1` selects `Serial1` and any other value selects `Serial2`; the pins must be valid for the chosen UART.

**Returns:** `true`.

---

## `gps.onData(callback)`

Registers a function called each time a complete, valid NMEA sentence has been decoded. The callback receives the same table as `gps.read()`. Pass `nil` to remove the callback. Registering a new function replaces the previous one.

```lua
gps.onData(function(d)
    if d.valid then
        print(string.format("Lat: %.6f  Lng: %.6f  Speed: %.1f km/h", d.lat, d.lng, d.speed))
    end
end)
```

The callback fires for **every** decoded sentence (a module typically emits several per second, with different sentence types), including while there is no fix yet — always test `d.valid` before using the position. If you only need a value from time to time, keep the callback light, store the table in a variable, and display it from a task.

**Returns:** `true`.

---

## `gps.read()`

Returns the last known data as a table, without waiting.

```lua
local d = gps.read()
if d and d.valid then
    print(d.lat, d.lng, d.alt)
end
```

| Field | Type | Unit | Description |
|---|---|---|---|
| `valid` | boolean | | `true` when the location is valid (fix acquired) |
| `lat` | number | degrees | Latitude, positive north. `0` if no fix |
| `lng` | number | degrees | Longitude, positive east. `0` if no fix |
| `alt` | number | meters | Altitude. `0` if unknown |
| `speed` | number | km/h | Ground speed. `0` if unknown |
| `course` | number | degrees | Heading, 0–360. `0` if unknown |
| `sats` | integer | | Number of satellites in use. `0` if unknown |
| `hdop` | number | | Horizontal dilution of precision (lower is better). `99.9` if unknown |

**Returns:** the table, or `false, "GPS not initialized"` if `gps.setup()` has not been called (or after `gps.close()`).

---

## `gps.getFix()`

Quick check of whether the receiver currently has a valid position.

```lua
if gps.getFix() then
    print("Fix OK")
else
    print("Searching for satellites...")
end
```

**Returns:** `true` if the GPS is initialized and the location is valid, otherwise `false` (never an error).

---

## `gps.close()`

Removes the callback, stops the UART and releases it. Call `gps.setup()` again to restart.

```lua
gps.close()
```

**Returns:** `true`.

---

## Full Example

```lua
gps.setup(16, 17, 9600)

-- Print the position at most once every 5 seconds
local lastPrint = 0
gps.onData(function(d)
    if not d.valid then return end
    local now = sys.millis()
    if now - lastPrint < 5000 then return end
    lastPrint = now
    print(string.format("%.6f, %.6f  alt %.0f m  %.1f km/h  %d sats  hdop %.1f",
        d.lat, d.lng, d.alt, d.speed, d.sats, d.hdop))
end)

-- Polling alternative, from a loop or a task
while not gps.getFix() do
    print("Waiting for fix...")
    sys.delay(2000)
end
local d = gps.read()
print("Position:", d.lat, d.lng)
```

## Notes & Tips

- **A first fix takes time.** A cold start can need a minute or more, and it usually requires a clear view of the sky: expect `valid = false` indoors.
- **Values are the latest decoded ones.** `gps.read()` never blocks and never forces an update; it returns whatever the parser knows at that moment, with the defaults shown above for fields that are not valid yet.
- **Use `hdop` to judge quality.** Roughly, below `2` is good, above `5` is poor.
- **Units.** Speed is in km/h and altitude in meters; convert yourself if you need knots or feet.
- **One GPS only.** The module keeps a single parser and a single UART; a second `gps.setup()` replaces the first.
- **Don't share the UART.** Do not use the same UART number with the `serial` module while the GPS is running.
