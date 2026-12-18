# LCD — Low-level drawing on a TFT or OLED display
# Lua Module Guide

Low-level drawing on a TFT (ILI9341) or monochrome OLED (SSD1306, SH1106) display. Provides primitives (pixels, lines, rectangles, circles, triangles), text rendering with selectable fonts, and image loading from a mounted filesystem.

## Overview

Call `lcd.init({...})` once to set up the display driver and its pins (SPI for the ILI9341, I2C for the OLEDs). After that, all `lcd.*` drawing functions become available. Coordinates are in pixels, colors are 16-bit **RGB565** values.

Three drivers are available:

| Driver | Type | Bus | Notes |
|---|---|---|---|
| `"ILI9341"` | 320×240 color TFT | SPI | Default driver. Drawing is immediate. |
| `"SSD1306"` | monochrome OLED | I2C | Drawing goes to a frame buffer: call `lcd.display()` to show it. |
| `"SH1106"` | monochrome OLED | I2C | Same as SSD1306, with a column offset (default `2`). |

On the monochrome OLEDs any non-zero color is drawn as "pixel on" and `0` (`lcd.BLACK`) as "pixel off". Color images (`drawBmp`) are converted to black and white with a luminance threshold.

The GUI module (`gui.*`) is built on top of `lcd` and shares the same `tft` instance — do not initialize the LCD twice.

---

## `lcd.init(config)`

Initializes the LCD driver. Can be called again to reinitialize with different settings (the previous instance is deleted).

- `config` (table): configuration table. Every key is optional; defaults depend on the board.

| Key | Type | Used by | Description |
|---|---|---|---|
| `driver` | string | all | `"ILI9341"` (default), `"SSD1306"` or `"SH1106"`. Not case-sensitive. |
| `mosi` | integer | ILI9341 | SPI MOSI pin |
| `miso` | integer | ILI9341 | SPI MISO pin |
| `sclk` | integer | ILI9341 | SPI clock pin |
| `cs` | integer | ILI9341 | Chip-select pin |
| `dc` | integer | ILI9341 | Data/command pin |
| `rst` | integer | ILI9341 | Reset pin (`-1` for none) |
| `bl` | integer | ILI9341 | Backlight pin |
| `sda` | integer | OLED | I2C data pin |
| `scl` | integer | OLED | I2C clock pin |
| `addr` | integer | OLED | I2C address. Default `0x3C` |
| `width` | integer | OLED | Width in pixels. Default `128` |
| `height` | integer | OLED | Height in pixels. Default `32` for SSD1306, `64` for SH1106 |
| `col_offset` | integer | SH1106 | Column offset of the controller. Default `2` |

**Default pins by board:**

| Key | ESP32 | Pico W / Pico 2 W |
|---|---|---|
| `mosi` | `13` | `19` |
| `miso` | `12` | `16` |
| `sclk` | `14` | `18` |
| `cs` | `15` | `17` |
| `dc` | `2` | `20` |
| `rst` | `-1` | `21` |
| `bl` | `21` | `22` |
| `sda` | `21` | `4` |
| `scl` | `22` | `5` |

On the Pico boards the ILI9341 uses `SPI0` (GP16–GP22) and the OLED uses `I2C0` (GP4/GP5). GPIO 23, 24, 25 and 29 are reserved for the Wi-Fi chip, and the SPI / I2C pins you choose must form a valid hardware combination for the RP2040/RP2350, otherwise `lcd.init()` fails.

```lua
-- ILI9341 TFT (SPI)
lcd.init({
    driver = "ILI9341",
    mosi = 13, miso = 12, sclk = 14,
    cs = 15, dc = 2, rst = -1, bl = 21
})

-- 128x64 SH1106 OLED (I2C)
lcd.init({ driver = "SH1106", sda = 21, scl = 22, addr = 0x3C, width = 128, height = 64 })

-- 128x32 SSD1306 OLED (I2C)
lcd.init({ driver = "SSD1306", sda = 21, scl = 22 })
```

**Returns:** `true` on success, or `false, "reason"` on failure, for example `"Configuration table required as argument"`, `"Unknown or unsupported LCD driver"` or, for an OLED that does not answer, `"Display init failed (check pins, wiring, I2C address)"`.

---

## `lcd.display()`

Sends the frame buffer to the screen. Required on the **SSD1306 / SH1106** OLEDs, where all drawing functions only modify a buffer in memory; nothing appears until `lcd.display()` is called. On the ILI9341, drawing is immediate and the call is harmless.

```lua
lcd.fillScreen(lcd.BLACK)
lcd.drawString("Hello", 0, 0)
lcd.display()   -- make it visible on an OLED
```

**Returns:** `true` on success, or `false, "Display not initialized. Call lcd.init({...}) first."`.

---

## `lcd.rgb(r, g, b)`

Converts a 24-bit RGB triplet to a 16-bit RGB565 color value.

- `r`, `g`, `b` (integers): each in `0`–`255`.

```lua
local teal = lcd.rgb(0, 128, 128)
lcd.fillScreen(teal)
```

**Returns:** integer (RGB565).

---

## `lcd.getScreenWidth()`

Returns the display width in pixels.

```lua
local w = lcd.getScreenWidth()
```

**Returns:** integer.

---

## `lcd.getScreenHeight()`

Returns the display height in pixels.

```lua
local h = lcd.getScreenHeight()
```

**Returns:** integer.

---

## `lcd.fillScreen(color)`

Fills the whole display with `color`.

```lua
lcd.fillScreen(lcd.BLACK)
```

**Returns:** `true` on success.

---

## `lcd.drawPixel(x, y, color)`

Draws a single pixel.

```lua
lcd.drawPixel(10, 20, lcd.RED)
```

**Returns:** `true` on success.

---

## `lcd.drawLine(x0, y0, x1, y1, color)`

Draws a straight line between two points.

```lua
lcd.drawLine(0, 0, 100, 100, lcd.WHITE)
```

**Returns:** `true` on success.

---

## `lcd.drawRect(x, y, w, h, color)`

Draws a rectangle outline.

```lua
lcd.drawRect(10, 10, 100, 50, lcd.WHITE)
```

**Returns:** `true` on success.

---

## `lcd.fillRect(x, y, w, h, color)`

Draws a filled rectangle.

```lua
lcd.fillRect(10, 10, 100, 50, lcd.BLUE)
```

**Returns:** `true` on success.

---

## `lcd.drawRoundRect(x, y, w, h, r, color)`

Draws a rectangle with rounded corners.

- `r` (integer): corner radius in pixels.

```lua
lcd.drawRoundRect(10, 10, 100, 50, 8, lcd.WHITE)
```

**Returns:** `true` on success.

---

## `lcd.fillRoundRect(x, y, w, h, r, color)`

Draws a filled rectangle with rounded corners.

```lua
lcd.fillRoundRect(10, 10, 100, 50, 8, lcd.GREEN)
```

**Returns:** `true` on success.

---

## `lcd.drawTriangle(x0, y0, x1, y1, x2, y2, color)`

Draws a triangle outline.

```lua
lcd.drawTriangle(10, 10, 50, 10, 30, 50, lcd.YELLOW)
```

**Returns:** `true` on success.

---

## `lcd.fillTriangle(x0, y0, x1, y1, x2, y2, color)`

Draws a filled triangle.

```lua
lcd.fillTriangle(10, 10, 50, 10, 30, 50, lcd.ORANGE)
```

**Returns:** `true` on success.

---

## `lcd.drawCircle(x, y, r, color)`

Draws a circle outline centered on `(x, y)`.

```lua
lcd.drawCircle(160, 120, 50, lcd.WHITE)
```

**Returns:** `true` on success.

---

## `lcd.fillCircle(x, y, r, color)`

Draws a filled circle.

```lua
lcd.fillCircle(160, 120, 50, lcd.RED)
```

**Returns:** `true` on success.

---

## `lcd.drawString(text, x, y)`

Draws text at `(x, y)` using the current font, font size, and text color.

- `text` (string): the text to draw.
- `x`, `y` (integers): position of the top-left corner.

```lua
lcd.drawString("Hello", 10, 10)
```

**Returns:** `true` on success.

---

## `lcd.setFont(font)`

Selects the active font. Pass one of the `lcd.FONT_*` constants.

```lua
lcd.setFont(lcd.FIXED_FONT_5X8)
```

**Returns:** `true` on success, or `false, "Unknown font"`.

---

## `lcd.setFontSize(size)`

Sets the text scaling factor.

- `size` (integer): `1` = native size, `2` = double, etc.

```lua
lcd.setFontSize(2)
```

**Returns:** `true` on success.

---

## `lcd.getTextWidth(text)`

Returns the pixel width of `text` with the current font and font size.

```lua
local w = lcd.getTextWidth("Hello")
```

**Returns:** integer.

---

## `lcd.getTextHeight()`

Returns the pixel height of the current font (with the current font size).

```lua
local h = lcd.getTextHeight()
```

**Returns:** integer.

---

## `lcd.setTextColor(fg, [bg])`

Sets the text foreground color, and optionally the background color.

- `fg` (integer): foreground RGB565 color.
- `bg` (integer, optional): background RGB565 color. If omitted, text is drawn transparently over the existing pixels.

```lua
lcd.setTextColor(lcd.WHITE)
lcd.setTextColor(lcd.BLACK, lcd.YELLOW)
```

**Returns:** `true` on success.

---

## `lcd.setRotation(mode)`

Rotates the display.

- `mode` (integer): `0`, `1`, `2`, or `3`.

```lua
lcd.setRotation(1)   -- landscape
```

**Returns:** `true` on success.

---

## `lcd.setLight(percent)`

Sets the backlight brightness.

- `percent` (integer): `0` (off) to `100` (full).

```lua
lcd.setLight(50)
```

**Returns:** `true` on success.

---

## `lcd.setOffset(x, y)`

Sets the display offset. Useful for panels whose visible area starts at a non-zero address.

```lua
lcd.setOffset(0, 0)
```

**Returns:** `true` on success.

---

## `lcd.drawBmp(path, x, y)`

Draws a BMP image from a file on a mounted filesystem, with its top-left corner at `(x, y)`.

- `path` (string): path to the `.bmp` file.

```lua
lcd.drawBmp("/images/logo.bmp", 10, 10)
```

**Returns:** `true` on success, or `false, "Failed to draw BMP image"`.

---

## `lcd.drawPng(path, x, y)`

Draws a PNG image (if PNG support is compiled in).

```lua
lcd.drawPng("/images/icon.png", 100, 100)
```

**Returns:** `true` on success, or `false, "Failed to draw PNG image"`.

---

## `lcd.drawJpg(path, x, y)`

Draws a JPG image (if JPEG support is compiled in).

```lua
lcd.drawJpg("/images/photo.jpg", 0, 0)
```

**Returns:** `true` on success, or `false, "Failed to draw JPG image"`.

---

## Constants

### Colors

Predefined RGB565 colors exposed as fields on `lcd`:

`BLACK`, `WHITE`, `RED`, `GREEN`, `BLUE`, `YELLOW`, `CYAN`, `MAGENTA`, `ORANGE`, `NAVY`, `DARKGREEN`, `DARKCYAN`, `MAROON`, `PURPLE`, `OLIVE`, `LIGHTGREY`, `DARKGREY`.

### Fonts

Font identifiers for use with `lcd.setFont()`:

| Constant | Description |
|---|---|
| `lcd.FONT_3X5` | Very small 3×5 pixel font |
| `lcd.NEATO_FONT_5X7` | Neato 5×7 pixel font |
| `lcd.FIXED_FONT_5X8` | Fixed 5×8 pixel font |
| `lcd.BALLY_FONT_5X8` | Bally 5×8 pixel font |
| `lcd.ROBOTRON_FONT_7X11` | Robotron 7×11 pixel font |

### Drivers

Driver names accepted by `lcd.init()` (not case-sensitive):

- `"ILI9341"` — color TFT over SPI (default)
- `"SSD1306"` — monochrome OLED over I2C
- `"SH1106"` — monochrome OLED over I2C

---

## Full Example

```lua
-- Initialize the display
lcd.init({
    driver = "ILI9341",
    mosi = 13, miso = 12, sclk = 14,
    cs = 15, dc = 2, rst = -1, bl = 21
})

-- Clear screen and draw a few shapes
lcd.fillScreen(lcd.BLACK)

lcd.fillRect(10, 10, 80, 40, lcd.BLUE)
lcd.drawRect(10, 60, 80, 40, lcd.WHITE)
lcd.fillCircle(200, 60, 30, lcd.RED)
lcd.drawTriangle(120, 10, 180, 10, 150, 60, lcd.YELLOW)

-- Draw some text
lcd.setFont(lcd.FIXED_FONT_5X8)
lcd.setFontSize(2)
lcd.setTextColor(lcd.WHITE, lcd.BLACK)
lcd.drawString("Hello ESP32", 20, 120)

-- Draw a BMP image from internal flash
if fs.exists("/logo.bmp") then
    lcd.drawBmp("/logo.bmp", 200, 150)
end

-- Backlight half-bright
lcd.setLight(60)
```

## Notes & Tips

- **Call `lcd.init()` before any other `lcd.*` call.** Any drawing function will return `false, "Display not initialized. Call lcd.init({...}) first."` otherwise.
- **Colors are RGB565.** Use `lcd.rgb(r, g, b)` or the predefined `lcd.*` constants. Full white `0xFFFF` and full black `0x0000` are safe everywhere.
- **Images come from a mounted filesystem.** Use `fs.mount(...)` first, then pass the full path (e.g. `/sd/photo.jpg`). PNG and JPG support depends on which decoders are compiled into the firmware; BMP is always available.
- **The GUI module uses the same `tft` instance.** Do not call `lcd.init()` while a GUI form is being displayed — you'll lose the current screen. Reinitialize only when no form is active.
- **`setTextColor(fg)` alone draws transparently.** If you draw on top of an existing picture, background pixels show through the gaps in characters. Pass a background color to get opaque text.
- **Rotation changes `getScreenWidth()` / `getScreenHeight()`.** If you have hardcoded layout math, re-query the dimensions after changing rotation.
- **Font size scales both dimensions.** `setFontSize(2)` makes characters twice as wide and twice as tall. `getTextWidth` and `getTextHeight` already account for it.
- **`drawBmp/drawPng/drawJpg` block until done.** Loading a large image from SD over SPI can take tens to hundreds of milliseconds. Avoid doing this inside a tight loop.
- **Reinitializing the LCD deletes the previous instance.** Calling `lcd.init()` a second time frees the driver and creates a fresh one; existing `gui` forms should be recreated afterward.
- **Unknown drivers are rejected.** The `driver` name is not case-sensitive, but only `ILI9341`, `SSD1306` and `SH1106` exist; anything else returns `false, "Unknown or unsupported LCD driver"`.
- **OLEDs need `lcd.display()`.** Forgetting it is the most common reason for a blank SSD1306/SH1106 screen.
- **OLED limits.** `lcd.setLight(percent)` sets the contrast (0–100 %), `lcd.setRotation()` supports `0` (normal) and `2` (180°), and `drawPng` / `drawJpg` are not supported (they return `false, "Failed to draw PNG image"` / `"Failed to draw JPG image"`); use `drawBmp`.
- **Check the I2C address.** Most OLED modules answer at `0x3C`; some use `0x3D`. If `lcd.init()` reports an init failure, check wiring and address first.