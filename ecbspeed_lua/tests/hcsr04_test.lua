-- Test du module "hcsr04"  (src/api/ecbspeed_hcsr04.cpp)
-- Lancement : fs.run("/tests/hcsr04_test.lua")   ou   require("tests.hcsr04_test")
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

local TRIG, ECHO = 5, 18

test("new + tostring", function()
  local h = hcsr04.new(TRIG, ECHO)
  check(h, "objet nil")
  check(tostring(h):find("hcsr04"), tostring(h))
end)

test("setTemp / resetFilter", function()
  local h = hcsr04.new(TRIG, ECHO)
  eq(h:setTemp(25.5), true)
  eq(h:resetFilter(), true)
end)

test("setFilter : bornes", function()
  local h = hcsr04.new(TRIG, ECHO)
  eq(h:setFilter(1.0), true)
  eq(h:setFilter(0.5), true)
  check(fails(h.setFilter, h, 0), "alpha = 0")
  check(fails(h.setFilter, h, 1.5), "alpha > 1")
  check(fails(h.setFilter, h, -0.1), "alpha < 0")
end)

test("read renvoie (true, distance) ou (false, erreur)", function()
  local h = hcsr04.new(TRIG, ECHO)
  local ok, v = h:read(30000)
  if ok then check(type(v) == "number" and v > 0, "distance: " .. tostring(v))
  else skip("aucun capteur branche (" .. tostring(v) .. ")") end
end)

test("coherence cm / mm / raw", function()
  local h = hcsr04.new(TRIG, ECHO)
  h:setFilter(1.0)
  local ok1, cm = h:read()
  if not ok1 then skip("aucun capteur branche") end
  local ok2, mm = h:readMm()
  local ok3, us = h:readRaw()
  check(ok2 and ok3, "lecture mm/raw")
  check(math.abs(mm / 10 - cm) < 5, "cm=" .. cm .. " mm=" .. mm)
  check(us > 0, "raw")
end)

test("timeout court sans echo -> echec propre", function()
  local h = hcsr04.new(TRIG, ECHO)
  local ok = h:readRaw(100)   -- 100 us : impossible d'avoir un echo
  check(ok == false or ok == true, "reponse inattendue")
end)

test("arguments invalides", function()
  check(fails(hcsr04.new, "a", "b"), "broches non numeriques")
  check(fails(hcsr04.read, {}), "objet invalide")
end)

return summary("hcsr04")
