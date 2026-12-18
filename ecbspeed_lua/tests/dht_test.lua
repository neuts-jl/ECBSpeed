-- Test du module "dht"  (src/api/ecbspeed_dht.cpp)
-- Lancement : fs.run("/tests/dht_test.lua")   ou   require("tests.dht_test")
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

local PIN = 4

test("constantes de type", function()
  check(dht.DHT11 ~= nil and dht.DHT22 ~= nil and dht.DHT11 ~= dht.DHT22, "DHT11/DHT22")
end)

test("new DHT22 / DHT11 + tostring", function()
  local a = dht.new(PIN, dht.DHT22)
  check(tostring(a):find("DHT22") or tostring(a):find("dht"), tostring(a))
  a:close()
  local b = dht.new(PIN, dht.DHT11)
  b:close()
end)

test("new refuse un type invalide", function()
  check(fails(dht.new, PIN, 99), "type 99")
  check(fails(dht.new, "x", dht.DHT22), "broche invalide")
end)

test("read : plages plausibles (si capteur present)", function()
  local s = dht.new(PIN, dht.DHT22)
  local ok, t, h = s:read(false, true)
  s:close()
  if not ok then skip("aucun capteur (" .. tostring(t) .. ")") end
  check(t > -41 and t < 81, "temperature: " .. t)
  check(h >= 0 and h <= 100, "humidite: " .. h)
end)

test("Fahrenheit = Celsius * 9/5 + 32", function()
  local s = dht.new(PIN, dht.DHT22)
  local okc, c = s:readTemperature(false, true)
  if not okc then s:close(); skip("aucun capteur") end
  sys.delay(2200)
  local okf, f = s:readTemperature(true, true)
  s:close()
  check(okf, "lecture F")
  check(math.abs(f - (c * 9 / 5 + 32)) < 2, "C=" .. c .. " F=" .. f)
end)

test("readHumidity", function()
  local s = dht.new(PIN, dht.DHT22)
  local ok, h = s:readHumidity(true)
  s:close()
  if not ok then skip("aucun capteur") end
  check(h >= 0 and h <= 100, "humidite: " .. h)
end)

test("close puis tostring", function()
  local s = dht.new(PIN, dht.DHT22)
  eq(s:close(), true)
  check(tostring(s):find("closed"), tostring(s))
end)

return summary("dht")
