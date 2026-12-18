-- Test du module "httputils"  (src/api/ecbspeed_http_utils.cpp)
-- Lancement : fs.run("/tests/httputils_test.lua")   ou   require("tests.httputils_test")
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

test("encodeURL / decodeURL", function()
  eq(httputils.encodeURL("a b&c"), "a%20b%26c")
  eq(httputils.decodeURL("a%20b%26c"), "a b&c")
  eq(httputils.encodeURL("AZaz09-_.~"), "AZaz09-_.~")
end)

test("aller-retour avec caracteres UTF-8", function()
  local s = "été à Liège / 100%"
  eq(httputils.decodeURL(httputils.encodeURL(s)), s)
end)

test("decodeURL laisse '+' ; decodeFormURL le convertit", function()
  eq(httputils.decodeURL("a+b"), "a+b")
  eq(httputils.decodeFormURL("a+b"), "a b")
  eq(httputils.decodeFormURL("a%2Bb"), "a+b")
end)

test("parseQuery", function()
  local q = httputils.parseQuery("a=1&b=2&c=x%20y")
  eq(q.a, "1"); eq(q.b, "2"); eq(q.c, "x y")
end)

test("parseQuery vide", function()
  local n = 0
  for _ in pairs(httputils.parseQuery("")) do n = n + 1 end
  eq(n, 0)
end)

test("buildQuery est reversible via parseQuery", function()
  local q = httputils.parseQuery(httputils.buildQuery({ a = "x y", b = "1&2" }))
  eq(q.a, "x y"); eq(q.b, "1&2")
end)

test("escapeHtml / unescapeHtml", function()
  local e = httputils.escapeHtml("<>&\"'")
  check(not e:find("[<>\"']"), "caracteres dangereux restants: " .. e)
  eq(httputils.unescapeHtml(e), "<>&\"'")
end)

test("escapeHtml neutralise un script", function()
  check(not httputils.escapeHtml("<script>alert(1)</script>"):find("<script"), "script non echappe")
end)

test("extractTag : premiere occurrence et index suivant", function()
  local html = "<p>un</p><p>deux</p>"
  local c1, i1 = httputils.extractTag(html, "p")
  eq(c1, "un")
  local c2, i2 = httputils.extractTag(html, "p", i1)
  eq(c2, "deux")
  local c3 = httputils.extractTag(html, "p", i2)
  eq(c3, nil)
end)

test("extractTag : balise absente", function()
  eq((httputils.extractTag("<p>x</p>", "div")), nil)
end)

test("extractAttr : lit les attributs successifs", function()
  local html = '<a href="/a">A</a><a href="/b">B</a>'
  local v1, i1 = httputils.extractAttr(html, "a", "href")
  eq(v1, "/a")
  local v2 = httputils.extractAttr(html, "a", "href", i1)
  eq(v2, "/b")
end)

test("extractAttr : attribut absent", function()
  eq((httputils.extractAttr('<a id="x">t</a>', "a", "href")), nil)
end)

test("parseHeaders : noms en minuscules, valeurs nettoyees", function()
  local h = httputils.parseHeaders("Host: esp32.local\r\nX-Test:  42 \r\n")
  eq(h["host"], "esp32.local")
  eq(h["x-test"], "42")
end)

test("arguments invalides", function()
  check(fails(httputils.encodeURL, nil), "encodeURL(nil)")
  check(fails(httputils.buildQuery, "pas une table"), "buildQuery(string)")
end)

return summary("httputils")
