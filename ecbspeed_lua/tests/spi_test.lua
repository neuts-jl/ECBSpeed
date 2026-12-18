-- Test du module "spi"  (src/api/ecbspeed_spi.cpp)
-- Lancement : fs.run("/tests/spi_test.lua")   ou   require("tests.spi_test")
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

-- Pour des valeurs significatives, relier MOSI a MISO (boucle).
local SCLK, MISO, MOSI, SS = 18, 19, 23, 5

test("begin avec table de broches", function()
  eq(spi.begin({ sclk = SCLK, miso = MISO, mosi = MOSI, ss = SS }), true)
end)

test("beginTransaction / endTransaction (valeurs par defaut et explicites)", function()
  eq(spi.beginTransaction(), true)
  eq(spi.endTransaction(), true)
  eq(spi.beginTransaction(2000000, 1, 0), true)
  eq(spi.endTransaction(), true)
end)

test("transfer 8/16/32 bits renvoient (true, entier)", function()
  spi.beginTransaction(1000000)
  local ok1, a = spi.transfer(0xA5)
  local ok2, b = spi.transfer16(0xA55A)
  local ok3, c = spi.transfer32(0x12345678)
  spi.endTransaction()
  eq(ok1, true); eq(ok2, true); eq(ok3, true)
  check(a >= 0 and a <= 0xFF, "8 bits")
  check(b >= 0 and b <= 0xFFFF, "16 bits")
  check(type(c) == "number", "32 bits")
end)

test("transferBytes : taille lue = taille demandee", function()
  spi.beginTransaction(1000000)
  local ok, rx = spi.transferBytes("\1\2\3\4", 4)
  eq(ok, true); eq(#rx, 4)
  local ok2, rx2 = spi.transferBytes("\1\2", 6)
  eq(ok2, true); eq(#rx2, 6)
  spi.endTransaction()
end)

test("boucle MOSI->MISO (si cablee)", function()
  spi.beginTransaction(1000000)
  local _, a = spi.transfer(0x5A)
  local _, b = spi.transfer(0xA5)
  spi.endTransaction()
  if a ~= 0x5A or b ~= 0xA5 then skip("MOSI/MISO non relies") end
  local _, w = spi.transfer16(0xBEEF)
  eq(w, 0xBEEF)
end)

test("arguments invalides", function()
  check(fails(spi.transfer), "transfer()")
  check(fails(spi.transferBytes), "transferBytes()")
end)

test("end", function()
  eq(spi["end"](), true)
end)

return summary("spi")
