# HTTPUTILS — URL / HTML / tag parsing utilities
# Lua Module Guide

URL encoding, query strings, HTML escaping, and lightweight tag/attribute/header
extraction. Pure string functions — no network I/O, no state, no platform
differences: this module behaves identically on every board ecbspeed targets
(ESP32, ESP32-C6, RP2040/RP2350).

## `httputils.encodeURL(str)`

Percent-encodes `str` per RFC 3986: characters outside `A-Za-z0-9-._~` are
replaced with `%XX`. Use this to safely build a path segment or a query value.

```lua
print(httputils.encodeURL("hello world/é"))
-- hello%20world%2F%C3%A9
```

**Returns:** the encoded string.

---

## `httputils.decodeURL(str)`

Percent-decodes `str`. `+` is left untouched (strict URL decoding — correct for
a path, not for a form-encoded value).

```lua
print(httputils.decodeURL("hello%20world"))
-- hello world
print(httputils.decodeURL("a+b"))
-- a+b   (unchanged, use decodeFormURL for form data)
```

**Returns:** the decoded string.

---

## `httputils.decodeFormURL(str)`

Percent-decodes `str` like `decodeURL`, but also turns `+` into a space —
the convention used by query strings and `application/x-www-form-urlencoded`
bodies.

```lua
print(httputils.decodeFormURL("hello+world%21"))
-- hello world!
```

**Returns:** the decoded string.

---

## `httputils.parseQuery(str)`

Splits a query string into a table. Keys and values are decoded with
`decodeFormURL` (so `+` is treated as a space, matching how browsers build
query strings).

```lua
local q = httputils.parseQuery("name=John+Doe&id=42")
print(q.name, q.id)   -- John Doe    42
```

An empty pair (`&&`, trailing `&`, or an empty string) is skipped. A key with
no `=` gets an empty string as its value.

**Returns:** a table `{key = value, ...}`.

---

## `httputils.buildQuery(table)`

Builds a query string from a Lua table, encoding every key and value with
`encodeURL`. Only entries whose key and value are `string` or `number` are
included; anything else (booleans, nested tables, functions) is silently
skipped.

```lua
print(httputils.buildQuery({ name = "John Doe", id = 42 }))
-- name=John%20Doe&id=42
```

Key order follows Lua's table iteration order (unspecified) — do not rely on
a particular field order in the output.

**Returns:** the query string (no leading `?`).

---

## `httputils.escapeHtml(str)`

Escapes `& < > " '` into their HTML entities (`&amp;`, `&lt;`, `&gt;`,
`&quot;`, `&#39;`). Use this before interpolating any request-derived value
(query, body, header) into HTML built by hand, to avoid injecting markup.

```lua
print(httputils.escapeHtml('<b>"hi" & bye</b>'))
-- &lt;b&gt;&quot;hi&quot; &amp; bye&lt;/b&gt;
```

**Returns:** the escaped string.

---

## `httputils.unescapeHtml(str)`

Reverses `escapeHtml`. Also understands `&apos;` in addition to `&#39;`.
Entities are decoded so that a double-escaped `&amp;lt;` correctly becomes
`&lt;` rather than `<`.

```lua
print(httputils.unescapeHtml("&lt;b&gt;hi&lt;/b&gt;"))
-- <b>hi</b>
```

**Returns:** the unescaped string.

---

## `httputils.extractTag(str, tag [, fromIndex])`

Returns the text content of the first `<tag>...</tag>` found in `str`
starting at `fromIndex` (1-based, default `1`), plus the index to resume
searching from for the *next* occurrence. This is a pragmatic string scan,
**not** a real XML/HTML parser: it does not handle nested tags of the same
name, comments, or CDATA sections.

```lua
local xml = "<root><status>200</status><msg>ok</msg></root>"
local content, nextIdx = httputils.extractTag(xml, "status")
print(content, nextIdx)   -- 200    32 (example)
print(httputils.extractTag(xml, "missing"))  -- nil
```

**Iterating over every occurrence** of the same tag:

```lua
local idx = 1
local content
repeat
    content, idx = httputils.extractTag(html, "div", idx)
    if content then print("Found div:", content) end
until not content
```

**Returns:** `content, nextIndex` on success, or `nil` if the tag isn't found
from `fromIndex` onward (no second value in that case).

---

## `httputils.extractAttr(str, tag, attr [, fromIndex])`

Returns the value of attribute `attr` on the first `<tag ...>` found in `str`
starting at `fromIndex` (1-based, default `1`), plus the index to resume
searching from. Accepts both `"` and `'` as the quote character.

```lua
local html = '<img src="/logo.png" alt="Logo">'
local src, nextIdx = httputils.extractAttr(html, "img", "src")
print(src)  -- /logo.png
```

**Unlike `extractTag`, a `nextIndex` is returned even when the attribute is
missing on a tag that *was* found** — only when the tag itself can't be
located does this return a bare `nil` with no second value. This lets you
skip past a tag without the attribute and keep scanning:

```lua
local idx = 1
local val
repeat
    val, idx = httputils.extractAttr(html, "a", "href", idx)
    if val then print("Found link:", val) end
until not idx or idx > #html
```

Note the loop condition above: it must check `not idx` (tag not found — stop)
separately from `not val` (tag found, attribute missing on *this* tag — keep
scanning), otherwise you'd stop at the first `<a>` that happens to lack an
`href`.

**Returns:** `value, nextIndex` if both the tag and the attribute are found;
`nil, nextIndex` if the tag is found but the attribute isn't; or a bare `nil`
if the tag itself can't be found from `fromIndex` onward.

---

## `httputils.parseHeaders(str)`

Parses a raw HTTP header block (`"Name: value\r\nName2: value2\r\n..."`) into
a table. Both `\r\n` and `\n` line endings are accepted. Names are
lower-cased and trimmed, since HTTP header names are case-insensitive; values
are trimmed.

```lua
local h = httputils.parseHeaders("Content-Type: application/json\r\nContent-Length: 42\r\n")
print(h["content-type"])    -- application/json
print(h["content-length"])  -- 42
```

**Returns:** a table `{name = value, ...}` (lower-cased keys).

---

## Full Example

```lua
httpd.get("/greet", function(req)
    -- req.query is expected to hold the raw query string, e.g. "name=John+Doe"
    local q = httputils.parseQuery(req.query or "")
    local name = q.name or "world"

    -- Never interpolate a request-derived value into HTML unescaped.
    local safe = httputils.escapeHtml(name)

    return "<p>Hello, " .. safe .. "!</p>"
end)

-- Building an outgoing URL
local url = "/api/search?" .. httputils.buildQuery({ q = "tea & cake", page = 2 })
print(url)  -- /api/search?q=tea%20%26%20cake&page=2

-- Pulling every link out of a small HTML snippet without a full parser
local html = '<a href="/a">A</a><a href="/b">B</a><a>no href</a>'
local idx, val = 1
repeat
    val, idx = httputils.extractAttr(html, "a", "href", idx)
    if val then print("Found link:", val) end
until not idx or idx > #html
```

## Notes & Tips

- **Pure functions, no I/O, no platform differences.** Everything in this
  module operates on the strings it's given; it never touches the network or
  the filesystem, and there is no `#if defined(...)` anywhere in this file.
  Safe to call from any context (routes, tasks, the REPL) on any board.
- **`extractTag` / `extractAttr` are scanners, not parsers.** They match the
  *first* occurrence of a tag by name from a given index and do not track
  nesting. Do not use them on documents where the same tag name can be nested
  inside itself.
- **Mind the two different "not found" shapes.** `extractTag` returns a bare
  `nil` when nothing is found — checking `not content` is enough to stop a
  loop. `extractAttr` can return `nil, nextIndex` (tag found, attribute
  missing) *or* a bare `nil` (tag not found) — a loop must check `not idx`
  to know when to actually stop, not just `not val` (see example above).
- **`parseQuery` / `buildQuery` use form-style encoding.** `+` means space on
  the way in (`parseQuery`, via `decodeFormURL`) and space becomes `%20` on
  the way out (`buildQuery`, via `encodeURL`). This matches typical browser
  behavior but is asymmetric by design — round-tripping a value through both
  functions changes a literal `+` into `%2B` unless you decode it first.
- **`decodeURL` vs `decodeFormURL`.** Use `decodeURL` for a path segment,
  `decodeFormURL` for a query value or an `application/x-www-form-urlencoded`
  body field. Picking the wrong one silently mangles any literal `+` in the
  data.
- **HTML escaping order matters.** `escapeHtml` encodes `&` first so entities
  it produces aren't re-escaped; `unescapeHtml` decodes specific entities
  before `&amp;`, so a value that was escaped twice decodes back correctly
  one layer at a time only if you call `unescapeHtml` once per layer.
- **`httpd` integration is not automatic.** As of the current `ecbspeed_httpd.cpp`,
  the raw query string is discarded during parsing (`req` has no `query`
  field yet). `parseQuery` is fully usable standalone, but a route callback
  needs that field added to be useful with it.
- **Base64 lives elsewhere.** This module intentionally does not duplicate
  `base64Encode` / `base64Decode` — use the existing encoder module for that.
