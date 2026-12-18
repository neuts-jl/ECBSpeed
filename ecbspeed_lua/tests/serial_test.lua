-- Test du module "serial"  (src/api/ecbspeed_serial.cpp)
-- Lancement : fs.run("/tests/serial_test.lua")   ou   require("tests.serial_test")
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

-- UART2 (RX=16, TX=17). Relier 16<->17 pour activer les tests de boucle.
local UART, RX, TX = 2, 16, 17

test("open / isOpen / close", function()
  local p = serial.open(UART, 115200, RX, TX)
  check(p, "open a echoue")
  eq(p:isOpen(), true)
  eq(p:close(), true)
  eq(p:isOpen(), false)
end)

test("double close echoue", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:close()
  check(fails(p.close, p), "2e close")
end)

test("numero d'UART invalide", function()
  check(fails(serial.open, 99), "UART 99")
end)

test("tostring", function()
  local p = serial.open(UART, 9600, RX, TX)
  check(tostring(p):find("UART"), tostring(p))
  p:close()
end)

test("write renvoie le nombre d'octets", function()
  local p = serial.open(UART, 115200, RX, TX)
  eq(p:write("hello"), 5)
  p:flush(); p:clear()
  p:close()
end)

test("read sans donnee -> nil", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:clear()
  eq(p:read(), nil)
  eq(p:available(), 0)
  p:close()
end)

test("boucle TX->RX : write / available / read", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:clear()
  p:write("ABCDEF"); p:flush(); sys.delay(50)
  if p:available() == 0 then p:close(); skip("TX2/RX2 non relies") end
  eq(p:available(), 6)
  eq(p:read(3), "ABC")
  eq(p:read(), "DEF")
  p:close()
end)

test("boucle : readLine", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:clear()
  p:write("ligne un\nligne deux\n"); p:flush(); sys.delay(50)
  if p:available() == 0 then p:close(); skip("TX2/RX2 non relies") end
  eq(p:readLine(500), "ligne un")
  eq(p:readLine(500), "ligne deux")
  p:close()
end)

test("readLine sans donnee respecte le timeout", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:clear()
  local t0 = sys.millis()
  local l = p:readLine(150)
  local dt = sys.millis() - t0
  p:close()
  check(l == nil or l == "", "ligne inattendue: " .. tostring(l))
  check(dt >= 100 and dt < 1000, "duree: " .. dt)
end)

test("operations apres close echouent", function()
  local p = serial.open(UART, 115200, RX, TX)
  p:close()
  check(fails(p.flush, p), "flush apres close")
end)

return summary("serial")
