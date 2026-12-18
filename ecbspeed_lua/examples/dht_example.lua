-- Exemple : module dht (DHT11 / DHT22, sans bibliotheque)
local PIN = 4
local sensor = dht.new(PIN, dht.DHT22)     -- ou dht.DHT11

for i = 1, 5 do
  local ok, t, h = dht.read(sensor)        -- temperature (C) et humidite (%)
  if ok then
    print(string.format("T=%.1f C  H=%.1f %%", t, h))
  else
    print("erreur de lecture :", t)
  end
  sys.delay(2500)                          -- un DHT22 ne se lit pas plus vite que 0.5 Hz
end

print("Fahrenheit :", select(2, sensor:readTemperature(true)))
print("Humidite   :", select(2, sensor:readHumidity()))
sensor:close()
