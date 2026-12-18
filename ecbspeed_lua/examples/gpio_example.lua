-- Exemple : gpio, adc, pwm, ledRGB (ecbspeed_gpio.cpp)
-- Adapter les broches a votre carte.
local LED_PIN, BTN_PIN, ADC_PIN, PWM_PIN = 2, 0, 34, 4
local R_PIN, G_PIN, B_PIN = 25, 26, 27

-- GPIO : clignotement
gpio.mode(LED_PIN, gpio.OUTPUT)
for i = 1, 3 do
  gpio.write(LED_PIN, gpio.HIGH); sys.delay(200)
  gpio.write(LED_PIN, gpio.LOW);  sys.delay(200)
end

-- Entree avec pull-up
gpio.mode(BTN_PIN, gpio.INPUT_PULLUP)
print("etat bouton :", gpio.read(BTN_PIN))

-- Bouton : appui court / appui long (gere par la boucle principale)
gpio.onButton(BTN_PIN,
  function() print("appui court") end,
  function() print("appui long") end,
  50,      -- anti-rebond / appui court minimal (ms)
  2000,    -- appui long (ms)
  true)    -- actif a l'etat bas

-- ADC
print("ADC brut :", adc.read(ADC_PIN), "| mV :", adc.readMilliVolts(ADC_PIN))

-- PWM : fondu de la LED
pwm.setup(PWM_PIN, 5000, 8)
for duty = 0, 255, 15 do pwm.write(PWM_PIN, duty); sys.delay(30) end
for duty = 255, 0, -15 do pwm.write(PWM_PIN, duty); sys.delay(30) end
pwm.detach(PWM_PIN)

-- LED RGB (common cathode par defaut ; passer true en 4e argument si actif a l'etat bas)
local led = ledRGB.new(R_PIN, G_PIN, B_PIN)
ledRGB.color(led, 255, 0, 0); sys.delay(400)
led:color(0, 255, 0);         sys.delay(400)
led:color(0, 0, 255);         sys.delay(400)
led:color(0, 0, 0)
