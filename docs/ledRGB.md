# ledRGB — Control a RGB LED
# Lua Module Guide

Controls a common-anode or common-cathode RGB LED using three PWM channels (one per color).

## `ledRGB.new(pinR, pinG, pinB, [active_low])`

Creates a new RGB LED instance and attaches PWM to the three given pins.

- `pinR` (integer): GPIO pin connected to the red channel.
- `pinG` (integer): GPIO pin connected to the green channel.
- `pinB` (integer): GPIO pin connected to the blue channel.
- `active_low` (boolean, optional): `true` for common-anode LEDs (color inverted), `false` for common-cathode. Default `false`.

```lua
local led = ledRGB.new(25, 26, 27)
local led = ledRGB.new(25, 26, 27, true)  -- common-anode
```

**Returns:** an `ledRGB` userdata object.

---

## `led:color(r, g, b)`or `ledRGB.color(led, r, g, b)`

Sets the RGB color of the LED. Each component is an integer `0`–`255`.

- Values outside `0`–`255` are clamped automatically.
- If the instance was created with `active_low = true`, the values are inverted internally.

```lua
led:color(255, 0, 0)     -- full red
led:color(0, 255, 0)     -- full green
led:color(0, 0, 255)     -- full blue
led:color(255, 255, 255) -- white
led:color(0, 0, 0)       -- off
```

**Returns:** `true` on success.

---

## Full Example

```lua
-- Cycle through colors on a common-cathode RGB LED
local led = ledRGB.new(25, 26, 27, false)

led:color(255, 0, 0)     -- red
sys.delay(500)
led:color(0, 255, 0)     -- green
sys.delay(500)
led:color(0, 0, 255)     -- blue
sys.delay(500)
led:color(255, 255, 0)   -- yellow
sys.delay(500)
led:color(0, 0, 0)       -- off
```

## Notes & Tips

- The three pins are automatically attached to PWM at `5000` Hz with 8-bit resolution during `new()`.
- On `new()`, the LED is set to off (or fully on if `active_low`, which corresponds to off for a common-anode LED).
- When the `ledRGB` object is garbage-collected, the PWM channels are automatically detached via `__gc`.
- Use `active_low = true` for common-anode LEDs (where the common pin is tied to VCC). If colors appear inverted (e.g. `led:color(255,0,0)` shows cyan), flip this flag.
- Only one instance per set of pins — creating two objects on the same pins will cause conflicting PWM writes.