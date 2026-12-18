-- Test du module "touch"  (src/api/ecbspeed_touch.cpp)
-- Lancement : fs.run("/tests/touch_test.lua")   ou   require("tests.touch_test")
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

if not touch then print("%s indisponible sur cette carte") return summary("touch") end
local CFG = { driver = "xpt2046", cs = 21, irq = 27, mosi = 23, miso = 19, sclk = 18, width = 320, height = 240 }

test("init", function()
  local ok, err = touch.init(CFG)
  if not ok then error("init impossible: " .. tostring(err), 0) end
end)

test("read sans contact : touched=false", function()
  local touched, x, y = touch.read()
  eq(type(touched), "boolean")
  if touched then skip("ecran touche pendant le test") end
end)

test("readRaw : coherent avec read", function()
  local t, rx, ry = touch.readRaw()
  eq(type(t), "boolean")
  if t then check(type(rx) == "number" and type(ry) == "number", "coordonnees") end
end)

test("setCalib", function()
  eq(touch.setCalib(200, 3900, 240, 3800), true)
  check(fails(touch.setCalib, 1, 2), "arguments manquants")
end)

test("setRotation", function()
  for m = 0, 3 do eq(touch.setRotation(m), true) end
  touch.setRotation(0)
end)

test("setOrientation", function()
  eq(touch.setOrientation(false), true)
  eq(touch.setOrientation(true, true, false), true)
  touch.setOrientation(false, false, false)
end)

test("lecture manuelle : toucher l'ecran dans les 5 s (facultatif)", function()
  local t0 = sys.millis()
  while sys.millis() - t0 < 5000 do
    local t, x, y = touch.read()
    if t then
      check(x >= 0 and y >= 0, "coordonnees negatives")
      print("   contact en", x, y)
      return
    end
    sys.delay(20)
  end
  skip("aucun contact detecte")
end)

return summary("touch")
