-- Test du module "httpd"  (src/api/ecbspeed_httpd.cpp)
-- Lancement : fs.run("/tests/httpd_test.lua")   ou   require("tests.httpd_test")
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

test("get/post/root : validation des arguments", function()
  check(fails(httpd.get), "get()")
  check(fails(httpd.get, "/x"), "get sans callback")
  check(fails(httpd.post, "/x", "pas une fonction"), "post(callback invalide)")
  check(fails(httpd.get, 42, function() end), "chemin non texte")
end)

test("get/post enregistrent des routes", function()
  httpd.get("/ut/a", function() return "a" end)
  httpd.post("/ut/b", function() return "b" end)
  local r = httpd._routes
  if type(r) ~= "table" then skip("table interne _routes non exposee") end
  eq(type(r.GET["/ut/a"]), "function")
  eq(type(r.POST["/ut/b"]), "function")
end)

test("re-enregistrer une route remplace le callback", function()
  local f1 = function() return "1" end
  local f2 = function() return "2" end
  httpd.get("/ut/r", f1)
  httpd.get("/ut/r", f2)
  if type(httpd._routes) ~= "table" then skip("_routes non exposee") end
  eq(httpd._routes.GET["/ut/r"], f2)
end)

test("root accepte un chemin ou rien", function()
  httpd.root("/www")
  httpd.root("www/")
  httpd.root()
end)

test("start sans reseau echoue", function()
  if ONLINE then skip("Wi-Fi connecte") end
  check(fails(httpd.start, 8081), "start hors ligne")
end)

test("start / stop (reseau requis)", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  eq(httpd.start(8081), true)
  eq(httpd.stop(), true)
  eq(httpd.start(), true) -- port 80 par defaut
  eq(httpd.stop(), true)
end)

test("stop quand deja arrete", function()
  eq(httpd.stop(), true)
end)

if ONLINE then
  httpd.get("/ut/ping", function(req) return { code = 200, type = "text/plain", body = "pong" } end)
  httpd.start(80)
  print("[INFO]  serveur de test actif : http://" .. select(2, wifi.ip()) .. "/ut/ping  (httpd.stop() pour l'arreter)")
end

return summary("httpd")
