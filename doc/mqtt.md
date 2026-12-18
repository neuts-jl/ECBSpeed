# MQTT — MQTT Client
# Lua Module Guide

The `mqtt` module is a thin Lua wrapper around the classic `PubSubClient` library. It lets a script connect to an MQTT broker, publish and subscribe to topics, and receive messages through a single Lua callback.

## Overview

There is one client instance shared by the whole script (no objects to create). Configure the broker with `mqtt.init(host, [port])`, connect with `mqtt.connect(...)`, then `publish`/`subscribe` as needed. Incoming messages are delivered to whatever function you registered with `mqtt.onMessage(fn)`.

Wi-Fi must already be connected before calling `mqtt.connect()` — the module doesn't manage networking itself, it just opens a TCP client over the existing Wi-Fi connection.

## API Reference

### `mqtt.init(host, [port])`

Configures the broker address and prepares the internal message callback. Must be called before `mqtt.connect()`.

- `host` (string): broker hostname or IP address.
- `port` (integer, optional): broker port. Default `1883`.

**Returns:** `true`.

```lua
mqtt.init("broker.hivemq.com")
mqtt.init("192.168.1.10", 1884)
```

---

### `mqtt.connect(client_id, [user], [pass])`

Connects to the broker configured with `mqtt.init()`.

- `client_id` (string): MQTT client identifier. Must be unique on the broker.
- `user` (string, optional): username, if the broker requires authentication.
- `pass` (string, optional): password. Only used if `user` is also given.

**Returns:** `true` on success, or `false, "Connection failed, state: <n>"` on failure, where `<n>` is the underlying `PubSubClient` state code (e.g. timeout, refused, bad credentials).

```lua
local ok, err = mqtt.connect("esp32-livingroom")
if not ok then
    print("MQTT connect failed: " .. err)
end
```

---

### `mqtt.publish(topic, payload, [retained])`

Publishes a message to a topic. Requires an active connection.

- `topic` (string): topic to publish to.
- `payload` (string): message body.
- `retained` (boolean, optional): ask the broker to retain the message for future subscribers. Default `false`.

**Returns:** `true` on success, or `false, "Publish failed"` / `false, "Not connected to MQTT broker"` on failure.

```lua
mqtt.publish("home/livingroom/temp", "21.5")
mqtt.publish("home/livingroom/status", "online", true)
```

---

### `mqtt.subscribe(topic)`

Subscribes to a topic. Requires an active connection.

- `topic` (string): topic filter (wildcards `+`/`#` supported by the broker as usual).

**Returns:** `true` on success, or `false, "Subscribe failed"` / `false, "Not connected to MQTT broker"` on failure.

```lua
mqtt.subscribe("home/livingroom/#")
```

---

### `mqtt.unsubscribe(topic)`

Unsubscribes from a topic.

- `topic` (string): topic filter previously passed to `subscribe`.

**Returns:** `true` on success, or `false, "Unsubscribe failed"` / `false, "Not connected to MQTT broker"` on failure.

```lua
mqtt.unsubscribe("home/livingroom/#")
```

---

### `mqtt.onMessage(fn)`

Registers the Lua function called whenever a message arrives on a subscribed topic. Registering a new function replaces the previous one.

- `fn` (function): called as `fn(topic, payload)`, both strings. `payload` is binary-safe (it may contain zero bytes).

**Returns:** `true` on success, or `false, "Argument must be a function"` if `fn` isn't a function.

```lua
mqtt.onMessage(function(topic, payload)
    print("Received on " .. topic .. ": " .. payload)
end)
```

---

### `mqtt.disconnect()`

Disconnects from the broker.

**Returns:** `true`.

```lua
mqtt.disconnect()
```

## Full Example

```lua
-- Assumes Wi-Fi is already connected
mqtt.init("broker.hivemq.com", 1883)

mqtt.onMessage(function(topic, payload)
    print("[" .. topic .. "] " .. payload)
    if topic == "home/livingroom/switch" and payload == "ON" then
        gpio.write(2, 1)
    elseif topic == "home/livingroom/switch" and payload == "OFF" then
        gpio.write(2, 0)
    end
end)

local ok, err = mqtt.connect("esp32-livingroom")
if ok then
    mqtt.subscribe("home/livingroom/switch")
    mqtt.publish("home/livingroom/status", "online", true)
else
    print("MQTT connect failed: " .. err)
end
```

## Notes & Tips

- **Single shared client.** There's only one MQTT connection per script; you can't have two independent broker connections at once (unlike `file` or `hcsr04`, which support multiple objects).
- **Wi-Fi first.** `mqtt.connect()` will fail (or hang until the underlying TCP connect times out) if Wi-Fi isn't connected yet — check `wifi.isConnected()` beforehand.
- **`publish`/`subscribe`/`unsubscribe` all require an active connection.** Call `mqtt.connect()` successfully first, or they return `false, "Not connected to MQTT broker"`.
- **One message handler for all topics.** `mqtt.onMessage(fn)` receives every message on every subscribed topic — branch on the `topic` argument inside `fn` to route messages, as in the example above.
- **Payloads are always strings.** Binary payloads are converted to Lua strings; embedded null bytes are preserved.
- **Background processing.** Incoming messages and keep-alives are pumped by the firmware's internal loop; you don't need to call anything yourself to keep the connection alive once connected.
