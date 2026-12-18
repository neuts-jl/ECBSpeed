-- Test du module "hx711"  (src/api/ecbspeed_hx711.cpp)
-- Lancement : fs.run("/tests/hx711_test.lua")   ou   require("tests.hx711_test")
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

local DOUT, SCK = 16, 17

test("new (table) + tostring", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  check(h, "objet nil")
  check(tostring(h):find("hx711"), tostring(h))
  h:close()
end)

test("new exige dout et sck", function()
  check(fails(hx711.new, { dout = DOUT }), "sck manquant")
  check(fails(hx711.new, { sck = SCK }), "dout manquant")
end)

test("scale : set/get", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  eq(h:setScale(2.5), true)
  local ok, s = h:getScale()
  eq(ok, true); check(math.abs(s - 2.5) < 1e-6, "scale=" .. tostring(s))
  h:close()
end)

test("offset : set/get", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  eq(h:setOffset(12345), true)
  local ok, o = h:getOffset()
  eq(ok, true); eq(o, 12345)
  h:close()
end)

test("isReady / isBusy renvoient des booleens", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  local ok1, r = h:isReady()
  local ok2, b = h:isBusy()
  eq(ok1, true); eq(type(r), "boolean")
  eq(ok2, true); eq(b, false)
  h:close()
end)

test("powerDown / powerUp", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  eq(h:powerDown(), true)
  eq(h:powerUp(), true)
  h:close()
end)

test("read est non bloquant (retour immediat)", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  local t0 = sys.millis()
  h:read(function() end, 500)
  local dt = sys.millis() - t0
  check(dt < 100, "appel bloquant: " .. dt .. " ms")
  -- on laisse expirer avant fermeture
  _G.__hx_keep = h
end)

test("close", function()
  local h = hx711.new({ dout = DOUT, sck = SCK })
  eq(h:close(), true)
  check(tostring(h):find("closed"), tostring(h))
end)

-- Test asynchrone : le callback doit etre appele (ok=true ou timeout ok=false).
do
  local h = hx711.new({ dout = DOUT, sck = SCK })
  local started = sys.millis()
  h:read(function(ok, v)
    print(string.format("[ OK ]  callback async appele apres %d ms (ok=%s, valeur=%s)",
      sys.millis() - started, tostring(ok), tostring(v)))
    h:close()
    if _G.__hx_keep then _G.__hx_keep:close(); _G.__hx_keep = nil end
  end, 300)
  print("[....]  test asynchrone hx711 lance, resultat dans ~0,5 s")
end

return summary("hx711")
