-- Exemple : module gui (widgets tactiles sur ecran LCD)
lcd.init({ driver = "ILI9341", mosi = 23, miso = 19, sclk = 18, cs = 15, dc = 2, rst = 4, bl = 32 })
touch.init({ driver = "xpt2046", cs = 21, irq = 27, mosi = 23, miso = 19, sclk = 18, width = 320, height = 240 })
lcd.setRotation(1)

gui.init()
gui.createForm("main", lcd.NAVY)

gui.addLabel("title", "Demo ECBSpeed", 10, 8, lcd.WHITE)
gui.addTextField("name", "Votre nom", 10, 30, 200, 28, "alpha")
gui.addCheckbox("chk", "Option A", 10, 70, true)
gui.addToggle("tgl", "Lumiere", 10, 95, false)
gui.addDropdown("dd", 150, 70, 120, 24, { "Rouge", "Vert", "Bleu" }, 1)
gui.addSlider("sld", 10, 130, 200, 20, 0, 100, 50)
gui.addProgressBar("bar", 10, 160, 200, 14, 0, 100, 50)
gui.addGauge("gau", 230, 110, 70, 0, 100, 30)
gui.addButton("ok", "Valider", 10, 190, 90, 36)
gui.addButton("quit", "Quitter", 110, 190, 90, 36)

gui.onChange("sld", function()
  local v = gui.getValue("sld")
  gui.setValue("bar", v)
  gui.setValue("gau", v)
end)

gui.onClick("ok", function()
  gui.showMessage("Bonjour", "Salut " .. tostring(gui.getValue("name")))
end)

gui.onClick("quit", function()
  gui.confirm("Quitter", "Fermer l'interface ?", function(yes)
    if yes then gui.stop(); gui.done(); lcd.fillScreen(lcd.BLACK) end
  end, "Oui", "Non")
end)

gui.showForm("main")
gui.start()            -- la boucle principale traite le tactile
