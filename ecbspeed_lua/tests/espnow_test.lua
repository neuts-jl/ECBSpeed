-- Test du module "espnow"  (src/api/ecbspeed_espnow.cpp)
-- Lancement : fs.run("/tests/espnow_test.lua")   ou   require("tests.espnow_test")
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

if not espnow then print("%s indisponible sur cette carte") return summary("espnow") end
local BCAST = "FF:FF:FF:FF:FF:FF"

test("mac : format AA:BB:CC:DD:EE:FF", function()
  check(espnow.mac():match("^%x%x:%x%x:%x%x:%x%x:%x%x:%x%x$"), "MAC: " .. tostring(espnow.mac()))
end)

test("callbacks : onReceive / onSent exigent une fonction", function()
  eq(espnow.onReceive(function() end), true)
  eq(espnow.onSent(function() end), true)
  check(fails(espnow.onReceive, 1), "onReceive(1)")
  check(fails(espnow.onSent, "x"), "onSent(string)")
end)

test("send avant init echoue", function()
  espnow.stop()
  check(fails(espnow.send, BCAST, "x"), "send sans init")
end)

test("init / stop", function()
  eq(espnow.init(), true)
  eq(espnow.stop(), true)
end)

test("start (init + demarrage) puis stop", function()
  eq(espnow.start(), true)
  eq(espnow.stop(), true)
end)

test("addPeer / removePeer", function()
  espnow.start()
  eq(espnow.addPeer(BCAST), true)
  eq(espnow.removePeer(BCAST), true)
  espnow.stop()
end)

test("MAC invalide refusee", function()
  espnow.start()
  check(fails(espnow.addPeer, "pas-une-mac"), "addPeer")
  check(fails(espnow.removePeer, "12:34"), "removePeer")
  check(fails(espnow.send, "ZZ:ZZ:ZZ:ZZ:ZZ:ZZ", "x"), "send")
  espnow.stop()
end)

test("send : limite de 250 octets", function()
  espnow.start(); espnow.addPeer(BCAST)
  eq(espnow.send(BCAST, string.rep("a", 250)), true)
  check(fails(espnow.send, BCAST, string.rep("a", 251)), "251 octets")
  espnow.stop()
end)

-- Test asynchrone : onSent doit etre appele apres un envoi broadcast
do
  local called = false
  espnow.onSent(function(mac, ok)
    if not called then
      called = true
      print("[ OK ]  onSent appele (mac=" .. tostring(mac) .. ", succes=" .. tostring(ok) .. ")")
      espnow.stop()
    end
  end)
  espnow.start(); espnow.addPeer(BCAST)
  espnow.send(BCAST, "ut-async")
  local chk
  chk = task.add(function()
    task.remove(chk)
    if not called then print("[FAIL]  onSent jamais appele (async)"); espnow.stop() end
  end, 1000)
  print("[....]  test asynchrone espnow lance, resultat dans ~1 s")
end

return summary("espnow")
