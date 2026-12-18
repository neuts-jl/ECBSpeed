-- Test du module "webdav"  (src/api/ecbspeed_webdav.cpp)
-- Lancement : fs.run("/tests/webdav_test.lua")   ou   require("tests.webdav_test")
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

if not webdav then print("%s indisponible sur cette carte") return summary("webdav") end
local ONLINE = wifi.isConnected()

test("isrunning renvoie un booleen", function()
  eq(type(webdav.isrunning()), "boolean")
end)

test("status : table complete", function()
  local ok, st = webdav.status()
  eq(ok, true)
  eq(type(st.running), "boolean")
  eq(type(st.port), "number")
  eq(type(st.ip), "string")
end)

test("showStatus", function()
  eq(webdav.showStatus(), true)
end)

test("start sans reseau echoue", function()
  if ONLINE then skip("Wi-Fi connecte") end
  check(fails(webdav.start, 8082), "start hors ligne")
end)

test("start / status / stop (reseau requis)", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  eq(webdav.start(8082), true)
  eq(webdav.isrunning(), true)
  local _, st = webdav.status()
  eq(st.running, true); eq(st.port, 8082)
  eq(webdav.stop(), true)
  eq(webdav.isrunning(), false)
end)

test("stop quand deja arrete", function()
  eq(webdav.stop(), true)
end)

return summary("webdav")
