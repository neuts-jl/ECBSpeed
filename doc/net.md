# NET — Network & Internet Utilities
# Lua Module Guide

The `net` module bundles the everyday network operations a script needs once Wi-Fi is connected: ICMP ping, HTTP(S) GET/POST, hostname resolution, raw UDP send, and NTP time sync.

## Overview

Every function in this module requires Wi-Fi to already be connected (`wifi.connect(...)` / `wifi.isConnected()`), except `net.resolve()` and `net.send()`, which don't explicitly check connection state themselves. There are no objects here — just plain functions.

## API Reference

### `net.ping(host, [count])`

Pings a host and prints the results to the console (like a typical command-line `ping`), including per-reply lines and a final statistics summary.

- `host` (string): hostname or IP address.
- `count` (integer, optional): number of ICMP echo requests to send. Default `4`.

**Returns:** `true` if at least one reply was received, or `false, "message"` on failure — either `"Wi-Fi not connected"`, `"Could not resolve host <host>"`, or `"Ping failed (100% loss)"`.

```lua
net.ping("8.8.8.8")
net.ping("example.com", 8)
```

---

### `net.pings(host, [count])`

Same as `net.ping()`, but silent — no console output — and returns the statistics as a Lua table instead.

- `host` (string): hostname or IP address.
- `count` (integer, optional): number of ICMP echo requests to send. Default `4`.

**Returns:** `true, stats` on success (at least one reply received), or `false, "message"` on failure (`"Wi-Fi not connected"` or `"Ping failed or host unreachable"`). `stats` is a table with:

| Field | Type | Description |
|---|---|---|
| `host` | string | the hostname passed in |
| `ip` | string | resolved IP address |
| `sent` | integer | requests sent |
| `received` | integer | replies received |
| `lost` | integer | `sent - received` |
| `loss` | integer | packet loss percentage (0–100) |
| `avgTime` | integer | average round-trip time in ms (0 if no replies) |
| `success` | boolean | always `true` when this table is returned |

```lua
local ok, stats = net.pings("example.com", 5)
if ok then
    print(string.format("%s: %d%% loss, avg %dms", stats.ip, stats.loss, stats.avgTime))
end
```

---

### `net.wget(url, [filepath])`

Performs an HTTP(S) GET request. If `filepath` is given, the response body is streamed straight to a file on the mounted filesystem instead of being held in RAM; otherwise it's returned as a string.

- `url` (string): full HTTP or HTTPS URL.
- `filepath` (string, optional): destination path to save the response body to.

**Returns:**
- Without `filepath`: `true, body_string` on success.
- With `filepath`: `true, bytes_written` on success.
- On failure: `false, "message"` — `"Wi-Fi not connected"`, an HTTP client error, `"HTTP Error code: <n>"` for non-200 responses, or a filesystem error (`"Destination filesystem not found for path '<path>'"`, `"Cannot open target file '<path>' for writing"`).

```lua
local ok, body = net.wget("http://example.com/status")

local ok2, bytes = net.wget("http://example.com/firmware.bin", "/update.bin")
```

---

### `net.get(url)`

Performs an HTTP(S) GET and returns the response body as a string. This is the same underlying implementation as `net.wget()` without a destination file.

- `url` (string): full HTTP or HTTPS URL.

**Returns:** `true, body_string` on success, or `false, "message"` on failure (same failure modes as `net.wget()`).

```lua
local ok, body = net.get("http://example.com/api/status")
if ok then print(body) end
```

---

### `net.post(url, payload, [type])`

Performs an HTTP(S) POST request with a body.

- `url` (string): full HTTP or HTTPS URL.
- `payload` (string): request body to send.
- `type` (string, optional): value of the `Content-Type` header. Default `"text/plain"`.

**Returns:** `true, response_body, http_code` on success (the server responded, whatever the status code), or `false, "POST request failed"` if the request itself couldn't be sent (e.g. connection error), or `false, "Wi-Fi not connected"`.

```lua
local ok, resp, code = net.post("http://example.com/api/data", '{"temp":21.5}', "application/json")
if ok then
    print("HTTP " .. code .. ": " .. resp)
end
```

---

### `net.resolve(hostname)`

Resolves a hostname to an IPv4 address string via DNS.

- `hostname` (string): hostname to resolve.

**Returns:** `true, ip_string` on success, or `false, "Unable to resolve hostname"` on failure.

```lua
local ok, ip = net.resolve("example.com")
```

---

### `net.send(ip, port, data)`

Sends a single UDP packet. Fire-and-forget — no response is read back.

- `ip` (string): destination IPv4 address.
- `port` (integer): destination UDP port.
- `data` (string): payload to send.

**Returns:** `true` on success, or `false, "Failed to send UDP packet"` on failure.

```lua
net.send("192.168.1.255", 4210, "PING")
```

---

### `net.time([ntp_server])`

Synchronizes the device's internal clock via NTP and returns the current Unix timestamp.

- `ntp_server` (string, optional): NTP server hostname. Default `"pool.ntp.org"`.

**Returns:** `true, unix_timestamp` on success, or `false, "NTP synchronization timeout"` if no reply was received within ~5 seconds.

```lua
local ok, ts = net.time()
if ok then
    print("Current Unix time: " .. ts)
end
```

## Full Example

```lua
if not wifi.isConnected() then
    print("Connect to Wi-Fi first")
    return
end

-- Quick reachability check
local ok, stats = net.pings("8.8.8.8", 3)
if ok then
    print(string.format("Internet OK (%d%% loss, avg %dms)", stats.loss, stats.avgTime))
end

-- Fetch remote data
local ok2, body = net.get("http://example.com/api/config")
if ok2 then
    print("Config: " .. body)
end

-- Sync clock
local ok3, ts = net.time()
if ok3 then
    print("Synced time: " .. ts)
end
```

## Notes & Tips

- **Wi-Fi must be connected first** for `ping`, `pings`, `wget`, `get`, and `post` — they all check and return `false, "Wi-Fi not connected"` otherwise. `resolve` and `send` don't perform this check themselves.
- **`net.get()` is literally `net.wget()`** under the hood — passing a second `filepath` argument to `net.get()` works too, even though the help text only documents the URL argument on `get`. Prefer `net.wget()` when you want that behavior to be explicit.
- **Streaming downloads.** When `net.wget(url, filepath)` is used, the response is written to the file in 512-byte chunks as it arrives rather than buffered fully in RAM — use this form for anything larger than a small API response.
- **`net.pings()` is the scriptable counterpart to `net.ping()`.** Use `ping` for interactive/console diagnostics, `pings` when you want to branch on the result in code.
- **NTP sync can take a few seconds.** `net.time()` polls for up to ~5 seconds (10 retries, 500 ms apart) before giving up.
- **UDP `send` is fire-and-forget.** There's no corresponding `net.receive()` in this module — build a listener in your own protocol code if you need to receive UDP.
