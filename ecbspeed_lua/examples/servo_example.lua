-- Exemple : module servo (servo RC, signal logiciel)
local PIN = 18
local s = servo.new(PIN)               -- impulsions 544..2400 us par defaut
-- local s = servo.new(PIN, 500, 2500) -- plage personnalisee

for angle = 0, 180, 30 do
  s:write(angle)                       -- equivalent : servo.write(s, angle)
  local _, a = s:read()
  print("commande", angle, "-> lu", a)
  sys.delay(400)
end

s:writeMicroseconds(1500)              -- position centrale
print("impulsion :", select(2, s:readMicroseconds()), "us")
sys.delay(500)

print("attache ?", select(2, s:attached()))
s:detach()
print("attache ?", select(2, s:attached()))

servo.detachAll()
