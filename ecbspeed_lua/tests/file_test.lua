-- Test du module "file"  (src/api/ecbspeed_file.cpp)
-- Lancement : fs.run("/tests/file_test.lua")   ou   require("tests.file_test")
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

if #fs.list() == 0 then fs.mount("internal") end
local P = "/ut_file.txt"
if fs.exists(P) then fs.remove(P) end

test("open (w) / write / close", function()
  local f = file.open(P, "w")
  check(f, "open a echoue")
  eq(f:write("abcdef"), 6)
  eq(f:close(), true)
end)

test("read complet", function()
  local f = file.open(P, "r")
  eq(f:read(), "abcdef")
  f:close()
end)

test("read par blocs puis nil en fin de fichier", function()
  local f = file.open(P, "r")
  eq(f:read(4), "abcd")
  eq(f:read(4), "ef")
  eq(f:read(4), nil)
  f:close()
end)

test("size et tell", function()
  local f = file.open(P, "r")
  eq(f:size(), 6)
  eq(f:tell(), 0)
  f:read(3)
  eq(f:tell(), 3)
  f:close()
end)

test("seek set / cur / end", function()
  local f = file.open(P, "r")
  f:seek("set", 2); eq(f:read(1), "c")
  f:seek("cur", 1); eq(f:read(1), "f")
  f:seek("end", 0); eq(f:tell(), 6)
  f:close()
end)

test("mode 'a' ajoute a la fin", function()
  local f = file.open(P, "a"); f:write("GH"); f:close()
  f = file.open(P, "r"); eq(f:read(), "abcdefGH"); f:close()
end)

test("mode 'w' tronque", function()
  local f = file.open(P, "w"); f:write("x"); f:close()
  f = file.open(P, "r"); eq(f:read(), "x"); f:close()
end)

test("mode 'r+' lit et ecrit", function()
  local f = file.open(P, "w"); f:write("12345"); f:close()
  f = file.open(P, "r+")
  f:seek("set", 1); f:write("ZZ"); f:flush()
  f:seek("set", 0); eq(f:read(), "1ZZ45")
  f:close()
end)

test("binaire preserve", function()
  local bin = "\0\255\1\2\0"
  local f = file.open(P, "w"); f:write(bin); f:close()
  f = file.open(P, "r"); eq(f:read(), bin); f:close()
end)

test("isOpen avant / apres close ; double close", function()
  local f = file.open(P, "r")
  eq(f:isOpen(), true)
  eq(f:close(), true)
  eq(f:isOpen(), false)
  check(fails(f.close, f), "2e close devrait echouer")
  check(fails(f.flush, f), "flush apres close devrait echouer")
end)

test("syntaxe fonctionnelle file.xxx(obj)", function()
  local f = file.open(P, "r")
  eq(file.isOpen(f), true)
  eq(file.size(f), 5)
  eq(file.read(f, 2), "\0\255")
  eq(file.tell(f), 2)
  eq(file.close(f), true)
end)

test("open d'un fichier absent en lecture echoue", function()
  check(fails(file.open, "/ut_absent_" .. sys.millis() .. ".txt", "r"), "devrait echouer")
end)

test("tostring de l'objet", function()
  local f = file.open(P, "r")
  check(tostring(f):find("file"), tostring(f))
  f:close()
  check(tostring(f):find("closed"), tostring(f))
end)

fs.remove(P)

return summary("file")
