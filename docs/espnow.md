# ESPNOW — Peer-to-peer wireless communication between ESP32 boards
# Lua Module Guide

Peer-to-peer wireless communication between ESP32 boards, without a Wi-Fi router. ESP-NOW is connectionless, low-latency, and works alongside normal Wi-Fi.

## Overview

The `espnow` module lets you:

- Send small messages (up to **250 bytes**) directly to another board by MAC address, or broadcast to all peers.
- Register receive and send callbacks that fire from Lua when events arrive.
- Manage a peer list (add/remove) so the radio knows who to talk to.

Two main entry points:

- `espnow.init([channel])` — initializes the ESP-NOW stack but leaves it idle.
- `espnow.start([channel])` — initializes then immediately activates (equivalent in current firmware, see Notes).

Once started, the firmware must call `processEspnow()` regularly in its main loop for the Lua callbacks (`onReceive`, `onSent`) to fire.

---

## `espnow.init([channel])`

Initializes the ESP-NOW stack. Does not require a router. If Wi-Fi is not started yet, the board is put into `WIFI_STA` mode automatically.

- `channel` (integer, optional): Wi-Fi channel to lock onto (1–13). Default `0` (leave the channel unchanged).

If the board is **already connected to a router**, the channel is left untouched — changing it would break the existing Wi-Fi connection. When not connected, the requested channel is applied.

```lua
espnow.init()      -- default channel
espnow.init(6)     -- lock to channel 6
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `espnow.start([channel])`

Initializes (if needed) and starts ESP-NOW. Same parameters as `init()`. Call this once before sending or registering peers.

```lua
espnow.start()
espnow.start(6)
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `espnow.stop()`

Stops ESP-NOW, unregisters the internal callbacks, frees the queues, and updates the module state. Safe to call even if not started.

```lua
espnow.stop()
```

**Returns:** `true` on success.

---

## `espnow.mac()`

Returns the board's own MAC address as a string in the form `"AA:BB:CC:DD:EE:FF"`. Useful to print or share with the peer board so it can target you.

```lua
print("My MAC: " .. espnow.mac())
```

**Returns:** string (MAC address).

---

## `espnow.addPeer(mac, [channel], [encrypt])`

Registers a peer so the radio knows it can be reached. Must be called before sending to a specific peer (the broadcast address `FF:FF:FF:FF:FF:FF` also needs to be registered as a peer).

- `mac` (string): peer MAC address, format `"AA:BB:CC:DD:EE:FF"`.
- `channel` (integer, optional): peer's Wi-Fi channel. Default `0` (use current channel).
- `encrypt` (boolean, optional): enable link-layer encryption for this peer. Default `false`.

```lua
espnow.addPeer("AA:BB:CC:DD:EE:FF")
espnow.addPeer("FF:FF:FF:FF:FF:FF")           -- broadcast
espnow.addPeer("AA:BB:CC:DD:EE:FF", 6, true)  -- channel 6, encrypted
```

**Returns:** `true` on success (also returns `true` if the peer already exists), or `false, "reason"` on failure.

---

## `espnow.removePeer(mac)`

Removes a previously registered peer.

- `mac` (string): peer MAC address, same format as `addPeer`.

```lua
espnow.removePeer("AA:BB:CC:DD:EE:FF")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

---

## `espnow.send(mac, data)`

Sends a string to a peer (or broadcast). The peer must be registered with `addPeer()` first.

- `mac` (string): destination MAC address, or `"FF:FF:FF:FF:FF:FF"` for broadcast.
- `data` (string): payload, up to **250 bytes**.

```lua
espnow.send("AA:BB:CC:DD:EE:FF", "hello")
espnow.send("FF:FF:FF:FF:FF:FF", "broadcast message")
```

**Returns:** `true` on success, or `false, "reason"` on failure.

Failure reasons include:
- ESP-NOW not initialized (`"espnow.init() ou espnow.start() before."`).
- Payload too long (`"Message too long (250 bytes max in ESP-NOW)."`).
- Invalid MAC format.
- Radio send failure.

---

## `espnow.onReceive(cb)`

Registers a callback invoked whenever a message is received. The callback is called with:

- `mac` (string): sender MAC address, format `"AA:BB:CC:DD:EE:FF"`.
- `data` (string): received payload.
- `rssi` (integer): signal strength in dBm (negative value; closer to 0 = stronger).

The callback fires only when the firmware calls `processEspnow()` in its main loop.

```lua
espnow.onReceive(function(mac, data, rssi)
    print("received from " .. mac .. ": " .. data .. " (" .. rssi .. " dBm)")
end)
```

**Returns:** `true` on success.

---

## `espnow.onSent(cb)`

Registers a callback invoked after every send attempt. The callback is called with:

- `mac` (string): destination MAC address.
- `success` (boolean): `true` if the peer acknowledged the frame, `false` otherwise.

```lua
espnow.onSent(function(mac, success)
    if success then
        print("sent to " .. mac)
    else
        print("FAILED to send to " .. mac)
    end
end)
```

**Returns:** `true` on success.

---

## Full Example

```lua
-- Two-way communication demo
print("My MAC: " .. espnow.mac())

espnow.onReceive(function(mac, data, rssi)
    print("RX from " .. mac .. ": " .. data .. " (" .. rssi .. " dBm)")
    -- Echo back
    espnow.send(mac, "ack:" .. data)
end)

espnow.onSent(function(mac, success)
    print("TX to " .. mac .. " -> " .. tostring(success))
end)

espnow.addPeer("AA:BB:CC:DD:EE:FF")   -- replace with peer's MAC
espnow.start()

-- Send a test message
espnow.send("AA:BB:CC:DD:EE:FF", "hello peer")

-- In the firmware's main loop, processEspnow() must be called
-- repeatedly to poll the internal queues and dispatch callbacks.
```

## Notes & Tips

- **Callback dispatch requires `processEspnow()`** in the firmware main loop. If your `onReceive` / `onSent` never fires but the stack is started, this is the first thing to check.
- **Payload limit: 250 bytes.** Larger strings are rejected with an explicit error.
- **Register broadcast** (`FF:FF:FF:FF:FF:FF`) with `addPeer()` before broadcasting, otherwise `send()` will fail.
- **Channel handling.** When connected to a Wi-Fi router, the channel is fixed by the router; passing a different `channel` to `init`/`start` will be ignored on purpose. When not connected, you must be on the **same channel** as your peer for ESP-NOW to work. The simplest setup: both boards call `espnow.start(6)` (or any fixed channel) without joining a router.
- **`init()` vs `start()`.** In the current firmware both perform the same initialization and mark ESP-NOW as started. `start()` exists for API symmetry and to make intent explicit.
- **`stop()` is idempotent.** Calling it multiple times is safe; only the first call has an effect.
- **Peer persistence.** Peers are stored in the ESP-NOW driver and persist across the lifetime of the ESP-NOW session. Call `espnow.stop()` to fully tear down; call `removePeer()` to drop a specific one.
- **RSSI** is reported as an integer in dBm, typically between `-30` (excellent) and `-90` (weak). It reflects the signal quality of the last received frame.
- **Encryption** is per-peer. If enabled on one side, it must be enabled on the other with matching keys (the driver manages keys internally — this API only toggles the LMK flag).