# ADC — Analog input reading
# Lua Module Guide

Analog input reading. Returns raw ADC values or millivolt-converted values.

Works on ESP32 boards and on the Raspberry Pi Pico W / Pico 2 W (see *Board differences* below). Calling it on a pin without an analog channel returns `false, "pin N has no ADC"`.

## `adc.read(pin)`

Reads the raw analog-to-digital converter value on `pin`.

```lua
local raw = adc.read(34)
print("Raw ADC value: " .. raw)
```

**Returns:** integer in range `0`–`4095` (12-bit resolution) on ESP32. On the Pico boards the range is `0`–`1023` (10-bit, default of the `arduino-pico` core).

---

## `adc.readMilliVolts(pin)`

Reads the pin voltage directly in millivolts. On ESP32 this uses the chip's calibrated conversion, which is more accurate than scaling `adc.read()` manually. On the Pico boards there is no calibrated equivalent: the value is computed from the raw reading assuming a `3.3 V` reference.

```lua
local mv = adc.readMilliVolts(34)
print("Voltage: " .. mv .. " mV")
```

**Returns:** integer, voltage in millivolts (mV).

---

## Full Example

```lua
-- Read a potentiometer on pin 34
local raw = adc.read(34)
local mv  = adc.readMilliVolts(34)

print("Raw: " .. raw .. "  |  " .. mv .. " mV")

-- Convert to a 0.0–1.0 ratio
local ratio = raw / 4095
print("Ratio: " .. ratio)
```

## Board differences

| | ESP32 | Pico W / Pico 2 W |
|---|---|---|
| ADC-capable pins | board dependent (typically GPIO 32–39 and several others) | GPIO **26, 27, 28** only |
| `adc.read()` range | `0`–`4095` | `0`–`1023` |
| `adc.readMilliVolts()` | calibrated by the SDK | `raw × 3300 / 1023` |

## Notes & Tips

- The ADC resolution is 12 bits on ESP32, so `adc.read()` returns a value between `0` and `4095` (`0`–`1023` on Pico boards — compute ratios with the right maximum, or use `adc.readMilliVolts()` which hides the difference).
- Only certain pins are ADC-capable (typically GPIO 32–39 on ESP32, GPIO 26–28 on Pico). Check your board's pinout before wiring; an invalid pin returns an error instead of a reading.
- `adc.readMilliVolts()` returns calibrated millivolts and is preferred over manually scaling raw readings when you need real-world voltage.
- `adc.read()` may return slightly noisy values; average several samples if you need a stable reading.

---

