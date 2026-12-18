#include "ecbspeed_task.h"
#include <cstdio>
#include <cstdint>
#include <cstring>

#define MAX_TASKS 32

const char *task_help_text =
    "task       : Unified task scheduler (system tasks + user tasks)\r\n"
    "              A system task only exists once its module has been loaded with require()\r\n"
    "task.add(fn_or_code,[time],[name],[running]) : Add a user task to the scheduler (function or string)\r\n"
    "                                 time    : minimum interval in ms (default 0 = every loop)\r\n"
    "                                 name    : optional unique name shown by task.showAll() and usable by\r\n"
    "                                           task.stop/start/remove (task.add(fn,1000,\"blink\"))\r\n"
    "                                 running : false = task created stopped, see task.start() (default true)\r\n"
    "                                 task.add(fn,false) is accepted (no interval, created stopped)\r\n"
    "                                 Returns a task ID (number)\r\n"
    "                                 Example:\r\n"
    "                                   task.add(\"gui.process()\")\r\n"
    "                                   task.add(function() print(\"every second\") end,1000)\r\n"
    "task.remove(id_or_code)       : Remove a USER task by its ID or string code (system tasks: error, use task.stop())\r\n"
    "                                 Example:\r\n"
    "                                   task.remove(id)\r\n"
    "                                   task.remove(\"gui.process()\")\r\n"
    "task.removeUserTasks()         : Remove all user tasks (system tasks are not affected)\r\n"
    "task.stopUserTasks()           : Pause all user tasks, nothing is removed (system tasks are not affected)\r\n"
    "task.startUserTasks()          : Restart all stopped user tasks (system tasks are not affected)\r\n"
    "task.stop(id_or_name_or_code)  : Stop ANY task without removing it\r\n"
    "                                 user task   : paused (stays listed, see task.start())\r\n"
    "                                 system task : stopFunc of its module is called (name = \"httpd\" or \"httpd.process\")\r\n"
    "                                               it restarts with its module (e.g. httpd.start())\r\n"
    "                                 A protected system task cannot be stopped (error): unprotect it first.\r\n"
    "                                 Example:\r\n"
    "                                   task.stop(id)\r\n"
    "                                   task.stop(\"httpd\")\r\n"
    "task.stopAll()                 : Stop every task (user tasks paused, non protected system tasks stopped)\r\n"
    "                                 Nothing is removed. Protected system tasks are skipped.\r\n"
    "task.start(id_or_code)         : Restart a stopped USER task (system task: error, restart its module instead)\r\n"
    "task.protect(id_or_name)       : Protect a system task (name = \"ide\" or \"ide.process\")\r\n"
    "                                 A protected task is not stopped by task.stopAll() / Ctrl-Break\r\n"
    "                                 nor by task.stop(\"name\").\r\n"
    "                                 Example:\r\n"
    "                                   task.protect(\"httpd\")\r\n"
    "task.unprotect(id_or_name)     : Remove the protection of a system task\r\n"
    "                                 Example:\r\n"
    "                                   task.unprotect(\"ide\")\r\n"
    "task.isProtected(id_or_name)   : Return true if the system task is protected\r\n"
    "task.showAll()                 : Print every task (system+user) with state (idle/running/stopped), delay, avg and max run time\r\n"
    "                                 (a system task is idle while its module is not started, a user task is stopped after task.stop())\r\n"
    "                                 (system* = protected system task)\r\n"
    "                                 The max column is a peak-hold value: it is reset to 0\r\n"
    "                                 right after being displayed, so each call shows the peak\r\n"
    "                                 reached since the previous task.showAll() call.\r\n";

enum TaskKind : uint8_t
{
  TASK_NATIVE,    // native C function (module->processFunc), registered automatically
  TASK_LUA_FUNC,  // Lua function (reference in LUA_REGISTRYINDEX)
  TASK_LUA_STRING // Lua code (string compiled once when added, reference in LUA_REGISTRYINDEX)
};

struct Task
{
  uint32_t id;
  String name;
  TaskKind kind;
  bool is_used; 
  bool is_user; 
  bool is_active;
  bool is_protected;      
  void (*stopFunc)(void); 
  String module_name;     
  bool (*nativeFunc)(void);
  int lua_ref;
  String code_or_name;
  String user_name;       // name chosen via task.add(..., name) (empty = none)
  int timeMS;
  unsigned long last_run;

  // statistics
  uint32_t run_count;
  uint64_t total_time_us;
  uint32_t max_time_us;
};

static Task tasks[MAX_TASKS];
static uint32_t next_task_id = 1;

static void freeTaskSlot(lua_State *L, Task &t)
{
  if (t.lua_ref != LUA_NOREF)
  {
    if (L)
      luaL_unref(L, LUA_REGISTRYINDEX, t.lua_ref);
    t.lua_ref = LUA_NOREF;
  }
  t.is_used = false;
  t.is_active = false;
  t.is_protected = false;
  t.stopFunc = nullptr;
  t.module_name = "";
  t.id = 0;
  t.name = "";
  t.code_or_name = "";
  t.user_name = "";
}

void registerSystemTask(const char *modname)
{
  if (!modname)
    return;

  const LuaModule *mod = nullptr;
  for (size_t i = 0; i < luaModulesCount; i++)
  {
    if (strcmp(luaModules[i].name, modname) == 0)
    {
      mod = &luaModules[i];
      break;
    }
  }
  if (!mod || mod->processFunc == nullptr)
    return; 

  int slot = -1;
  for (int j = 0; j < MAX_TASKS; j++)
  {
    if (tasks[j].is_used)
    {
      if (!tasks[j].is_user && tasks[j].module_name == modname)
        return;
    }
    else if (slot == -1)
      slot = j;
  }

  if (slot == -1)
  {
    TRACE(TL_ERROR, "task table full: system task %s.process not registered.", modname);
    return;
  }

  Task &t = tasks[slot];
  t.id = next_task_id++;
  t.name = String(mod->name) + ".process";
  t.kind = TASK_NATIVE;
  t.is_used = true;
  t.is_user = false;
  t.is_active = false;
  t.is_protected = mod->isProtected;
  t.stopFunc = mod->stopFunc;
  t.module_name = mod->name;
  t.nativeFunc = mod->processFunc;
  t.lua_ref = LUA_NOREF;
  t.code_or_name = t.name;
  t.timeMS = 0;
  t.last_run = millis();
  t.run_count = 0;
  t.total_time_us = 0;
  t.max_time_us = 0;
}

void removeUserTasks(lua_State *L)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (t.is_used && t.is_user)
      freeTaskSlot(L, t);
  }
}

// task.stopUserTasks(): pauses all user tasks (nothing is removed)
static void stopUserTasks()
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (t.is_used && t.is_user)
      t.is_active = false;
  }
}

// task.startUserTasks(): restarts all stopped user tasks (the interval restarts from now).
static void startUserTasks()
{
  unsigned long now = millis();
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (t.is_used && t.is_user && !t.is_active)
    {
      t.is_active = true;
      t.last_run = now;
    }
  }
}

static void stopSystemTask(Task &t)
{
  if (t.stopFunc)
    t.stopFunc();
  t.is_active = false;
}

static bool isIdeTask(const Task &t)
{
  return !t.is_user && t.module_name == "ide";
}

void stopAllTasks(bool from_ide)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used)
      continue;
    if (t.is_user)
      t.is_active = false;
    else if (!t.is_protected && !(from_ide && isIdeTask(t)))
      stopSystemTask(t);
  }
}

// Ctrl-Break / IDE Stop button: stopAll() + removeUserTasks()
void stopAllAndRemoveUserTasks(lua_State *L, bool from_ide)
{
  stopAllTasks(from_ide);
  removeUserTasks(L);
}

static Task *findSystemTask(const char *name)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (t.is_used && !t.is_user && (t.module_name == name || t.name == name))
      return &t;
  }
  return nullptr;
}

// System tasks (httpd, mqtt, udp, espnow, ...) are native C++ functions that also push values on the Lua stack
// (request table, MQTT payload...). Called directly from loop(), a Lua "not enough memory" raised there has no
// protected call to land in: Lua panics and the board reboots. Running them inside lua_pcall turns that case into
// an ordinary reported error (the board keeps running).
static int nativeTaskTrampoline(lua_State *L)
{
  Task *t = (Task *)lua_touserdata(L, 1);
  lua_pushboolean(L, t->nativeFunc() ? 1 : 0);
  return 1;
}

static int runNativeProtected(lua_State *L, Task &t)
{
  if (!L)
    return t.nativeFunc() ? 1 : 0;

  lua_pushcfunction(L, nativeTaskTrampoline);
  lua_pushlightuserdata(L, &t);
  if (lua_pcall(L, 1, 1, 0) != LUA_OK)
  {
    const char *m = lua_tostring(L, -1);
    String msg = m ? m : "unknown error";
    lua_pop(L, 1);
    reportLuaError(String("[system task ") + t.name + "] " + msg);
    return t.is_active ? 1 : 0; // keep the task as it was
  }
  int active = lua_toboolean(L, -1);
  lua_pop(L, 1);
  return active;
}

void runAllTasks(lua_State *L)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    // Between two tasks (never during a callback): handle a pending Ctrl-Break (= task.stopAll() + task.removeUserTasks())
    ctrlBreakPoll();

    Task &t = tasks[i];

    if (!t.is_used)
      continue;

    if (t.is_user && !t.is_active)
      continue; // user task stopped (task.stop): ignored until task.start

    // Time re-read for each task: a slow task no longer delays the following ones
    unsigned long now = millis();
    if (t.timeMS > 0 && (now - t.last_run < (unsigned long)t.timeMS))
      continue; // delay not elapsed yet

    t.last_run = now;

    // Remembered id: if the task removes itself while running and a new task takes the same slot, the stats/errors
    // are not attributed to the new occupant.
    const uint32_t run_id = t.id;
    unsigned long t0 = micros();
    bool success = true;
    String err_msg = "";

    if (t.kind == TASK_NATIVE)
    {
      int active = runNativeProtected(L, t);
      if (!t.is_used || t.id != run_id)
        continue; // the task was removed while it ran
      if (active != t.is_active)
      {
        t.is_active = active;
        if (active)
        {
          t.run_count = 0;
          t.total_time_us = 0;
          t.max_time_us = 0;
        }
      }
    }
    else // TASK_LUA_FUNC or TASK_LUA_STRING (string already compiled to a function)
    {
      if (!L)
        continue;
      lua_rawgeti(L, LUA_REGISTRYINDEX, t.lua_ref);
      success = callLuaFunction(L, 0, 0, &err_msg);
    }

    // The task was removed (or its slot reused) during its own Lua processing
    if (!t.is_used || t.id != run_id)
      continue;

    uint32_t elapsed_us = (uint32_t)(micros() - t0);
    t.run_count++;
    t.total_time_us += elapsed_us;
    if (elapsed_us > t.max_time_us)
      t.max_time_us = elapsed_us;

    // A failing user (Lua) task is reported then freed immediately.
    if (!success)
    {
      String full_err = String("[Task ID ") + t.id + " (" + t.code_or_name + ")] " + err_msg;
      reportLuaError(full_err);
      freeTaskSlot(L, t);
    }
  }
}

static void jsonAppendEscaped(String &out, const String &s)
{
  out += '"';
  for (size_t i = 0; i < s.length(); i++)
  {
    char c = s[i];
    switch (c)
    {
    case '"':  out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    case '\n': out += "\\n"; break;
    case '\r': out += "\\r"; break;
    case '\t': out += "\\t"; break;
    default:
      if ((uint8_t)c < 0x20)
        out += ' ';
      else
        out += c;
    }
  }
  out += '"';
}

String tasksToJson()
{
  String json = "{\"tasks\":[";
  bool first = true;
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used)
      continue;
    if (!first)
      json += ',';
    first = false;
    uint32_t avg_us = (t.run_count > 0) ? (uint32_t)(t.total_time_us / t.run_count) : 0;
    json += "{\"id\":" + String((unsigned long)t.id);
    json += ",\"name\":";
    jsonAppendEscaped(json, t.name);
    json += String(",\"type\":\"") + (t.is_user ? "user" : "system") + "\"";
    json += ",\"delay\":" + String(t.timeMS);
    json += String(",\"active\":") + (t.is_active ? "true" : "false");
    json += String(",\"protected\":") + ((!t.is_user && t.is_protected) ? "true" : "false");
    json += ",\"avg\":" + String((unsigned long)avg_us);
    json += ",\"max\":" + String((unsigned long)t.max_time_us);
    json += ",\"runs\":" + String((unsigned long)t.run_count);
    json += '}';
  }
  json += "],\"max\":" + String(MAX_TASKS) + "}";
  return json;
}

bool removeTaskById(lua_State *L, uint32_t id, String &msg)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used || t.id != id)
      continue;
    if (!t.is_user)
    {
      msg = "system task cannot be removed (stop it instead)";
      return false;
    }
    freeTaskSlot(L, t);
    TRACE(TL_INFO, "task ID=%lu removed.", (unsigned long)id);
    return true;
  }
  msg = "task not found";
  return false;
}

bool stopTaskById(uint32_t id, String &msg)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used || t.id != id)
      continue;
    if (t.is_user)
    {
      t.is_active = false;
      TRACE(TL_INFO, "task ID=%lu stopped.", (unsigned long)id);
      return true;
    }
    if (isIdeTask(t))
    {
      msg = "the ide task cannot be stopped from the ide";
      return false;
    }
    if (t.is_protected)
    {
      msg = "system task is protected";
      return false;
    }
    stopSystemTask(t);
    TRACE(TL_INFO, "system task %s stopped.", t.name.c_str());
    return true;
  }
  msg = "task not found";
  return false;
}

bool startTaskById(uint32_t id, String &msg)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used || t.id != id)
      continue;
    if (!t.is_user)
    {
      msg = "only user tasks can be started (start its module instead)";
      return false;
    }
    if (!t.is_active)
    {
      t.is_active = true;
      t.last_run = millis();
    }
    TRACE(TL_INFO, "task ID=%lu started.", (unsigned long)id);
    return true;
  }
  msg = "task not found";
  return false;
}

bool setTaskProtectedById(uint32_t id, bool value, String &msg)
{
  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];
    if (!t.is_used || t.id != id)
      continue;
    if (t.is_user)
    {
      msg = "only system tasks can be protected";
      return false;
    }
    t.is_protected = value;
    return true;
  }
  msg = "task not found";
  return false;
}

static int lua_task_add(lua_State *L)
{
  int timeMS = 0;
  bool running = true;
  bool bad_bool = false;
  String userName;
  bool time_is_bool = lua_isboolean(L, 2);

  if (time_is_bool)                      // task.add(fn, false[, name]): no interval
    running = lua_toboolean(L, 2) != 0;
  else
    timeMS = (int)luaL_optinteger(L, 2, 0);

  // Argument 3: name (string) or, for compatibility, running (boolean). After a name, running is argument 4.
  int next = 3;
  if (lua_type(L, next) == LUA_TSTRING)
  {
    userName = lua_tostring(L, next);
    next++;
  }
  if (lua_isboolean(L, next))
  {
    if (time_is_bool)                    // task.add(fn, false, ..., x): ambiguous -> error
      bad_bool = true;
    else
      running = lua_toboolean(L, next) != 0;
  }
  else if (!lua_isnoneornil(L, next))    // nil/absent = true by default
    bad_bool = true;

  if (userName.length() > 0)
  {
    for (int i = 0; i < MAX_TASKS; i++)
    {
      const Task &o = tasks[i];
      if (!o.is_used)
        continue;
      if (o.is_user ? (o.user_name == userName)
                    : (o.module_name == userName || o.name == userName))
        return push_error_result(L, "task name already used");
    }
  }

  int slot = -1;
  for (int i = 0; i < MAX_TASKS; i++)
  {
    if (!tasks[i].is_used)
    {
      slot = i;
      break;
    }
  }

  if (slot == -1)
    return push_error_result(L, "task table full");

  if (bad_bool)
    return push_error_result(L, "boolean expected");

  Task &t = tasks[slot];

  if (lua_isfunction(L, 1))
  {
    lua_pushvalue(L, 1);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);

    t.id = next_task_id++;
    t.name = userName.length() ? userName : String("function()");
    t.user_name = userName;
    t.kind = TASK_LUA_FUNC;
    t.is_used = true;
    t.is_user = true;
    t.is_active = running;
    t.is_protected = false;
    t.stopFunc = nullptr;
    t.module_name = "";
    t.nativeFunc = nullptr;
    t.lua_ref = ref;
    t.code_or_name = "function()";
    t.timeMS = timeMS;
    t.last_run = millis();
    t.run_count = 0;
    t.total_time_us = 0;
    t.max_time_us = 0;
    TRACE(TL_INFO,"task ID=%lu added.", (unsigned long)t.id);
    lua_pushinteger(L, t.id);
    return 1;
  }
  else if (lua_type(L, 1) == LUA_TSTRING)
  {
    size_t code_len = 0;
    const char *code = lua_tolstring(L, 1, &code_len);

    // Compiled once when added (instead of recompiling the string at each run); a syntax error is reported right away by task.add().
    String chunk_id = String("@") + code;
    if (luaL_loadbuffer(L, code, code_len, chunk_id.c_str()) != LUA_OK)
    {
      String err = getLuaError(L);
      return push_error_result(L, err.c_str());
    }
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);

    t.id = next_task_id++;
    t.name = userName.length() ? userName : String(code);
    t.user_name = userName;
    t.kind = TASK_LUA_STRING;
    t.is_used = true;
    t.is_user = true;
    t.is_active = running;
    t.is_protected = false;
    t.stopFunc = nullptr;
    t.module_name = "";
    t.nativeFunc = nullptr;
    t.lua_ref = ref;
    t.code_or_name = String(code);
    t.timeMS = timeMS;
    t.last_run = millis();
    t.run_count = 0;
    t.total_time_us = 0;
    t.max_time_us = 0;
    TRACE(TL_INFO,"task ID=%lu added.", (unsigned long)t.id);
    lua_pushinteger(L, t.id);
    return 1;
  }

  return push_error_result(L, "string or function expected");
}

// --- finding a user task (numeric id or exact code/string) ---
static Task *findUserTask(lua_State *L)
{
  if (lua_type(L, 1) == LUA_TNUMBER)
  {
    uint32_t id = (uint32_t)lua_tointeger(L, 1);
    for (int i = 0; i < MAX_TASKS; i++)
      if (tasks[i].is_used && tasks[i].is_user && tasks[i].id == id)
        return &tasks[i];
  }
  else if (lua_isstring(L, 1))
  {
    String code = lua_tostring(L, 1);
    for (int i = 0; i < MAX_TASKS; i++)
      if (tasks[i].is_used && tasks[i].is_user &&
          ((tasks[i].user_name.length() && tasks[i].user_name == code) || tasks[i].code_or_name == code))
        return &tasks[i];
  }
  return nullptr;
}

// Finds a SYSTEM task by id (number) or name (string), to give a precise error when remove()/start() target a system task.
static Task *findSystemTaskArg(lua_State *L)
{
  if (lua_type(L, 1) == LUA_TNUMBER)
  {
    uint32_t id = (uint32_t)lua_tointeger(L, 1);
    for (int i = 0; i < MAX_TASKS; i++)
      if (tasks[i].is_used && !tasks[i].is_user && tasks[i].id == id)
        return &tasks[i];
    return nullptr;
  }
  if (lua_isstring(L, 1))
    return findSystemTask(lua_tostring(L, 1));
  return nullptr;
}

// --- task.remove(id_or_code): user tasks only ---
static int lua_task_remove(lua_State *L)
{
  Task *t = findUserTask(L);
  if (t)
  {
    uint32_t id = t->id;
    freeTaskSlot(L, *t);
    TRACE(TL_INFO, "task ID=%lu removed.", (unsigned long)id);
    return push_success_result(L);
  }
  if (findSystemTaskArg(L))
    return push_error_result(L, "system task cannot be removed (use task.stop())");
  return push_error_result(L, "task not found");
}

// --- task.stop(id_or_name_or_code): any task, without removing it ---
// User task: pause (task.start resumes). System task: the module's stopFunc, error if protected.
// A stopped system task stays listed and becomes active again when its module restarts.
static int lua_task_stop(lua_State *L)
{
  Task *t = findUserTask(L);
  if (t)
  {
    t->is_active = false;
    TRACE(TL_INFO, "task ID=%lu stopped.", (unsigned long)t->id);
    return push_success_result(L);
  }
  t = findSystemTaskArg(L);
  if (!t)
    return push_error_result(L, "task not found");
  if (t->is_protected)
    return push_error_result(L, "system task is protected (task.unprotect(name) first)");
  stopSystemTask(*t);
  TRACE(TL_INFO, "system task %s stopped.", t->name.c_str());
  return push_success_result(L);
}

// --- task.stopAll(): stop everything, remove nothing ---
static int lua_task_stopAll(lua_State *L)
{
  stopAllTasks(false);
  TRACE(TL_INFO, "All user tasks stopped, unprotected system tasks stopped.");
  return push_success_result(L);
}

// --- task.start(id_or_code): user tasks only ---
static int lua_task_start(lua_State *L)
{
  Task *t = findUserTask(L);
  if (t)
  {
    if (!t->is_active)
    {
      t->is_active = true;
      t->last_run = millis();
    }
    TRACE(TL_INFO, "task ID=%lu started.", (unsigned long)t->id);
    return push_success_result(L);
  }
  if (findSystemTaskArg(L))
    return push_error_result(L, "system task cannot be started (start its module instead)");
  return push_error_result(L, "task not found");
}

// --- task.removeUserTasks(): user tasks only ---
static int lua_task_removeUserTasks(lua_State *L)
{
  removeUserTasks(L);
  TRACE(TL_INFO, "All user tasks removed.");
  return push_success_result(L);
}

// --- task.stopUserTasks(): pause all user tasks ---
static int lua_task_stopUserTasks(lua_State *L)
{
  stopUserTasks();
  TRACE(TL_INFO, "All user tasks stopped.");
  return push_success_result(L);
}

// --- task.startUserTasks(): restart all user tasks ---
static int lua_task_startUserTasks(lua_State *L)
{
  startUserTasks();
  TRACE(TL_INFO, "All user tasks started.");
  return push_success_result(L);
}

// Resolves argument 1 (id or name "httpd" / "httpd.process") to a system task. Returns it, or nullptr after pushing the error result (*nres).
static Task *resolveProtectTarget(lua_State *L, int *nres)
{
  Task *found = nullptr;

  if (lua_type(L, 1) == LUA_TNUMBER)
  {
    uint32_t id = (uint32_t)lua_tointeger(L, 1);
    for (int i = 0; i < MAX_TASKS; i++)
      if (tasks[i].is_used && tasks[i].id == id)
        found = &tasks[i];
    if (found && found->is_user)
    {
      *nres = push_error_result(L, "only system tasks can be protected");
      return nullptr;
    }
  }
  else if (lua_type(L, 1) == LUA_TSTRING)
    found = findSystemTask(lua_tostring(L, 1));
  else
  {
    *nres = push_error_result(L, "task id or name expected");
    return nullptr;
  }

  if (!found)
  {
    *nres = push_error_result(L, "system task not found");
    return nullptr;
  }
  return found;
}

// --- task.protect(task): protects a system task ---
// Compatibility: task.protect(task, bool) is still accepted (false = unprotect).
static int lua_task_protect(lua_State *L)
{
  int nres = 0;
  Task *found = resolveProtectTarget(L, &nres);
  if (!found)
    return nres;

  bool value = true;
  if (!lua_isnoneornil(L, 2))
  {
    if (!lua_isboolean(L, 2))
      return push_error_result(L, "boolean expected");
    value = lua_toboolean(L, 2);
  }

  found->is_protected = value;
  TRACE(TL_INFO, "system task %s %s.", found->name.c_str(), value ? "protected" : "unprotected");
  return push_success_result(L);
}

// --- task.unprotect(task): removes the protection of a system task ---
static int lua_task_unprotect(lua_State *L)
{
  int nres = 0;
  Task *found = resolveProtectTarget(L, &nres);
  if (!found)
    return nres;

  found->is_protected = false;
  TRACE(TL_INFO, "system task %s unprotected.", found->name.c_str());
  return push_success_result(L);
}

// --- task.isProtected(task): protection state of a system task ---
static int lua_task_isProtected(lua_State *L)
{
  int nres = 0;
  Task *found = resolveProtectTarget(L, &nres);
  if (!found)
    return nres;

  lua_pushboolean(L, found->is_protected);
  return 1;
}

// Formats a duration in microseconds as "X.YYYms" without relying on printf %f support (not guaranteed on all Arduino cores).
static String formatUsAsMs(uint32_t us)
{
  uint32_t ms = us / 1000;
  uint32_t rem = us % 1000;
  char buf[24];
  snprintf(buf, sizeof(buf), "%lu.%03lums", (unsigned long)ms, (unsigned long)rem);
  return String(buf);
}

static int lua_task_showAll(lua_State *L)
{
  // State as in the IDE Tasks tab: a system task is "idle" while its module is not started (processFunc returns false),
  // otherwise "running"; a user task is "running" or "stopped" (task.stop).
  printlnConsole("ID   Type    Name                           State   Delay      Avg          Max          Runs");
  printlnConsole("---- ------- ------------------------------ ------- ---------- ------------ ------------ --------");

  // Global total (all tasks, idle included)
  uint64_t total_time_us = 0;
  uint32_t big_total_max_us = 0;
  uint32_t big_total_runs = 0;

  for (int i = 0; i < MAX_TASKS; i++)
  {
    Task &t = tasks[i];

    if (!t.is_used)
      continue;

    total_time_us += t.total_time_us;
    if (t.max_time_us > big_total_max_us)
      big_total_max_us = t.max_time_us;
    big_total_runs += t.run_count;

    uint32_t avg_us = (t.run_count > 0) ? (uint32_t)(t.total_time_us / t.run_count) : 0;

    char delay_buf[16];
    if (t.timeMS > 0)
      snprintf(delay_buf, sizeof(delay_buf), "%dms", t.timeMS);
    else
      snprintf(delay_buf, sizeof(delay_buf), "every loop");

    char line[200];
    snprintf(line, sizeof(line), "%-4lu %-7s %-30s %-7s %10s %12s %12s %8lu",
             (unsigned long)t.id,
             t.is_user ? "user" : (t.is_protected ? "system*" : "system"),
             t.name.c_str(),
             t.is_active ? "running" : (t.is_user ? "stopped" : "idle"),
             delay_buf,
             formatUsAsMs(avg_us).c_str(),
             formatUsAsMs(t.max_time_us).c_str(),
             (unsigned long)t.run_count);

    printlnConsole(String(line));

    t.max_time_us = 0;
  }

  printlnConsole("---- ------- ------------------------------ ------- ---------- ------------ ------------ --------");

  uint32_t total_avg_us = (big_total_runs > 0) ? (uint32_t)(total_time_us / big_total_runs) : 0;
  char total_line[200];
  snprintf(total_line, sizeof(total_line), "%-4s %-7s %-30s %-7s %10s %12s %12s %8lu",
           "",
           "",
           "TOTAL",
           "",
           "",
           formatUsAsMs(total_avg_us).c_str(),
           formatUsAsMs(big_total_max_us).c_str(),
           (unsigned long)big_total_runs);

  printlnConsole(String(total_line));

  return push_success_result(L);
}

// clang-format off
static const luaL_Reg task_module[] =
{
    {"add",        lua_task_add},
    {"remove",     lua_task_remove},
    {"removeUserTasks", lua_task_removeUserTasks},
    {"stopUserTasks",   lua_task_stopUserTasks},
    {"startUserTasks",  lua_task_startUserTasks},
    {"stop",       lua_task_stop},
    {"stopAll",    lua_task_stopAll},
    {"start",      lua_task_start},
    {"protect",    lua_task_protect},
    {"unprotect",  lua_task_unprotect},
    {"isProtected", lua_task_isProtected},
    {"showAll",    lua_task_showAll},
    {NULL, NULL}
};
// clang-format on

void luaRegisterTask(lua_State *L)
{
  luaL_newlib(L, task_module);
  lua_setglobal(L, "task");
}