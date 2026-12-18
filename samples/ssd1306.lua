require("lcd")

-- Initialisation avec le driver SSD1306
lcd.init({
    driver = "ssd1306",
    sda = 21,
    scl = 22,
    addr = 0x3C
})

lcd.fillScreen(lcd.BLACK)

lcd.setFont(lcd.ROBOTRON_FONT_7X11)
lcd.setTextColor(lcd.WHITE)
lcd.drawString("MAKERHAWK", 10, 2)

lcd.setFont(lcd.NEATO_5X7)
lcd.drawString("OLED 128x32 I2C", 10, 18)

lcd.drawRect(0, 0, 128, 32, lcd.WHITE)

lcd.display()