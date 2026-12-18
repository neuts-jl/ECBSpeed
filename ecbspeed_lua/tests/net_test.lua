-- Test du module "net"  (src/api/ecbspeed_net.cpp)
-- Lancement : fs.run("/tests/net_test.lua")   ou   require("tests.net_test")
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
local function need_net() if not ONLINE then skip("pas de connexion Wi-Fi") end end

test("sans Wi-Fi : ping/get/time echouent proprement", function()
  if ONLINE then skip("connecte") end
  check(fails(net.ping, "8.8.8.8", 1), "ping")
  check(fails(net.get, "http://example.com/"), "get")
  check(fails(net.post, "http://example.com/", "x"), "post")
end)

test("arguments invalides", function()
  check(fails(net.resolve), "resolve()")
  check(fails(net.get), "get()")
  check(fails(net.post, "http://example.com/"), "post sans payload")
  check(fails(net.send, "1.2.3.4"), "send incomplet")
end)

test("resolve : localhost / nom valide", function()
  need_net()
  local ok, ip = net.resolve("example.com")
  eq(ok, true)
  check(ip:match("^%d+%.%d+%.%d+%.%d+$"), "ip: " .. tostring(ip))
end)

test("resolve : nom inexistant", function()
  need_net()
  check(fails(net.resolve, "nom-inexistant-" .. sys.millis() .. ".invalid"), "devrait echouer")
end)

test("pings : table de statistiques", function()
  need_net()
  local ok, r = net.pings("8.8.8.8", 2)
  eq(ok, true)
  eq(r.host, "8.8.8.8")
  check(r.sent == 2 and r.received <= r.sent, "sent/received")
  eq(r.lost, r.sent - r.received)
  check(r.loss >= 0 and r.loss <= 100, "loss")
end)

test("ping (affichage)", function()
  need_net()
  eq(net.ping("8.8.8.8", 1), true)
end)

test("get : contenu HTTP", function()
  need_net()
  local ok, body = net.get("http://example.com/")
  eq(ok, true)
  check(#body > 100 and body:lower():find("<html"), "corps inattendu")
end)

test("get : URL injoignable", function()
  need_net()
  check(fails(net.get, "http://nom-inexistant-" .. sys.millis() .. ".invalid/"), "devrait echouer")
end)

test("post : renvoie (true, corps, code)", function()
  need_net()
  local ok, body, code = net.post("http://httpbin.org/post", "a=1", "application/x-www-form-urlencoded")
  if not ok then skip("httpbin injoignable: " .. tostring(body)) end
  eq(code, 200)
end)

test("wget vers un fichier", function()
  need_net()
  if #fs.list() == 0 then fs.mount("internal") end
  local ok, size = net.wget("http://example.com/", "/ut_net.html")
  eq(ok, true)
  check(size > 100, "taille: " .. tostring(size))
  eq(fs.info("/ut_net.html").size, size)
  fs.remove("/ut_net.html")
end)

test("wget vers une chaine", function()
  need_net()
  local ok, s = net.wget("http://example.com/")
  eq(ok, true); check(#s > 100, "contenu vide")
end)

test("time : synchronisation NTP", function()
  need_net()
  local ok, ts = net.time("pool.ntp.org")
  eq(ok, true)
  check(ts > 1700000000, "timestamp: " .. tostring(ts))
end)

test("send UDP", function()
  need_net()
  eq(net.send("127.0.0.1", 9, "ping"), true)
end)

return summary("net")
