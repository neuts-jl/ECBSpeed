-- Test du module "mqtt"  (src/api/ecbspeed_mqtt.cpp)
-- Lancement : fs.run("/tests/mqtt_test.lua")   ou   require("tests.mqtt_test")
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

local HOST, PORT = "test.mosquitto.org", 1883
local ONLINE = wifi.isConnected()

mqtt.disconnect()

test("init", function()
  eq(mqtt.init(HOST, PORT), true)
  eq(mqtt.init(HOST), true) -- port 1883 par defaut
  check(fails(mqtt.init), "init sans hote")
end)

test("onMessage exige une fonction", function()
  eq(mqtt.onMessage(function() end), true)
  check(fails(mqtt.onMessage, "x"), "onMessage(string)")
end)

test("publish/subscribe/unsubscribe sans connexion echouent", function()
  check(fails(mqtt.publish, "t", "p"), "publish")
  check(fails(mqtt.subscribe, "t"), "subscribe")
  check(fails(mqtt.unsubscribe, "t"), "unsubscribe")
end)

test("disconnect sans connexion reussit", function()
  eq(mqtt.disconnect(), true)
end)

test("connect : client_id obligatoire", function()
  check(fails(mqtt.connect), "connect()")
end)

test("connexion reelle + publish/subscribe", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  mqtt.init(HOST, PORT)
  local ok, err = mqtt.connect("ecbspeed-ut-" .. sys.millis())
  if not ok then skip("broker injoignable: " .. tostring(err)) end
  eq(mqtt.subscribe("ecbspeed/ut/#"), true)
  eq(mqtt.publish("ecbspeed/ut/x", "1"), true)
  eq(mqtt.publish("ecbspeed/ut/y", "2", false), true)
  eq(mqtt.unsubscribe("ecbspeed/ut/#"), true)
  eq(mqtt.disconnect(), true)
end)

-- Test asynchrone : aller-retour publish -> onMessage
if ONLINE then
  mqtt.init(HOST, PORT)
  local topic = "ecbspeed/ut/" .. sys.millis()
  local got = false
  mqtt.onMessage(function(t, p)
    if t == topic and p == "pong" and not got then
      got = true
      print("[ OK ]  aller-retour MQTT async")
      mqtt.disconnect()
    end
  end)
  if mqtt.connect("ecbspeed-ut-a-" .. sys.millis()) then
    mqtt.subscribe(topic)
    mqtt.publish(topic, "pong")
    local chk
    chk = task.add(function()
      task.remove(chk)
      if not got then print("[FAIL]  aucun message MQTT recu (async)"); mqtt.disconnect() end
    end, 3000)
    print("[....]  test asynchrone mqtt lance, resultat dans ~3 s")
  end
end

return summary("mqtt")
