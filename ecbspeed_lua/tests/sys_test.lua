-- Test du module "sys"  (src/api/ecbspeed_sys.cpp)
-- Lancement : fs.run("/tests/sys_test.lua")   ou   require("tests.sys_test")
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

test("freemem renvoie un entier positif", function()
  local m = sys.freemem()
  check(type(m) == "number" and m > 0, "freemem invalide")
end)

test("millis est monotone", function()
  local a = sys.millis(); sys.delay(20); local b = sys.millis()
  check(b >= a + 15, "millis n'avance pas (" .. a .. " -> " .. b .. ")")
end)

test("delay refuse un delai negatif", function()
  check(fails(sys.delay, -1), "delay(-1) devrait echouer")
end)

test("delay refuse un non-nombre", function()
  check(fails(sys.delay, "abc"), "delay('abc') devrait echouer")
end)

test("infos puce coherentes", function()
  eq(type(sys.getChipModel()), "string")
  check(sys.getChipCores() >= 1, "coeurs")
  check(sys.getCpuFreqMHz() >= 80, "frequence CPU")
  check(sys.getFlashChipSize() > 0, "taille flash")
  eq(type(sys.isESP32()), "boolean")
end)

test("niveaux de trace set/get", function()
  local old = sys.getTrace()
  eq(sys.setTrace(sys.TL.WARN), true)
  eq(sys.getTrace(), sys.TL.WARN)
  eq(sys.getTraceStr() ~= nil, true)
  check(fails(sys.setTrace, "x"), "setTrace(string) devrait echouer")
  sys.setTrace(old)
end)

test("constantes TL ordonnees", function()
  local TL = sys.TL
  check(TL.OFF < TL.FATAL and TL.FATAL < TL.ERROR and TL.ERROR < TL.WARN
    and TL.WARN < TL.INFO and TL.INFO < TL.USER and TL.USER < TL.DEBUG
    and TL.DEBUG < TL.VERBOSE, "ordre des niveaux")
end)

test("setBreakError / getBreakError", function()
  local old = sys.getBreakError()
  eq(sys.setBreakError(true), true)
  eq(sys.getBreakError(), true)
  sys.setBreakError(false)
  eq(sys.getBreakError(), false)
  check(fails(sys.setBreakError, 1), "setBreakError(1) devrait echouer")
  sys.setBreakError(old)
end)

test("mode break: l'erreur est levee", function()
  sys.setBreakError(true)
  local okp = pcall(sys.delay, -1)
  sys.setBreakError(false)
  eq(okp, false)
end)

test("sys.date() format YYYY-MM-DD", function()
  check(sys.date():match("^%d%d%d%d%-%d%d%-%d%d$"), "format date: " .. tostring(sys.date()))
end)

test("sys.date('*t') renvoie une table complete", function()
  local d = sys.date("*t")
  for _, k in ipairs({ "year", "month", "day", "hour", "min", "sec", "wday", "yday" }) do
    check(type(d[k]) == "number", "champ manquant: " .. k)
  end
  check(d.month >= 1 and d.month <= 12, "mois")
end)

test("sys.time() timestamp et format", function()
  check(type(sys.time()) == "number", "timestamp")
  check(sys.time("%H:%M:%S"):match("^%d%d:%d%d:%d%d$"), "format heure")
end)

test("sys.date(fmt, ts) formate un timestamp donne", function()
  eq(sys.date("%Y", 0) ~= nil, true)
  local s = sys.date("%Y-%m-%d", 86400 * 365)
  check(s:match("^19%d%d%-") or s:match("^20%d%d%-"), "annee: " .. tostring(s))
end)

test("print accepte plusieurs valeurs et nocr", function()
  print("a", 1, true, "nocr")
  print()
end)

return summary("sys")
