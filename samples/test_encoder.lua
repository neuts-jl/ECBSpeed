-- Base64
local encoded = encoder.toBase64("Hello World")
print(encoded)              -- SGVsbG8gV29ybGQ=

local decoded = encoder.fromBase64(encoded)
print(decoded)               -- Hello World

-- Hexadécimal
local hex = encoder.toHex("ABC")
print(hex)                   -- 414243

local fromHex = encoder.fromHex(hex)
print(fromHex)                -- ABC

-- JSON : Lua -> JSON
local data = {
    nom = "Alice",
    age = 30,
    langues = {"fr", "en", "es"},
    actif = true
}

local json_str = encoder.toJson(data)
print(json_str)
-- {"nom":"Alice","age":30,"langues":["fr","en","es"],"actif":true}

local json_pretty = encoder.toJson(data, true)
print(json_pretty)
-- version indentée

-- JSON -> Lua
local parsed = encoder.fromJson(json_str)
print(parsed.nom)            -- Alice
print(parsed.age)            -- 30
print(parsed.langues[1])     -- fr
print()
print(parsed)

-- ============================================================
-- Chiffrement AES-GCM (encoder.toCrypt / encoder.fromCrypt)
-- ============================================================
-- Cle en octets binaires : 16 = AES-128, 24 = AES-192, 32 = AES-256.
-- La sortie contient nonce(12) + ciphertext + tag(16), donc elle
-- change a chaque appel meme pour le meme texte clair.

local key128 = "0123456789ABCDEF"                 -- 16 octets -> AES-128
local key256 = "01234567890123456789012345678901" -- 32 octets -> AES-256
local message = "Message secret ECBSpeed"

-- Chiffrement / dechiffrement simple, cle 128 bits
local crypted = encoder.toCrypt("aes-gcm", key128, message)
print("Chiffre (hex): " .. encoder.toHex(crypted))
print("Taille chiffre: " .. #crypted .. " octets (12 nonce + " ..
      #message .. " texte + 16 tag = " .. (12 + #message + 16) .. ")")

local clear = encoder.fromCrypt("aes-gcm", key128, crypted)
print("Dechiffre: " .. clear)
print("Roundtrip OK: " .. tostring(clear == message))

-- Deux chiffrements du meme message donnent des sorties differentes
-- (nonce aleatoire a chaque appel), mais dechiffrent vers le meme clair.
local crypted2 = encoder.toCrypt("aes-gcm", key128, message)
print("Nonces differents: " .. tostring(crypted ~= crypted2))
print("Dechiffre (2e appel): " .. encoder.fromCrypt("aes-gcm", key128, crypted2))

-- AES-256 (cle 32 octets)
local crypted256 = encoder.toCrypt("aes-gcm", key256, message)
local clear256 = encoder.fromCrypt("aes-gcm", key256, crypted256)
print("AES-256 roundtrip OK: " .. tostring(clear256 == message))

-- Mauvaise cle -> l'authentification GCM doit rejeter, pas renvoyer
-- un texte corrompu. En cas d'erreur l'API renvoie (false, message).
local wrongKey = "FEDCBA9876543210" -- 16 octets, differente de key128
local ok, err = encoder.fromCrypt("aes-gcm", wrongKey, crypted)
print("Mauvaise cle rejetee: " .. tostring(ok == false) .. " (" .. tostring(err) .. ")")

-- Donnees alterees -> le tag ne correspond plus, doit aussi echouer.
local tampered = crypted:sub(1, #crypted - 1) .. string.char(0)
local ok2, err2 = encoder.fromCrypt("aes-gcm", key128, tampered)
print("Donnees alterees rejetees: " .. tostring(ok2 == false) .. " (" .. tostring(err2) .. ")")

-- Longueur de cle invalide (ni 16, ni 24, ni 32 octets) -> erreur
local ok3, err3 = encoder.toCrypt("aes-gcm", "trop_courte", message)
print("Cle invalide rejetee: " .. tostring(ok3 == false) .. " (" .. tostring(err3) .. ")")