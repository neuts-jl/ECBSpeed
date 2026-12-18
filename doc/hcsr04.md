# HCSR04 — Ultrasonic Distance Sensor
# Lua Module Guide

The `hcsr04` module provides a simple Lua API for driving an HC-SR04 ultrasonic distance sensor. It supports raw pulse readings, distance readings in centimeters or millimeters, temperature-compensated speed-of-sound calculations, and optional exponential moving average (EMA) smoothing.

## Overview

Use `hcsr04.new(trig_pin, echo_pin)` to create a sensor object, then call methods on it either with `:` syntax or by passing the object as the first argument (`hcsr04.read(obj, ...)`). Each object keeps its own temperature setting, filter setting, and last filtered distance, so you can drive several HC-SR04 sensors independently in the same script.

## How It Works

The HC-SR04 measures distance by emitting a 40 kHz ultrasonic pulse and timing how long it takes for the echo to return. The module:

1. Triggers a pulse on the object's `trig` pin.
2. Measures the echo pulse duration (in microseconds) on the `echo` pin.
3. Converts that duration into a distance, using the speed of sound adjusted for the object's ambient temperature.
4. Optionally smooths the result with an EMA filter to reduce jitter.

## API Reference

### `hcsr04.new(trig_pin, echo_pin)`

Creates a sensor object and initializes its GPIO pins.

- `trig_pin` (integer): GPIO pin connected to the sensor's `Trig` input.
- `echo_pin` (integer): GPIO pin connected to the sensor's `Echo` output.

**Returns:** a sensor object.

```lua
local sonar = hcsr04.new(5, 18)
```

---

### `hcsr04.read(obj, [timeout_us])` or `obj:read([timeout_us])`

Measures the distance in **centimeters**. Applies the object's configured EMA filter (see `setFilter`).

- `obj`: sensor object returned by `hcsr04.new()`.
- `timeout_us` (integer, optional): Maximum time in microseconds to wait for the echo. Default: `30000` (30 ms, ~5 m range).

**Returns:** `true, distance_cm` on success, or `false, error_message` on failure (e.g. out of range or timeout).

```lua
local ok, cm = hcsr04.read(sonar)
if ok then
    print("Distance: " .. cm .. " cm")
else
    print("Read failed: " .. cm)
end
```

Using a custom timeout (e.g. shorter timeout for a sensor limited to ~1 m range):

```lua
local ok, cm = hcsr04.read(sonar, 6000)
```

---

### `hcsr04.readMm(obj, [timeout_us])` or `obj:readMm([timeout_us])`

Measures the distance in **millimeters**, returned as an integer (tenths of a mm precision applied internally). Also subject to the object's EMA filter.

- `obj`: sensor object.
- `timeout_us` (integer, optional): Same as `read()`. Default: `30000`.

**Returns:** `true, distance_mm` on success, or `false, error_message` on failure.

```lua
local ok, mm = hcsr04.readMm(sonar)
if ok then
    print("Distance: " .. mm .. " mm")
end
```

---

### `hcsr04.readRaw(obj, [timeout_us])` or `obj:readRaw([timeout_us])`

Returns the **raw echo pulse duration** in microseconds, with no distance conversion or filtering applied. Useful for debugging or custom calculations.

- `obj`: sensor object.
- `timeout_us` (integer, optional): Default: `30000`.

**Returns:** `true, duration_us` on success, or `false, error_message` on failure.

```lua
local ok, duration = hcsr04.readRaw(sonar)
if ok then
    print("Raw pulse duration: " .. duration .. " us")
end
```

---

### `hcsr04.setTemp(obj, temp_c)` or `obj:setTemp(temp_c)`

Sets the ambient temperature used to compute the speed of sound for this object, improving measurement accuracy. Affects `read()` and `readMm()` for that object only.

- `obj`: sensor object.
- `temp_c` (number): Ambient temperature in degrees Celsius. Default: `20.0`.

```lua
hcsr04.setTemp(sonar, 25.5)  -- warmer room, slightly faster speed of sound
```

---

### `hcsr04.setFilter(obj, alpha)` or `obj:setFilter(alpha)`

Configures the EMA smoothing factor applied to this object's distance readings.

- `obj`: sensor object.
- `alpha` (number): Must be `> 0.0` and `<= 1.0`.
  - `1.0` — filtering disabled (each reading is used as-is).
  - Lower values (e.g. `0.2`) — heavier smoothing, slower to respond to changes but less jittery.

**Returns:** `true` on success, or `false, error_message` if `alpha` is out of range.

```lua
local ok, err = hcsr04.setFilter(sonar, 0.3)
if not ok then
    print("Error: " .. err)
end
```

---

### `hcsr04.resetFilter(obj)` or `obj:resetFilter()`

Clears the object's stored filtered value, so the next reading starts fresh instead of blending with a stale previous measurement. Useful after the sensor has been idle or pointed at a very different target.

```lua
hcsr04.resetFilter(sonar)
```

## Full Example

```lua
-- Create sensor object: Trig on pin 5, Echo on pin 18
local sonar = hcsr04.new(5, 18)

-- Optional: tune for accuracy and smoothing
hcsr04.setTemp(sonar, 22.0)
hcsr04.setFilter(sonar, 0.4)

-- Take repeated readings
for i = 1, 10 do
    local ok, value = hcsr04.read(sonar)
    if ok then
        print(string.format("Reading %d: %.1f cm", i, value))
    else
        print(string.format("Reading %d failed: %s", i, value))
    end
    sys.delay(200) -- wait 200 ms between readings
end

-- Reset smoothing before measuring a completely different object
hcsr04.resetFilter(sonar)
local ok, mm = hcsr04.readMm(sonar, 6000)
if ok then
    print("New target distance: " .. mm .. " mm")
end
```

Multiple sensors, independently:

```lua
local front = hcsr04.new(5, 18)
local rear  = hcsr04.new(19, 21)

front:setFilter(0.5)
rear:setFilter(0.5)

local okF, cmF = front:read()
local okR, cmR = rear:read()
```

## Notes & Tips

- **`hcsr04.init()` no longer exists.** Use `hcsr04.new(trig_pin, echo_pin)` to get a sensor object; every `read*`/`set_*` call takes that object as its first argument (or use `:` syntax).
- A `false` return with `"Out of range or timeout"` typically means no object was detected within range, or the target is too close/far/absorbent for a clean echo.
- `read()` and `readMm()` share the same internal smoothed value **per object** — mixing calls between them is fine, both use that object's filter state.
- `readRaw()` never applies filtering or temperature compensation, so it's useful as a sanity check when readings from `read()`/`readMm()` look off.
- Lower `timeout_us` values reduce max detectable range but make failed reads return faster (useful in tight control loops).
- **Multiple sensors are independent.** Temperature, filter factor, and last distance are stored per object, so driving several `hcsr04.new(...)` instances at once doesn't interfere between them.
- **`tostring(obj)`** returns `"hcsr04 (trig=<n>, echo=<n>)"` — handy for logging which sensor object you're dealing with.
