#include "ecbspeed_sys.h"
#include "ecbspeed_fs.h"
#include "ecbspeed_task.h"
#include "ecbspeed_sh_lua.h"
#include <time.h>
#include <sys/time.h>
#include <vector>
#include <algorithm>
#include <cstring>
#include <cctype>

const char *sys_help_text =
    "sys        : Console and system management module\r\n"
    "cls()                          : Clear console screen\r\n"
    "help([arg])                    : Show general help, module help, or search string\r\n"
    "print(v1, v2, ..., [\"nocr\"])   : Print values or tables (adds newline unless \"nocr\" is last)\r\n"
    "require(modname)               : Loads/runs a module from a mounted fs (LittleFS/SD)\r\n"
    "                                 - 'foo.bar' -> reads /foo/bar.lua\r\n"
    "                                 - cached in package.loaded[modname]\r\n"
    "sys.reboot()                   : Restart the board\r\n"
    "sys.setBreakError(enable)      : Set blocking error mode for APIs (false by default)\r\n"
    "                                 true  : an API error raises a Lua error (script stops)\r\n"
    "                                 false : the API returns false, error_message\r\n"
    "sys.getBreakError()            : Get current blocking error status\r\n"
    "sys.trace(level,msg)           : Print msg to the console, only when tracing is enabled\r\n"
    "sys.setTrace(level)            : Set trace level\r\n"
    "  sys.TL.OFF\r\n"
    "  sys.TL.FATAL\r\n"
    "  sys.TL.ERROR\r\n"
    "  sys.TL.WARN\r\n"
    "  sys.TL.INFO\r\n"
    "  sys.TL.USER\r\n"
    "  sys.TL.DEBUG\r\n"
    "  sys.TL.VERBOSE\r\n"
    "sys.getTrace()                 : Get current trace level\r\n"
    "sys.getTraceStr()              : Get current trace level in string format\r\n"
    "sys.freemem()                  : Return free memory\r\n"
    "sys.millis()                   : Return milliseconds since board boot\r\n"
    "                                 Lua numbers are 32 bits here (integers: 32-bit, floats: single precision,\r\n"
    "                                 exact up to 16777216) : sys.millis() becomes negative after ~24.8 days,\r\n"
    "                                 but differences (sys.millis() - t0) stay correct (integer wrap-around)\r\n"
    "sys.delay(ms)                  : Pause execution in milliseconds\r\n"
    "sys.date([fmt|tbl], [ts])      : Get or set system date:\r\n"
    "                                 - sys.date() -> returns 'YYYY-MM-DD'\r\n"
    "                                 - sys.date(fmt, [ts]) -> format string (e.g. '%d/%m/%Y')\r\n"
    "                                   or '*t' for table {year,month,day,hour,min,sec,wday,yday}\r\n"
    "                                 - sys.date({year=Y, month=M, day=D}) -> sets system date (returns boolean)\r\n"
    "sys.time([fmt|tbl])            : Get or set system time:\r\n"
    "                                 - sys.time() -> returns UNIX timestamp in seconds\r\n"
    "                                 - sys.time(fmt) -> returns formatted time string (e.g. '%H:%M:%S')\r\n"
    "                                 - sys.time({hour=H, min=M, sec=S}) -> sets system time (returns boolean)\r\n"
    "                                 See the 'task' module for task scheduling (task.add/remove/...)\r\n"
    "sys.isESP32()                  : Return true if esp32 platform\r\n"
    "sys.getChipModel()             : Return chip model name string\r\n"
    "sys.getChipRevision()          : Return chip revision number\r\n"
    "sys.getChipCores()             : Return CPU core count\r\n"
    "sys.getCpuFreqMHz()            : Return CPU frequency in MHz\r\n"
    "sys.getFlashChipSize()         : Return total flash memory size in bytes\r\n"
    "sys.getTemperature()           : Return internal chip temperature in degrees Celsius (float)\r\n";

#define PRINT_TABLE_MAX_DEPTH 8

// Recursively prints a Lua table. path holds the ancestor tables, to detect circular references (e.g. package.loaded._G == _G)
// without blocking tables that are merely shared. Depth is limited to PRINT_TABLE_MAX_DEPTH.
static void print_lua_table(lua_State *L, int index, int indent,
                            std::vector<const void *> &path)
{
  if (index < 0)
    index = lua_gettop(L) + index + 1;

  String indent_str = "";
  for (int i = 0; i < indent; i++)
    indent_str += "  ";

  const void *ptr = lua_topointer(L, index);

  // Cycle: this table is already an ancestor
  if (std::find(path.begin(), path.end(), ptr) != path.end())
  {
    printConsole(indent_str + "{<cycle>}");
    return;
  }

  // Maximum depth reached
  if (indent >= PRINT_TABLE_MAX_DEPTH)
  {
    printConsole(indent_str + "{...}");
    return;
  }

  // Enough Lua stack space for the key, the value and the calls
  if (!lua_checkstack(L, 6))
  {
    printConsole(indent_str + "{<stack overflow>}");
    return;
  }

  path.push_back(ptr);

  printlnConsole(indent_str + "{");
  lua_pushnil(L);

  while (lua_next(L, index) != 0)
  {
    String child_indent = indent_str + "  ";
    printConsole(child_indent);

    if (lua_type(L, -2) == LUA_TSTRING)
      printfConsole("%s = ", lua_tostring(L, -2));
    else if (lua_type(L, -2) == LUA_TNUMBER)
      printfConsole("[%lld] = ", (long long)lua_tointeger(L, -2));
    else
      printfConsole("[%s] = ", lua_typename(L, lua_type(L, -2)));

    int val_type = lua_type(L, -1);
    if (val_type == LUA_TTABLE)
    {
      printlnConsole();
      print_lua_table(L, lua_gettop(L), indent + 1, path);
      printlnConsole();
    }
    else if (val_type == LUA_TSTRING)
    {
      printConsole("\"");
      printConsole(lua_tostring(L, -1));
      printConsole("\"\r\n");
    }
    else if (val_type == LUA_TBOOLEAN)
      printlnConsole(lua_toboolean(L, -1) ? "true" : "false");
    else if (val_type == LUA_TNUMBER)
    {
      if (lua_isinteger(L, -1))
        printfConsole("%lld\r\n", (long long)lua_tointeger(L, -1));
      else
        printfConsole("%g\r\n", lua_tonumber(L, -1));
    }
    else
      printlnConsole(lua_typename(L, val_type));

    lua_pop(L, 1);
  }

  printConsole(indent_str + "}");
  path.pop_back();
}

static int lua_print(lua_State *L)
{
  int n = lua_gettop(L);
  bool add_newline = true;

  if (n > 0 && lua_type(L, n) == LUA_TSTRING)
  {
    const char *last_arg = lua_tostring(L, n);
    if (strcmp(last_arg, "nocr") == 0)
    {
      add_newline = false;
      n--;
    }
  }

  for (int i = 1; i <= n; i++)
  {
    if (i > 1)
      printConsole("\t");

    if (lua_istable(L, i))
    {
      std::vector<const void *> path;
      print_lua_table(L, i, 0, path);
      if (i < n || add_newline)
        printlnConsole();
    }
    else
    {
      // luaL_tolstring: does not depend on the global "tostring" (which may be redefined/erased)
      const char *s = luaL_tolstring(L, i, NULL);
      printConsole(s ? s : "nil");
      lua_pop(L, 1);
    }
  }

  if (add_newline && n > 0 && !lua_istable(L, n))
    printlnConsole();

  return 0;
}

static int lua_cls(lua_State *L)
{
  printConsole(ANSI_CLEAR_SCREEN ANSI_CURSOR_HOME);
  return 0;
}

static int lua_sys_millis(lua_State *L)
{
  lua_pushinteger(L, (lua_Integer)millis());
  return 1;
}

static int lua_sys_delay(lua_State *L)
{
  if (!lua_isnumber(L, 1))
    return push_error_result(L, "invalid milliseconds argument");

  lua_Integer ms = lua_tointeger(L, 1);
  if (ms < 0)
    return push_error_result(L, "delay cannot be negative");

  if (ms > 0)
  {
    uint32_t start = millis();
    uint32_t duration = (uint32_t)ms;

    while (millis() - start < duration)
    {
      luaCheckBreak(L); // Ctrl-B / IDE Stop: this C loop runs no Lua instruction, so the hook would never fire
      // runTasks() returns immediately when sys.delay() is called from a task (re-entrancy guard): always yield the CPU
      // here, otherwise the loop would spin (idle task starved, especially on single-core C6).
      if (!runTasks())
        vtDelay(1);
    }
  }

  return push_success_result(L);
}

static int lua_sys_setBreakError(lua_State *L)
{
  if (!lua_isboolean(L, 1))
    return push_error_result(L, "boolean expected");
  current_break_on_error = lua_toboolean(L, 1);
  TRACE(TL_INFO, "break on error is %s", current_break_on_error ? "true" : "false");
  return push_success_result(L);
}

static int lua_sys_getBreakError(lua_State *L)
{
  lua_pushboolean(L, current_break_on_error);
  return 1;
}

static int lua_sys_setTrace(lua_State *L)
{
  if (!lua_isinteger(L, 1))
    return push_error_result(L, "integer expected");

  lua_Integer level = lua_tointeger(L, 1);

  if (level < TL_OFF || level > TL_VERBOSE)
    return push_error_result(L, "trace level out of range (0-7)");

  current_trace_level = (TraceLevel)level;

  TRACE(TL_INFO, "trace level set to %d", current_trace_level);
  return push_success_result(L);
}

static int lua_sys_getTrace(lua_State *L)
{
  lua_pushinteger(L, (int)current_trace_level);
  return 1;
}

static const char *trace_level_to_string(TraceLevel level)
{
  switch (level)
  {
  case TL_OFF:
    return "OFF";
  case TL_FATAL:
    return "FATAL";
  case TL_ERROR:
    return "ERROR";
  case TL_WARN:
    return "WARN";
  case TL_INFO:
    return "INFO";
  case TL_USER:
    return "USER";
  case TL_DEBUG:
    return "DEBUG";
  case TL_VERBOSE:
    return "VERBOSE";
  default:
    return "UNKNOWN";
  }
}

static int lua_sys_getTrace_str(lua_State *L)
{
  const char *str = trace_level_to_string(current_trace_level);
  lua_pushstring(L, str);
  return 1;
}

static int lua_sys_trace(lua_State *L)
{
  int n = lua_gettop(L);
  if (n < 1)
    return 0;

  TraceLevel level = TL_INFO;
  int start_idx = 1;

  if (lua_isinteger(L, 1))
  {
    level = (TraceLevel)lua_tointeger(L, 1);
    start_idx = 2;
  }

  if (start_idx > n)
    return 0;

  String msg = "";
  for (int i = start_idx; i <= n; i++)
  {
    if (i > start_idx)
      msg += "\t";

    const char *s = luaL_tolstring(L, i, NULL);
    msg += (s ? s : "nil");
    lua_pop(L, 1);
  }

  trace(level, "%s", msg.c_str());
  return 0;
}

static int lua_sys_date(lua_State *L)
{
  if (lua_gettop(L) > 0 && lua_istable(L, 1))
  {
    time_t now = time(NULL);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);

    lua_getfield(L, 1, "year");
    if (lua_isnumber(L, -1))
      timeinfo.tm_year = (int)lua_tointeger(L, -1) - 1900;
    lua_pop(L, 1);

    lua_getfield(L, 1, "month");
    if (lua_isnumber(L, -1))
      timeinfo.tm_mon = (int)lua_tointeger(L, -1) - 1;
    lua_pop(L, 1);

    lua_getfield(L, 1, "day");
    if (lua_isnumber(L, -1))
      timeinfo.tm_mday = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);

    struct timeval tv = {.tv_sec = mktime(&timeinfo), .tv_usec = 0};
    if (settimeofday(&tv, NULL) != 0)
      return push_error_result(L, "failed to set system date");

    return push_success_result(L);
  }

  const char *fmt = luaL_optstring(L, 1, "%Y-%m-%d");
  time_t t = (time_t)luaL_optinteger(L, 2, time(NULL));

  struct tm timeinfo;
  localtime_r(&t, &timeinfo);

  if (strcmp(fmt, "*t") == 0)
  {
    lua_createtable(L, 0, 8);
    lua_pushinteger(L, timeinfo.tm_year + 1900);
    lua_setfield(L, -2, "year");
    lua_pushinteger(L, timeinfo.tm_mon + 1);
    lua_setfield(L, -2, "month");
    lua_pushinteger(L, timeinfo.tm_mday);
    lua_setfield(L, -2, "day");
    lua_pushinteger(L, timeinfo.tm_hour);
    lua_setfield(L, -2, "hour");
    lua_pushinteger(L, timeinfo.tm_min);
    lua_setfield(L, -2, "min");
    lua_pushinteger(L, timeinfo.tm_sec);
    lua_setfield(L, -2, "sec");
    lua_pushinteger(L, timeinfo.tm_wday + 1);
    lua_setfield(L, -2, "wday");
    lua_pushinteger(L, timeinfo.tm_yday + 1);
    lua_setfield(L, -2, "yday");
    return 1;
  }

  char buf[100];
  if (strftime(buf, sizeof(buf), fmt, &timeinfo) == 0)
    buf[0] = '\0'; // result too long (or empty): buf content undefined
  lua_pushstring(L, buf);
  return 1;
}

static int lua_sys_time(lua_State *L)
{
  if (lua_gettop(L) > 0 && lua_istable(L, 1))
  {
    time_t now = time(NULL);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);

    lua_getfield(L, 1, "hour");
    if (lua_isnumber(L, -1))
      timeinfo.tm_hour = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);

    lua_getfield(L, 1, "min");
    if (lua_isnumber(L, -1))
      timeinfo.tm_min = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);

    lua_getfield(L, 1, "sec");
    if (lua_isnumber(L, -1))
      timeinfo.tm_sec = (int)lua_tointeger(L, -1);
    lua_pop(L, 1);

    struct timeval tv = {.tv_sec = mktime(&timeinfo), .tv_usec = 0};
    if (settimeofday(&tv, NULL) != 0)
    {
      return push_error_result(L, "failed to set system time");
    }

    return push_success_result(L);
  }

  if (lua_gettop(L) == 0)
  {
    lua_pushinteger(L, (lua_Integer)time(NULL));
    return 1;
  }

  const char *fmt = luaL_checkstring(L, 1);
  time_t now = time(NULL);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  char buf[100];
  if (strftime(buf, sizeof(buf), fmt, &timeinfo) == 0)
    buf[0] = '\0'; // result too long (or empty): buf content undefined
  lua_pushstring(L, buf);
  return 1;
}

static String getHelpString(String query)
{
  query.toLowerCase();
  const String extra(sh_help_text); // Lua-implemented module, listed even when not loaded

  if (query.length() > 0)
  {
    for (size_t i = 0; i < luaModulesCount; i++)
    {
      if (query == luaModules[i].name)
        return luaModules[i].help ? String(luaModules[i].help) : String("");
    }
    if (extra.length() > 0 && extra.startsWith(query + " "))
      return extra;
  }

  std::vector<String> helpList;

  for (size_t i = 0; i <= luaModulesCount; i++)
  {
    const char *help_str = (i < luaModulesCount) ? luaModules[i].help : (extra.length() > 0 ? extra.c_str() : nullptr);
    if (!help_str)
      continue;

    String content(help_str);
    int start = 0;
    while (start < (int)content.length())
    {
      int end = content.indexOf('\n', start);
      if (end == -1)
        end = content.length();
      String line = content.substring(start, end);

      if (query.length() == 0)
      {
        helpList.push_back(line);
        break;
      }

      String lineLower = line;
      lineLower.toLowerCase();
      if (lineLower.indexOf(query) != -1)
      {
        helpList.push_back(line);
      }
      start = end + 1;
    }
  }

  std::sort(helpList.begin(), helpList.end(), [](const String &a, const String &b)
            {
        String aLower = a;
        String bLower = b;
        aLower.toLowerCase();
        bLower.toLowerCase();
        return aLower < bLower; });

  String out;
  for (const String &line : helpList)
  {
    out += line;
    out += "\r\n";
  }
  return out;
}

static int lua_help(lua_State *L)
{
  String query = "";
  if (lua_gettop(L) > 0 && lua_isstring(L, 1))
    query = lua_tostring(L, 1);

  printConsole(getHelpString(query));
  return 0;
}

String buildHelpText(const String &queryIn)
{
  return getHelpString(queryIn);
}

static inline bool isIdentChar(char c)
{
  return isalnum((unsigned char)c) || c == '_' || c == '.';
}

static void extractModuleKeywords(const char *help, std::vector<String> &out)
{
  if (!help)
    return;

  const char *p = help;

  // Skip the 1st line (module title)
  while (*p && *p != '\n')
    p++;
  if (*p == '\n')
    p++;

  while (*p)
  {
    // Delimit the current line [lineStart, lineEnd)
    const char *lineStart = p;
    const char *lineEnd = p;
    while (*lineEnd && *lineEnd != '\n' && *lineEnd != '\r')
      lineEnd++;

    // Advance p to the start of the next line (handles \r\n, \n, \r)
    p = lineEnd;
    if (*p == '\r')
      p++;
    if (*p == '\n')
      p++;

    // Skip leading whitespace
    const char *s = lineStart;
    while (s < lineEnd && (*s == ' ' || *s == '\t'))
      s++;
    if (s >= lineEnd)
      continue;

    // Indented line? (functions must be in column 0)
    const bool indented = (s != lineStart);

    // A name must start with a letter or '_' (eliminates "- cached...", "'foo.bar'", etc.)
    if (!isalpha((unsigned char)*s) && *s != '_')
      continue;

    // Read the identifier (letters, digits, '_', '.')
    const char *e = s;
    while (e < lineEnd && isIdentChar(*e))
      e++;

    if (e < lineEnd && *e == '(')
    {
      // Function: only in first position, no leading space (avoids indented examples like "  print(...)")
      if (indented)
        continue;

      // Keep up to the matching closing parenthesis
      int depth = 0;
      const char *q = e;
      const char *close = nullptr;
      while (q < lineEnd)
      {
        if (*q == '(')
          depth++;
        else if (*q == ')')
        {
          if (--depth == 0)
          {
            close = q;
            break;
          }
        }
        q++;
      }
      if (close)
        out.push_back(String(s).substring(0, (unsigned int)(close - s + 1)));
    }
    else
    {
      // Constant: identifier with at least one '.', no space, followed by end of line or a space; does not end with '.'
      bool hasDot = false;
      for (const char *q = s; q < e; q++)
        if (*q == '.')
        {
          hasDot = true;
          break;
        }

      bool endsOk = (e == lineEnd) || *e == ' ' || *e == '\t' || *e == ':';

      if (hasDot && endsOk && *(e - 1) != '.')
        out.push_back(String(s).substring(0, (unsigned int)(e - s)));
    }
  }
}

static String jsonEscape(const String &s)
{
  String out;
  out.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); i++)
  {
    char c = s[i];
    if (c == '"' || c == '\\')
      out += '\\';
    out += c;
  }
  return out;
}

static bool isFunctionKeyword(const String &s)
{
  return s.indexOf('(') >= 0;
}

static bool keywordLess(const String &a, const String &b)
{
  // 1) Functions (with '(') come before constants
  bool fa = isFunctionKeyword(a);
  bool fb = isFunctionKeyword(b);
  if (fa != fb)
    return fa; // a is a function, b is not -> a first

  // 2) Same category: case-insensitive alphabetical sort
  const char *pa = a.c_str();
  const char *pb = b.c_str();
  int tie = 0; // <0: a has a lowercase where b has an uppercase, >0: the opposite

  while (*pa && *pb)
  {
    unsigned char ca = (unsigned char)*pa;
    unsigned char cb = (unsigned char)*pb;
    int la = std::tolower(ca);
    int lb = std::tolower(cb);

    if (la != lb)
      return la < lb;

    if (tie == 0 && ca != cb)
      tie = std::islower(ca) ? -1 : 1;

    pa++;
    pb++;
  }

  if (*pa != *pb)
    return *pb != 0; // shorter first
  return tie < 0;
}

String buildModuleKeywordsJson()
{
  std::vector<String> kws;
  for (size_t i = 0; i < luaModulesCount; i++)
    extractModuleKeywords(luaModules[i].help, kws);

  std::sort(kws.begin(), kws.end(), keywordLess);

  String json = "[";
  for (size_t i = 0; i < kws.size(); i++)
  {
    if (i > 0)
      json += ",";
    json += "\"" + jsonEscape(kws[i]) + "\"";
  }
  json += "]";
  return json;
}

static void pushPackageLoadedTable(lua_State *L)
{
  lua_getglobal(L, "package");
  if (!lua_istable(L, -1))
  {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_setglobal(L, "package");
    lua_getglobal(L, "package");
  }
  lua_getfield(L, -1, "loaded");
  if (!lua_istable(L, -1))
  {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_setfield(L, -2, "loaded");
    lua_getfield(L, -1, "loaded");
  }
  lua_remove(L, -2);
}

void markModuleLoaded(lua_State *L, const char *modname)
{
  pushPackageLoadedTable(L);
  lua_pushboolean(L, true);
  lua_setfield(L, -2, modname);
  lua_pop(L, 1);
}

// "module being loaded" marker (only its address matters)
static char require_loading_tag;

static int lua_require(lua_State *L)
{
  const char *modname = luaL_checkstring(L, 1);

  pushPackageLoadedTable(L);
  lua_getfield(L, -1, modname);
  if (lua_islightuserdata(L, -1) && lua_touserdata(L, -1) == &require_loading_tag)
    return luaL_error(L, "loop detected while loading module '%s'", modname);
  if (!lua_isnil(L, -1))
  {
    lua_remove(L, -2);
    return 1;
  }
  lua_pop(L, 1);

  for (size_t i = 0; i < luaModulesCount; i++)
  {
    if (strcmp(luaModules[i].name, modname) == 0)
    {
      luaModules[i].registerFunc(L);
      registerSystemTask(modname); // module system task (processFunc): created at require only

      lua_getglobal(L, modname);
      if (lua_isnil(L, -1))
      {
        lua_pop(L, 1);
        lua_pushboolean(L, true);
      }

      lua_pushvalue(L, -1);
      lua_setfield(L, -3, modname);
      lua_remove(L, -2);
      return 1;
    }
  }

  // "sh" is embedded in the firmware: loaded straight from flash, never copied to the file system
  const bool embedded = strcmp(modname, "sh") == 0;
  String path, code;
  const char *buf;
  size_t buflen;

  if (embedded)
  {
    ensureShell();
    path = "sh";
    buf = SH_LUA;
    buflen = strlen(SH_LUA);
  }
  else
  {
    path = "/";
    for (const char *p = modname; *p; p++)
    {
      path += (*p == '.') ? '/' : *p;
    }
    path += ".lua";

    String rel_path;
    fs::FS *fs = get_fs_for_path(path, rel_path);
    if (!fs || !fs->exists(rel_path))
    {
      lua_pop(L, 1);
      return luaL_error(L, "module '%s' not found (%s)", modname, path.c_str());
    }

    File file = fs->open(rel_path, FILE_READ);
    if (!file || file.isDirectory() || file.size() == 0)
    {
      if (file)
        file.close();
      lua_pop(L, 1);
      return luaL_error(L, "cannot open module '%s' (%s)", modname, path.c_str());
    }
    code = file.readString();
    file.close();
    buf = code.c_str();
    buflen = code.length();
  }
  String chunk_id = (embedded ? "=" : "@") + path;
  if (luaL_loadbuffer(L, buf, buflen, chunk_id.c_str()) != LUA_OK)
  {
    String err = getLuaError(L);
    lua_pop(L, 1);
    return luaL_error(L, "%s", err.c_str());
  }

  // stack: [loaded, chunk] -> loaded[modname] = marker (anti-recursion)
  lua_pushlightuserdata(L, &require_loading_tag);
  lua_setfield(L, -3, modname);

  lua_pushstring(L, modname);
  if (lua_pcall(L, 1, 1, 0) != LUA_OK)
  {
    // stack: [loaded, err] -> remove the marker
    lua_pushnil(L);
    lua_setfield(L, -3, modname);
    String err = getLuaError(L);
    lua_pop(L, 1);
    return luaL_error(L, "%s", err.c_str());
  }

  if (lua_isnil(L, -1))
  {
    lua_pop(L, 1);
    lua_pushboolean(L, true);
  }

  lua_pushvalue(L, -1);
  lua_setfield(L, -3, modname);
  lua_remove(L, -2);

  TRACE(TL_DEBUG, "%s loaded", modname);
  return 1;
}

static int lua_sys_reboot(lua_State *L)
{
  TRACE(TL_INFO, "System restarting...");
  Serial.flush();
  vtDelay(1000);
#if defined(ARDUINO_ARCH_ESP32)
  ESP.restart();
#else
  rp2040.reboot();
#endif
  return 0;
}

static int lua_sys_get_freemem(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, ESP.getFreeHeap());
#else
  lua_pushinteger(L, rp2040.getFreeHeap());
#endif
  return 1;
}

const char *ecbChipModel(void)
{
#if defined(ARDUINO_ARCH_ESP32)
  return ESP.getChipModel();
#elif defined(PICO_RP2350)
  return "RP2350";
#else
  return "RP2040";
#endif
}

static int lua_sys_getChipModel(lua_State *L)
{
  lua_pushstring(L, ecbChipModel());
  return 1;
}

static int lua_sys_isESP32(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushboolean(L, true);
#else
  lua_pushboolean(L, false);
#endif
  return 1;
}

static int lua_sys_getChipRevision(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, ESP.getChipRevision());
#else
  lua_pushinteger(L, 0);
#endif
  return 1;
}

static int lua_sys_getChipCores(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, ESP.getChipCores());
#else
  lua_pushinteger(L, 2);
#endif
  return 1;
}

static int lua_sys_getCpuFreqMHz(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, ESP.getCpuFreqMHz());
#else
  lua_pushinteger(L, F_CPU / 1000000);
#endif
  return 1;
}

static int lua_sys_getFlashChipSize(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushinteger(L, ESP.getFlashChipSize());
#else
  lua_pushinteger(L, PICO_FLASH_SIZE_BYTES);
#endif
  return 1;
}

static int lua_sys_getTemperature(lua_State *L)
{
#if defined(ARDUINO_ARCH_ESP32)
  lua_pushnumber(L, temperatureRead());
#else
  lua_pushnumber(L, analogReadTemp());
#endif
  return 1;
}

// clang-format off
static const luaL_Reg sys_module[] =
{
    {"reboot",           lua_sys_reboot},
    {"setBreakError",    lua_sys_setBreakError},
    {"getBreakError",    lua_sys_getBreakError},
    {"trace",            lua_sys_trace},
    {"setTrace",         lua_sys_setTrace},
    {"getTraceStr",      lua_sys_getTrace_str},
    {"getTrace",         lua_sys_getTrace},
    {"millis",           lua_sys_millis},
    {"delay",            lua_sys_delay},
    {"date",             lua_sys_date},
    {"time",             lua_sys_time},
    {"freemem",          lua_sys_get_freemem},
    {"isESP32",          lua_sys_isESP32},
    {"getChipModel",     lua_sys_getChipModel},
    {"getChipRevision",  lua_sys_getChipRevision},
    {"getChipCores",     lua_sys_getChipCores},
    {"getCpuFreqMHz",    lua_sys_getCpuFreqMHz},
    {"getFlashChipSize", lua_sys_getFlashChipSize},
    {"getTemperature",   lua_sys_getTemperature},
    {NULL, NULL}
};

void luaRegisterSys(lua_State *L)
{
  lua_register(L, "print",   lua_print);
  lua_register(L, "cls",     lua_cls);
  lua_register(L, "help",    lua_help);
  lua_register(L, "require", lua_require);

  luaL_newlib(L, sys_module);

  lua_newtable(L);
  lua_pushinteger(L, TL_OFF);
  lua_setfield(L, -2, "OFF");
  lua_pushinteger(L, TL_FATAL);
  lua_setfield(L, -2, "FATAL");
  lua_pushinteger(L, TL_ERROR);
  lua_setfield(L, -2, "ERROR");
  lua_pushinteger(L, TL_WARN);
  lua_setfield(L, -2, "WARN");
  lua_pushinteger(L, TL_INFO);
  lua_setfield(L, -2, "INFO");
  lua_pushinteger(L, TL_USER);
  lua_setfield(L, -2, "USER");
  lua_pushinteger(L, TL_DEBUG);
  lua_setfield(L, -2, "DEBUG");
  lua_pushinteger(L, TL_VERBOSE);
  lua_setfield(L, -2, "VERBOSE");

  lua_setfield(L, -2, "TL");

  lua_setglobal(L, "sys");
}
// clang-format on