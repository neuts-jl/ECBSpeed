-- Exemple : module espnow (ESP32, communication directe sans routeur)
print("ma MAC :", espnow.mac())

espnow.onReceive(function(mac, data, rssi)
  print(string.format("de %s (%d dBm) : %s", mac, rssi, data))
end)

espnow.onSent(function(mac, success)
  print("envoi vers", mac, success and "OK" or "ECHEC")
end)

espnow.start()                                  -- init + demarrage (canal courant)

local BCAST = "FF:FF:FF:FF:FF:FF"
espnow.addPeer(BCAST)
espnow.send(BCAST, "hello")

-- Pair precis (a remplacer par la MAC de l'autre carte) :
-- espnow.addPeer("AA:BB:CC:DD:EE:FF", 0, false)
-- espnow.send("AA:BB:CC:DD:EE:FF", "message prive")

task.add(function() espnow.send(BCAST, "tick " .. sys.millis()) end, 3000)
-- Arret : task.stopAll() ; task.removeUserTasks() ; espnow.stop()
