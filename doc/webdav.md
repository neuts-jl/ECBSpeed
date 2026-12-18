# WebDAV Module — File partage
# Lua Module Guide

The `webdav` module lets your ECBSpeed device expose its filesystem (LittleFS) over the network using the WebDAV protocol, so you can browse, upload, and edit files directly from your computer's file manager — no cables, no extra software.

> ⚠️ **No authentication.** This module currently has no access control. Anyone on the same network can read and write files on the device. Do not use it on untrusted or public networks, and don't store sensitive files while the server is running.

## Implementation notes

The module works the same on **ESP32 and RP2040 (Pico W / Pico 2 W)**. It uses its own small WebDAV engine (`ecbspeed_webdav_server.cpp`), with no third-party library, built on `WiFiServer` / `WiFiClient` and the mounted filesystems (so an SD card mounted under `/sd` is also visible).

- **Methods:** `OPTIONS`, `PROPFIND`, `PROPPATCH` (neutral answer, properties are not stored), `GET`, `HEAD`, `PUT` (with `Content-Length` or chunked), `DELETE` (recursive), `MKCOL`, `COPY`, `MOVE`.
- **Locks are fake.** `LOCK` returns a made-up token and `UNLOCK` accepts it, but nothing is actually locked. This is what Windows and macOS need to mount the share read/write. Two clients can still overwrite the same file.
- **One request at a time**, executed while the scheduler runs the `webdav` task. No `Range` requests.
- Hidden files (names starting with `.`) are **not** hidden here: a client sees every file, including `/.wifi.cfg`.

---

## API Reference

| Function | Description |
|---|---|
| `webdav.start([port])` | Starts the WebDAV server. `port` is optional (default `80`). |
| `webdav.stop()` | Stops the WebDAV server. |
| `webdav.showStatus()` | Prints a formatted status block to the console. |
| `webdav.status()` | Returns `(ok, table)` with `running`, `port`, and `ip` fields. |
| `webdav.isrunning()` | Returns `true`/`false`. |

All functions return a success/error result following the standard ECBSpeed Lua convention (`ok, err = webdav.xxx()`).

**Requirement:** the device must already be connected to WiFi (station mode) or have an active Access Point before calling `webdav.start()` — otherwise it returns an error (`"Network not connected."`).

---

## Quick Start

```lua
-- Start the WebDAV server on the default port (80)
local ok, err = webdav.start()
if not ok then
    print("Failed to start WebDAV: " .. tostring(err))
else
    print("WebDAV server started")
end
```

Then connect from your computer using the device's IP address (see [Finding the Device's IP](#finding-the-devices-ip) below).

---

## Examples

### 1. Start on a custom port

```lua
local ok, err = webdav.start(8080)
if ok then
    print("WebDAV running on port 8080")
else
    print("Error: " .. tostring(err))
end
```

### 2. Check status and print details

```lua
webdav.showStatus()
-- Console output:
-- --- WEBDAV STATUS ---------------------------------------------------
--   State:      RUNNING
--   Port:       80
--   URL:        http://192.168.1.50:80/
-- -----------------------------------------------------------------------
```

### 3. Read status programmatically

```lua
local ok, status = webdav.status()
if ok then
    print("Running: " .. tostring(status.running))
    print("Port:    " .. tostring(status.port))
    print("IP:      " .. tostring(status.ip))
end
```

### 4. Guard other logic with `isrunning()`

```lua
if webdav.isrunning() then
    print("WebDAV already active, skipping start")
else
    webdav.start()
end
```

### 5. Stop the server

```lua
webdav.stop()
print("WebDAV server stopped")
```

### 6. Full startup routine (e.g. in your device's `setup` script)

```lua
-- Wait until WiFi is connected, then expose the filesystem over WebDAV
if wifi.isConnected() then
    local ok, err = webdav.start(80)
    if ok then
        webdav.showStatus()
    else
        print("WebDAV start failed: " .. tostring(err))
    end
end
```
*(Adjust the WiFi check to whatever connectivity API your firmware actually provides — shown here for illustration.)*

---

## Connecting from a Computer

### Finding the Device's IP

Run this in the Lua console:

```lua
webdav.showStatus()
```

or:

```lua
local ok, status = webdav.status()
print(status.ip, status.port)
```

### Windows

**Option A — Add a network location**
1. Open **File Explorer**
2. Right-click **This PC** → **Add a network location**
3. Enter the address: `http://<device-ip>:<port>/`

**Option B — Map network drive**
1. File Explorer → right-click **This PC** → **Map network drive...**
2. Folder: `\\<device-ip>@<port>\`

> Windows' built-in WebDAV client (WebClient service) can be picky with non-standard ports. If it refuses to connect, check that the **WebClient** service is running (`services.msc`), or try port `80`.

### macOS

1. Finder → **Go** → **Connect to Server** (⌘K)
2. Enter: `http://<device-ip>:<port>/`
3. Click **Connect**

### Linux

Using `davfs2`:
```bash
sudo apt install davfs2
sudo mount -t davfs http://<device-ip>:<port>/ /mnt/mydav
```
When prompted for credentials, just press Enter (no authentication is configured).

Or browse directly in a file manager (Nautilus, Dolphin, etc.) using the address:
```
dav://<device-ip>:<port>/
```

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| `webdav.start()` returns `"Network not connected."` | Device isn't connected to WiFi/AP yet | Connect to WiFi first, then call `webdav.start()` |
| Can't connect from Windows | WebClient service picky with port | Try port 80, or ensure the WebClient service is running |
| Files not visible from the client | LittleFS not mounted / no files on it | Confirm the filesystem is initialized on the device |
| Connection drops during large file transfer | Wi-Fi bandwidth limits on embedded devices | Expected — ESP32 WebDAV is best suited for small files (docs, configs, small images), not video or large bulk transfers |

---

## Security Notes

- There is currently **no authentication** — anyone with network access to the device can read/write its files.
- Recommended mitigations until authentication is added:
  - Only run `webdav.start()` on trusted, private networks.
  - Call `webdav.stop()` when file access is no longer needed.
  - Avoid storing sensitive data on the exposed filesystem while the server is active.
