-- Test du module "encoder"  (src/api/ecbspeed_encoder.cpp)
-- Lancement : fs.run("/tests/encoder_test.lua")   ou   require("tests.encoder_test")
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

test("Base64 : vecteurs connus", function()
  eq(encoder.toBase64(""), "")
  eq(encoder.toBase64("f"), "Zg==")
  eq(encoder.toBase64("fo"), "Zm8=")
  eq(encoder.toBase64("foo"), "Zm9v")
  eq(encoder.toBase64("foobar"), "Zm9vYmFy")
end)

test("Base64 : aller-retour (binaire inclus)", function()
  local bin = "\0\1\2\255\254 hello"
  eq(encoder.fromBase64(encoder.toBase64(bin)), bin)
end)

test("Base64 : entree invalide", function()
  check(fails(encoder.fromBase64, "@@@"), "devrait echouer")
end)

test("Hex : encodage / decodage", function()
  eq(encoder.toHex("ABC"):lower(), "414243")
  eq(encoder.fromHex("414243"), "ABC")
  eq(encoder.fromHex(encoder.toHex("\0\255")), "\0\255")
end)

test("Hex : longueur impaire et caractere invalide", function()
  check(fails(encoder.fromHex, "ABC"), "longueur impaire")
  check(fails(encoder.fromHex, "ZZ"), "caractere invalide")
end)

test("JSON : encodage scalaire/table", function()
  eq(encoder.toJson(42), "42")
  eq(encoder.toJson(true), "true")
  eq(encoder.toJson("a"), '"a"')
  eq(encoder.toJson({ 1, 2, 3 }), "[1,2,3]")
end)

test("JSON : aller-retour d'une structure", function()
  local src = { name = "x", n = 3, ok = false, list = { 1, 2, { k = "v" } } }
  local back = encoder.fromJson(encoder.toJson(src))
  eq(back.name, "x"); eq(back.n, 3); eq(back.ok, false)
  eq(back.list[2], 2); eq(back.list[3].k, "v")
end)

test("JSON : pretty contient des retours a la ligne", function()
  check(encoder.toJson({ a = 1, b = 2 }, true):find("\n"), "pas de saut de ligne")
end)

test("JSON : echappement des caracteres speciaux", function()
  local s = 'ligne1\nligne2 "cite" \\ fin'
  eq(encoder.fromJson(encoder.toJson(s)), s)
end)

test("JSON : syntaxe invalide", function()
  check(fails(encoder.fromJson, "{ pas du json"), "devrait echouer")
  check(fails(encoder.fromJson, "[1,2"), "devrait echouer")
end)

test("AES-GCM : aller-retour 128/192/256 bits", function()
  for _, len in ipairs({ 16, 24, 32 }) do
    local key = string.rep("k", len)
    local c = encoder.toCrypt("aes-gcm", key, "secret")
    eq(encoder.fromCrypt("aes-gcm", key, c), "secret", "cle " .. len)
  end
end)

test("AES-GCM : nonce aleatoire (sorties differentes)", function()
  local key = string.rep("k", 16)
  check(encoder.toCrypt("aes-gcm", key, "x") ~= encoder.toCrypt("aes-gcm", key, "x"),
    "deux chiffrements identiques")
end)

test("AES-GCM : mauvaise cle refusee", function()
  local c = encoder.toCrypt("aes-gcm", string.rep("a", 16), "secret")
  check(fails(encoder.fromCrypt, "aes-gcm", string.rep("b", 16), c), "cle fausse acceptee")
end)

test("AES-GCM : donnees alterees refusees", function()
  local key = string.rep("a", 16)
  local c = encoder.toCrypt("aes-gcm", key, "secret")
  local last = c:byte(#c)
  local tampered = c:sub(1, #c - 1) .. string.char((last + 1) % 256)
  check(fails(encoder.fromCrypt, "aes-gcm", key, tampered), "alteration non detectee")
end)

test("AES-GCM : parametres invalides", function()
  check(fails(encoder.toCrypt, "aes-gcm", "court", "x"), "cle trop courte")
  check(fails(encoder.toCrypt, "rot13", string.rep("a", 16), "x"), "algo inconnu")
  check(fails(encoder.fromCrypt, "aes-gcm", string.rep("a", 16), "xx"), "chiffre trop court")
end)

return summary("encoder")
