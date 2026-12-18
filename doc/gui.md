# GUI — Graphical User Interface manager for the LCD 
# Lua Module Guide

Graphical User Interface manager for the LCD (with touch input). Provides forms, widgets, and a modal dialog system.

## Overview

The GUI module is form-based:

- You **create a form** (`gui.createForm`), add widgets to it (labels, buttons, text fields, …), then **show it** on screen (`gui.showForm`).
- Touch input is polled in the firmware's main loop, so `gui.start()` must be called once, and the firmware must call `processGui()` regularly (this usually happens automatically).
- Widgets are addressed by **string IDs** that are unique within their form.
- Two event hooks are available: **`onClick`** (buttons, checkboxes, dropdowns, …) and **`onChange`** (sliders during drag).

Most coordinates are in pixels. Colors are 16-bit **RGB565** integers (e.g. `0xFFFF` = white, `0x001F` = blue, `0xF800` = red).

---

## `gui.init()`

Frees every existing form and widget, resets the keyboard layout to `"azerty"`, and clears the screen.

```lua
gui.init()
```

**Returns:** `true` on success.

---

## `gui.done()`

Frees all allocated forms and widgets and releases Lua callback references. Call this before rebuilding the entire UI.

```lua
gui.done()
```

**Returns:** `true` on success.

---

## `gui.start()`

Starts the touch-processing loop for the current form. Requires a form to exist and the touch device to be initialized.

```lua
gui.start()
```

**Returns:** `true` on success, or `false, "reason"` (`"LCD not initialized"`, `"No form created"`, `"touch device not initialized"`).

---

## `gui.stop()`

Stops the touch-processing loop. The current form and its widgets are kept in memory.

```lua
gui.stop()
```

**Returns:** `true` on success.

---

## `gui.setKeyboard(layout)`

Selects the layout for the built-in virtual keyboard.

- `layout` (string): `"azerty"` (default) or `"qwerty"`.

```lua
gui.setKeyboard("qwerty")
```

**Returns:** `true` on success.

---

## `gui.createForm(id, [bgColor])`

Creates a new form or selects an existing one as the current form. Subsequent `gui.addXxx(...)` calls add widgets to it.

- `id` (string): form identifier.
- `bgColor` (integer, optional): background color in RGB565. Default `0x0000` (black).

```lua
gui.createForm("main")
gui.createForm("settings", 0x2104)
```

**Returns:** `true` on success.

---

## `gui.showForm(id)`

Switches the current form to `id` and renders it on the LCD.

```lua
gui.showForm("settings")
```

**Returns:** `true` on success, or `false, "Form not found"`.

---

## Widget constructors

All `gui.addXxx` calls target the **current form** and return `true` on success, or `false, "No form created"` if no form is active.

### `gui.addLabel(id, text, x, y, [fgColor])`

Static text label.

```lua
gui.addLabel("title", "Hello", 10, 10, 0xFFFF)
```

---

### `gui.addButton(id, label, x, y, w, h, [isSubmit], [fgColor], [bgColor])`

Clickable button.

- `isSubmit` (boolean, optional): if `true`, the button refuses to fire until every required `TextField` on the form is non-empty. A "Required: <label>" message box is shown otherwise. Default `false`.

```lua
gui.addButton("ok", "OK", 10, 100, 100, 35)
gui.addButton("send", "Send", 10, 150, 100, 35, true)
```

---

### `gui.addCheckbox(id, label, x, y, [checked], [fgColor])`

On/off checkbox.

```lua
gui.addCheckbox("opt1", "Enable option", 10, 40, false)
```

---

### `gui.addRadioButton(id, group, label, x, y, [checked], [fgColor])`

Radio button. All buttons in the same `group` are mutually exclusive.

```lua
gui.addRadioButton("r1", "mode", "Fast", 10, 70, true)
gui.addRadioButton("r2", "mode", "Slow", 10, 95)
```

---

### `gui.addToggle(id, label, x, y, [checked], [activeColor], [inactiveColor])`

Slide toggle (switch style). Default size is 44×22 px.

```lua
gui.addToggle("wifi", "Wi-Fi", 10, 120, true, 0x07E0)
```

---

### `gui.addDropdown(id, x, y, w, h, optionsTable, [selectedIndex], [fgColor], [bgColor], [maxVisibleItems])`

Dropdown list. `selectedIndex` is **1-based** (default `1`). `maxVisibleItems` controls how many rows are shown before scroll arrows appear (default `5`). If the list doesn't fit below, it opens above.

```lua
gui.addDropdown("lang", 10, 160, 150, 25,
    {"Lua", "C", "Python"}, 1, 0xFFFF, 0x2104, 4)
```

---

### `gui.addTextField(id, placeholder, x, y, w, h, [type], [required], [fgColor], [bgColor])`

Text input. Tapping opens the virtual keyboard.

- `type` (string, optional): `"alpha"` (default), `"num"`, `"email"`, `"password"`. Password fields are masked (`#`) and show a reveal toggle.
- `required` (boolean, optional): if `true`, the enclosing form's submit button checks this field is non-empty.

```lua
gui.addTextField("user", "Username", 10, 200, 200, 30, "alpha", true)
gui.addTextField("pwd", "Password", 10, 240, 200, 30, "password")
```

---

### `gui.addProgressBar(id, x, y, w, h, min, max, [val], [fgColor])`

Horizontal progress bar.

```lua
gui.addProgressBar("pb", 10, 280, 200, 15, 0, 100, 0, 0x07E0)
```

---

### `gui.addGauge(id, x, y, size, min, max, [val], [fgColor])`

Circular gauge with a needle. `size` sets both width and height (it is a square).

```lua
gui.addGauge("speed", 150, 150, 120, 0, 200, 0, 0xF800)
```

---

### `gui.addSlider(id, x, y, w, h, min, max, [val], [fgColor])`

Horizontal slider with graduations.

```lua
gui.addSlider("vol", 10, 320, 200, 30, 0, 100, 50)
```

---

### `gui.addNumericSpinner(id, x, y, w, h, min, max, [val], [digitCount], [fgColor], [bgColor])`

Numeric field with −/+ buttons. `digitCount` is the zero-padded width (default `3`).

```lua
gui.addNumericSpinner("count", 10, 360, 120, 30, 0, 999, 0, 3)
```

---

### `gui.addShape(id, shape, x, y, w, h, [filled], [fgColor], [cornerRadius])`

Draws a decorative shape.

- `shape` (string): `"rect"`, `"roundrect"`, `"circle"`, `"ellipse"`.
- `filled` (boolean, optional): `true` (default) draws a solid shape, `false` draws an outline.
- `cornerRadius` applies only to `"roundrect"`.

```lua
gui.addShape("box", "roundrect", 10, 400, 150, 60, true, 0x2104, 8)
gui.addShape("dot", "circle", 200, 400, 40, 40, false, 0xFFFF)
```

---

### `gui.addTabControl(id, x, y, w, h, tabsTable, [selectedIndex], [fgColor], [bgColor])`

Tab header bar. `selectedIndex` is **1-based** (default `1`). Attach widgets to pages using `gui.setWidgetTab`.

```lua
gui.addTabControl("tabs", 0, 0, 320, 30, {"Home", "Net", "About"})
```

---

### `gui.setWidgetTab(widgetId, tabControlId, tabIndex, [formId])`

Attaches a widget to a specific page of a tab control. The widget becomes visible only when that tab is selected.

- `tabIndex` (integer): **1-based** tab index.
- `formId` (string, optional): target form. Defaults to the current form.

```lua
gui.addLabel("home_lbl", "Welcome", 10, 50)
gui.setWidgetTab("home_lbl", "tabs", 1)
```

---

### `gui.addGraph(id, x, y, w, h, dataTable, [style], [fgColor], [bgColor])`

Line or bar chart. `dataTable` is an array of numbers; the graph auto-scales between min and max of the series.

- `style` (string, optional): `"line"` (default) or `"bar"`.

```lua
gui.addGraph("chart", 10, 450, 300, 100, {1, 3, 2, 5, 4, 6}, "line", 0x07E0)
```

---

### `gui.addImage(id, x, y, w, h, pixelDataTable)`

Blits an image from a **flat w×h array of RGB565 values**, line by line.

```lua
local pixels = {}
for i = 1, 32*32 do pixels[i] = 0xF800 end   -- 32x32 red block
gui.addImage("img", 10, 560, 32, 32, pixels)
```

---

## `gui.setValue(id, value, [formId])`

Sets a widget's value.

- `value` can be a **number** (sliders, gauges, spinners, progress bars, tab index for tab controls, selected index for dropdowns), a **string** (text fields, dropdown option text), a **boolean** (checkbox, radio, toggle), or a **table** (graph data, image pixel array).
- `formId` (string, optional): target form. Defaults to the current form.

```lua
gui.setValue("pb", 75)
gui.setValue("user", "alice")
gui.setValue("opt1", true)
gui.setValue("chart", {4, 8, 6, 10})
```

**Returns:** `true` on success, or `false, "reason"`.

---

## `gui.getValue(id, [formId])`

Reads a widget's value.

- Checkbox / radio / toggle → boolean.
- Text field / dropdown → string (selected option text for dropdowns).
- Tab control → integer (1-based selected index).
- Graph → table of integers.
- Other widgets → integer.

```lua
local on = gui.getValue("opt1")
local txt = gui.getValue("user")
local tab = gui.getValue("tabs")   -- 1-based
```

**Returns:** the value (any Lua type), or `false, "reason"` on failure.

---

## `gui.setProperty(id, property, value, [formId])`

Updates an arbitrary widget property.

Supported properties: `x`, `y`, `w`, `h`, `label`, `fgColor`, `bgColor`, `minVal`, `maxVal`, `digitCount`, `group`, `required`, `visible`, `enabled`, `filled`, `cornerRadius`, `maxVisibleItems`.

```lua
gui.setProperty("lbl", "label", "New text")
gui.setProperty("btn", "fgColor", 0xF800)
gui.setProperty("box", "visible", false)
```

**Returns:** `true` on success, or `false, "reason"` (`"Widget not found"`, `"Unknown property"`, …).

---

## `gui.getProperty(id, property, [formId])`

Reads a widget property. Same property names as `setProperty`.

```lua
local visible = gui.getProperty("box", "visible")
local color   = gui.getProperty("btn", "fgColor")
```

**Returns:** the property value, or `false, "reason"`.

---

## `gui.onClick(widgetId, callback)`

Registers a click callback for a specific widget. The callback receives the **form ID** as argument.

```lua
gui.onClick("ok", function(formId)
    print("clicked OK on " .. formId)
end)
```

**Returns:** `true` on success, or `false, "reason"`.

**Fires for:** buttons, checkboxes, toggles, dropdowns, radio buttons, sliders (on release), numeric spinners, text fields (on tap), tab controls.

---

## `gui.onChange(widgetId, callback)`

Registers a change callback for a widget. Fired **during drag** for sliders — use it for live previews.

```lua
gui.onChange("vol", function(formId)
    print("volume =", gui.getValue("vol"))
end)
```

**Returns:** `true` on success, or `false, "reason"`.

---

## `gui.showCurrentForm()`

Full repaint of the current form: clears the screen and redraws every widget.

```lua
gui.showCurrentForm()
```

**Returns:** `true` on success.

---

## `gui.redrawWidget(id)`

Redraws only the specified widget's area on the current form. Much cheaper than a full repaint.

```lua
gui.redrawWidget("pb")
```

**Returns:** `true` on success, or `false, "reason"`.

---

## `gui.showMessage(title, message)`

Displays a modal information dialog with a single **OK** button. Blocks the touch handler until dismissed.

```lua
gui.showMessage("Info", "Operation complete")
```

**Returns:** `true` on success.

---

## `gui.confirm(title, message, callback, [yesLabel], [noLabel])`

Displays a modal Yes/No dialog. The callback receives a **boolean** result (`true` for Yes / button 1, `false` for No / button 2).

- `yesLabel` (string, optional): label for the confirming button. Default `"Yes"`.
- `noLabel` (string, optional): label for the cancelling button. Default `"No"`.

```lua
gui.confirm("Delete?", "This cannot be undone.",
    function(result)
        if result then
            print("Confirmed")
        else
            print("Cancelled")
        end
    end,
    "Delete", "Cancel")
```

**Returns:** `true` on success.

---

## Full Example

```lua
gui.init()
gui.setKeyboard("azerty")

gui.createForm("main")

gui.addLabel("title", "ESP32 Demo", 10, 10, 0xFFFF)
gui.addTextField("name", "Your name", 10, 40, 220, 30, "alpha", true)
gui.addCheckbox("agree", "I agree", 10, 80, false)
gui.addRadioButton("r1", "size", "Small", 10, 110, true)
gui.addRadioButton("r2", "size", "Large", 10, 135)
gui.addDropdown("color", 10, 165, 180, 28,
    {"Red", "Green", "Blue"}, 1, 0xFFFF, 0x2104, 3)
gui.addSlider("vol", 10, 210, 220, 40, 0, 100, 50)
gui.addProgressBar("pb", 10, 260, 220, 15, 0, 100, 0, 0x07E0)
gui.addButton("ok", "Submit", 10, 290, 100, 35, true)
gui.addButton("cancel", "Cancel", 130, 290, 100, 35)

gui.onClick("ok", function(formId)
    print("Name:", gui.getValue("name"))
    print("Color:", gui.getValue("color"))
    gui.showMessage("Done", "Form submitted")
end)

gui.onClick("cancel", function()
    gui.confirm("Quit?", "Discard changes?", function(result)
        if result then gui.showMessage("", "Cancelled") end
    end, "Yes", "No")
end)

gui.onChange("vol", function()
    gui.setValue("pb", gui.getValue("vol"))
end)

gui.showForm("main")
gui.start()
```

## Notes & Tips

- **`gui.start()` requires a form and touch device.** If `gui.start()` fails, no touch events will be processed.
- **The firmware must call `processGui()` in its main loop.** This is usually transparent, but if touches never register, this is the first thing to check.
- **Colors are RGB565.** To convert from 24-bit RGB, use the standard formula: `((R>>3)<<11) | ((G>>2)<<5) | (B>>3)`. Common values: `0xFFFF` white, `0x0000` black, `0xF800` red, `0x07E0` green, `0x001F` blue.
- **Dropdown and tab indices are 1-based in Lua**, but stored 0-based internally. `gui.getValue` on a tab control returns a 1-based index for consistency.
- **Radio buttons must share a `group` string** to be mutually exclusive. Setting `checked = true` on one automatically unchecks others in the same group.
- **Text fields with `type = "password"`** display `#` characters. Tap the eye icon at the top-right while the keyboard is shown to toggle reveal.
- **`isSubmit = true` on a button** enforces that every `TextField` with `required = true` is non-empty before firing the click callback. On failure, a message box appears.
- **`onChange` fires many times while dragging** a slider. Use it sparingly (avoid heavy redraws inside it) — for one-shot actions, use `onClick` instead.
- **Widgets are drawn in creation order.** To layer widgets, create the background widget first, then the foreground ones.
- **Dropdown lists can overflow the field.** When an expanded dropdown sits near the bottom of the screen, its list opens **above** the field.
- **Widget properties use string keys.** `"visible"` and `"enabled"` are the two most common; `enabled = false` draws the widget with dimmed colors.
- **`gui.done()` releases Lua callback references.** If your script creates and destroys forms repeatedly, always call `gui.done()` (or `gui.init()`) before rebuilding to avoid memory leaks.
- **`gui.init()` clears the screen** and resets the keyboard layout to `"azerty"`. Use it as a "factory reset" for the GUI subsystem.