-- Test du module "max7219"  (src/api/ecbspeed_max7219.cpp)
-- Lancement : fs.run("/tests/max7219_test.lua")   ou   require("tests.max7219_test")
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

local DIN, CLK, CS = 23, 18, 5

test("new (1 module) + tostring", function()
  local m = max7219.new(DIN, CLK, CS)
  check(m, "objet nil")
  check(tostring(m):find("max7219"), tostring(m))
end)

test("new (4 modules)", function()
  local m = max7219.new(DIN, CLK, CS, 4)
  check(tostring(m):find("4"), tostring(m))
end)

test("write : lignes 0..7", function()
  local m = max7219.new(DIN, CLK, CS)
  for row = 0, 7 do eq(m:write(0, row, 0xFF >> row), true) end
  for row = 0, 7 do m:write(0, row, 0) end
end)

test("write : ligne hors plage", function()
  local m = max7219.new(DIN, CLK, CS)
  check(fails(m.write, m, 0, 8, 0xFF), "ligne 8")
  check(fails(m.write, m, 0, -1, 0xFF), "ligne -1")
end)

test("brightness 0..15", function()
  local m = max7219.new(DIN, CLK, CS)
  eq(m:brightness(0), true)
  eq(m:brightness(15), true)
  eq(m:brightness(8), true)
end)

test("rotate : angles valides / invalides", function()
  local m = max7219.new(DIN, CLK, CS)
  for _, a in ipairs({ 0, 90, 180, 270 }) do eq(m:rotate(a), true, "angle " .. a) end
  check(fails(m.rotate, m, 45), "45 degres")
end)

test("flip / inverse", function()
  local m = max7219.new(DIN, CLK, CS)
  eq(m:flip(true, true), true)
  eq(m:flip(false, false), true)
  eq(m:inverse(true), true)
  eq(m:inverse(false), true)
end)

test("syntaxe fonctionnelle max7219.xxx(obj)", function()
  local m = max7219.new(DIN, CLK, CS)
  eq(max7219.brightness(m, 3), true)
  eq(max7219.write(m, 0, 0, 0x81), true)
  max7219.write(m, 0, 0, 0)
end)

test("arguments invalides", function()
  check(fails(max7219.new, "a", "b", "c"), "broches non numeriques")
  check(fails(max7219.write, {}, 0, 0, 0), "objet invalide")
end)

return summary("max7219")
