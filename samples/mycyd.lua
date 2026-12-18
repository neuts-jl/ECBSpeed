
require("lcd")
require("touch")
local mycyd = {}

function mycyd.init()
  lcd.init({
      driver = "ILI9341",
      mosi   = 13,
      miso   = 12,
      sclk   = 14,
      cs     = 15,
      dc     = 2,
      rst    = -1,
      bl     = 21
  })

  touch.init({
      driver = "XPT2046",
      cs     = 33,
      irq    = 36,
      mosi   = 32,
      miso   = 39,
      sclk   = 25,
      width  = lcd.getScreenWidth(),
      height = lcd.getScreenHeight(),
      swap_xy = true
  })

  lcd.setRotation(0)
  lcd.setFont(lcd.BALLY_FONT_5X8) 
  lcd.setFontSize(1)
  lcd.fillScreen(lcd.BLACK)
  lcd.setLight(100)
end

return mycyd