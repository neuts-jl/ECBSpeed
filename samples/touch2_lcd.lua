mycyd=require("mycyd")
mycyd.init()

while true do
    local touched, y, x= touch.read()
    if touched then
        lcd.fillCircle(x, y, 3, lcd.CYAN)
        print("Touch verifie -> X:", x, "Y:", y)
    end
    sys.delay(20)
end
