-- Exemple : module touch (ecran tactile XPT2046)
touch.init({ driver = "xpt2046", cs = 21, irq = 27, mosi = 23, miso = 19, sclk = 18,
             width = 320, height = 240 })

-- Calibration brute : relever les valeurs lues aux 4 coins
print("touchez l'ecran (Ctrl-B pour arreter)...")
task.add(function()
  local touched, rx, ry = touch.readRaw()
  if touched then
    local _, x, y = touch.read()
    print(string.format("brut(%d,%d) -> ecran(%d,%d)", rx, ry, x, y))
  end
end, 100)

-- Ajuster si necessaire :
-- touch.setCalib(200, 3900, 240, 3800)   -- xmin, xmax, ymin, ymax
-- touch.setRotation(1)
-- touch.setOrientation(true, false, true) -- swap_xy, inv_x, inv_y
