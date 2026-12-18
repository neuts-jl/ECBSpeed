# PWM — Pulse-width modulation output
# Lua Module Guide

Pulse-width modulation output for dimming LEDs, driving servos, or generating variable voltages.

## `pwm.setup(pin, freq, [res])`

Attaches a PWM channel to `pin` and configures it. The pin must be able to act as an output (see the pin validation table in `gpio.md`); otherwise the call returns `false, "reason"`.

- `pin` (integer): the output GPIO pin.
- `freq` (integer): PWM frequency in Hz.
- `res` (integer, optional): resolution in bits. Default `8` (duty range `0`–`255`).

```lua
pwm.setup(2, 5000)       -- 5 kHz, 8-bit resolution
pwm.setup(5, 1000, 10)   -- 1 kHz, 10-bit resolution (duty 0–1023)
```

**Returns:** `true` on success, or `false, "Failed to setup PWM pin"` on failure.

---

## `pwm.write(pin, duty)`

Sets the duty cycle of a PWM pin previously configured with `pwm.setup()`.

- `pin` (integer): the pin to write to.
- `duty` (integer): duty cycle value. Range depends on the resolution set in `pwm.setup()` — for 8-bit it's `0`–`255`, for 10-bit it's `0`–`1023`.

```lua
pwm.write(2, 128)   -- 50% duty on an 8-bit channel
pwm.write(2, 255)   -- 100% duty (always on)
pwm.write(2, 0)     -- 0% duty (always off)
```

**Returns:** `true` on success.

---

## `pwm.detach(pin)`

Detaches the PWM channel from `pin`, releasing it for other uses (e.g. plain GPIO).

```lua
pwm.detach(2)
```

**Returns:** `true` on success.

---

## Full Example

```lua
-- Fade an LED on pin 2 in and out
pwm.setup(2, 5000)

while true do
    for duty = 0, 255, 5 do
        pwm.write(2, duty)
        sys.delay(20)
    end
    for duty = 255, 0, -5 do
        pwm.write(2, duty)
        sys.delay(20)
    end
end
```

## Board differences

| | ESP32 | Pico W / Pico 2 W |
|---|---|---|
| Frequency / resolution | per pin (LEDC channel) | **global**: shared by every PWM pin (`analogWriteFreq` / `analogWriteRange`) |
| `pwm.detach(pin)` | releases the LEDC channel | sets the pin back to `INPUT` |

## Notes & Tips

- You must call `pwm.setup()` on a pin before using `pwm.write()` on it.
- The `duty` range depends on the resolution: `2^res - 1` is the maximum. Default 8-bit gives `0`–`255`.
- Higher frequencies generally require lower resolution to stay within the hardware's timing limits.
- Call `pwm.detach(pin)` when you're done with PWM to free the pin.

---
- On the Pico boards the frequency and resolution are shared by all PWM pins: the last call to `pwm.setup()` wins for every pin already in use.
