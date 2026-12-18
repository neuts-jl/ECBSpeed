**Online documentation: https://neuts-jl.github.io/ECBSpeed/**

**Binaries: https://sourceforge.net/projects/ecbspeed/files/** (not stored in this repository)

# ECBSpeed — Lua Firmware for Microcontrollers

# Overview

**ECBSpeed** is a Lua scripting environment that runs directly on the microcontroller. Instead of writing C/C++, flashing, and rebooting for every change, you write Lua scripts that call built-in modules for GPIO, displays, sensors, networking, and storage — and iterate live through the on-device IDE.

It targets a growing family of boards, and the same Lua script can often run unmodified across them — though each board has its own quirks and level of support, detailed below.

<p align="center">
  <img src="docs/ECBSpeedIDE.png" alt="[ECBSpeed IDE" width="300" />
</p>

## Why "ECBSpeed"?

**ECB** stands for **Electronic Card Board**, the electronic board you actually work on. **Speed** because the whole project is built around going fast, on three fronts.

**Fast to develop.** The usual embedded cycle (write C++, compile, flash, reboot, test) costs tens of seconds per try, and you repeat it a hundred times a day. With ECBSpeed, you edit a Lua script and run it right away, from the console or the web IDE: no toolchain, no recompiling, no reflashing. An idea becomes a test in seconds.

**Fast to run.** Lua is a lightweight, compact interpreter, and in our benchmarks it runs up to 10 times faster than MicroPython on the same microcontroller. ECBSpeed goes further: most of its libraries (GPIO, displays, networking, filesystem, sensors...) are implemented natively in C++ and simply exposed to Lua. Your script orchestrates; the heavy lifting runs at native speed.

**Fast to react.** A board never waits: it receives a network packet, a button press, a sensor reading. ECBSpeed is event-driven: you declare a task or a callback, and the scheduler calls it at the right moment, with no threads or locks to manage. The system stays responsive, and your script stays simple.

> **ECBSpeed: from idea to board, and from event to reaction, without losing a second.**

> **Work in progress.** This project is under active development: some modules are more mature than others, APIs may still shift, and board support is being filled in gradually. This overview reflects the current state, not a finished spec.

## Philosophy

ECBSpeed aims to provide a self-contained, modular, and interactive environment where Lua scripts handle low-level logic, peripherals, connectivity, and the user interface — without ever requiring a C++ recompile. Its main strengths:

- **Live execution** — develop directly in the interactive REPL console or through the embedded web IDE (WebEdit).
- **Event-driven, multi-tasking architecture** — a built-in task module runs code in the background without blocking the main loop (`runTasks()`).
- **Unified filesystem handling** — internal (LittleFS) and external (SD) volumes are abstracted behind the same API.
- **Fault tolerance and safety** — native boot-loop detection protects against crashes or overload in the autorun script (`/init.lua`).

## Supported Boards

| Board | Chip | Notes |
|---|---|---|
| **ESP32 WROOM** | ESP32 (dual-core Xtensa) | Reference target — the most complete support. Bluetooth is available as a build-time option (on/off). |
| **ESP32-C6** | ESP32-C6 (RISC-V, single-core) | Same Lua API surface where the Espressif SDK exposes equivalent peripherals. No Bluetooth support. |
| **CYD** (Cheap Yellow Display) | ESP32(-S3) module + integrated ILI9341 LCD and XPT2046 touch | Ships pre-wired for the display and touch modules. |
| **Raspberry Pi Pico W2** (RP2350 + CYW43439 Wi-Fi) | RP2350 (dual-core Arm/RISC-V switchable) | Newest and still-evolving target. Bluetooth is supported. ESP-NOW is not available (Espressif-proprietary) — use Wi-Fi/MQTT/HTTP for cross-board networking instead. |

## What's Inside

ECBSpeed exposes each hardware or system feature as a small Lua module — hardware I/O (GPIO, ADC, PWM, SPI, RGB LEDs), sensors and displays (ultrasonic, GPS, LED matrix, TFT/LCD and OLED, touch), storage (file/filesystem access across LittleFS, SD, etc.), networking (Wi-Fi, HTTP, MQTT, ESP-NOW, a mini web server, WebDAV), and on-device tooling (the browser-based IDE, a text editor, system utilities, a GUI shell for display-equipped boards).

Modules are either a flat table of functions (`gpio.write(...)`) or an object you create once and reuse (`file.open(...)`, `hcsr04.new(...)`). Each module has its own reference page with full details — this page is just the map, not the inventory.

| Category | Modules |
|---|---|
| System & Files | `sys`, `fs`, `task`, `file`, `ide`, `sh` (Lua shell) |
| Network & Web | `wifi`, `net`, `httpd`, `httputils`, `webdav`, `mqtt`, `udp`, `espnow` |
| Hardware & Buses | `gpio`, `adc`, `pwm`, `i2c`, `spi`, `serial` |
| Peripherals & Display | `lcd`, `gui`, `touch`, `ledRGB`, `max7219`, `dht`, `hcsr04`, `hx711`, `encoder`, `servo`, `gps`, `bluetooth` |

## Getting Started

```lua
-- Blink an LED and report distance from an ultrasonic sensor
require("sys")
require("gpio")
require("hcsr04")

gpio.mode(2, gpio.OUTPUT)
sonar = hcsr04.new(5, 18)

task.add(function()
    gpio.toggle(2)
    local ok, cm = hcsr04.read(sonar)
    if ok then
        print(string.format("Distance: %.1f cm", cm))
    end
end, 500)

```

Connect over the on-device IDE or WebDAV, drop the script on the filesystem, and run it — no recompilation, no reflashing.

## Getting Help (`help()`)

The global `help()` function queries the module registry and its embedded descriptions:

- **Global help** — lists every function and constant available in the system.
  ```lua
  help()
  ```
- **Module-specific help** — pass a module name (e.g. `"fs"` or `"sys"`) as a string to print its usage manual:
  ```lua
  help("fs")
  ```
- **Keyword search** — runs a case-insensitive filter across all modules:
  ```lua
  help("reboot")
  ```

## The REPL Console

The interactive console, reachable over the serial link (115200 baud), offers an experience close to a classic system terminal:

- **Command prompt** — shown as `>`, it accepts direct evaluation of Lua code or system commands.
- **Command history** — navigate with the Up/Down arrow keys, keeping up to 10 lines in memory.
- **Advanced line editing** — supports Left/Right, Backspace, Delete, as well as the `Ctrl+A` (start of line) and `Ctrl+E` (end of line) shortcuts.
- **Emergency interrupt (Ctrl-Break)** — sending `Ctrl+B` (0x02) interrupts the running Lua code (main script, user tasks, callbacks, `sys.delay`) without rebooting the microcontroller, then runs `task.stopAll()` and `task.removeUserTasks()`: unprotected system tasks (servers, listeners...) are stopped and user tasks are deleted. Protect a service with `task.protect(name)` to keep it running; the IDE is protected by default. See [`task`](docs/task.md).

## Trace Mode and Error Handling (`break_error`)

### 1. The trace system (`sys.trace`)

Lets you finely control the verbosity of messages emitted on the console through several trace levels:

- **Available levels** (`sys.TL`): `OFF` (0), `FATAL` (1), `ERROR` (2), `WARN` (3), `INFO` (4), `USER` (5), `DEBUG` (6), `VERBOSE` (7).
- **Configuration:**
  ```lua
  sys.setTrace(sys.TL.DEBUG) -- change the active level
  print(sys.getTraceStr())   -- returns "DEBUG"
  ```
- **Usage in scripts:**
  ```lua
  sys.trace(sys.TL.WARN, "Warning: high temperature")
  ```

### 2. Error handling (`sys.setBreakError`)

The system lets you switch how the C++ APIs behave when a runtime error occurs:

- **Non-blocking mode** (`sys.setBreakError(false)`) — the default at boot; API functions return a pair (`false, "error message"`) without interrupting the script.
- **Interrupt / strict mode** (`sys.setBreakError(true)`) — any error raised by an API immediately halts execution (`luaL_error`) and is shown with an `[API]` prefix.

## Developer Convenience Features

ECBSpeed bundles a set of tools designed to speed up embedded prototyping:

- **Structured output (`print`)** — `print()` automatically inspects Lua tables recursively (with cycle detection and a depth limit of 8 levels). Passing `"nocr"` as the last argument skips the trailing newline.
- **Autoload and modularity (`require`)** — `require("my_module")` looks up and automatically loads scripts from the mounted filesystems (e.g. `/my_module.lua` or `/folder/script.lua`).
- **Embedded text editor (`fs.edit`)** — edit a text file or script directly from the serial terminal:
  ```lua
  fs.edit("/config.lua")
  ```
- **Web IDE & WebDAV** — through the `ide` and `webdav` modules, the microcontroller can serve a web editing interface (WebEdit) with a real-time console over WebSocket, or expose its folders as a network drive mountable from your PC.

## The Web IDE

From live file management to interactive debugging, here are the key strengths of the embedded web IDE:

### 1. Embedded development with no toolchain requirements

- **Client-agnostic** — no compiler, toolchain (GCC/ESP-IDF), or USB driver to install on the computer. A plain web browser is enough.
- **Hot (OTA) updates** — edit, save, and run Lua scripts in real time on the board over Wi-Fi.
- **Cross-platform access** — usable from any OS (Windows, macOS, Linux, tablet) connected to the local network.

### 2. Full-featured, ergonomic code editor

- **Versatile syntax highlighting** — native support for Lua, HTML, CSS, and JavaScript with dynamic syntax detection.
- **Assisted input** — keyword and module-function autocompletion, with interactive tooltips for parameter signatures.
- **Standard keyboard shortcuts** — support for the usual combinations (`Ctrl+S` save, `Ctrl+R` run, `Ctrl+F` find/replace, `Ctrl+N` new file).
- **Visual comfort** — toggling between light and dark themes, with exact cursor-position memory per file.

### 3. Full-featured file manager (Explorer)

- **Multi-filesystem support** — a unified tree handling both internal flash storage (LittleFS) and external SD cards (`/sd`).
- **Advanced file operations** — create, delete, rename, duplicate, move, and import/export documents.
- **Media handling** — built-in preview for images (`.png`, `.jpg`, `.svg`, etc.).
- **Visual indicators** — immediate detection of unsaved, modified files.

### 4. Live console and real-time debugging

- **Reactive WebSocket stream** — instant, continuous delivery of `print()` output and system logs without HTTP request overhead.
- **Priority control channel** — a dedicated break/stop button on an independent WebSocket channel to interrupt a stuck script (same as Ctrl-Break: it also stops the user tasks and the unprotected system tasks).
- **Direct execution console** — run Lua command lines on the fly.
- **Trace-level menu** — dynamically adjust the trace level (`sys.setTrace`) from 0 (Off) to 6 (Verbose).

### 5. System monitoring & built-in documentation

- **Status dashboard** — a detailed, real-time view of:
  - **Network** — Wi-Fi status, IP address, MAC address, and signal quality (RSSI).
  - **Storage** — total, used, and free space on each mount point.
  - **Memory** — heap status (free, minimum free, total size).
  - **System** — chip model, cores, CPU frequency, flash size, and uptime.
- **Tasks tab** — a live view of the scheduler (system and user tasks, state, interval, average and peak run time) with a context menu to stop, start or remove a task, stop all tasks, remove all user tasks, protect/unprotect a system task, and show or hide idle tasks.
- **Built-in help and documentation** (Help tab) — a module help search engine accessible directly in the interface without interrupting the running script.

### 6. Software architecture optimized for microcontrollers

- **Chunked streaming (`sendLarge`)** — the web page is sent in fragments to avoid large contiguous heap allocations and prevent the server from crashing.
- **Small memory footprint** — web assets (HTML/CSS/JS) are stored directly in flash memory as literals.
- **Execution isolation** — the HTTP server and the WebSocket loop are kept separate to keep the microcontroller stable during debugging.

## Notes & Tips

- **Board differences matter.** Peripheral availability, pin defaults, and radio features (Bluetooth, ESP-NOW) vary by board — check the board table above before assuming a script is fully portable.
- **Board-specific pins.** Default pins for the display/touch modules match the CYD wiring; override them explicitly on other boards.
- Each module has its own dedicated reference page with full function signatures, return values, and examples.