# HTTPD — Mini Web Server
# Lua Module Guide

A minimal HTTP/1.1 server: register route callbacks for GET/POST, or serve a
static directory from the filesystem. One request/response per TCP
connection (`Connection: close` — no keep-alive, no chunked transfer).

Cross-platform: this module has no `#if defined(...)` branches — it behaves
identically on ESP32 and RP2040/RP2350, built on `WiFiServer`/`WiFiClient`.

---

## `httpd.start([port])`

Starts the server. Requires an already-connected network (station **or**
access-point mode) — call `wifi.connect()` or `wifi.ap()` first.

- `port` (integer, optional): TCP port. Default `80`.

Calling this again while already started restarts the server on the new
port (the previous listener is closed first).

```lua
wifi.connect("myssid", "mypassword")
httpd.start(80)
```

**Returns:** `true` on success, or `false, "Network not connected."` if
neither station nor AP mode is currently active.

---

## `httpd.stop()`

Stops the server and closes the listening socket.

```lua
httpd.stop()
```

**Returns:** `true` on success (also `true` if already stopped).

---

## `httpd.root(path)`

Sets the directory served for any request that doesn't match a registered
route. Leading `/` is added automatically if missing; a trailing `/` is
stripped. Call with no valid string (or `nil`) to disable static serving.

```lua
httpd.root("/www")   -- serves /www/index.html for "/", /www/style.css for "/style.css", etc.
```

A request path ending in `/` is mapped to `index.html` inside that
directory. The `Content-Type` is derived from the file extension via the
shared `httpMimeTypeForPath()` helper (same MIME table used by the IDE's own
file server).

**Returns:** nothing.

---

## `httpd.get(path, callback)` / `httpd.post(path, callback)`

Registers a route callback for an exact path match (no wildcards, no path
parameters — `"/led/on"` matches only `"/led/on"`).

- `path` (string): exact request path, e.g. `"/led/on"`.
- `callback` (function): `function(req) ... end`, called with a table:
  - `req.method` — `"GET"` or `"POST"`
  - `req.path` — the request path (query string already stripped)
  - `req.body` — the raw request body as a string (empty for GET)

The callback must **return** one of:
- a plain string → sent as the body with `Content-Type: text/html; charset=utf-8`, status `200`
- a table `{ code = 200, type = "application/json", body = "{...}" }` → all three fields optional, defaulting to `200`, `text/html; charset=utf-8`, and `""`

```lua
gpio.mode(2, gpio.OUTPUT)
httpd.get("/led/on", function(req) gpio.write(2, 1) return "LED ON" end)
httpd.get("/led/off", function(req) gpio.write(2, 0) return "LED OFF" end)

httpd.post("/api/echo", function(req)
    return { code = 200, type = "application/json", body = req.body }
end)
```

If the callback raises a Lua error, the client receives `500 Internal
Server Error` with the error message as the body, and the route lookup
stops there (no fallback to static files for that request).

**Returns:** nothing.

---

## Operational notes

- **`processHttpd()` must be pumped regularly** from the firmware's main
  loop/scheduler — this module only accepts and answers connections when
  that function runs. If your script only ever calls `httpd.start()` and
  then sits in a tight loop of its own, requests won't be served.
- **Up to 4 connections handled per `processHttpd()` call** — under heavier
  concurrent load, later connections wait for the next call rather than
  queuing indefinitely at the application level (they still sit in the TCP
  backlog).
- **Request parsing timeouts**: 1000 ms to receive the full header block
  (capped at 4096 bytes — a request with larger headers is rejected as
  incomplete), then up to 500 ms more to receive the body once
  `Content-Length` is known. A request that doesn't complete in time is
  dropped without a response (connection closed).
- **No cap on body size beyond the 500 ms timeout** — a client sending a
  large `Content-Length` body fast enough will have it fully buffered in RAM
  before your callback runs. Keep this in mind on memory-constrained
  boards; there's no streaming/chunked body handling.
- **CORS is wide open by default** — every route/static response includes
  `Access-Control-Allow-Origin: *`. There's no way to restrict this per
  route from Lua currently.
- **The query string is discarded, not exposed.** `req.path` already has
  everything after `?` stripped, and there is currently no `req.query`
  field — `httputils.parseQuery()` (see that module's docs) has nothing to
  parse from a route callback yet. If you need query parameters today,
  parse them yourself from a full URL you control another way, or wait for
  this field to be added.

---

## Full Example

```lua
wifi.connect("myssid", "mypassword")

gpio.mode(2, gpio.OUTPUT)
httpd.root("/www")

httpd.get("/led/on", function(req)
    gpio.write(2, 1)
    return "LED ON"
end)

httpd.get("/led/off", function(req)
    gpio.write(2, 0)
    return "LED OFF"
end)

httpd.post("/api/echo", function(req)
    return { code = 200, type = "application/json", body = req.body }
end)

httpd.start(80)
print("Server ready on", wifi.ip())
```

## Notes & Tips

- **Exact-match routing only.** There's no `"/led/:id"`-style pattern
  matching — register every path you need explicitly.
- **One route per (method, path) pair.** Registering `httpd.get("/x", ...)`
  twice silently replaces the first callback (routes are stored in a plain
  Lua table keyed by path).
- **Static files are the fallback, not a priority.** A registered route
  always wins over a same-named static file; static serving only kicks in
  when no route matched.
- **No built-in auth.** Any callback you register is reachable by anyone who
  can reach the device on the network — add your own checks (e.g. a shared
  token in a header or query string, once available) if that matters.
