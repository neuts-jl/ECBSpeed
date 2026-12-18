-- Test du module "ide"  (src/api/ecbspeed_ide.cpp)
-- Lancement : fs.run("/tests/ide_test.lua")   ou   require("tests.ide_test")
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

local ONLINE = wifi.isConnected()

test("status renvoie une table", function()
  local r1, r2 = ide.status()
  local t = (type(r1) == "table") and r1 or r2
  eq(type(t), "table")
end)

test("stop quand arrete", function()
  eq(ide.stop(), true)
end)

test("start / stop (port par defaut et explicite)", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  eq(ide.start(8090), true)
  eq(ide.stop(), true)
  eq(ide.start(), true)
  eq(ide.stop(), true)
end)

test("start : port invalide", function()
  check(fails(ide.start, "abc"), "port non numerique")
end)

return summary("ide")
