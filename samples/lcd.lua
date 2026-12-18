mycyd=require("mycyd")
mycyd.init()

-- Trac� de cadres
lcd.drawRect(10, 10, 300, 220, lcd.CYAN)   -- Grand cadre contour
lcd.fillRect(30, 80, 260, 60, lcd.NAVY)    -- Cadre plein int�rieur

-- Affichage de textes
lcd.setTextColor(lcd.YELLOW, lcd.BLACK)     -- Texte Jaune sur fond Noir
lcd.drawString("TEST LUA / lcd", 40, 30, 2)

lcd.setTextColor(lcd.WHITE, lcd.NAVY)      -- Texte Blanc sur fond Bleu marine
lcd.drawString("Hello World !", 50, 100, 2)