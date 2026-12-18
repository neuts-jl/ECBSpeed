-- La LED de la carte suit l'entree GP17 (sortie du CNX35).
--
-- LED allumee = GP17 a 0 (porteuse TIC presente / phototransistor passant)
-- LED eteinte = GP17 a 1 (ligne au repos, tiree vers 3V3 par R2)
--
-- Avec le Linky branche, la LED doit scintiller en continu : la ligne TIC
-- est toujours active. Si la LED reste fixe, GP17 ne change jamais d'etat.
--
-- INVERT = true : l'etat de la LED est inverse (allumee quand GP17 = 1).
-- PULLUP = true : active la resistance interne ~50k vers 3V3 (test sans R2).

local PIN    = 17
local INVERT = false
local PULLUP = false

gpio.mode(PIN, PULLUP and gpio.INPUT_PULLUP or gpio.INPUT)
gpio.mode(gpio.LED_BUILTIN, gpio.OUTPUT)

local last = -1
while true do
    local v = gpio.read(PIN)
    if v ~= last then
        last = v
        local on = (v == 0)
        if INVERT then on = not on end
        gpio.write(gpio.LED_BUILTIN, on and 1 or 0)
    end
end
