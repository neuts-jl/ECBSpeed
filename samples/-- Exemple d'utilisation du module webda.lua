-- Exemple d'utilisation du module webdav

-- Démarrer le serveur WebDAV sur le port par défaut (80)
local ok, err = webdav.start()
if not ok then
    print("Erreur au démarrage : " .. tostring(err))
else
    print("Serveur WebDAV démarré")
end

-- Ou démarrer sur un port personnalisé
-- webdav.start(8080)

-- Vérifier si le serveur tourne
if webdav.isrunning() then
    print("Le serveur WebDAV est actif")
end

-- Afficher le statut formaté dans la console
webdav.showStatus()

-- Récupérer le statut sous forme de table
local ok2, status = webdav.status()
if ok2 then
    print("Running : " .. tostring(status.running))
    print("Port    : " .. tostring(status.port))
    print("IP      : " .. tostring(status.ip))
end

-- Arrêter le serveur quand nécessaire
-- webdav.stop()