-- Test du module "udp"  (src/api/ecbspeed_udp.cpp)
-- Lancement : fs.run("/tests/udp_test.lua")   ou   require("tests.udp_test")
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

local PORT = 4210
local ONLINE = wifi.isConnected()

test("send avant start echoue", function()
  udp.stop()
  check(fails(udp.send, "127.0.0.1", PORT, "x"), "send sans start")
  check(fails(udp.broadcast, PORT, "x"), "broadcast sans start")
end)

test("ip renvoie une chaine", function()
  eq(type(udp.ip()), "string")
end)

test("onReceive exige une fonction", function()
  check(fails(udp.onReceive, "pas une fonction"), "onReceive(string)")
  eq(udp.onReceive(function() end), true)
end)

test("start / stop", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  eq(udp.start(PORT), true)
  eq(udp.stop(), true)
end)

test("send : adresse invalide", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  udp.start(PORT)
  check(fails(udp.send, "pas.une.ip", PORT, "x"), "ip invalide")
  udp.stop()
end)

test("envoi vers soi-meme (loopback)", function()
  if not ONLINE then skip("pas de Wi-Fi") end
  udp.start(PORT)
  eq(udp.send(udp.ip(), PORT, "self"), true)
  eq(udp.broadcast(PORT, "bcast"), true)
  udp.stop()
end)

-- Test asynchrone : reception d'un message envoye a soi-meme
if ONLINE then
  local got = false
  udp.start(PORT)
  udp.onReceive(function(ip, port, data)
    if data == "ut-udp-async" and not got then
      got = true
      print("[ OK ]  reception UDP async de " .. ip .. ":" .. port)
      udp.stop()
    end
  end)
  udp.send(udp.ip(), PORT, "ut-udp-async")
  local chk
  chk = task.add(function()
    task.remove(chk)
    if not got then print("[FAIL]  aucune reception UDP async"); udp.stop() end
  end, 1500)
  print("[....]  test asynchrone udp lance, resultat dans ~1,5 s")
end

return summary("udp")
