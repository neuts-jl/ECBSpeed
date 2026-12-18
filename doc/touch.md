# TOUCH — Touchscreen Manager
# Lua Module Guide

The `touch` module drives a resistive touchscreen controller (currently the XPT2046) over SPI. It reports touch coordinates already mapped to screen pixels, with calibration and orientation to match however the panel is physically mounted — typically paired with `lcd` on boards like the CYD.

## Overview

There is a single shared touch device per script (no objects to create). Call `touch.init({...})` once to configure the SPI bus and driver, then poll with `touch.read()` in your main loop. Calibration (`setCalib`) and orientation (`setRotation`/`setOrientation`) adjust how raw ADC readings map to screen `x`/`y`.

## API Reference

### `touch.init({[driver], [cs], [irq], [mosi], [miso], [sclk], [width], [height], [swap_xy], [inv_x], [inv_y]})`

Initializes the touch controller and its dedicated SPI bus. Calling it again replaces the previous instance.

- `driver` (string, optional): touch driver to use. Default `"xpt2046"`. Currently the only supported value.
- `cs` (integer, optional): SPI chip-select pin. Default `33`.
- `irq` (integer, optional): touch interrupt pin. Default `36`.
- `mosi` (integer, optional): SPI data-out pin. Default `32`.
- `miso` (integer, optional): SPI data-in pin. Default `39`.
- `sclk` (integer, optional): SPI clock pin. Default `25`.
- `width` (integer, optional): screen width in pixels, used to scale touch coordinates. Default `320`.
- `height` (integer, optional): screen height in pixels. Default `240`.
- `swap_xy` (boolean, optional): swap X and Y axes. Default `false`.
- `inv_x` (boolean, optional): invert the X axis. Default `false`.
- `inv_y` (boolean, optional): invert the Y axis. Default `false`.

The touch controller runs on its **own SPI bus (HSPI)**, independent from the bus typically used by `lcd` (VSPI) — the two can run at the same time without conflict.

**Returns:** `true` on success, or `false, "Unknown or unsupported Touch driver"` / `false, "Configuration table required as argument"` on failure.

```lua
touch.init({ cs = 33, irq = 36, mosi = 32, miso = 39, sclk = 25, width = 320, height = 240 })
```

---

### `touch.read()`

Reads the current touch state, calibrated and mapped to screen coordinates.

**Returns:** `touched` (boolean). If `touched` is `true`, also returns `x, y` (integers, pixel coordinates). If `false`, only the boolean is returned.

**Errors:** `false, "Touch device not initialized."` if `touch.init({...})` hasn't been called yet.

```lua
local touched, x, y = touch.read()
if touched then
    print("Touch at " .. x .. "," .. y)
end
```

---

### `touch.readRaw()`

Reads the current touch state as raw, uncalibrated controller output — useful for building your own calibration routine.

**Returns:** `touched` (boolean). If `touched` is `true`, also returns `rawX, rawY` (integers, raw ADC counts). If `false`, only the boolean is returned.

**Errors:** `false, "Touch device not initialized."` if not initialized.

```lua
local touched, rawX, rawY = touch.readRaw()
if touched then
    print("Raw: " .. rawX .. "," .. rawY)
end
```

---

### `touch.setCalib(xmin, xmax, ymin, ymax)`

Sets the raw-ADC-to-pixel calibration range used by `touch.read()`. Typically derived by touching the screen's corners and recording the `readRaw()` values.

- `xmin`, `xmax` (integer): raw X range.
- `ymin`, `ymax` (integer): raw Y range.

**Returns:** `true` on success.

**Errors:** `false, "Touch device not initialized."` if not initialized.

```lua
touch.setCalib(200, 3900, 200, 3900)
```

---

### `touch.setRotation(mode)`

Sets the touch controller's rotation to match the display's rotation.

- `mode` (integer): rotation mode (driver-specific, mirrors `lcd.setRotation`'s convention).

**Returns:** `true` on success.

**Errors:** `false, "Touch device not initialized."` if not initialized.

```lua
touch.setRotation(1)
```

---

### `touch.setOrientation(swap_xy, [inv_x], [inv_y])`

Adjusts axis swapping/inversion after initialization, without recreating the touch device — useful for fine-tuning orientation live instead of re-running `touch.init({...})`.

- `swap_xy` (boolean): swap X and Y axes.
- `inv_x` (boolean, optional): invert the X axis. Default `false`.
- `inv_y` (boolean, optional): invert the Y axis. Default `false`.

**Returns:** `true` on success.

**Errors:** `false, "Touch device not initialized."` if not initialized.

```lua
touch.setOrientation(false, true, false)
```

## Full Example

```lua
lcd.init({ driver = "ILI9341", cs = 15, dc = 2, rst = -1, bl = 21 })
touch.init({ cs = 33, irq = 36, mosi = 32, miso = 39, sclk = 25, width = 320, height = 240 })

lcd.fillScreen(lcd.BLACK)
lcd.setTextColor(lcd.WHITE)
lcd.drawString("Touch the screen", 60, 100)

while true do
    local touched, x, y = touch.read()
    if touched then
        lcd.fillCircle(x, y, 3, lcd.RED)
    end
    sys.delay(10)
end
```

## Notes & Tips

- **Single shared device.** Only one touch controller is active at a time; calling `touch.init({...})` again tears down and replaces the previous one.
- **Independent SPI bus.** The touch controller uses its own `HSPI` bus by default, separate from `lcd`'s bus, so touch polling doesn't interfere with screen drawing.
- **Calibrate for accurate coordinates.** Out of the box, `touch.read()` maps raw readings to `width`/`height` using default assumptions; for a precisely aligned touch-to-pixel mapping, derive real corner values with `touch.readRaw()` and apply them via `touch.setCalib(...)`.
- **`readRaw()` vs `read()`.** Use `readRaw()` only for calibration or custom mapping logic — for normal UI interaction, `read()` already gives you screen-space pixel coordinates.
- **Match orientation to your display.** If touch coordinates feel mirrored or rotated relative to what's on screen, adjust `swap_xy`/`inv_x`/`inv_y` (at init time or live via `setOrientation`) and/or `setRotation` to match `lcd.setRotation(...)`.
