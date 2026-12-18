-- Exemple : module hcsr04 (capteur ultrason HC-SR04)
local TRIG, ECHO = 5, 18
local sonar = hcsr04.new(TRIG, ECHO)

sonar:setTemp(22.0)          -- compensation de la vitesse du son (defaut 20 C)
sonar:setFilter(0.4)         -- lissage exponentiel (1.0 = desactive)

for i = 1, 10 do
  local ok, cm = sonar:read()
  if ok then
    print(string.format("%.1f cm", cm))
  else
    print("pas de mesure :", cm)
  end
  sys.delay(200)
end

print("mm  :", select(2, sonar:readMm()))
print("raw :", select(2, sonar:readRaw()), "us")
sonar:resetFilter()
