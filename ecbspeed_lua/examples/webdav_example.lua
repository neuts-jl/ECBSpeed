-- Exemple : module webdav (acces aux fichiers depuis l'explorateur / un lecteur reseau)
-- Necessite le Wi-Fi. Monter ensuite http://<ip>/ comme lecteur WebDAV.
if #fs.list() == 0 then fs.mount("internal") end

local ok, err = webdav.start(80)
if not ok then print("echec :", err) return end

webdav.showStatus()
local _, st = webdav.status()
print("en marche :", st.running, "| port :", st.port, "| ip :", st.ip)
print("isrunning :", webdav.isrunning())

-- Plus tard : webdav.stop()
