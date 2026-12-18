-- Exemple : module max7219 (matrice LED 8x8, chainable)
local DIN, CLK, CS = 23, 18, 5
local m = max7219.new(DIN, CLK, CS, 1)       -- 1 module (4 pour les barrettes classiques)

m:brightness(4)                              -- 0..15

-- Un smiley : 8 lignes de 8 bits
local smiley = { 0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x99, 0x42, 0x3C }
for row = 0, 7 do
  m:write(0, row, smiley[row + 1])           -- module 0, ligne, donnees
end
sys.delay(1500)

-- Transformations logicielles
for _, angle in ipairs({ 90, 180, 270, 0 }) do
  m:rotate(angle)
  for row = 0, 7 do m:write(0, row, smiley[row + 1]) end
  sys.delay(600)
end

m:flip(true, false)                          -- miroir horizontal
for row = 0, 7 do m:write(0, row, smiley[row + 1]) end
sys.delay(600)
m:flip(false, false)

m:inverse(true)                              -- inverse les pixels
for row = 0, 7 do m:write(0, row, smiley[row + 1]) end
sys.delay(600)
m:inverse(false)

for row = 0, 7 do m:write(0, row, 0) end     -- effacer
