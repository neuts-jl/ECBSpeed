# UDP — Direct UDP Peer-to-Peer Communication
# Lua Module Guide

The `udp` module lets a Lua script send and receive raw UDP datagrams directly, without a broker or server in the middle. It works on ESP32 and Pico W boards and is useful for simple peer-to-peer messaging, LAN discovery, or talking to other UDP-based devices/services.

## Overview

There is one UDP socket shared by the whole script (no objects to create). Start listening with `udp.start([port])`, then send unicast datagrams with `udp.send(ip, port, data)` or broadcast to the whole subnet with `udp.broadcast(port, data)`. Incoming datagrams are delivered to whatever function you registered with `udp.onReceive(cb)`.

Wi-Fi must already be connected before calling `udp.start()` — the module doesn't manage networking itself, it just binds a UDP socket over the existing Wi-Fi connection.

## API Reference

### `udp.start([port])`

Binds the UDP socket to a local port and starts listening for incoming datagrams.

- `port` (integer, optional): local UDP port to listen on. Default `8888`.

**Returns:** `true` on success, or `false, "Wi-Fi not connected."` / `false, "Failed to bind UDP port."` on failure.

```lua
udp.start()        -- listen on default port 8888
udp.start(9000)    -- listen on a custom port
```

---

### `udp.stop()`

Stops the UDP listener and frees the socket. Safe to call even if `udp.start()` was never called.

**Returns:** `true`.

```lua
udp.stop()
```

---

### `udp.ip()`

Returns the board's current IP address (independent of whether the UDP socket is started).

**Returns:** the IP address as a string.

```lua
print("My IP: " .. udp.ip())
```

---

### `udp.send(ip, port, data)`

Sends a unicast UDP datagram to a specific host. Requires the socket to be started.

- `ip` (string): destination IP address, e.g. `"192.168.1.42"`.
- `port` (integer): destination UDP port.
- `data` (string): payload to send (bytes/string).

**Returns:** `true` on success, or `false, "udp.start() before sending."` / `false, "Invalid IP address format."` / `false, "UDP send failed."` on failure.

```lua
udp.send("192.168.1.42", 8888, "hello")
```

---

### `udp.broadcast(port, data)`

Sends a UDP datagram to the subnet's broadcast address, reaching every listening device on the local network. Requires the socket to be started.

- `port` (integer): destination UDP port.
- `data` (string): payload to send (bytes/string).

**Returns:** `true` on success, or `false, "udp.start() before sending."` / `false, "UDP broadcast failed."` on failure.

```lua
udp.broadcast(8888, "discover")
```

---

### `udp.onReceive(cb)`

Registers the Lua function called whenever a UDP datagram arrives on the listening socket. Registering a new function replaces the previous one.

- `cb` (function): called as `cb(ip, port, data)` — sender IP (string), sender port (integer), payload (string).

**Returns:** `true` on success.

```lua
udp.onReceive(function(ip, port, data)
    print("From " .. ip .. ":" .. port .. " -> " .. data)
end)
```

## Full Example

```lua
-- Assumes Wi-Fi is already connected
udp.onReceive(function(ip, port, data)
    print("[" .. ip .. ":" .. port .. "] " .. data)
    if data == "PING" then
        udp.send(ip, port, "PONG")
    end
end)

local ok, err = udp.start(8888)
if ok then
    print("Listening on " .. udp.ip() .. ":8888")
    udp.broadcast(8888, "HELLO")
else
    print("UDP start failed: " .. err)
end
```

## Notes & Tips

- **Single shared socket.** There's only one UDP listener per script; you can't bind two independent sockets at once.
- **Wi-Fi first.** `udp.start()` fails immediately if Wi-Fi isn't connected — check `wifi.isConnected()` beforehand.
- **`send`/`broadcast` both require the socket to be started.** Call `udp.start()` successfully first, or they return `false, "udp.start() before sending."`.
- **No delivery guarantee.** UDP is connectionless and unreliable by nature — there's no acknowledgment, ordering, or retry; handle timeouts/retries in your script if you need them.
- **Payload size limit.** Incoming datagrams are read into a 512-byte buffer; any part of a larger incoming packet beyond that is truncated. Keep payloads well under 512 bytes for safety.
- **Payloads are always strings.** Binary payloads are converted to Lua strings; embedded null bytes are preserved.
- **Background processing.** Incoming datagrams are pumped by the firmware's internal loop; you don't need to call anything yourself to keep receiving messages once `udp.start()` succeeds.