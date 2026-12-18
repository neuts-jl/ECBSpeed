-- Exemple : module mqtt (client)
-- Necessite le Wi-Fi et un broker (ex: mosquitto, test.mosquitto.org).
mqtt.init("test.mosquitto.org", 1883)

mqtt.onMessage(function(topic, payload)
  print("message", topic, "=>", payload)
end)

local ok, err = mqtt.connect("esp32-" .. sys.millis())      -- + user, pass si besoin
if not ok then print("connexion KO :", err) return end

mqtt.subscribe("ecbspeed/demo/#")
mqtt.publish("ecbspeed/demo/hello", "bonjour")
mqtt.publish("ecbspeed/demo/etat", "online", true)           -- retained

task.add(function()
  mqtt.publish("ecbspeed/demo/uptime", tostring(sys.millis()))
end, 10000)

-- mqtt.unsubscribe("ecbspeed/demo/#") ; mqtt.disconnect()
