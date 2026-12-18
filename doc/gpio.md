# GPIO — Digital input/output management
# Lua Module Guide

Digital input/output management, including debounced button events.

## Constants

The `gpio` table exposes these constants for use with `mode()` and `write()`:

| Constant | Value | Meaning |
|---|---|---|
| `gpio.INPUT` | 0 | Plain input |
| `gpio.OUTPUT` | 1 | Output |
| `gpio.INPUT_PULLUP` | 2 | Input with internal pull-up |
| `gpio.INPUT_PULLDOWN` | 3 | Input with internal pull-down |
| `gpio.HIGH` | 1 | Logic high |
| `gpio.LOW` | 0 | Logic low |
| `gpio.LED_BUILTIN` | board-dependent | Pin number of the onboard LED (`64` on Pico W / Pico 2 W, where the LED is driven by the Wi-Fi chip; `2` on ESP32 WROOM DevKit; a virtual RGB-LED pin on ESP32-C6, output only; `-1` if the board has none) |

## `gpio.mode(pin, mode)`

Configures a pin's mode.

```lua
gpio.mode(2, gpio.OUTPUT)
gpio.mode(4, gpio.INPUT_PULLUP)
```

**Returns:** `true` on success, or `false, "reason"` if the pin is not usable (see [Pin validation](#pin-validation)).

---

## `gpio.write(pin, val)`

Sets the output state of a pin. `val` can be `gpio.HIGH`/`gpio.LOW`, or any truthy/falsy integer (non-zero = HIGH).

```lua
gpio.write(2, gpio.HIGH)  -- turn pin 2 on
gpio.write(2, 0)          -- turn pin 2 off
```

**Returns:** `true` on success, or `false, "reason"` if the pin cannot be used as an output.

---

## `gpio.toggle(pin)`

Inverts the output state of a pin and returns the new state. The state is tracked internally by the module, so call `gpio.write()` (or toggle twice) to put the pin in a known state first — the first `toggle()` on a pin that was never written starts from `0` and therefore switches it to `1`.

```lua
gpio.mode(gpio.LED_BUILTIN, gpio.OUTPUT)
local state = gpio.toggle(gpio.LED_BUILTIN)   -- 1
state = gpio.toggle(gpio.LED_BUILTIN)         -- 0
```

**Returns:** `0` or `1` (the new state), or `false, "reason"` if the pin cannot be used as an output.

---

## `gpio.read(pin)`

Reads the current digital state of a pin.

```lua
local state = gpio.read(4)
if state == gpio.HIGH then
    print("Pin 4 is HIGH")
end
```

**Returns:** `0` or `1`, or `false, "reason"` if the pin cannot be read.

---

## `gpio.onButton(pin, short_cb, long_cb, [short_ms], [long_ms], [active_low])`

Registers debounced short-press and long-press callbacks for a button on `pin`. Button state is polled internally — this only works if the firmware calls `processGpio()` in its main loop.

- `pin` (integer): the button's GPIO pin.
- `short_cb` (function or `nil`): called with `pin` as argument when a short press is detected (release before `long_ms` elapses, held at least `short_ms`).
- `long_cb` (function or `nil`): called with `pin` as argument once the button has been held for `long_ms`.
- `short_ms` (integer, optional): minimum hold time in ms to register as a short press. Default `50`.
- `long_ms` (integer, optional): hold time in ms to trigger a long press. Default `5000`.
- `active_low` (boolean, optional): `true` if the button reads `LOW` when pressed (e.g. wired with a pull-up). Default `true`.

Up to 8 buttons can be registered at once. Calling `onButton` again on a pin already registered replaces its callbacks.

```lua
gpio.mode(4, gpio.INPUT_PULLUP)

gpio.onButton(4,
    function(pin) print("Short press on pin " .. pin) end,
    function(pin) print("Long press on pin " .. pin) end,
    50,     -- short_ms
    3000,   -- long_ms
    true    -- active_low
)
```

**Returns:** `true` on success, or `false, "Maximum button listeners reached"` if all 8 slots are in use.

## `gpio.releaseButtons([pin])`

Releases the button listeners registered with `gpio.onButton` and frees their callbacks.

- `pin` (integer, optional): release only the listener of this pin. When omitted, **all** listeners are released.

```lua
gpio.releaseButtons(4)   -- stop listening to the button on pin 4
gpio.releaseButtons()    -- release every button listener
```

**Returns:** `true, count` — `count` is the number of listeners released (`0` if there was none).

This is also what the `gpio` system task does when it is stopped by `task.stop("gpio")`, `task.stopAll()` or Ctrl-Break (see [`task`](task.md)). The pin modes and levels are not changed.

## Pin validation

Every `gpio`, `adc`, `pwm` and `ledRGB` call checks the pin number first and returns `false, "reason"` (or raises an `[API]` error in strict mode, see `sys.setBreakError`) instead of touching a pin that cannot work:

| Board | Rejected pins | Message |
|---|---|---|
| ESP32 (all) | out of range | `invalid pin N` |
| ESP32 classic | GPIO 6–11 (wired to the SPI flash) | `pin N is used by flash` |
| ESP32 classic | GPIO 34–39 used as output / PWM | `pin N is input only` |
| Any ESP32 | ADC requested on a pin with no analog channel | `pin N has no ADC` |
| Pico W / Pico 2 W | anything outside 0–28 and 64 | `invalid pin N (0-22, 26-28, 64=LED)` |
| Pico W / Pico 2 W | GPIO 23–25 (reserved for the Wi-Fi/Bluetooth chip) | `pin N is reserved for WiFi/BT chip` |
| Pico W / Pico 2 W | ADC requested on GPIO 0–22 | `pin N has no ADC (use 26-28)` |

On the Pico W / Pico 2 W, pin `64` is the onboard LED (also available as `gpio.LED_BUILTIN`). It can be written and read but has no ADC and no PWM-specific wiring.

---

## Full Example

```lua
gpio.mode(2, gpio.OUTPUT)
gpio.mode(4, gpio.INPUT_PULLUP)

gpio.onButton(4,
    function(pin)
        print("Short press -> toggling output")
        gpio.write(2, 1 - gpio.read(2))
    end,
    function(pin)
        print("Long press -> turning output off")
        gpio.write(2, gpio.LOW)
    end,
    50, 2000, true
)

-- In the firmware's main loop, processGpio() must be called
-- repeatedly to poll button state and trigger callbacks.
```

## Notes & Tips

- `gpio.onButton` callbacks are only fired when `processGpio()` is called from the main loop — this typically happens automatically in firmware, but confirm it's being called if button events don't fire.
- Only 8 buttons can be registered simultaneously (`MAX_BUTTONS = 8`). Registering a 9th returns an error.
- Re-registering `onButton` on the same pin replaces the previous callbacks rather than adding new ones.
- Button listeners are released by Ctrl-Break (`task.stopAll()`). Register them again from your script if you need them after a break.
- `gpio.toggle()` relies on the last value written through this module. If something else (PWM, another library) changed the pin, call `gpio.write()` first.
- Use `gpio.LED_BUILTIN` instead of a hardcoded pin number to keep a blink script portable between ESP32 and Pico boards.
