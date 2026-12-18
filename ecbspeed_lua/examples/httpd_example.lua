-- Exemple : module httpd (mini serveur web)
-- Necessite le Wi-Fi (voir wifi.lua). Le serveur est servi par la boucle principale.
local LED = 2
gpio.mode(LED, gpio.OUTPUT)

-- Reponse simple (chaine = HTML, code 200)
httpd.get("/", function(req)
  return "<h1>ESP32</h1><a href='/led/on'>ON</a> <a href='/led/off'>OFF</a>"
end)

httpd.get("/led/on",  function(req) gpio.write(LED, 1) return "LED ON"  end)
httpd.get("/led/off", function(req) gpio.write(LED, 0) return "LED OFF" end)

-- Reponse JSON avec code et type
httpd.get("/api/status", function(req)
  return {
    code = 200,
    type = "application/json",
    body = encoder.toJson({ uptime = sys.millis(), free = sys.freemem() }),
  }
end)

-- POST : lecture du corps
httpd.post("/api/echo", function(req)
  return { code = 201, type = "text/plain", body = "recu: " .. req.body }
end)

-- Fichiers statiques servis depuis /www
httpd.root("/www")

httpd.start(80)
print("http://" .. select(2, wifi.ip()) .. "/")
-- httpd.stop()
