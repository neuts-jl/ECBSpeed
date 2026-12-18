mycyd=require("mycyd")
mycyd.init()
require("gui")

gui.init()
gui.setKeyboard("azerty")
gui.createForm("dashboard", 0x1082) -- Fond sombre (RGB565)
gui.addToggle("toggle_power", "Alimentation", 220, 45, true, 0x07E0)
gui.addLabel("lbl_slider", "Puissance (0 - 100) :", 20, 65, 0xFFFF)
gui.addSlider("slider_val", 20, 85, 280, 20, 0, 100, 45, 0x07FF)
gui.addGauge("gauge_temp", 40, 150, 90, 0, 100, 45, 0xF800)
gui.addProgressBar("progress_level", 150, 150, 150, 25, 0, 100, 45, 0x07E0)
local options = {"Mode Eco", "Mode Normal", "Mode Sport"}
gui.addDropdown("combo_mode", 20, 20, 180, 20, options, 2, 0xFFFF, 0x2104)
gui.addButton("btn_close","X",240,20,20,20,false,lcd.WHITE, lcd.BLUE)
gui.addNumericSpinner("sp1", 150, 180, 100, 30, 10, 100, 50,3)
gui.onClick("btn_close", function(formId)
        lcd.setLight(0)
    end)
gui.onChange("slider_val", function(formId)
        local val = gui.getValue("slider_val")
        gui.setValue("gauge_temp", val)
        gui.setValue("progress_level", val)
    end)

gui.showForm("dashboard")


