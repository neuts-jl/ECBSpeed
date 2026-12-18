# ENCODER — String encoding/decoding utilities
# Lua Module Guide

String encoding and decoding helpers: Base64, hexadecimal, and JSON. Useful for exchanging binary-safe or structured data over text-only channels (console, serial, HTTP, config files, etc.).

## Overview

All functions are stateless and operate on a single input value, returning a new string (or Lua value for JSON) without side effects. There is no setup step — `encoder` is always available, no mounting or configuration required.

Three families of functions:

- **`toXxx` / `fromXxx`** — Base64 and hex are always string → string.
- **`toJson` / `fromJson`** — JSON conversions bridge Lua values (tables, numbers, strings, booleans, nil) and JSON text.
- **`toCrypt` / `fromCrypt`** — authenticated symmetric encryption/decryption (AES-GCM), string → string.

---

## `encoder.toBase64(s)`

Encodes a string to Base64.

- `s` (string): data to encode. Binary-safe (may contain embedded NULs).

```lua
local encoded = encoder.toBase64("hello world")
print(encoded)  -- "aGVsbG8gd29ybGQ="
```

**Returns:** the Base64-encoded string, or `false, "reason"` on failure.

Failure reasons: `"Memory allocation failed"`, `"Base64 encoding failed"`.

---

## `encoder.fromBase64(s)`

Decodes a Base64 string.

- `s` (string): Base64 text to decode.

```lua
local decoded = encoder.fromBase64("aGVsbG8gd29ybGQ=")
print(decoded)  -- "hello world"
```

**Returns:** the decoded string, or `false, "reason"` on failure.

Failure reasons: `"Memory allocation failed"`, `"Invalid Base64 input"`.

---

## `encoder.toHex(s)`

Encodes a string to lowercase hexadecimal.

- `s` (string): data to encode. Binary-safe.

```lua
local hex = encoder.toHex("AB")
print(hex)  -- "4142"
```

**Returns:** the hex-encoded string.

---

## `encoder.fromHex(s)`

Decodes a hexadecimal string.

- `s` (string): hex text to decode. Must have an even length.

```lua
local raw = encoder.fromHex("4142")
print(raw)  -- "AB"
```

**Returns:** the decoded string, or `false, "reason"` on failure.

Failure reasons: `"Invalid hex string length"` (odd number of characters), `"Invalid hex character"` (non hex digit), `"Memory allocation failed"`.

---

## `encoder.toCrypt(type, key, s)`

Encrypts a string with authenticated AES-GCM encryption.

- `type` (string): cipher identifier. Only `"aes-gcm"` is currently supported.
- `key` (string): binary key. Must be exactly **16, 24, or 32 bytes**, selecting **AES-128, AES-192, or AES-256** respectively. Any other length is rejected.
- `s` (string): plaintext to encrypt. Binary-safe.

```lua
-- A 16-byte key selects AES-128-GCM. Build one however you like, e.g. from hex:
local key = encoder.fromHex("000102030405060708090a0b0c0d0e0f")

local encrypted = encoder.toCrypt("aes-gcm", key, "secret payload")
-- encrypted is a binary string: 12-byte nonce + ciphertext + 16-byte tag
```

**Returns:** a binary string laid out as `nonce (12 bytes) || ciphertext (same length as the plaintext) || tag (16 bytes)`, or `false, "reason"` on failure.

Failure reasons: `"Unsupported cipher type (expected \"aes-gcm\")"`, `"Invalid key length: expected 16, 24 or 32 bytes"`, `"Failed to initialize random generator"`, `"Memory allocation failed"`, `"Failed to generate nonce"`, `"Failed to initialize AES-GCM key"`, `"AES-GCM encryption failed"`.

Notes:

- The nonce is generated randomly on every call from a hardware-seeded CSPRNG, so **encrypting the same plaintext with the same key twice produces a different output each time** — this is expected and is what keeps GCM secure.
- The output is always exactly `plaintext length + 28` bytes (12-byte nonce + 16-byte tag overhead).
- No additional authenticated data (AAD) is attached — only the plaintext itself is encrypted and authenticated.

---

## `encoder.fromCrypt(type, key, s)`

Decrypts and authenticates a string produced by `encoder.toCrypt`.

- `type` (string): cipher identifier. Only `"aes-gcm"` is currently supported, and must match what was used to encrypt.
- `key` (string): the same binary key (16, 24, or 32 bytes) used to encrypt. A wrong key causes authentication to fail rather than returning garbage plaintext.
- `s` (string): the encrypted blob as returned by `encoder.toCrypt` (nonce + ciphertext + tag).

```lua
local decrypted = encoder.fromCrypt("aes-gcm", key, encrypted)
print(decrypted)  -- "secret payload"
```

**Returns:** the original plaintext string, or `false, "reason"` on failure.

Failure reasons: `"Unsupported cipher type (expected \"aes-gcm\")"`, `"Invalid key length: expected 16, 24 or 32 bytes"`, `"Invalid ciphertext length"` (input shorter than the minimum 28-byte nonce+tag overhead), `"Memory allocation failed"`, `"Failed to initialize AES-GCM key"`, `"Decryption failed: invalid key or corrupted data"` (wrong key, or the ciphertext/tag was altered).

> **Authentication happens before decryption is trusted.** If the tag doesn't verify — wrong key, or the data was tampered with in transit — `fromCrypt` returns an error and never hands back a plaintext buffer, even a partial or wrong one.

---

## `encoder.toJson(value, [pretty])`

Serializes a Lua value to a JSON string.

- `value` (any): value to encode. Tables, strings, numbers, booleans, and `nil` are supported.
- `pretty` (boolean, optional): if `true`, formats the output with indentation. Default `false` (compact).

```lua
local t = {name = "ecbspeed", version = 1, tags = {"lua", "esp32"}}
print(encoder.toJson(t))
-- {"name":"ecbspeed","tags":["lua","esp32"],"version":1}

print(encoder.toJson(t, true))
-- {
--     "name": "ecbspeed",
--     "tags": ["lua", "esp32"],
--     "version": 1
-- }
```

**Returns:** the JSON string, or `false, "reason"` on failure.

Failure reasons: `"Failed to encode value"`, `"JSON serialization failed"`.

Encoding rules:

- A table with **contiguous integer keys starting at 1** (and no other keys) is encoded as a JSON **array**.
- Any other table (including an **empty table**, which has no keys to distinguish it) is encoded as a JSON **object**. Use `{}` deliberately when you need an empty array in the output.
- `nil` values, functions, userdata, and threads are encoded as JSON `null`.
- Non-string/non-integer table keys are coerced to strings.
- **Nesting is capped at 32 levels.** Any table nested deeper than that is encoded as `null` instead of being expanded further, to protect against runaway recursion (e.g. accidental circular references).

---

## `encoder.fromJson(str)`

Parses a JSON string into a Lua value.

- `str` (string): JSON text to decode.

```lua
local t = encoder.fromJson('{"name":"ecbspeed","tags":["lua","esp32"]}')
print(t.name)      -- "ecbspeed"
print(t.tags[1])   -- "lua"
```

**Returns:** the decoded Lua value (table, string, number, boolean, or `nil`), or `false, "reason"` on failure.

Failure reasons: `"JSON parse error near: ..."` (includes a short excerpt of the input near the parse error).

> JSON `null` decodes to Lua `nil`. Since Lua tables cannot store `nil` values, a JSON object field set to `null` will simply be **absent** from the resulting table rather than present with a `nil` value.

> Parsing stops as soon as one valid JSON value has been read. Extra trailing characters after that value (e.g. `{"a":1} garbage`) are silently ignored rather than causing a parse error.

---

## Full Example

```lua
-- Base64 round-trip
local msg = "secret payload"
local b64 = encoder.toBase64(msg)
print("Base64:", b64)
print("Back:", encoder.fromBase64(b64))

-- Hex round-trip
local hex = encoder.toHex(msg)
print("Hex:", hex)
print("Back:", encoder.fromHex(hex))

-- AES-GCM round-trip (16-byte key -> AES-128)
local key = encoder.fromHex("000102030405060708090a0b0c0d0e0f")
local encrypted = encoder.toCrypt("aes-gcm", key, msg)
local decrypted = encoder.fromCrypt("aes-gcm", key, encrypted)
print("Decrypted:", decrypted)

-- Build a config table and serialize it
local config = {
    name = "ecbspeed",
    version = 1,
    enabled = true,
    channels = {1, 2, 3}
}

local json = encoder.toJson(config, true)
print(json)

-- Save it to disk (requires the fs module)
fs.write("/config.json", json)

-- Reload and decode
local raw = fs.read("/config.json")
local loaded = encoder.fromJson(raw)
print(loaded.name, loaded.version, loaded.channels[1])
```

## Notes & Tips

- **Base64 and hex are always binary-safe.** Embedded NUL bytes and arbitrary byte values round-trip correctly since Lua strings carry an explicit length.
- **`encoder.toHex` output is lowercase.** `encoder.fromHex` accepts both upper and lower case on input.
- **Array vs object is inferred, not declared.** If you build a table by inserting only at increasing integer indices starting from `1`, it becomes a JSON array; mixing in a string key (or leaving a gap) makes it an object.
- **Empty tables encode as `{}`.** There is no way to distinguish an "empty array" from an "empty object" in Lua, so `encoder.toJson({})` always produces `{}`.
- **JSON numbers become Lua numbers (floats).** There is no separate integer type in JSON; large integers may lose precision beyond the usual floating-point limits.
- **`pretty` only affects `toJson`.** `fromJson` parses either compact or indented JSON identically.
- **Errors return `false, "reason"`, they don't throw.** Wrap calls with `if not ok then ... end` rather than `pcall`, consistent with the rest of the module.
- **Deeply nested tables get truncated, not rejected.** Past 32 levels of nesting, `encoder.toJson` swaps in `null` for the remaining structure instead of failing outright — worth knowing if you're serializing deeply recursive or self-referential data.
- **`toCrypt`/`fromCrypt` only support `"aes-gcm"` today.** The `type` argument exists for forward compatibility with other ciphers, but any value other than `"aes-gcm"` is rejected.
- **Key management is the caller's responsibility.** The module has no key storage or derivation helpers — generate/store your 16/24/32-byte key however fits your application (e.g. provisioned at flash time, derived elsewhere, etc.).