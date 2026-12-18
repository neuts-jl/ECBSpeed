#include "ecbspeed_encoder.h"
#include <Crypto.h>
#include <AES.h>
#include <GCM.h>
#include <ArduinoJson.h>
#include <string.h>

// clang-format off
#if defined(ARDUINO_ARCH_ESP32)
  #include <esp_random.h>
#else
  #include <pico/rand.h> 
#endif
// clang-format on

const char *encoder_help_text =
    "encoder    : String encoding/decoding module\r\n"
    "encoder.toBase64(s)                 : Encodes a string to Base64\r\n"
    "encoder.fromBase64(s)               : Decodes a Base64 string\r\n"
    "encoder.toHex(s)                    : Encodes a string to hexadecimal\r\n"
    "encoder.fromHex(s)                  : Decodes a hexadecimal string\r\n"
    "encoder.toJson(v, [pretty])         : Serializes a Lua value to a JSON string\r\n"
    "encoder.fromJson(str)               : Parses a JSON string into a Lua value\r\n"
    "encoder.toCrypt(type, key, s)       : Encrypts s (type=\"aes-gcm\", key=16/24/32 bytes\r\n"
    "                                       binary string -> AES-128/192/256). Output is a\r\n"
    "                                       binary string (nonce+ciphertext+tag); differs on\r\n"
    "                                       every call even for the same input (random nonce).\r\n"
    "encoder.fromCrypt(type, key, s)     : Decrypts/authenticates a string from toCrypt;\r\n"
    "                                       fails if the key is wrong or data was altered";

static void hw_random_bytes(uint8_t *buf, size_t len)
{
#if defined(ARDUINO_ARCH_ESP32)
  while (len >= 4)
  {
    uint32_t r = esp_random();
    memcpy(buf, &r, 4);
    buf += 4;
    len -= 4;
  }
  if (len)
  {
    uint32_t r = esp_random();
    memcpy(buf, &r, len);
  }
#else
  while (len >= 4)
  {
    uint32_t r = get_rand_32();
    memcpy(buf, &r, 4);
    buf += 4;
    len -= 4;
  }
  if (len)
  {
    uint32_t r = get_rand_32();
    memcpy(buf, &r, len);
  }
#endif
}

static const char b64_alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static size_t base64_encoded_len(size_t len)
{
  return ((len + 2) / 3) * 4;
}

static void base64_encode_buf(const unsigned char *in, size_t len, char *out)
{
  size_t i = 0, o = 0;
  while (i + 3 <= len)
  {
    uint32_t n = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8) | in[i + 2];
    out[o++] = b64_alphabet[(n >> 18) & 0x3F];
    out[o++] = b64_alphabet[(n >> 12) & 0x3F];
    out[o++] = b64_alphabet[(n >> 6) & 0x3F];
    out[o++] = b64_alphabet[n & 0x3F];
    i += 3;
  }
  size_t rem = len - i;
  if (rem == 1)
  {
    uint32_t n = (uint32_t)in[i] << 16;
    out[o++] = b64_alphabet[(n >> 18) & 0x3F];
    out[o++] = b64_alphabet[(n >> 12) & 0x3F];
    out[o++] = '=';
    out[o++] = '=';
  }
  else if (rem == 2)
  {
    uint32_t n = ((uint32_t)in[i] << 16) | ((uint32_t)in[i + 1] << 8);
    out[o++] = b64_alphabet[(n >> 18) & 0x3F];
    out[o++] = b64_alphabet[(n >> 12) & 0x3F];
    out[o++] = b64_alphabet[(n >> 6) & 0x3F];
    out[o++] = '=';
  }
}

static inline int b64_val(unsigned char c)
{
  if (c >= 'A' && c <= 'Z')
    return c - 'A';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 26;
  if (c >= '0' && c <= '9')
    return c - '0' + 52;
  if (c == '+')
    return 62;
  if (c == '/')
    return 63;
  return -1;
}

// Decodes standard Base64 (with '=' padding); false if the string is invalid.
static bool base64_decode_buf(const char *in, size_t len, unsigned char *out, size_t *out_len)
{
  if (len == 0)
  {
    *out_len = 0;
    return true;
  }
  if (len % 4 != 0)
    return false;

  size_t o = 0;
  for (size_t i = 0; i < len; i += 4)
  {
    int pad = 0;
    int vals[4];
    for (int k = 0; k < 4; k++)
    {
      unsigned char c = (unsigned char)in[i + k];
      if (c == '=')
      {
        // Padding is only valid at the end of the string
        if (i + 4 != len)
          return false;
        pad++;
        vals[k] = 0;
      }
      else
      {
        int v = b64_val(c);
        if (v < 0)
          return false;
        vals[k] = v;
      }
    }
    if (pad > 2)
      return false;

    uint32_t n = ((uint32_t)vals[0] << 18) | ((uint32_t)vals[1] << 12) |
                 ((uint32_t)vals[2] << 6) | (uint32_t)vals[3];

    out[o++] = (unsigned char)((n >> 16) & 0xFF);
    if (pad < 2)
      out[o++] = (unsigned char)((n >> 8) & 0xFF);
    if (pad < 1)
      out[o++] = (unsigned char)(n & 0xFF);
  }
  *out_len = o;
  return true;
}

static int lua_encoder_toBase64(lua_State *L)
{
  size_t len = 0;
  const char *s = luaL_checklstring(L, 1, &len);

  size_t out_cap = base64_encoded_len(len) + 1; // +1 margin
  // Buffer owned by Lua (userdata, released by the GC): no leak if lua_pushlstring() raises "not enough memory"
  char *out = (char *)lua_newuserdatauv(L, out_cap, 0);

  base64_encode_buf((const unsigned char *)s, len, out);
  size_t written = base64_encoded_len(len);

  lua_pushlstring(L, out, written);
  return 1;
}

static int lua_encoder_fromBase64(lua_State *L)
{
  size_t len = 0;
  const char *s = luaL_checklstring(L, 1, &len);

  size_t out_cap = (len / 4 + 1) * 3 + 1; // safety margin
  unsigned char *out = (unsigned char *)lua_newuserdatauv(L, out_cap, 0); // owned by Lua (GC), see toBase64

  size_t written = 0;
  if (!base64_decode_buf(s, len, out, &written))
  {
    lua_pop(L, 1);
    return push_error_result(L, "Invalid Base64 input");
  }

  lua_pushlstring(L, (const char *)out, written);
  return 1;
}

// ---- Hex ----

static int lua_encoder_toHex(lua_State *L)
{
  size_t len = 0;
  const char *s = luaL_checklstring(L, 1, &len);

  static const char hex_chars[] = "0123456789abcdef";
  String hex;
  hex.reserve(len * 2);

  for (size_t i = 0; i < len; i++)
  {
    uint8_t b = (uint8_t)s[i];
    hex += hex_chars[(b >> 4) & 0x0F];
    hex += hex_chars[b & 0x0F];
  }

  lua_pushlstring(L, hex.c_str(), hex.length());
  return 1;
}

static inline int hex_nibble(char c)
{
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

static int lua_encoder_fromHex(lua_State *L)
{
  size_t len = 0;
  const char *s = luaL_checklstring(L, 1, &len);

  if (len % 2 != 0)
  {
    return push_error_result(L, "Invalid hex string length");
  }

  size_t out_len = len / 2;
  char *out = (char *)lua_newuserdatauv(L, out_len > 0 ? out_len : 1, 0); // owned by Lua (GC), see toBase64

  for (size_t i = 0; i < out_len; i++)
  {
    int hi = hex_nibble(s[2 * i]);
    int lo = hex_nibble(s[2 * i + 1]);
    if (hi < 0 || lo < 0)
    {
      lua_pop(L, 1);
      return push_error_result(L, "Invalid hex character");
    }
    out[i] = (char)((hi << 4) | lo);
  }

  lua_pushlstring(L, out, out_len);
  return 1;
}

// ---- Crypto (AES-GCM via the "Crypto" lib) ----

#define GCM_NONCE_LEN 12 // recommended GCM size
#define GCM_TAG_LEN 16   // full-size authentication tag

// AES variant (bits) from the key length: 16/24/32 bytes -> AES-128/192/256, anything else is rejected.
static int aes_bits_from_key_len(size_t key_len)
{
  switch (key_len)
  {
  case 16:
    return 128;
  case 24:
    return 192;
  case 32:
    return 256;
  default:
    return -1;
  }
}

template <typename CipherType>
static bool gcm_encrypt_impl(const unsigned char *key, size_t key_len,
                             const unsigned char *nonce, size_t nonce_len,
                             const unsigned char *plain, size_t plain_len,
                             unsigned char *cipher, unsigned char *tag, size_t tag_len)
{
  GCM<CipherType> gcm;
  if (!gcm.setKey(key, key_len))
    return false;
  if (!gcm.setIV(nonce, nonce_len))
    return false;
  gcm.encrypt(cipher, plain, plain_len);
  gcm.computeTag(tag, tag_len);
  return true;
}

template <typename CipherType>
static bool gcm_decrypt_impl(const unsigned char *key, size_t key_len,
                             const unsigned char *nonce, size_t nonce_len,
                             const unsigned char *cipher, size_t cipher_len,
                             unsigned char *plain, const unsigned char *tag, size_t tag_len)
{
  GCM<CipherType> gcm;
  if (!gcm.setKey(key, key_len))
    return false;
  if (!gcm.setIV(nonce, nonce_len))
    return false;
  gcm.decrypt(plain, cipher, cipher_len);
  return gcm.checkTag(tag, tag_len);
}

static bool gcm_encrypt(int key_bits,
                        const unsigned char *key, size_t key_len,
                        const unsigned char *nonce, size_t nonce_len,
                        const unsigned char *plain, size_t plain_len,
                        unsigned char *cipher, unsigned char *tag, size_t tag_len)
{
  switch (key_bits)
  {
  case 128:
    return gcm_encrypt_impl<AES128>(key, key_len, nonce, nonce_len, plain, plain_len, cipher, tag, tag_len);
  case 192:
    return gcm_encrypt_impl<AES192>(key, key_len, nonce, nonce_len, plain, plain_len, cipher, tag, tag_len);
  case 256:
    return gcm_encrypt_impl<AES256>(key, key_len, nonce, nonce_len, plain, plain_len, cipher, tag, tag_len);
  default:
    return false;
  }
}

static bool gcm_decrypt(int key_bits,
                        const unsigned char *key, size_t key_len,
                        const unsigned char *nonce, size_t nonce_len,
                        const unsigned char *cipher, size_t cipher_len,
                        unsigned char *plain, const unsigned char *tag, size_t tag_len)
{
  switch (key_bits)
  {
  case 128:
    return gcm_decrypt_impl<AES128>(key, key_len, nonce, nonce_len, cipher, cipher_len, plain, tag, tag_len);
  case 192:
    return gcm_decrypt_impl<AES192>(key, key_len, nonce, nonce_len, cipher, cipher_len, plain, tag, tag_len);
  case 256:
    return gcm_decrypt_impl<AES256>(key, key_len, nonce, nonce_len, cipher, cipher_len, plain, tag, tag_len);
  default:
    return false;
  }
}

static int lua_encoder_toCrypt(lua_State *L)
{
  const char *type = luaL_checkstring(L, 1);
  if (strcmp(type, "aes-gcm") != 0)
  {
    return push_error_result(L, "Unsupported cipher type (expected \"aes-gcm\")");
  }

  size_t key_len = 0;
  const char *key = luaL_checklstring(L, 2, &key_len);
  int key_bits = aes_bits_from_key_len(key_len);
  if (key_bits < 0)
  {
    return push_error_result(L, "Invalid key length: expected 16, 24 or 32 bytes");
  }

  size_t plain_len = 0;
  const char *plain = luaL_checklstring(L, 3, &plain_len);

  // Output = nonce (12) || ciphertext || tag (16)
  size_t out_len = GCM_NONCE_LEN + plain_len + GCM_TAG_LEN;
  unsigned char *out = (unsigned char *)lua_newuserdatauv(L, out_len, 0); // owned by Lua (GC), see toBase64

  unsigned char *nonce = out;
  unsigned char *cipher = out + GCM_NONCE_LEN;
  unsigned char *tag = out + GCM_NONCE_LEN + plain_len;

  // A distinct nonce per call is required for GCM security (see hw_random_bytes()).
  hw_random_bytes(nonce, GCM_NONCE_LEN);

  bool ok = gcm_encrypt(key_bits,
                        (const unsigned char *)key, key_len,
                        nonce, GCM_NONCE_LEN,
                        (const unsigned char *)plain, plain_len,
                        cipher, tag, GCM_TAG_LEN);
  if (!ok)
  {
    lua_pop(L, 1);
    return push_error_result(L, "AES-GCM encryption failed");
  }

  lua_pushlstring(L, (const char *)out, out_len);
  return 1;
}

static int lua_encoder_fromCrypt(lua_State *L)
{
  const char *type = luaL_checkstring(L, 1);
  if (strcmp(type, "aes-gcm") != 0)
  {
    return push_error_result(L, "Unsupported cipher type (expected \"aes-gcm\")");
  }

  size_t key_len = 0;
  const char *key = luaL_checklstring(L, 2, &key_len);
  int key_bits = aes_bits_from_key_len(key_len);
  if (key_bits < 0)
  {
    return push_error_result(L, "Invalid key length: expected 16, 24 or 32 bytes");
  }

  size_t data_len = 0;
  const char *data = luaL_checklstring(L, 3, &data_len);

  if (data_len < (size_t)(GCM_NONCE_LEN + GCM_TAG_LEN))
  {
    return push_error_result(L, "Invalid ciphertext length");
  }

  const unsigned char *nonce = (const unsigned char *)data;
  const unsigned char *cipher = (const unsigned char *)data + GCM_NONCE_LEN;
  size_t cipher_len = data_len - GCM_NONCE_LEN - GCM_TAG_LEN;
  const unsigned char *tag = (const unsigned char *)data + GCM_NONCE_LEN + cipher_len;

  char *plain = (char *)lua_newuserdatauv(L, cipher_len > 0 ? cipher_len : 1, 0); // owned by Lua (GC), see toBase64

  // gcm_decrypt() checks the tag BEFORE the plaintext is valid: on failure, do not return `plain`.
  bool ok = gcm_decrypt(key_bits,
                        (const unsigned char *)key, key_len,
                        nonce, GCM_NONCE_LEN,
                        cipher, cipher_len,
                        (unsigned char *)plain, tag, GCM_TAG_LEN);
  if (!ok)
  {
    lua_pop(L, 1);
    return push_error_result(L, "Decryption failed: invalid key or corrupted data");
  }

  lua_pushlstring(L, plain, cipher_len);
  return 1;
}

// ---- JSON (ArduinoJson v7) ----

#define JSON_MAX_DEPTH 32

static void lua_value_to_json(JsonVariant dst, lua_State *L, int idx, int depth)
{
  idx = lua_absindex(L, idx);

  if (depth > JSON_MAX_DEPTH)
  {
    return; // leave `dst` at its default (null)
  }

  int type = lua_type(L, idx);
  switch (type)
  {
  case LUA_TNIL:
    return; // stays null

  case LUA_TBOOLEAN:
    dst.set(lua_toboolean(L, idx) != 0);
    return;

  case LUA_TNUMBER:
    dst.set(lua_tonumber(L, idx));
    return;

  case LUA_TSTRING:
  {
    size_t len = 0;
    const char *s = lua_tolstring(L, idx, &len);
    dst.set(s ? s : "");
    return;
  }

  case LUA_TTABLE:
  {
    lua_Integer n = (lua_Integer)luaL_len(L, idx);

    // Plain array (keys 1..n, nothing else) or object?
    lua_Integer count = 0;
    bool is_array = true;

    lua_pushnil(L);
    while (lua_next(L, idx) != 0)
    {
      count++;
      if (lua_type(L, -2) != LUA_TNUMBER)
      {
        is_array = false;
      }
      else
      {
        lua_Number k = lua_tonumber(L, -2);
        if (k != (lua_Number)(lua_Integer)k || k < 1 || k > n)
        {
          is_array = false;
        }
      }
      lua_pop(L, 1); // pop value, keep key for lua_next
    }
    if (count != n)
      is_array = false;

    if (is_array && n > 0)
    {
      JsonArray arr = dst.to<JsonArray>();
      for (lua_Integer i = 1; i <= n; i++)
      {
        lua_rawgeti(L, idx, i);
        lua_value_to_json(arr.add<JsonVariant>(), L, -1, depth + 1);
        lua_pop(L, 1);
      }
      return;
    }

    // Empty table -> empty object {}
    JsonObject obj = dst.to<JsonObject>();
    lua_pushnil(L);
    while (lua_next(L, idx) != 0)
    {
      String key;
      int key_type = lua_type(L, -2);
      if (key_type == LUA_TSTRING)
      {
        key = lua_tostring(L, -2);
      }
      else if (key_type == LUA_TNUMBER)
      {
        key = String(lua_tonumber(L, -2), 14);
      }
      else
      {
        key = "?";
      }
      lua_value_to_json(obj[key].to<JsonVariant>(), L, -1, depth + 1);
      lua_pop(L, 1);
    }
    return;
  }

  default:
    // functions, userdata, threads: not representable in JSON
    return; // stays null
  }
}

static void json_to_lua_value(lua_State *L, JsonVariantConst item)
{
  if (item.isNull())
  {
    lua_pushnil(L);
    return;
  }

  if (item.is<bool>())
  {
    lua_pushboolean(L, item.as<bool>());
    return;
  }

  if (item.is<JsonArrayConst>())
  {
    JsonArrayConst arr = item.as<JsonArrayConst>();
    lua_newtable(L);
    int i = 1;
    for (JsonVariantConst child : arr)
    {
      json_to_lua_value(L, child);
      lua_rawseti(L, -2, i++);
    }
    return;
  }

  if (item.is<JsonObjectConst>())
  {
    JsonObjectConst obj = item.as<JsonObjectConst>();
    lua_newtable(L);
    for (JsonPairConst kv : obj)
    {
      json_to_lua_value(L, kv.value());
      lua_setfield(L, -2, kv.key().c_str());
    }
    return;
  }

  if (item.is<double>())
  {
    lua_pushnumber(L, item.as<double>());
    return;
  }

  if (item.is<const char *>())
  {
    const char *s = item.as<const char *>();
    lua_pushstring(L, s ? s : "");
    return;
  }

  lua_pushnil(L);
}

static int lua_encoder_toJson(lua_State *L)
{
  luaL_checkany(L, 1);
  bool pretty = lua_toboolean(L, 2);

  JsonDocument doc;
  lua_value_to_json(doc, L, 1, 0);

  String out;
  if (pretty)
  {
    serializeJsonPretty(doc, out);
  }
  else
  {
    serializeJson(doc, out);
  }

  lua_pushlstring(L, out.c_str(), out.length());
  return 1;
}

static int lua_encoder_fromJson(lua_State *L)
{
  const char *s = luaL_checkstring(L, 1);

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, s);

  if (err)
  {
    String msg = "JSON parse error: ";
    msg += err.c_str();
    return push_error_result(L, msg.c_str());
  }

  json_to_lua_value(L, doc.as<JsonVariantConst>());
  return 1;
}

// clang-format off
static const luaL_Reg encoder_module[] = 
{
    {"toBase64",   lua_encoder_toBase64},
    {"fromBase64", lua_encoder_fromBase64},
    {"toHex",      lua_encoder_toHex},
    {"fromHex",    lua_encoder_fromHex},
    {"toJson",     lua_encoder_toJson},
    {"fromJson",   lua_encoder_fromJson},
    {"toCrypt",    lua_encoder_toCrypt},
    {"fromCrypt",  lua_encoder_fromCrypt},
    {NULL, NULL}
};
// clang-format on

void luaRegisterEncoder(lua_State *L)
{
  luaL_newlib(L, encoder_module);
  lua_setglobal(L, "encoder");
}