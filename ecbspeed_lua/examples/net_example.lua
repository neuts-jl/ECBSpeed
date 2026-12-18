-- Exemple : module net (HTTP, DNS, ping, NTP, UDP rapide)
-- Necessite une connexion Wi-Fi (voir wifi.lua).
if not wifi.isConnected() then print("pas de Wi-Fi") return end

-- DNS
local _, ip = net.resolve("example.com")
print("example.com ->", ip)

-- Ping : affichage ou resultats dans une table
net.ping("8.8.8.8", 2)
local _, r = net.pings("8.8.8.8", 3)
print(string.format("%s: %d/%d recus, perte %d%%", r.host, r.received, r.sent, r.loss))

-- Heure NTP
local ok, ts = net.time("pool.ntp.org")
print("heure NTP :", ok and sys.date("%Y-%m-%d %H:%M:%S", ts) or "echec")

-- HTTP GET / POST
local _, body = net.get("http://example.com/")
print("GET :", #body, "octets")

local _, resp, code = net.post("http://httpbin.org/post", '{"x":1}', "application/json")
print("POST :", code)

-- Telechargement dans un fichier
if #fs.list() == 0 then fs.mount("internal") end
local _, size = net.wget("http://example.com/", "/example.html")
print("wget :", size, "octets")
fs.remove("/example.html")

-- Paquet UDP rapide
net.send("192.168.1.255", 9999, "hello")
