-- Test du module "i2c"  (src/api/ecbspeed_i2c.cpp)
-- Lancement : fs.run("/tests/i2c_test.lua")   ou   require("tests.i2c_test")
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

local SDA, SCL = 21, 22

test("begin (table d'options)", function()
  eq(i2c.begin({ sda = SDA, scl = SCL, freq = 100000 }), true)
end)

test("setClock", function()
  eq(i2c.setClock(400000), true)
  eq(i2c.setClock(100000), true)
end)

test("scan renvoie (true, table d'adresses 1..126)", function()
  local ok, list = i2c.scan()
  eq(ok, true)
  eq(type(list), "table")
  for _, a in ipairs(list) do check(a >= 1 and a <= 126, "adresse hors plage: " .. a) end
end)

test("ecriture : entier, chaine, endTransmission", function()
  eq(i2c.beginTransmission(0x3C), true)
  local ok, n = i2c.write(0x00)
  eq(ok, true); eq(n, 1)
  local ok2, n2 = i2c.write("\1\2\3")
  eq(ok2, true); eq(n2, 3)
  local ok3, code = i2c.endTransmission()
  eq(ok3, true)
  check(type(code) == "number" and code >= 0 and code <= 5, "code erreur: " .. tostring(code))
end)

test("endTransmission sur adresse absente != 0 (NACK)", function()
  i2c.beginTransmission(0x7A)
  local _, code = i2c.endTransmission()
  local found = false
  for _, a in ipairs(select(2, i2c.scan())) do if a == 0x7A then found = true end end
  if found then skip("un peripherique repond en 0x7A") end
  check(code ~= 0, "NACK attendu, code=" .. tostring(code))
end)

test("requestFrom / available / read / readBytes", function()
  local ok, addrs = i2c.scan()
  if #addrs == 0 then skip("aucun peripherique I2C sur le bus") end
  local a = addrs[1]
  local ok1, n = i2c.requestFrom(a, 2)
  eq(ok1, true)
  local _, avail = i2c.available()
  eq(avail, n)
  if n > 0 then
    local okr, b = i2c.read()
    eq(okr, true); check(b >= 0 and b <= 255, "octet")
  end
  i2c.requestFrom(a, 2)
  local okb, s = i2c.readBytes(2)
  eq(okb, true); check(#s <= 2, "trop d'octets")
end)

test("read sans donnee echoue", function()
  i2c.requestFrom(0x7A, 0)
  check(fails(i2c.read), "read devrait echouer")
end)

test("arguments invalides", function()
  check(fails(i2c.beginTransmission, "x"), "adresse non numerique")
  check(fails(i2c.requestFrom, 0x3C), "quantite manquante")
end)

test("end puis appels sans bus echouent", function()
  eq(i2c["end"](), true)
  check(fails(i2c.scan), "scan apres end")
  i2c.begin({ sda = SDA, scl = SCL })
  i2c["end"]()
end)

return summary("i2c")
