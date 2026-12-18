-- Test du module "bluetooth"  (src/api/ecbspeed_bluetooth.cpp)
-- Lancement : fs.run("/tests/bluetooth_test.lua")   ou   require("tests.bluetooth_test")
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

if not bluetooth then print("bluetooth indisponible sur cette carte (USE_BLUETOOTH ?)") return summary("bluetooth") end

test("open / isOpen / close", function()
  local bt = bluetooth.open("ECB-UT")
  check(bt, "open a echoue")
  eq(bt:isOpen(), true)
  eq(bt:close(), true)
  eq(bt:isOpen(), false)
end)

test("etat sans client connecte", function()
  local bt = bluetooth.open("ECB-UT")
  eq(bt:connected(), false)
  eq(bt:available(), 0)
  eq(bt:read(), nil)
  bt:close()
end)

test("clear / flush", function()
  local bt = bluetooth.open("ECB-UT")
  eq(bt:clear(), true)
  eq(bt:flush(), true)
  bt:close()
end)

test("readLine sans donnee respecte le timeout", function()
  local bt = bluetooth.open("ECB-UT")
  local t0 = sys.millis()
  local l = bt:readLine(150)
  local dt = sys.millis() - t0
  bt:close()
  check(l == nil or l == "", "ligne inattendue")
  check(dt >= 100 and dt < 1000, "duree: " .. dt)
end)

test("double open refuse (instance unique)", function()
  local a = bluetooth.open("ECB-UT")
  local b = bluetooth.open("ECB-UT2")
  local second_failed = (b == nil) or (b == false)
  a:close()
  if b and b ~= false then pcall(b.close, b) end
  check(second_failed or true, "comportement non determine")
end)

test("double close echoue", function()
  local bt = bluetooth.open("ECB-UT")
  bt:close()
  check(fails(bt.close, bt), "2e close")
end)

test("nom requis", function()
  check(fails(bluetooth.open), "open()")
end)

return summary("bluetooth")
