# Servo — Software-Driven RC Servo Control
# Lua Module Guide

The `servo` module drives standard RC servos (0°-180°, 50 Hz PWM control signal) from Lua, on any pin, **without using the Arduino `Servo` library**. The pulse signal is generated entirely in software by `processServo()`, a background refresh function you must call periodically from the main loop — exactly like `processGpio()` for buttons.

## Overview

Use `servo.new(pin, [min_us], [max_us])` to create a servo object, then drive it with `:write(angle)` or `:writeMicroseconds(us)`. Each object keeps its own pin, pulse-width range, and current target pulse width, so several servos can be driven independently and simultaneously in the same script.

Because there is no hardware timer/interrupt involved and no `Servo` library, the module relies entirely on being called back often: **`processServo()` must run on every pass of the firmware's background loop** (the same one that calls `processGpio()`). It looks at elapsed time (`micros()`) and toggles each active servo's pin HIGH/LOW to build the 20 ms / 500-2500 µs pulse train. If it isn't called often enough (or stalls for tens of milliseconds), servos will jitter or momentarily stop moving — this module has no concept of an "idle" pulse maintained by hardware, unlike a PWM peripheral.

## How It Works

1. `servo.new(...)` reserves a slot, sets the pin to `OUTPUT`, and records `min_us`/`max_us` (default `544`/`2400`, the classic RC servo range) plus a starting neutral pulse (midpoint of the range).
2. `:write(angle)` / `:writeMicroseconds(us)` only update the *target* pulse width stored for that slot — they don't touch the pin directly.
3. `processServo()`, called every loop iteration, does the actual bit-banging: for each active servo, it drives the pin HIGH at the start of every 20 ms cycle, then LOW once the target pulse width has elapsed within that cycle.

## API Reference

### `servo.new(pin, [min_us=544], [max_us=2400])`

Creates a servo object and initializes its GPIO pin as `OUTPUT`.

- `pin` (integer): GPIO pin connected to the servo's signal wire.
- `min_us` (integer, optional): pulse width, in microseconds, for angle `0`. Default `544`.
- `max_us` (integer, optional): pulse width, in microseconds, for angle `180`. Default `2400`.

**Returns:** a servo object on success, or `false, "servo.new requires 0 < min_us < max_us"` / `false, "Maximum number of servos reached"` on error.

```lua
local arm = servo.new(13)
local claw = servo.new(14, 600, 2300) -- custom range for this servo model
```

---

### `servo.write(obj, angle)` or `obj:write(angle)`

Moves the servo to the given angle, in degrees, mapped linearly onto `[min_us, max_us]`.

- `obj`: servo object.
- `angle` (integer): target angle, `0` to `180`. Values outside this range are clamped.

**Returns:** `true` on success, or `false, "servo object detached..."` if the object was detached.

```lua
arm:write(90) -- move to mid position
```

---

### `servo.writeMicroseconds(obj, us)` or `obj:writeMicroseconds(us)`

Sets the pulse width directly, in microseconds, bypassing the angle mapping. Useful for fine control or servos calibrated outside the standard 0°-180° convention.

- `obj`: servo object.
- `us` (integer): pulse width in microseconds. Clamped to this object's `[min_us, max_us]`.

**Returns:** `true` on success, or `false, "servo object detached..."` if the object was detached.

```lua
arm:writeMicroseconds(1500) -- ~ neutral position on most servos
```

---

### `servo.read(obj)` or `obj:read()`

Returns the last commanded position as an angle in degrees (derived from the stored pulse width — not a physical feedback reading, RC servos don't report position).

**Returns:** `true, angle` on success, or `false, "servo object detached..."` if detached.

```lua
local ok, angle = arm:read()
```

---

### `servo.readMicroseconds(obj)` or `obj:readMicroseconds()`

Returns the last commanded pulse width, in microseconds.

**Returns:** `true, us` on success, or `false, "servo object detached..."` if detached.

```lua
local ok, us = arm:readMicroseconds()
```

---

### `servo.detach(obj)` or `obj:detach()`

Stops driving the pin (sets it back to `INPUT`) and frees the servo's slot so `servo.new()` can reuse it. Safe to call more than once. After detaching, every other method on this object returns `false, "servo object detached. Call servo.new(...) again."`. Also called automatically when the object is garbage-collected.

```lua
arm:detach()
```

---

### `servo.detachAll()`

Stops every active servo at once: each driven pin is set to `LOW` then back to `INPUT`, and all servo slots are freed. Handy at the end of a script, or before restarting it, to be sure no pin keeps driving a servo. Existing servo objects are not destroyed, but they behave like detached objects afterwards.

```lua
servo.detachAll()
```

**Returns:** `true`.

---

### `servo.attached(obj)` or `obj:attached()`

Reports whether the object is still driving a pin.

**Returns:** `true, attached` where `attached` is a boolean.

```lua
local ok, isAttached = arm:attached()
```

## Full Example

```lua
local arm = servo.new(13)

arm:write(0)
sys.delay(500)
arm:write(180)
sys.delay(500)
arm:write(90)

arm:detach() -- release the pin when done
```

Multiple servos, independently:

```lua
local pan  = servo.new(13)
local tilt = servo.new(14, 600, 2300)

pan:write(45)
tilt:write(120)
```

## Notes & Tips

- **No `Servo` library, no hardware timer.** This module bit-bangs the 50 Hz / 500-2500 µs signal itself, entirely inside `processServo()`, so it needs no PWM peripheral and has no channel limit beyond the module's own slot table.
- **`processServo()` must be called every loop iteration**, the same way `processGpio()` already is. It is non-blocking and just checks elapsed time, so calling it often costs very little — but calling it *rarely* (or stalling the loop for tens of milliseconds, e.g. with a long `delay()`) will make servos twitch, stall mid-pulse, or send an oversized/undersized pulse for that cycle.
- **`servo.new(...)` sets a neutral starting pulse** (midpoint of `min_us`/`max_us`) but the pin only actually starts pulsing once `processServo()` runs — nothing moves before the first background pass.
- **Up to 8 servos at once** (`MAX_SERVOS`), each with its own pin, pulse range and target — driving several doesn't interfere between them.
- **`write()` and `writeMicroseconds()` never move the servo instantly.** They only change the target pulse; the actual signal catches up on the next 20 ms cycle generated by `processServo()`.
- **Detached objects fail safely.** Once `detach()` has been called (or the object was garbage-collected), every method on it returns `false, "servo object detached. Call servo.new(...) again."` instead of touching a freed slot.
- **`tostring(obj)`** returns `"servo (pin=<n>, us=<n>)"` while attached, or `"servo (detached)"` afterwards — handy for logging which servo you're dealing with.
