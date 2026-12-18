gpio.mode(2, gpio.OUTPUT)

local ok, err = wifi.connect("NeutSSoftware", "gaspard62")
if ok then
  local _, ip = wifi.ip()
  print("Connecté au Wi-Fi ! Adresse IP : " .. ip)

  httpd.root("/www/")
  httpd.get("/led/on", function(req) gpio.write(2, 1) return "LED ON" end)
  httpd.get("/led/off", function(req) gpio.write(2, 0) return "LED OFF" end)
  httpd.start()
else
  print("Erreur de connexion Wi-Fi : " .. tostring(err))
end