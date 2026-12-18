-- Sonde logicielle de GP17 (sans UART) : que voit reellement la Pico ?
-- Pendant 3 s, lit GP17 le plus vite possible et compte les 1, les 0
-- et les changements d'etat. Lancer avec le Linky branche.
--
--  Linky OK + bon niveau : des 0 ET des 1, beaucoup de changements
--  (porteuse 50 kHz lue en vrac) ou des paquets de changements (bits)
--  Toujours 0 : le niveau haut n'atteint pas ~2 V (3V3 / R2 mal branches)
--  Toujours 1 : la LED du CNX35 ne s'allume jamais (pas de courant TIC)

gpio.mode(17, gpio.INPUT)

local ones, zeros, edges = 0, 0, 0
local last = gpio.read(17)
local t0 = sys.millis()
while sys.millis() - t0 < 3000 do
    local v = gpio.read(17)
    if v == 1 then ones = ones + 1 else zeros = zeros + 1 end
    if v ~= last then edges = edges + 1; last = v end
end
print(string.format("GP17 : %d lectures a 1, %d a 0, %d changements en 3 s",
    ones, zeros, edges))
