-- Test du module "servo"  (src/api/ecbspeed_servo.cpp)
-- Lancement : fs.run("/tests/servo_test.lua")   ou   require("tests.servo_test")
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

local PIN = 18

test("new avec valeurs par defaut", function()
  local s = servo.new(PIN)
  check(s, "objet nil")
  s:detach()
end)

test("write / read en degres", function()
  local s = servo.new(PIN)
  eq(s:write(90), true)
  local ok, a = s:read()
  eq(ok, true)
  check(math.abs(a - 90) <= 1, "angle lu: " .. tostring(a))
  s:detach()
end)

test("writeMicroseconds / readMicroseconds", function()
  local s = servo.new(PIN)
  eq(s:writeMicroseconds(1500), true)
  local ok, us = s:readMicroseconds()
  eq(ok, true); eq(us, 1500)
  s:detach()
end)

test("plage personnalisee", function()
  local s = servo.new(PIN, 1000, 2000)
  s:write(0);   eq(select(2, s:readMicroseconds()), 1000)
  s:write(180); eq(select(2, s:readMicroseconds()), 2000)
  s:detach()
end)

test("attached avant / apres detach", function()
  local s = servo.new(PIN)
  eq(select(2, s:attached()), true)
  eq(s:detach(), true)
  eq(select(2, s:attached()), false)
end)

test("syntaxe fonctionnelle servo.xxx(obj)", function()
  local s = servo.new(PIN)
  eq(servo.write(s, 45), true)
  eq(select(2, servo.read(s)) >= 44, true)
  servo.detach(s)
end)

test("new refuse une plage invalide", function()
  check(fails(servo.new, PIN, 2000, 1000), "min > max")
  check(fails(servo.new, PIN, 0, 2000), "min = 0")
end)

test("limite du nombre de servos puis detachAll libere", function()
  local list, err = {}, nil
  for i = 1, 64 do
    local s, e = servo.new(PIN + 0)
    if not s then err = e; break end
    list[#list + 1] = s
  end
  check(err ~= nil, "aucune limite atteinte en 64 servos")
  eq(servo.detachAll(), true)
  local s = servo.new(PIN)
  check(s, "creation impossible apres detachAll")
  s:detach()
end)

test("tostring", function()
  local s = servo.new(PIN)
  check(tostring(s):find("servo"), tostring(s))
  s:detach()
end)

return summary("servo")
