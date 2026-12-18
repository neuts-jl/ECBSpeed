-- Exemple : module lcd (ecran ILI9341)
lcd.init({ driver = "ILI9341", mosi = 23, miso = 19, sclk = 18, cs = 15, dc = 2, rst = 4, bl = 32 })

local W, H = lcd.getScreenWidth(), lcd.getScreenHeight()
print("ecran :", W .. "x" .. H)

lcd.setRotation(1)
lcd.setLight(80)                                  -- retroeclairage en %
lcd.fillScreen(lcd.BLACK)

-- Formes
lcd.drawRect(5, 5, 100, 60, lcd.WHITE)
lcd.fillRoundRect(10, 10, 90, 50, 8, lcd.BLUE)
lcd.drawCircle(160, 40, 30, lcd.YELLOW)
lcd.fillCircle(160, 40, 15, lcd.ORANGE)
lcd.drawTriangle(230, 10, 280, 10, 255, 60, lcd.GREEN)
lcd.fillTriangle(230, 70, 280, 70, 255, 120, lcd.MAGENTA)
lcd.drawLine(0, 100, W - 1, 100, lcd.CYAN)
lcd.drawPixel(W // 2, 110, lcd.RED)
lcd.fillRect(10, 120, 60, 20, lcd.rgb(255, 128, 0))

-- Texte
lcd.setFont(lcd.ROBOTRON_FONT_7X11)
lcd.setFontSize(2)
lcd.setTextColor(lcd.WHITE, lcd.NAVY)             -- avant-plan, fond optionnel
local txt = "ECBSpeed"
lcd.drawString(txt, (W - lcd.getTextWidth(txt)) // 2, 160)
print("hauteur texte :", lcd.getTextHeight())

-- Images (sur le systeme de fichiers)
-- lcd.drawBmp("/logo.bmp", 0, 0)
-- lcd.drawPng("/logo.png", 0, 0)
-- lcd.drawJpg("/photo.jpg", 0, 0)
