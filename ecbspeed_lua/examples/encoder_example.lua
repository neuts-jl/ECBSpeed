-- Exemple : module encoder (Base64, Hex, JSON, AES-GCM)

-- Base64
local b64 = encoder.toBase64("Bonjour ESP32")
print("base64 :", b64)
print("decode :", encoder.fromBase64(b64))

-- Hexadecimal
local hex = encoder.toHex("ABC")
print("hex    :", hex)                 -- 414243
print("decode :", encoder.fromHex(hex))

-- JSON
local doc = {
  name = "capteur1",
  values = { 21.5, 22.0, 23.1 },
  active = true,
  meta = { room = "salon" },
}
local json = encoder.toJson(doc)
print("json   :", json)
print("pretty :")
print(encoder.toJson(doc, true))

local back = encoder.fromJson(json)
print("name =", back.name, "| values[2] =", back.values[2], "| room =", back.meta.room)

-- Chiffrement AES-GCM (cle de 16, 24 ou 32 octets)
local key = "0123456789abcdef"                       -- AES-128
local secret = encoder.toCrypt("aes-gcm", key, "message confidentiel")
print("chiffre (hex) :", encoder.toHex(secret))
print("dechiffre     :", encoder.fromCrypt("aes-gcm", key, secret))

-- Une mauvaise cle est detectee
sys.setBreakError(false)
print("mauvaise cle  :", encoder.fromCrypt("aes-gcm", "fedcba9876543210", secret))
sys.setBreakError(true)
