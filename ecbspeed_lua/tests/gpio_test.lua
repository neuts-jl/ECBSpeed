-- Test du module "gpio"  (src/api/ecbspeed_gpio.cpp)
-- Lancement : fs.run("/tests/gpio_test.lua")   ou   require("tests.gpio_test")
-- Sortie    : [ OK ] / [FAIL] / [SKIP] par test, puis un resume ; renvoie true si aucun echec.
-- Les tests dependant du materiel ou du reseau sont ignores (SKIP) s'ils ne sont pas disponibles.
-- ---------------------------------------------------------------------
-- Mini harness (autonome, aucune dependance)
-- ---------------------------------------------------------------------
local pass, fail, skipped = 0, 0, 0
local prev_break = sys.getBreakError()
sys.setBreakError(false) -- les API renvoient (false, "msg") au lieu de lever une erreur

local function skip(why) error({ skip = why }, 0) end
local function check(cond, msg) if not cond then error(msg or "assertion failed", 0) end end
local function eq(got, want, msg)
  if got ~= want then
    error((msg or "eq") .. ": attendu " .. tostring(want) .. ", obtenu " .. tostring(got), 0)
  end
end
-- true si l'appel leve une erreur OU renvoie false en premier resultat
local function fails(f, ...)
  local r = table.pack(pcall(f, ...))
  if not r[1] then return true end
  return r[2] == false
end
local function test(name, fn)
  local okp, err = pcall(fn)
  if okp then
    pass = pass + 1; print("[ OK ]  " .. name)
  elseif type(err) == "table" and err.skip then
    skipped = skipped + 1; print("[SKIP]  " .. name .. " (" .. err.skip .. ")")
  else
    fail = fail + 1; print("[FAIL]  " .. name .. " -> " .. tostring(err))
  end
end
local function summary(mod)
  sys.setBreakError(prev_break)
  print(string.format("== %s : %d ok, %d echec(s), %d ignore(s)", mod, pass, fail, skipped))
  return fail == 0
end
-- ---------------------------------------------------------------------

-- Broches de test (modifiables). OUT_PIN ne doit rien piloter de critique.
local OUT_PIN, PWM_PIN, ADC_PIN = 2, 4, 34
local R_PIN, G_PIN, B_PIN = 25, 26, 27

test("constantes gpio", function()
  eq(gpio.INPUT, 0); eq(gpio.OUTPUT, 1)
  eq(gpio.INPUT_PULLUP, 2); eq(gpio.INPUT_PULLDOWN, 3)
  eq(gpio.LOW, 0); eq(gpio.HIGH, 1)
end)

test("sortie : write puis read", function()
  eq(gpio.mode(OUT_PIN, gpio.OUTPUT), true)
  eq(gpio.write(OUT_PIN, gpio.HIGH), true)
  eq(gpio.read(OUT_PIN), 1)
  gpio.write(OUT_PIN, gpio.LOW)
  eq(gpio.read(OUT_PIN), 0)
end)

test("read renvoie 0 ou 1 en entree pull-up", function()
  gpio.mode(OUT_PIN, gpio.INPUT_PULLUP)
  local v = gpio.read(OUT_PIN)
  check(v == 0 or v == 1, "valeur: " .. tostring(v))
  gpio.mode(OUT_PIN, gpio.INPUT_PULLDOWN)
  local w = gpio.read(OUT_PIN)
  check(w == 0 or w == 1, "valeur: " .. tostring(w))
end)

test("arguments invalides", function()
  check(fails(gpio.mode, "x", gpio.OUTPUT), "mode(pin string)")
  check(fails(gpio.write, nil, 1), "write(nil)")
  check(fails(gpio.read), "read()")
end)

test("onButton enregistre un ecouteur", function()
  eq(gpio.onButton(OUT_PIN, function() end, function() end, 50, 1000, true), true)
end)

test("adc.read dans 0-4095", function()
  local v = adc.read(ADC_PIN)
  check(type(v) == "number" and v >= 0 and v <= 4095, "adc.read=" .. tostring(v))
end)

test("adc.readMilliVolts coherent (0-3900 mV)", function()
  local mv = adc.readMilliVolts(ADC_PIN)
  check(type(mv) == "number" and mv >= 0 and mv <= 3900, "mV=" .. tostring(mv))
end)

test("pwm setup / write / detach", function()
  eq(pwm.setup(PWM_PIN, 5000, 8), true)
  eq(pwm.write(PWM_PIN, 128), true)
  eq(pwm.write(PWM_PIN, 0), true)
  eq(pwm.detach(PWM_PIN), true)
end)

test("pwm : valeurs par defaut de frequence/resolution", function()
  eq(pwm.setup(PWM_PIN, 1000), true)
  pwm.detach(PWM_PIN)
end)

test("pwm : arguments invalides", function()
  check(fails(pwm.setup, "x", 5000), "setup(pin string)")
  check(fails(pwm.write), "write()")
end)

test("ledRGB : creation et couleurs", function()
  local led = ledRGB.new(R_PIN, G_PIN, B_PIN)
  check(led, "objet nil")
  eq(ledRGB.color(led, 255, 0, 0), true)
  eq(led:color(0, 255, 0), true)
  eq(led:color(0, 0, 0), true)
end)

test("ledRGB : active_low et arguments invalides", function()
  local led = ledRGB.new(R_PIN, G_PIN, B_PIN, true)
  eq(led:color(10, 20, 30), true)
  led:color(0, 0, 0)
  check(fails(ledRGB.new, "r", "g", "b"), "broches non numeriques")
  check(fails(ledRGB.color, {}, 1, 2, 3), "objet invalide")
end)

return summary("gpio")
