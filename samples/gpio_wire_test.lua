-- Test de cablage SANS UART : GP16 (sortie) -> fil -> GP17 (entree).
-- Debrancher le montage Linky de GP17, relier GP16 a GP17 par un fil.
-- Affiche ce que GP17 lit quand GP16 passe a 0 puis a 1.

gpio.mode(16, gpio.OUTPUT)
gpio.mode(17, gpio.INPUT)

local state = 0
task.add(function()
    state = 1 - state
    gpio.write(16, state)
    print("GP16 ecrit " .. state .. "  ->  GP17 lit " .. gpio.read(17))
end, 1000)
