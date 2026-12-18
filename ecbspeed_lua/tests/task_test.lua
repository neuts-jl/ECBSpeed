-- Test du module "task"  (src/api/ecbspeed_task.cpp)
-- Lancement : fs.run("/tests/task_test.lua")   ou   require("tests.task_test")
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

local ids = {}

test("add (fonction) renvoie un id numerique", function()
  local id = task.add(function() end, 1000)
  check(type(id) == "number", "id attendu")
  ids[#ids + 1] = id
end)

test("add (chaine de code) renvoie un id numerique", function()
  local id = task.add("local x = 1", 1000)
  check(type(id) == "number", "id attendu")
  ids[#ids + 1] = id
end)

test("les ids sont distincts", function()
  check(ids[1] ~= ids[2], "ids identiques")
end)

test("add refuse un type invalide", function()
  check(fails(task.add, 42), "add(42) devrait echouer")
  check(fails(task.add, {}), "add({}) devrait echouer")
end)

test("remove par id", function()
  eq(task.remove(ids[1]), true)
  check(fails(task.remove, ids[1]), "2e remove du meme id devrait echouer")
end)

test("remove par chaine de code", function()
  local code = "local unique_marker = 987"
  task.add(code, 1000)
  eq(task.remove(code), true)
end)

test("add avec nom : remove / stop / start par nom", function()
  local id = task.add(function() end, 1000, "tname")
  check(type(id) == "number", "id attendu")
  eq(task.stop("tname"), true)
  eq(task.start("tname"), true)
  eq(task.remove("tname"), true)
  check(fails(task.remove, "tname"), "le nom ne doit plus exister")
end)

test("add avec nom et running=false", function()
  task.add(function() end, 1000, "tname2", false)
  eq(task.start("tname2"), true)
  eq(task.remove("tname2"), true)
  task.add(function() end, false, "tname3")   -- sans intervalle, cree arrete
  eq(task.remove("tname3"), true)
end)

test("add refuse un nom deja utilise", function()
  task.add(function() end, 1000, "tdup")
  check(fails(task.add, function() end, 1000, "tdup"), "nom en double")
  eq(task.remove("tdup"), true)
end)

test("remove id inconnu echoue", function()
  check(fails(task.remove, 999999), "id inconnu")
end)

test("showAll ne plante pas", function()
  eq(task.showAll(), true)
end)

test("removeUserTasks vide les taches utilisateur", function()
  task.add(function() end, 1000)
  eq(task.removeUserTasks(), true)
  check(fails(task.remove, ids[2]), "la tache devrait avoir disparu")
end)

-- Test asynchrone : le planificateur ne tourne qu'apres la fin du script.
-- Le resultat s'affiche donc ~600 ms plus tard.
local ticks = 0
local watch
local checker
checker = task.add(function()
  task.remove(watch)
  task.remove(checker)
  if ticks >= 3 then
    print("[ OK ]  tache periodique executee " .. ticks .. " fois (async)")
  else
    print("[FAIL]  tache periodique: seulement " .. ticks .. " execution(s) (async)")
  end
end, 700)
watch = task.add(function() ticks = ticks + 1 end, 100)
print("[....]  test asynchrone lance, resultat dans ~1 s")

return summary("task")
