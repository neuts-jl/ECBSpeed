-- 1. Configuration du Broker
mqtt.init("192.168.1.50", 1883)

-- 2. Définition de la fonction de réception des messages
mqtt.onMessage(function(topic, payload)
    print("Reçu sur [" .. topic .. "] : " .. payload)
end)

-- 3. Connexion
local ok, err = mqtt.connect("ESP32_Client", "user", "password")
if ok then
    print("Connecté au broker MQTT !")
    mqtt.subscribe("maison/garage/porte")
    mqtt.publish("maison/statut", "ESP32 en ligne", true)
else
    print("Erreur connexion : " .. tostring(err))
end

-- 4. Dans la boucle principale de votre firmware
while true do
    mqtt.process() -- Maintient la connexion et traite les messages entrants
    -- vos autres traitements...
end