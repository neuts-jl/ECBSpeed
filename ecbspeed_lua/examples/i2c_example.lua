-- Exemple : module i2c (bus I2C materiel)
i2c.begin({ sda = 21, scl = 22, freq = 400000 })   -- bus_num = 0 par defaut

-- Scan du bus
local ok, devices = i2c.scan()
for _, a in ipairs(devices) do
  print(string.format("peripherique en 0x%02X", a))
end

local ADDR = devices[1] or 0x3C

-- Ecriture : adresse, puis octets (entier ou chaine), puis fin
i2c.beginTransmission(ADDR)
i2c.write(0x00)                 -- un octet
i2c.write("\x10\x20")           -- plusieurs octets
local _, err = i2c.endTransmission()   -- err == 0 : succes
print("endTransmission, code :", err)

-- Lecture de 4 octets
local _, n = i2c.requestFrom(ADDR, 4)
print("octets recus :", n, "disponibles :", select(2, i2c.available()))
while select(2, i2c.available()) > 0 do
  print(string.format("0x%02X", select(2, i2c.read())))
end

-- Ou en un seul appel
i2c.requestFrom(ADDR, 4)
local _, data = i2c.readBytes(4)
print("readBytes :", encoder and encoder.toHex(data) or #data)

i2c.setClock(100000)
i2c["end"]()
