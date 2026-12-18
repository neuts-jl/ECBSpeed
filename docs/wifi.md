# WIFI — Wi-Fi and network management
# Lua Module Guide

Connect to a Wi-Fi network, scan for nearby networks, or run as an Access
Point. Built on the `WiFi` object provided by each core's Arduino API
(`arduino-esp32` on ESP32, `arduino-pico` on RP2040/RP2350) — the Lua-facing
API is the same on both, only one internal detail (security/auth type names)
differs between platforms.

## `wifi.connect(ssid [, password [, timeout_s]])`

Connects to a Wi-Fi network in station mode. Blocks until connected, until the connection is judged failed, or until `timeout_s` seconds have elapsed.

- `ssid` (string): network name.
- `password` (string, optional): WPA/WPA2 password. Omit it, or pass an empty string, for an open network.
- `timeout_s` (integer, optional): maximum wait in seconds. Default `30`; values are clamped to the range `5`–`120`.

```lua
local ok, err = wifi.connect("myssid", "mypassword")
if not ok then
    print("Wi-Fi connect failed:", err)
end

wifi.connect("myssid", "mypassword", 60)   -- wait up to 60 s
```

**Mesh networks / several access points.** Before connecting, the module scans and, if several access points share the same SSID, it targets the one with the best signal (RSSI) on its own channel. If the SSID is not seen in the scan (hidden network, wrong name, unsupported channel), a warning listing the networks seen is traced and the connection is attempted anyway.

**Early failure.** If the access point keeps answering "SSID not found" or "authentication refused" for about 5 seconds, the call gives up without waiting for the full timeout.

**Blocking behavior.** The call polls the connection every 500 ms using the system delay, which lets the RTOS (and the watchdog) breathe on ESP32. It still occupies the Lua script that called it: nothing else in that script runs until it returns.

**Returns:** `true` on success, or `false, "Connection failed: <reason>"`. Typical reasons:

| Reason | Meaning |
|---|---|
| `SSID not found` / `access point not found` | the network is out of range or the name is wrong |
| `authentication/association refused (wrong password or security mode?)` | bad password or unsupported security mode |
| `connection lost` | the link dropped during the attempt |
| `disconnected (no answer, or no IP from DHCP)` | associated but no IP address obtained |
| `associated but no IP address (DHCP)` | same, reported by the Pico (CYW43) chip |
| `association failed` | the access point refused the association (Pico) |
| `timeout` / `timeout (no answer from access point)` | nothing worked before `timeout_s` elapsed |

---

## `wifi.disconnect()`

Disconnects from the current network (also clears saved STA config, per
`WiFi.disconnect(true)`).

```lua
wifi.disconnect()
```

**Returns:** `true` (always succeeds).

---

## `wifi.scan()`

Scans for nearby networks and returns them as a table. Fails if currently
connected (disconnect first). Puts the radio in station mode and waits
~100 ms before scanning.

```lua
local ok, networks = wifi.scan()
if ok then
    for _, net in ipairs(networks) do
        print(net.ssid, net.rssi, net.channel, net.auth)
    end
end
```

Each entry: `{ ssid, rssi, channel, auth }` — `auth` is a short label like
`"Open"`, `"WPA2"`, etc. (see the platform note under `wifi.showScan()`
below for exactly which labels can appear on which board).

**Returns:** `true, table` on success, or `false, "reason"` (`"Wi-Fi is
connected"` or `"Wi-Fi scan failed"`).

---

## `wifi.showScan()`

Same scan as `wifi.scan()`, but prints a formatted table straight to the
console instead of returning Lua data — handy from the REPL.

```lua
wifi.showScan()
```

```
--- WIFI SCAN [3 Found] ------------------------------------------------
   1: HomeNetwork                  -45 dBm  Ch: 6  WPA2
   2: Neighbour5G                  -71 dBm  Ch:36  WPA2
   3: OpenCafe                     -80 dBm  Ch: 1  Open
--------------------------------------------------------------------
```

**Platform difference in the `auth`/security label:**

| Label | ESP32 | RP2040/RP2350 |
|---|---|---|
| `Open` | ✓ | ✓ |
| `WEP` | ✓ | ✓ |
| `WPA` | ✓ | ✓ (mapped from `ENC_TYPE_TKIP`) |
| `WPA2` | ✓ | ✓ (mapped from `ENC_TYPE_CCMP`) |
| `WPA/WPA2` (mixed mode) | ✓ | never reported (no distinct case on this platform) |
| `WPA3` | never reported as such — see `Protected` | never reported as such — see `Protected` |
| `Auto` | never reported | ✓ (`ENC_TYPE_AUTO`, RP2040-only case) |
| `Protected` | fallback for any other/unrecognized mode (incl. WPA3) | fallback for any other/unrecognized mode |

Don't branch your script logic on an exact label like `"WPA3"` — it's
never actually produced; anything not explicitly listed above (WPA3
included) comes back as the generic `"Protected"`.

**Returns:** `true` on success, or `false, "reason"` (same failure cases as
`wifi.scan()`).

---

## `wifi.status()`

Returns connection status and metadata as a table, without printing
anything.

```lua
local ok, info = wifi.status()
print(info.connected, info.ssid, info.ip, info.rssi, info.mac)
```

Fields: `connected` (boolean), `ssid` (string, `""` if disconnected), `ip`
(string, `"0.0.0.0"` if disconnected), `rssi` (integer, `0` if
disconnected), `mac` (string, always populated).

**Returns:** `true, table` (always succeeds — "not connected" is a value in
the table, not an error here, unlike `wifi.ip()` below).

---

## `wifi.showStatus()`

Same data as `wifi.status()`, printed to the console.

```lua
wifi.showStatus()
```

```
--- WIFI STATUS ------------------------------------------------------
  State:      CONNECTED
  SSID:       HomeNetwork
  IP Address: 192.168.1.42
  RSSI:       -45 dBm
  MAC:        AA:BB:CC:DD:EE:FF
--------------------------------------------------------------------
```

**Returns:** `true` (always succeeds).

---

## `wifi.isConnected()`

Quick boolean connectivity check, no table allocation.

```lua
if wifi.isConnected() then
    httpd.start(80)
end
```

**Returns:** boolean.

---

## `wifi.ip()`

Returns the local IP address — the only "status" function here that
actually fails if not connected, rather than returning a placeholder value.

```lua
local ok, ip = wifi.ip()
if ok then print("IP:", ip) end
```

**Returns:** `true, "a.b.c.d"` if connected, or `false, "Wi-Fi not connected"`.

---

## `wifi.ap(ssid [, password])`

Switches to Access Point mode (disconnecting from any current station
connection first) and starts broadcasting `ssid`.

```lua
wifi.ap("ECBSpeed-Setup", "12345678")
print("AP IP:", wifi.ip())  -- once connected as a client to it, or check WiFi.softAPIP() on-device
```

**Returns:** `true` on success, or `false, "Failed to start Access Point"`.

---

## `wifi.setSleep([enabled])`

Turns Wi-Fi power saving on (`true`) or off (`false`, faster response). The choice is remembered and re-applied at each `wifi.connect()`.

```lua
wifi.setSleep(false)
print(wifi.setSleep())   -- true, false
```

**Returns:** `true` on success. Without argument: `true, state` (`state` is `nil` if never chosen). A non-boolean argument raises an error.

---

## `wifi.hostname([name])`

Gets or sets the network name shown by the router. It is applied at the next `wifi.connect()`. Default: `ECBSpeed-<version>-<cpu>`.

- `name` (string, optional): 1 to 32 characters, letters, digits and `-` (not first or last).

```lua
wifi.hostname("linky-pico")
print(wifi.hostname())   -- true, linky-pico
```

**Returns:** `true` on success, or `false, "reason"` for an invalid name. Without argument: `true, current_name`.

---

## Full Example

```lua
local ok, err = wifi.connect("myssid", "mypassword")
if not ok then
    print("STA connect failed (", err, "), falling back to AP mode")
    wifi.ap("ECBSpeed-Setup")
end

wifi.showStatus()

if wifi.isConnected() or true then -- AP mode also counts as "network up" for httpd
    httpd.start(80)
end
```

## Notes & Tips

- **`wifi.connect()` blocks the calling script for up to `timeout_s`
  seconds** (30 s by default). There is no async variant: run it at startup,
  or lower `timeout_s` if you retry in a loop.
- **Mesh friendly.** With several access points sharing one SSID,
  `wifi.connect()` picks the strongest one automatically.
- **Scanning requires disconnecting first.** Both `wifi.scan()` and
  `wifi.showScan()` refuse to run while connected (`"Wi-Fi is connected"`) —
  this is standard Wi-Fi radio behavior (can't scan and stay associated at
  the same time on most chipsets), not a bug.
- **Don't rely on exact auth-mode label strings across boards** — see the
  table under `wifi.showScan()`. Check for `"Open"` specifically if that's
  all you care about; treat everything else as "some form of secured".
- **`wifi.ap()` disconnects any existing station connection** — you can't
  run STA and AP simultaneously through this module (even though the
  underlying `WIFI_AP_STA` mode exists and is recognized by `httpd.start()`'s
  connectivity check, this module never sets it itself).
