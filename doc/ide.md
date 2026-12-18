# IDE — Web-based code editor, file manager, and live console
# Lua Module Guide

Web-based code editor, file manager, and live console for ECBSpeed. The IDE runs entirely on the board and is accessed from any browser on the same network.

## Overview

`ide.start()` starts two servers:

- **HTTP server** on port `8080` (default) — serves the IDE web page and its REST API.
- **WebSocket server** on port `8081` (default) — pushes console output live and receives control messages (like the Stop button).

Once started, open `http://<board-ip>:8080/ide` in your browser. You get:

- A **file explorer** (browse, create, rename, move, delete, import, export).
- A **multi-tab editor** with syntax highlighting for Lua / JS / HTML, autocomplete for module keywords, and signature tooltips for parameters.
- A **live console** with a Lua command prompt, a **Help** tab, a **Status** tab and a **Tasks** tab (live view of the task scheduler).
- **Run / Stop** controls, plus toggles for `sys.setBreakError` and `sys.setTrace`.

The firmware must call `processIde()` regularly in its main loop (usually automatic) for HTTP requests and console streaming to be served.

---

## Using the IDE from the browser

### Opening the IDE

After `ide.start()`, the board prints its server ports to the console. Point your browser at:

```
http://<board-ip>:8080/ide
```

`http://<board-ip>:8080/` also works — it redirects to `/ide`.

### File explorer (left panel)

- **Click a folder** to expand/collapse it.
- **Click a file** to open it in a new tab.
- **Right-click** any item for a context menu: `Rename`, `Duplicate`, `Move`, `Export`, `Delete`.
- **Drag and drop** a file onto a folder to move it. Drop onto the empty tree area to move it back to `/`.
- **Hover a file** to reveal inline icons: `⭳` (export) and `🗑` (delete).
- **Mount points** (e.g. an SD card mounted at `/sd`) appear as folders with a `💾` icon and cannot be dragged or deleted.

### Editor (main panel)

- **Tabs**: click a tab to switch; the `✕` closes it; right-click for `Close` / `Close Others` / `Close All`.
- **Modified files** show a yellow dot next to the tab name.
- **Cursor positions are remembered per file** (stored in browser localStorage).
- **Autocomplete** appears automatically while typing Lua code that matches a module keyword or Lua builtin.
- **Signature tooltips** appear when your cursor is inside an unfinished call like `gpio.mode(` — the current parameter is highlighted.
- **Keyboard shortcuts**:
  - `Ctrl+S` — Save
  - `Ctrl+R` — Run
  - `Ctrl+B` — Stop (break)
  - `Ctrl+N` — New file
  - `Ctrl+F` — Find / Replace
  - `Ctrl+H` — Find / Replace (focus replace field)
  - `F3` — Find next

### Find / Replace bar

- `Find` field, `Aa` case-sensitivity toggle, `↓ (F3)` next.
- `Replace` field, `Replace` (one), `All` (replace all).
- `Line #` field + `Goto` button to jump to a specific line.

### Console panel

- **Console** tab: live output from `print()`, `trace()`, and errors; plus a `>` prompt for entering Lua commands directly (up-arrow recalls history).
- **Help** tab: clickable list of modules; clicking one shows its full help. Use `← back to help` to return.
- **Tasks** tab: live table of the scheduler (see [Tasks tab](#tasks-tab) below).
- **Toolbar buttons**:
  - `⬇` / `➡` — Dock the console at the bottom or right.
  - `⊗` — Toggle `sys.setBreakError` (stop on error).
  - `▤` — Toggle `sys.setTrace` (enable `trace()` output).
  - `⌫` — Clear the console.
  - `✕` — Collapse the console (a "Show console ▲" bar appears).

### Tasks tab

The **Tasks** tab shows the same table as `task.showAll()` (see [`task`](task.md)), refreshed automatically every 1.5 seconds while the tab is visible.

| Column | Meaning |
|---|---|
| `ID` | Task ID |
| `Type` | `user` or `system` (with a 🔒 when the system task is protected) |
| `Name` | `module.process` for system tasks, the code string or `function()` for user tasks |
| `State` | `running`; `idle` for a system task whose module is not started; `stopped` for a user task paused by `task.stop()` / `task.stopAll()` / `task.stopUserTasks()` or created with `task.add(..., false)` (idle and stopped rows are greyed out) |
| `Delay` | Task interval, or `every loop` |
| `Avg` / `Max` / `Runs` | Average run time, longest run, number of runs |

Unlike `task.showAll()`, the tab does **not** reset the `Max` peak values.

**Columns are hidden progressively when the console panel gets narrow** (for example when it is docked on the right): `Runs` first, then `Max`, `Avg`, `Delay`, `State` and `Type`. `ID` and `Name` are always shown.

**Right-click** opens a context menu:

- *On a task row:*
  - `Stop task #id` / `Stop system task (name)` — stops the task without removing it (same as `task.stop(id)` / `task.stop("name")`). A **user** task is paused; a **system** task has its module stopped, and the entry is greyed out when it is protected. Only offered for active tasks.
  - `Start task #id` — for a stopped **user** task (same as `task.start(id)`). System tasks restart with their module.
  - `Remove task #id` — for a **user** task, deletes it (same as `task.remove(id)`). System tasks cannot be removed.
  - `Protect` / `Unprotect` — for a **system** task, toggles its protection (same as `task.protect(name)` / `task.unprotect(name)`).
- *Anywhere in the tab:*
  - `Stop all (pause user tasks, stop unprotected system tasks)` — same as `task.stopAll()`.
  - `Remove user tasks` — same as `task.removeUserTasks()`.
  - `Stop all + remove user tasks (Ctrl-Break)` — same as `task.stopAll()` followed by `task.removeUserTasks()`, i.e. what Ctrl-Break does.
  - `Show idle tasks` — shows or hides the idle system tasks (checked = shown). The choice is remembered in the browser. Stopped user tasks are always shown.

The list is not refreshed while the menu is open, so the row you clicked does not move. An error (for example stopping a protected task) is displayed in a message box.

The IDE never stops its own task: the `ide` system task is skipped by `Stop all` and `Stop all + remove user tasks` and cannot be stopped from the Tasks tab, even when unprotected. Use `ide.stop()` (or `task.stop("ide")` after `task.unprotect("ide")`) from the serial console to stop it.

### Toolbar

- `+ File` / `+ Folder` — Create a new file or folder.
- `Save` / `Save As` — Save the current file.
- `Delete` — Delete the current file.
- `Find` — Toggle the find/replace bar.
- `Run` — Save (if modified) and execute the current Lua file. A file with a syntax error is not run; the error is shown in the console.
- `Hidden` checkbox (Explorer header) — show files and folders whose name starts with a dot (hidden by default, like Linux). The choice is remembered by the browser.
- **Syntax check on save** — saving a `.lua` file checks that it compiles. On a syntax error the error is shown in the console and the IDE asks for confirmation (**Save anyway**); if you decline, nothing is written. `Run` never runs a file with a syntax error.
- `Stop` — Send a **Ctrl-Break** to the board (works even if a script is blocking an HTTP request, thanks to the WebSocket). The running Lua code is interrupted **and** `task.stopAll()` followed by `task.removeUserTasks()` is executed: all unprotected system tasks are stopped and all user tasks are deleted. See [Ctrl-Break](task.md#ctrl-break). The `ide` task is protected by default, so the IDE stays available.
- `Import` — Upload one or more files from your PC to the board.
- `Export` — Download the current file.
- `Light theme` — Switch between dark and light themes.

### Server-side API (for reference)

The IDE exposes a small REST API under `/ide/api/`. It's used by the web frontend; you normally don't call it directly, but it's useful to know:

| Endpoint | Method | Purpose |
|---|---|---|
| `/ide/api/list?path=/[&hidden=1]` | GET | List directory contents (JSON). Names starting with `.` are omitted unless `hidden=1` |
| `/ide/api/read?path=/file` | GET | Read a file (add `&download=1` for attachment) |
| `/ide/api/write` | POST | Write a file (`path`, `content`). For `.lua` files the syntax is checked first: if it does not compile and `force=1` is not given, nothing is written and the status is `409` with the Lua error. With `force=1` the file is saved and the response is `WARNING: <message>` |
| `/ide/api/remove?path=/file` | DELETE | Delete file or empty folder |
| `/ide/api/mkdir` | POST | Create a folder (`path`) |
| `/ide/api/run?path=/file.lua` | GET | Execute a Lua script. The syntax is checked first: on error the script is **not** run and the status is `422` |
| `/ide/api/exec` | POST | Execute a Lua snippet (`code`) |
| `/ide/api/upload?path=/dest` | POST | Multipart file upload |
| `/ide/api/console` | GET | (Legacy) Poll console logs |
| `/ide/api/keywords` | GET | JSON list of `module.method(params)` signatures |
| `/ide/api/help?q=name` | GET | Help text — title list, module name, or keyword search |
| `/ide/api/tasks` | GET | Snapshot of all tasks (JSON: `id`, `name`, `type`, `delay`, `active`, `protected`, `avg`, `max`, `runs`) |
| `/ide/api/tasks/remove?id=N` | POST | Same as `task.remove(id)` (user task only; a system task is refused) |
| `/ide/api/tasks/stop?id=N` | POST | Same as `task.stop(id)` (user task: pause; system task: stop it if unprotected; the `ide` task is refused) |
| `/ide/api/tasks/start?id=N` | POST | Same as `task.start(id)` (user task only) |
| `/ide/api/tasks/stopAll` | POST | Same as `task.stopAll()` (the `ide` task is skipped) |
| `/ide/api/tasks/removeUser` | POST | Same as `task.removeUserTasks()` |
| `/ide/api/tasks/removeAll` | POST | `task.stopAll()` + `task.removeUserTasks()`, same as Ctrl-Break (the `ide` task is skipped) |
| `/ide/api/tasks/protect?id=N&value=0\|1` | POST | Protect (`1`) or unprotect (`0`) a system task |
| `/ide/api/move` | POST | Move/rename a file or folder (`from`, `to`), binary-safe, also across volumes |
| `/ide/api/copy` | POST | Copy a file or folder (`from`, `to`), binary-safe |
| `/ide/api/wstoken` | GET | Token required to open the console WebSocket |

**Security of the API:**

- Every `/ide/api/*` request except `read` must carry the header `X-ECB-IDE: 1` (the IDE page adds it automatically). Requests without it are refused with `403`. This blocks cross-site requests (CSRF): a web page from another site cannot add this header.
- When a password is set (`ide.start(port, password)`), every request requires HTTP Basic authentication (user `admin`).
- The WebSocket only accepts clients that connect with `?token=<token>`, the token being returned by `/ide/api/wstoken`. A new token is generated at each `ide.start()`.

---

## `ide.start([port], [password])`

Starts the IDE HTTP server and its WebSocket companion.

- `port` (integer, optional): HTTP port. Default `8080`. The WebSocket server uses `port + 1`.
- `password` (string, optional): protects the IDE. The browser asks for a login: user `admin` and this password. Without a password, anyone on the network can read/write files and run Lua code on the board (a warning is printed).

```lua
ide.start()                  -- HTTP on 8080, WS on 8081, no password
ide.start(80)                -- HTTP on 80, WS on 81
ide.start(8080, "s3cret")    -- password protected (user "admin")
```

**Returns:** `true` on success.

Calling `ide.start()` again while started updates the password, generates a new WebSocket token (connected consoles reconnect automatically) and, if the port changed, restarts the servers on the new port.

> HTTP Basic authentication is **not encrypted**: the password travels in clear (base64) on the network. Use it on a trusted network.

---

## `ide.stop()`

Stops both the HTTP and WebSocket servers, freeing their resources.

```lua
ide.stop()
```

**Returns:** `true` on success.

---

## `ide.status()`

Returns a table describing the current IDE state.

```lua
local s = ide.status()
print(s.running, s.port, s.wsPort)
```

Fields:

| Field    | Type    | Description                          |
|----------|---------|--------------------------------------|
| `running`| boolean | `true` if the IDE is started         |
| `port`   | integer | HTTP port (default 8080)             |
| `wsPort` | integer | WebSocket port (default `port + 1`)  |
| `passwordProtected` | boolean | `true` if a password was given to `ide.start()` |

**Returns:** a table.

---

## `ide.printConsole(message)`

Appends a message directly to the console stream sent to connected browser clients.

```lua
ide.printConsole("Rebooting in 3 seconds...")
```

**Returns:** `true` on success.

This is equivalent to `print()` (which also feeds the same console stream), but a plain string with no formatting is more efficient.

---

## Full Example

```lua
-- Start the IDE once the network is up
wifi.connect("MySSID", "MyPassword")

ide.start(8080)
print("IDE available at http://" .. wifi.ip() .. ":8080/ide")
print("My MAC: " .. espnow.mac())

-- A tiny periodic task so the console shows activity in the IDE
sys.addTask(function()
    trace("tick")   -- visible only if the Trace button is on
end, 5000)
```

## Notes & Tips

- **Open the IDE at `/ide`, not `/`.** The root path redirects to `/ide`, but using the direct URL avoids an extra round trip.
- **WebSocket is independent of HTTP.** The Stop button sends `"break"` over the WebSocket, so it works even when a Lua script is blocking an HTTP request (e.g. a long `run`). The firmware raises a Ctrl-Break request (the same one as `Ctrl+B` on the serial console), which interrupts the Lua code through its debug hook and then runs `task.stopAll()` and `task.removeUserTasks()`.
- **Rename, move and duplicate are done on the board.** Binary files (images...) are copied byte for byte and are no longer corrupted.
- **Console output is buffered and pushed live.** New output accumulated between firmware ticks is sent to every authenticated client, and the buffer is cleared afterwards. Opening a second browser tab shows the same live stream from that point on.
- **`processIde()` must be called from the main loop.** If the IDE page loads but the console never updates, or requests hang, this is the first thing to check.
- **Firmware during long scripts.** While a Lua script runs, HTTP handlers may be blocked. The WebSocket still works, so you can watch console output and use Stop even mid-execution.
- **Firmware uses chunked send for large pages.** The HTML/CSS/JS pages are several dozen KB each and are streamed to the browser in 512-byte blocks to avoid heap fragmentation issues. You don't need to do anything for this — it's transparent.
- **File editing is text-only in the browser.** Binary files (images) are previewed, not editable.
- **Autocomplete and signature hints are Lua-only.** JS and HTML files get syntax highlighting but no completion.
- **The theme, cursor positions, layout (console dock, sidebar width) are saved in the browser's localStorage.** They follow the browser, not the board.
- **Mount points appear as folders.** An SD card mounted at `/sd` shows in the tree at that path with a `💾` icon; you can browse it but not drag it.
- **Imports use multipart upload.** Files arrive in chunks and are written straight to the target filesystem — no full-file buffering. Large imports are fine as long as there is space and the request timeout is generous.
- **Exports use the `download=1` flag** so the browser saves the file instead of displaying it. The IDE triggers it via a hidden `<a download>`, avoiding Chrome's "insecure download blocked" warning.
- **The IDE consumes RAM and sockets.** Each HTTP/WebSocket client uses some heap. If you have memory pressure (heavy Lua, ESP-NOW traffic), stop the IDE when you don't need it.
- **Port choice.** `8080`/`8081` are convenient defaults. If those ports conflict with another service on your network, pass a different value — for example `ide.start(9090)` gives HTTP on 9090 and WebSocket on 9091.
- **Stop is not a hard kill.** The break request flags the Lua interpreter at its next debug-hook checkpoint. It also interrupts `sys.delay()`, user tasks and the callbacks called by system tasks. A script stuck in a long native (C) call that does not return to Lua will not stop until the call returns.
- **Stop also stops your services.** Because Stop runs `task.stopAll()` and `task.removeUserTasks()`, an `httpd`, `mqtt`, `udp`, `webdav`... service started by your script is stopped too, unless you protected it with `task.protect("httpd")`.