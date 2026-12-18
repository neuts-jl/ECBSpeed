#include <ctype.h>
#include "ecbspeed_http_utils.h"

const char *http_utils_help_text =
    "httputils  : URL / HTML / tag parsing utilities\r\n"
    "httputils.encodeURL(str)                   : Percent-encode a string (RFC 3986)\r\n"
    "httputils.decodeURL(str)                   : Percent-decode a string\r\n"
    "httputils.decodeFormURL(str)               : Percent-decode, '+' treated as space\r\n"
    "httputils.parseQuery(str)                  : \"a=1&b=2\" -> table {a=\"1\", b=\"2\"}\r\n"
    "httputils.buildQuery(table)                : table -> \"a=1&b=2\" (auto-encoded)\r\n"
    "httputils.escapeHtml(str)                  : Escape & < > \" '\r\n"
    "httputils.unescapeHtml(str)                : Reverse of escapeHtml\r\n"
    "httputils.extractTag(str, tag [, idx])     : Text between <tag>...</tag>, nextIdx (or nil)\r\n"
    "httputils.extractAttr(str, tag, attr[,idx]): Value of attr on <tag>, nextIdx (or nil)\r\n"
    "httputils.parseHeaders(str)                : Raw header block -> table {name=value}\r\n\r\n"
    "Examples:\r\n"
    "  -- 1. Query string parsing & encoding\r\n"
    "  local q = httputils.parseQuery(req.query)\r\n"
    "  local name = httputils.decodeFormURL(q.name or \"\")\r\n"
    "  local safe = httputils.escapeHtml(name)\r\n"
    "  \r\n"
    "  -- 2. Iterate all tags in HTML\r\n"
    "  local idx = 1\r\n"
    "  local content\r\n"
    "  repeat\r\n"
    "    content, idx = httputils.extractTag(html, \"div\", idx)\r\n"
    "    if content then print(\"Found div:\", content) end\r\n"
    "  until not content\r\n"
    "  \r\n"
    "  -- 3. Iterate all attributes in HTML\r\n"
    "  idx = 1\r\n"
    "  local val\r\n"
    "  repeat\r\n"
    "    val, idx = httputils.extractAttr(html, \"a\", \"href\", idx)\r\n"
    "    if val then print(\"Found link:\", val) end\r\n"
    "  until not idx or idx > #html\r\n";

// ---- Internal helpers (pure String functions, no Lua dependency) ----

static inline int hexDigitValue(char h)
{
  if (h >= '0' && h <= '9')
    return h - '0';
  if (h >= 'a' && h <= 'f')
    return h - 'a' + 10;
  if (h >= 'A' && h <= 'F')
    return h - 'A' + 10;
  return -1;
}

static String urlEncode(const String &str)
{
  const char *hex = "0123456789ABCDEF";
  String out;
  out.reserve(str.length() * 3);
  for (size_t i = 0; i < str.length(); i++)
  {
    unsigned char c = (unsigned char)str[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
    {
      out += (char)c;
    }
    else
    {
      out += '%';
      out += hex[(c >> 4) & 0xF];
      out += hex[c & 0xF];
    }
  }
  return out;
}

// formMode = true: '+' decodes to a space (query strings / x-www-form-urlencoded); false: '+' is kept (strict URL decoding).
static String urlDecode(const String &str, bool formMode)
{
  String out;
  out.reserve(str.length());
  for (size_t i = 0; i < str.length(); i++)
  {
    char c = str[i];
    if (c == '%' && i + 2 < str.length())
    {
      int hi = hexDigitValue(str[i + 1]);
      int lo = hexDigitValue(str[i + 2]);
      if (hi >= 0 && lo >= 0)
      {
        out += (char)((hi << 4) | lo);
        i += 2;
        continue;
      }
    }
    if (formMode && c == '+')
      out += ' ';
    else
      out += c;
  }
  return out;
}

static String htmlEscape(const String &str)
{
  String out = str;
  out.replace("&", "&amp;"); // must stay first
  out.replace("<", "&lt;");
  out.replace(">", "&gt;");
  out.replace("\"", "&quot;");
  out.replace("'", "&#39;");
  return out;
}

static String htmlUnescape(const String &str)
{
  String out = str;
  // Specific entities first, &amp; last: otherwise "&amp;lt;" would wrongly decode to "<".
  out.replace("&lt;", "<");
  out.replace("&gt;", ">");
  out.replace("&quot;", "\"");
  out.replace("&#39;", "'");
  out.replace("&apos;", "'");
  out.replace("&amp;", "&");
  return out;
}

// Locates <tag ...>...</tag> (first occurrence) and returns the content bounds and the attribute block bounds
// (for extractAttr). No nesting, comments or CDATA support: a pragmatic scan, not a real XML/HTML parser.
static bool findTagBounds(const String &str, const String &tag,
                          int &contentStart, int &contentEnd,
                          int &attrStart, int &attrEnd)
{
  String openPrefix = "<" + tag;
  int pos = 0;

  while (true)
  {
    int idx = str.indexOf(openPrefix, pos);
    if (idx == -1)
      return false;

    int afterName = idx + openPrefix.length();
    // Prevents a search for "div" from matching "<divider ...>".
    if (afterName < (int)str.length())
    {
      char c = str[afterName];
      if (!isspace((unsigned char)c) && c != '>' && c != '/')
      {
        pos = idx + 1;
        continue;
      }
    }

    int gt = str.indexOf('>', afterName);
    if (gt == -1)
      return false;

    attrStart = afterName;
    attrEnd = gt; // may include a trailing '/' for self-closing tags
    contentStart = gt + 1;

    String closeTag = "</" + tag + ">";
    int closeIdx = str.indexOf(closeTag, contentStart);
    if (closeIdx == -1)
      return false;

    contentEnd = closeIdx;
    return true;
  }
}

// Looks for attrName="value" (or 'value') in the attribute block already isolated by findTagBounds.
static bool findAttrValue(const String &attrsBlock, const String &attrName, String &value)
{
  int pos = 0;
  while (true)
  {
    int idx = attrsBlock.indexOf(attrName, pos);
    if (idx == -1)
      return false;

    // Make sure it is not the end of another attribute name (searching "id" must not match "grid").
    if (idx > 0)
    {
      char before = attrsBlock[idx - 1];
      if (isalnum((unsigned char)before) || before == '-' || before == '_')
      {
        pos = idx + 1;
        continue;
      }
    }

    int i = idx + attrName.length();
    while (i < (int)attrsBlock.length() && isspace((unsigned char)attrsBlock[i]))
      i++;

    if (i >= (int)attrsBlock.length() || attrsBlock[i] != '=')
    {
      pos = idx + 1;
      continue;
    }
    i++; // skip '='

    while (i < (int)attrsBlock.length() && isspace((unsigned char)attrsBlock[i]))
      i++;
    if (i >= (int)attrsBlock.length())
      return false;

    char quote = attrsBlock[i];
    if (quote != '"' && quote != '\'')
      return false;
    i++;

    int valStart = i;
    int valEnd = attrsBlock.indexOf(quote, valStart);
    if (valEnd == -1)
      return false;

    value = attrsBlock.substring(valStart, valEnd);
    return true;
  }
}

// ---- Lua bindings ----

static int lua_httputils_encodeURL(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  lua_pushstring(L, urlEncode(String(str)).c_str());
  return 1;
}

static int lua_httputils_decodeURL(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  lua_pushstring(L, urlDecode(String(str), false).c_str());
  return 1;
}

static int lua_httputils_decodeFormURL(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  lua_pushstring(L, urlDecode(String(str), true).c_str());
  return 1;
}

static int lua_httputils_escapeHtml(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  lua_pushstring(L, htmlEscape(String(str)).c_str());
  return 1;
}

static int lua_httputils_unescapeHtml(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  lua_pushstring(L, htmlUnescape(String(str)).c_str());
  return 1;
}

// "a=1&b=hello+world" -> { a = "1", b = "hello world" }
// Keys and values are decoded in form mode.
static int lua_httputils_parseQuery(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  String query(str);

  lua_newtable(L);

  int pos = 0;
  while (pos <= (int)query.length())
  {
    int amp = query.indexOf('&', pos);
    String pair = (amp == -1) ? query.substring(pos) : query.substring(pos, amp);

    if (pair.length() > 0)
    {
      int eq = pair.indexOf('=');
      String rawKey = (eq == -1) ? pair : pair.substring(0, eq);
      String rawVal = (eq == -1) ? "" : pair.substring(eq + 1);

      String key = urlDecode(rawKey, true);
      String val = urlDecode(rawVal, true);

      lua_pushstring(L, val.c_str());
      lua_setfield(L, -2, key.c_str());
    }

    if (amp == -1)
      break;
    pos = amp + 1;
  }

  return 1;
}

// Lua table {key = value, ...} -> "key=value&..." (RFC 3986 encoding). Only string/number pairs are included.
static int lua_httputils_buildQuery(lua_State *L)
{
  luaL_checktype(L, 1, LUA_TTABLE);

  String result;
  bool first = true;

  lua_pushnil(L);
  while (lua_next(L, 1) != 0)
  {
    // value at -1, key at -2

    int keyType = lua_type(L, -2);
    int valType = lua_type(L, -1);

    if ((keyType == LUA_TSTRING || keyType == LUA_TNUMBER) &&
        (valType == LUA_TSTRING || valType == LUA_TNUMBER))
    {
      // Convert a COPY of the key (lua_tostring on the original could change its type and break lua_next()).
      lua_pushvalue(L, -2);
      String key(lua_tostring(L, -1));
      lua_pop(L, 1);

      String val(lua_tostring(L, -1));

      if (!first)
        result += "&";
      result += urlEncode(key) + "=" + urlEncode(val);
      first = false;
    }

    lua_pop(L, 1); // pop the value, keep the key for the next iteration
  }

  lua_pushstring(L, result.c_str());
  return 1;
}

// httputils.extractTag(str, tag [, fromIndex])
// Returns: content, nextIndex (nil if not found)
static int lua_httputils_extractTag(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  const char *tag = luaL_checkstring(L, 2);
  int startPos = luaL_optinteger(L, 3, 1) - 1; // Lua 1-based -> C++ 0-based

  String fullStr(str);
  if (startPos < 0 || startPos >= (int)fullStr.length())
  {
    lua_pushnil(L);
    return 1;
  }

  String sub = fullStr.substring(startPos);
  String tagStr(tag);

  int contentStart, contentEnd, attrStart, attrEnd;
  if (!findTagBounds(sub, tagStr, contentStart, contentEnd, attrStart, attrEnd))
  {
    lua_pushnil(L);
    return 1;
  }

  String content = sub.substring(contentStart, contentEnd);
  lua_pushstring(L, content.c_str());

  // Absolute index after the closing </tag> (+1 for Lua's 1-based indexing)
  int absoluteNextPos = startPos + contentEnd + tagStr.length() + 3 + 1;
  lua_pushinteger(L, absoluteNextPos);

  return 2;
}

// httputils.extractAttr(str, tag, attr [, fromIndex])
// Returns: value, nextIndex (nil if not found)
static int lua_httputils_extractAttr(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  const char *tag = luaL_checkstring(L, 2);
  const char *attr = luaL_checkstring(L, 3);
  int startPos = luaL_optinteger(L, 4, 1) - 1; // Lua 1-based -> C++ 0-based

  String fullStr(str);
  if (startPos < 0 || startPos >= (int)fullStr.length())
  {
    lua_pushnil(L);
    return 1;
  }

  String sub = fullStr.substring(startPos);
  String tagStr(tag);

  int contentStart, contentEnd, attrStart, attrEnd;
  if (!findTagBounds(sub, tagStr, contentStart, contentEnd, attrStart, attrEnd))
  {
    lua_pushnil(L);
    return 1;
  }

  String attrsBlock = sub.substring(attrStart, attrEnd);
  String value;
  bool foundAttr = findAttrValue(attrsBlock, String(attr), value);

  // Absolute index after the end of the opening tag '>'
  int absoluteNextPos = startPos + attrEnd + 1 + 1;

  if (foundAttr)
  {
    lua_pushstring(L, value.c_str());
    lua_pushinteger(L, absoluteNextPos);
    return 2;
  }

  // If the attribute is not found on this tag, return the next position so the caller can continue
  lua_pushnil(L);
  lua_pushinteger(L, absoluteNextPos);
  return 2;
}

// Raw header block ("Name: value\r\nName2: value2\r\n...") -> table {name = value, ...}.
// Names are lowercased (HTTP headers are case-insensitive).
static int lua_httputils_parseHeaders(lua_State *L)
{
  const char *str = luaL_checkstring(L, 1);
  String headers(str);
  headers.replace("\r\n", "\n"); // accept both line ending styles

  lua_newtable(L);

  int pos = 0;
  while (pos <= (int)headers.length())
  {
    int nl = headers.indexOf('\n', pos);
    String line = (nl == -1) ? headers.substring(pos) : headers.substring(pos, nl);

    int colon = line.indexOf(':');
    if (colon != -1)
      {
      String name = line.substring(0, colon);
      String value = line.substring(colon + 1);
      name.trim();
      value.trim();
      name.toLowerCase();

      if (name.length() > 0)
      {
        lua_pushstring(L, value.c_str());
        lua_setfield(L, -2, name.c_str());
      }
    }

    if (nl == -1)
      break;
    pos = nl + 1;
  }

  return 1;
}

// clang-format off
static const luaL_Reg http_utils_lib[] = {
    {"encodeURL",     lua_httputils_encodeURL},
    {"decodeURL",     lua_httputils_decodeURL},
    {"decodeFormURL", lua_httputils_decodeFormURL},
    {"parseQuery",    lua_httputils_parseQuery},
    {"buildQuery",    lua_httputils_buildQuery},
    {"escapeHtml",    lua_httputils_escapeHtml},
    {"unescapeHtml",  lua_httputils_unescapeHtml},
    {"extractTag",    lua_httputils_extractTag},
    {"extractAttr",   lua_httputils_extractAttr},
    {"parseHeaders",  lua_httputils_parseHeaders},
    {NULL, NULL}
};
// clang-format on

void luaRegisterHttpUtils(lua_State *L)
{
  luaL_newlib(L, http_utils_lib);
  lua_setglobal(L, "httputils");
}