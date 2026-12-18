-- Exemple : module ide (editeur web + console WebSocket)
-- Necessite le Wi-Fi. Console WebSocket sur le port + 1.
ide.start(8080)
print("IDE : http://" .. select(2, wifi.ip()) .. ":8080/")
print("etat :", encoder.toJson(ide.status(), true))

-- ide.stop()
