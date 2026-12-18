-- Exemple : module wifi
local SSID, PASS = "MonReseau", "MotDePasse"

-- Scan des reseaux (impossible si deja connecte)
if wifi.isConnected() then wifi.disconnect() end
local ok, nets = wifi.scan()
table.sort(nets, function(a, b) return a.rssi > b.rssi end)
for i, n in ipairs(nets) do
  print(string.format("%2d. %-24s %4d dBm  canal %2d  %s", i, n.ssid, n.rssi, n.channel, n.auth))
end

-- Connexion
sys.setBreakError(false)
local connected, err = wifi.connect(SSID, PASS)
if connected then
  print("connecte, IP :", select(2, wifi.ip()))
  local _, st = wifi.status()
  print("SSID", st.ssid, "RSSI", st.rssi, "MAC", st.mac)
  wifi.showStatus()
else
  print("echec :", err)
end
sys.setBreakError(true)

-- Point d'acces local (alternative)
-- wifi.ap("ESP32-Test", "12345678")
