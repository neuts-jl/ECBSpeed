-- Test du module "fs"  (src/api/ecbspeed_fs.cpp)
-- Lancement : fs.run("/tests/fs_test.lua")   ou   require("tests.fs_test")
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
local D = "/ut_fs"

-- nettoyage d'une execution precedente interrompue
if fs.exists(D) then
  for _, f in ipairs(fs.dir(D, true)) do fs.remove(D .. "/" .. f.name:match("([^/]+)$")) end
  fs.rmdir(D)
end

test("list : au moins un volume monte, champs presents", function()
  local l = fs.list()
  check(#l >= 1, "aucun volume")
  for _, k in ipairs({ "path", "type", "total", "used", "free" }) do
    check(l[1][k] ~= nil, "champ manquant: " .. k)
  end
end)

test("mkdir / exists / rmdir", function()
  eq(fs.exists(D), false)
  eq(fs.mkdir(D), true)
  eq(fs.exists(D), true)
end)

test("write / read aller-retour", function()
  eq(fs.write(D .. "/a.txt", "salut"), true)
  eq(fs.read(D .. "/a.txt"), "salut")
end)

test("write en mode 'w' ecrase", function()
  fs.write(D .. "/a.txt", "un")
  fs.write(D .. "/a.txt", "deux")
  eq(fs.read(D .. "/a.txt"), "deux")
end)

test("write en mode 'a' ajoute", function()
  fs.write(D .. "/b.txt", "A")
  fs.write(D .. "/b.txt", "B", "a")
  eq(fs.read(D .. "/b.txt"), "AB")
end)

test("donnees binaires preservees", function()
  local bin = "\0\1\2\255\10\13"
  fs.write(D .. "/bin.dat", bin)
  eq(fs.read(D .. "/bin.dat"), bin)
end)

test("writeTable / readTable aller-retour", function()
  local t = { ssid = 'Ma "Box"\n', pass = "a\\b\0c", port = 80, ratio = 1.5, on = true,
              list = { 10, 20, 30 }, sub = { x = 1, ["a-b"] = "y" }, [100] = "k" }
  eq(fs.writeTable(D .. "/t.cfg", t), true)
  local r = fs.readTable(D .. "/t.cfg")
  check(type(r) == "table", "table attendue")
  eq(r.ssid, t.ssid); eq(r.pass, t.pass); eq(r.port, 80); eq(r.ratio, 1.5); eq(r.on, true)
  eq(#r.list, 3); eq(r.list[3], 30); eq(r.sub.x, 1); eq(r.sub["a-b"], "y"); eq(r[100], "k")
end)

test("readTable : fichier invalide ou absent echoue", function()
  check(fails(fs.readTable, D .. "/absent.cfg"), "absent")
  fs.write(D .. "/bad.cfg", "return {")
  check(fails(fs.readTable, D .. "/bad.cfg"), "syntaxe")
  fs.write(D .. "/num.cfg", "return 42")
  check(fails(fs.readTable, D .. "/num.cfg"), "pas une table")
end)

test("readTable : environnement vide (aucune fonction appelable)", function()
  fs.write(D .. "/evil.cfg", "return { x = sys.reboot() }")
  check(fails(fs.readTable, D .. "/evil.cfg"), "doit echouer")
end)

test("writeTable refuse fonction / table circulaire", function()
  check(fails(fs.writeTable, D .. "/f.cfg", { f = print }), "fonction")
  local c = {}; c.self = c
  check(fails(fs.writeTable, D .. "/c.cfg", c), "circulaire")
end)

test("read fichier absent echoue", function()
  check(fails(fs.read, D .. "/absent.txt"), "devrait echouer")
end)

test("read sur un repertoire echoue", function()
  check(fails(fs.read, D), "devrait echouer")
end)

test("copy", function()
  eq(fs.copy(D .. "/a.txt", D .. "/c.txt"), true)
  eq(fs.read(D .. "/c.txt"), fs.read(D .. "/a.txt"))
  check(fails(fs.copy, D .. "/absent", D .. "/x"), "copie d'un absent")
end)

test("rename", function()
  eq(fs.rename(D .. "/c.txt", D .. "/d.txt"), true)
  eq(fs.exists(D .. "/c.txt"), false)
  eq(fs.exists(D .. "/d.txt"), true)
end)

test("rename refuse d'ecraser et source absente", function()
  check(fails(fs.rename, D .. "/a.txt", D .. "/b.txt"), "destination existante")
  check(fails(fs.rename, D .. "/absent", D .. "/zzz"), "source absente")
end)

test("dir : liste les fichiers avec name/size/isDir", function()
  local found = {}
  for _, f in ipairs(fs.dir(D)) do
    found[f.name:match("([^/]+)$")] = f
  end
  check(found["a.txt"], "a.txt absent du listing")
  eq(found["a.txt"].size, 4) -- "deux" = 4 octets
  eq(found["a.txt"].isDir, false)
end)

test("dir : fichiers caches (.xxx) masques par defaut", function()
  eq(fs.write(D .. "/.hid", "x"), true)
  local function names(list)
    local t = {}
    for _, f in ipairs(list) do t[f.name:match("([^/]+)$")] = true end
    return t
  end
  local def = names(fs.dir(D))
  check(def["a.txt"], "a.txt visible")
  check(not def[".hid"], ".hid ne doit pas etre liste par defaut")
  check(not names(fs.dir(D, false))[".hid"], "hidden=false")
  check(names(fs.dir(D, true))[".hid"], ".hid attendu avec hidden=true")
  check(fails(fs.dir, D, "oui"), "hidden doit etre un booleen")
  eq(fs.showDir(D), true)
  eq(fs.showDir(D, true), true)
  fs.remove(D .. "/.hid")
end)

test("info : fichier et inexistant", function()
  local i = fs.info(D .. "/a.txt")
  eq(i.size, 4)
  check(i.type == "file", "type")
  check(fails(fs.info, D .. "/absent"), "info d'un absent")
end)

test("freeSpace / hasSpace", function()
  local free = fs.freeSpace("/")
  check(type(free) == "number" and free > 0, "freeSpace")
  eq(fs.hasSpace(1), true)
  eq(fs.hasSpace(free + 1024 * 1024 * 1024), false)
  check(fails(fs.hasSpace, -5), "taille negative")
end)

test("run execute un script", function()
  _G.__ut_fs_ran = nil
  fs.write(D .. "/s.lua", "__ut_fs_ran = 123")
  eq(fs.run(D .. "/s.lua"), true)
  eq(_G.__ut_fs_ran, 123)
  _G.__ut_fs_ran = nil
end)

test("run : erreur de syntaxe / fichier vide / absent", function()
  fs.write(D .. "/bad.lua", "this is not lua !!")
  check(fails(fs.run, D .. "/bad.lua"), "syntaxe")
  fs.write(D .. "/empty.lua", "")
  check(fails(fs.run, D .. "/empty.lua"), "fichier vide")
  check(fails(fs.run, D .. "/nope.lua"), "absent")
end)

test("remove : fichier puis fichier absent", function()
  eq(fs.remove(D .. "/a.txt"), true)
  check(fails(fs.remove, D .. "/a.txt"), "deja supprime")
end)

test("parametres manquants", function()
  check(fails(fs.write), "write sans chemin")
  check(fails(fs.mkdir), "mkdir sans chemin")
  check(fails(fs.mount, ""), "mount sans cible")
  check(fails(fs.format, "inconnu"), "format type inconnu")
end)

-- nettoyage final
for _, f in ipairs(fs.dir(D, true)) do fs.remove(D .. "/" .. f.name:match("([^/]+)$")) end
test("rmdir (vide) puis disparition", function()
  eq(fs.rmdir(D), true)
  eq(fs.exists(D), false)
end)

return summary("fs")
