mycyd=require("mycyd")
mycyd.init()

-- ==========================================
-- 3. Interface graphique de base
-- ==========================================
-- Titre
lcd.setTextColor(lcd.YELLOW, lcd.BLACK)
lcd.drawString("TEST TACTILE", 10, 10, 2)
lcd.setTextColor(lcd.WHITE, lcd.BLACK)
lcd.drawString("Touche l'ecran...", 10, 35, 2)

-- Bouton "EFFACER"
lcd.fillRect(10, 280, 220, 35, lcd.RED)
lcd.setTextColor(lcd.WHITE, lcd.RED)
lcd.drawString("EFFACER", 80, 290, 2)

-- ==========================================
-- 4. Boucle principale de lecture
-- ==========================================
while true do
    -- Lecture des coordonnees via la bibliotheque touch
    local touched, x, y = touch.read()

    if touched then
        -- Affichage des coordonnees brutes en haut
        local info = string.format("X: %03d | Y: %03d  ", x, y)
        lcd.setTextColor(lcd.GREEN, lcd.BLACK)
        lcd.drawString(info, 10, 60, 2)

        -- Dessine un point bleu cyan sur la zone de dessin
        if y > 80 and y < 275 then
            lcd.fillCircle(x, y, 3, lcd.CYAN)
        end

        -- Action sur le bouton EFFACER
        if y >= 280 and x >= 10 and x <= 230 then
            lcd.fillRect(0, 80, 240, 195, lcd.BLACK)
            print("Ecran efface")
        end

        print("Touch detecte -> X:", x, "Y:", y)
    end

    sys.delay(20)
end
