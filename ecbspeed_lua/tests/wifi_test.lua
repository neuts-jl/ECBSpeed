-- Test du module "wifi"  (src/api/ecbspeed_wifi.cpp)
-- Lancement : fs.run("/tests/wifi_test.lua")   ou   require("tests.wifi_test")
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

-- Renseigner SSID/PASS pour tester la connexion reelle (sinon ces tests sont ignores).
local SSID, PASS = nil, nil

test("isConnected renvoie un booleen", function()
  eq(type(wifi.isConnected()), "boolean")
end)

test("status : table complete", function()
  local ok, st = wifi.status()
  eq(ok, true)
  eq(type(st.connected), "boolean")
  eq(type(st.ssid), "string")
  eq(type(st.ip), "string")
  eq(type(st.rssi), "number")
  check(st.mac:match("^%x%x:%x%x:%x%x:%x%x:%x%x:%x%x$"), "MAC: " .. tostring(st.mac))
end)

test("status coherent avec isConnected", function()
  local _, st = wifi.status()
  eq(st.connected, wifi.isConnected())
  if not st.connected then eq(st.ip, "0.0.0.0") end
end)

test("ip : echec si non connecte, adresse sinon", function()
  if wifi.isConnected() then
    local ok, ip = wifi.ip()
    eq(ok, true)
    check(ip:match("^%d+%.%d+%.%d+%.%d+$"), "ip: " .. tostring(ip))
  else
    check(fails(wifi.ip), "ip sans connexion")
  end
end)

test("showStatus ne plante pas", function()
  eq(wifi.showStatus(), true)
end)

test("scan (si deconnecte) : champs des reseaux", function()
  if wifi.isConnected() then skip("deja connecte : scan refuse") end
  local ok, list = wifi.scan()
  eq(ok, true)
  eq(type(list), "table")
  if #list == 0 then skip("aucun reseau visible") end
  local n = list[1]
  eq(type(n.ssid), "string"); eq(type(n.rssi), "number")
  eq(type(n.channel), "number"); eq(type(n.auth), "string")
  check(n.rssi < 0, "rssi doit etre negatif")
end)

test("scan refuse si connecte", function()
  if not wifi.isConnected() then skip("non connecte") end
  check(fails(wifi.scan), "scan alors que connecte")
end)

test("showScan", function()
  if wifi.isConnected() then skip("deja connecte") end
  eq(wifi.showScan(), true)
end)

test("connect : arguments invalides", function()
  check(fails(wifi.connect), "connect()")
  check(fails(wifi.ap), "ap()")
end)

test("connect a un reseau inexistant echoue", function()
  if wifi.isConnected() then skip("deja connecte") end
  check(fails(wifi.connect, "__reseau_inexistant_" .. sys.millis()), "connexion improbable")
end)

test("connect reel + disconnect", function()
  if not SSID then skip("SSID/PASS non renseignes") end
  if wifi.isConnected() then wifi.disconnect() end
  eq(wifi.connect(SSID, PASS), true)
  eq(wifi.isConnected(), true)
  eq(wifi.disconnect(), true)
  eq(wifi.isConnected(), false)
end)

test("disconnect sans connexion reussit", function()
  eq(wifi.disconnect(), true)
end)

test("ap demarre un point d'acces", function()
  eq(wifi.ap("ESP32-UT-" .. (sys.millis() % 1000), "12345678"), true)
  wifi.disconnect()
end)

return summary("wifi")
