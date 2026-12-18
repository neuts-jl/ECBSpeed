#include <stdarg.h>
#include "ecbspeed.h"
#include "ecbspeed_config.h"
#include "src/api/ecbspeed_prefs_compat.h"
#include "src/api/ecbspeed_ac_lua.h"
#include "src/api/ecbspeed_init_lua.h"
#include "src/api/ecbspeed_sh_lua.h"
#include "src/api/ecbspeed_bluetooth.h"
#include "src/api/ecbspeed_dht.h"
#include "src/api/ecbspeed_dio.h"
#include "src/api/ecbspeed_encoder.h"
#include "src/api/ecbspeed_espnow.h"
#include "src/api/ecbspeed_file.h"
#include "src/api/ecbspeed_fs.h"
#include "src/api/ecbspeed_gpio.h"
#include "src/api/ecbspeed_gps.h"
#include "src/api/ecbspeed_gui.h"
#include "src/api/ecbspeed_i2c.h"
#include "src/api/ecbspeed_ide.h"
#include "src/api/ecbspeed_hx711.h"
#include "src/api/ecbspeed_index_html.h"
#include "src/api/ecbspeed_hcsr04.h"
#include "src/api/ecbspeed_httpd.h"
#include "src/api/ecbspeed_http_utils.h"
#include "src/api/ecbspeed_lcd.h"
#include "src/api/ecbspeed_max7219.h"
#include "src/api/ecbspeed_mqtt.h"
#include "src/api/ecbspeed_net.h"
#include "src/api/ecbspeed_rcswitch.h"
#include "src/api/ecbspeed_serial.h"
#include "src/api/ecbspeed_servo.h"
#include "src/api/ecbspeed_spi.h"
#include "src/api/ecbspeed_sys.h"
#include "src/api/ecbspeed_task.h"
#include "src/api/ecbspeed_touch.h"
#include "src/api/ecbspeed_udp.h"
#include "src/api/ecbspeed_webdav.h"
#include "src/api/ecbspeed_wifi.h"

// clang-format off
#if defined(ARDUINO_ARCH_ESP32)
  #include "esp_task_wdt.h"
#elif defined(ARDUINO_ARCH_RP2040)
  #include <pico/cyw43_arch.h>
#else
  #error "ecbspeed: (ESP32 / RP2040) platforms only."
#endif
// clang-format on

void ideServiceDuringLuaHook();
Preferences bootPrefs;

// Optional LuaModule fields (omitted = nullptr / false): 4th processFunc (system task registered
// by "task"), 5th stopFunc (task.stop / stopAll / Ctrl-Break), 6th isProtected (initial protection:
// a protected task is never stopped by stopAll / Ctrl-Break).
// clang-format off
LuaModule luaModules[] = 
{
#if defined(ARDUINO_ARCH_ESP32)
    {"espnow",    luaRegisterEspNow,    espnow_help_text,     processEspnow,  stopEspnow},
#endif
    {"webdav",    luaRegisterWebdav,    webdav_help_text,     processWebdav,  stopWebdav},
#if defined(USE_BLUETOOTH) && !defined(CONFIG_IDF_TARGET_ESP32C6)
    {"bluetooth", luaRegisterBluetooth, bluetooth_help_text},
#endif
    {"adc",       luaRegisterAdc,       adc_help_text},
    {"dht",       luaRegisterDht,       dht_help_text},
    {"dio",       luaRegisterDio,       dio_help_text,        processDio,     stopDio},
    {"encoder",   luaRegisterEncoder,   encoder_help_text},
    {"file",      luaRegisterFile,      file_help_text},
    {"fs",        luaRegisterFs,        fs_help_text},
    {"gpio",      luaRegisterGpio,      gpio_help_text,       processGpio,    stopGpio},
    {"gps",       luaRegisterGps,       gps_help_text,        processGps,     stopGps},
    {"gui",       luaRegisterGui,       gui_help_text,        processGui,     stopGui},
    {"hcsr04",    luaRegisterHcsr04,    hcsr04_help_text},
    {"httpd",     luaRegisterHttpd,     httpd_help_text,      processHttpd,   stopHttpd},
    {"httputils", luaRegisterHttpUtils, http_utils_help_text},
    {"i2c",       luaRegisterI2c,       i2c_help_text},
    {"ide",       luaRegisterIde,       ide_help_text,        processIde,     stopIde,   true},
    {"hx711",     luaRegisterHx711,     hx711_help_text,      processHx711,   stopHx711},
    {"lcd",       luaRegisterLcd,       lcd_help_text},
    {"ledRGB",    luaRegisterLedRGB,    ledrgb_help_text},
    {"max7219",   luaRegisterMax7219,   max7219_help_text},
    {"mqtt",      luaRegisterMqtt,      mqtt_help_text,       processMqtt,    stopMqtt},
    {"net",       luaRegisterNet,       net_help_text},
    {"pwm",       luaRegisterPwm,       pwm_help_text},
    {"rcswitch",  luaRegisterRcswitch,  rcswitch_help_text,   processRcswitch, stopRcswitch},
    {"serial",    luaRegisterSerial,    serial_help_text},
    {"servo",     luaRegisterServo,     servo_help_text,      processServo,   stopServo},
    {"spi",       luaRegisterSpi,       spi_help_text},
    {"sys",       luaRegisterSys,       sys_help_text},
    {"task",      luaRegisterTask,      task_help_text},
    {"touch",     luaRegisterTouch,     touch_help_text},
    {"udp",       luaRegisterUdp,       udp_help_text,        processUdp,     stopUdp},
    {"wifi",      luaRegisterWifi,      wifi_help_text}
};
// clang-format on  

const size_t luaModulesCount = sizeof(luaModules) / sizeof(luaModules[0]);

lua_State *L = nullptr;

// --- Boot-loop protection ---
// The reset counter is kept in non-volatile storage; only abnormal resets (panic, watchdog,
// brownout) are counted. Above BOOT_LOOP_THRESHOLD, /init.lua is skipped.
#define BOOT_LOOP_THRESHOLD 4     // consecutive quick reboots before we bail out
#define BOOT_LOOP_STABLE_MS 10000 // ms of uptime after which we consider the boot "successful"

static bool bootCountCleared = false;

#if defined(ARDUINO_ARCH_ESP32)
static const char *resetReasonName(esp_reset_reason_t r)
{
  switch (r)
  {
  case ESP_RST_POWERON:   return "power-on";
  case ESP_RST_EXT:       return "external pin";
  case ESP_RST_SW:        return "software (esp_restart)";
  case ESP_RST_PANIC:     return "panic / exception";
  case ESP_RST_INT_WDT:   return "interrupt watchdog";
  case ESP_RST_TASK_WDT:  return "task watchdog";
  case ESP_RST_WDT:       return "other watchdog";
  case ESP_RST_DEEPSLEEP: return "deep sleep wake-up";
  case ESP_RST_BROWNOUT:  return "brownout";
  case ESP_RST_SDIO:      return "SDIO";
  default:                return "unknown";
  }
}

// true if the previous reset was a crash
static bool isAbnormalReset(esp_reset_reason_t r)
{
  return r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
         r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
}
#elif defined(ARDUINO_ARCH_RP2040)
static const char *resetReasonName(RP2040::resetReason_t r)
{
  switch (r)
  {
  case RP2040::PWRON_RESET:    return "power-on";
  case RP2040::RUN_PIN_RESET:  return "RUN pin";
  case RP2040::SOFT_RESET:     return "software (reboot / upload)";
  case RP2040::WDT_RESET:      return "watchdog";
  case RP2040::DEBUG_RESET:    return "debug port";
  case RP2040::GLITCH_RESET:   return "power glitch";
  case RP2040::BROWNOUT_RESET: return "brownout";
  default:                     return "unknown";
  }
}

// true if the previous reset was a crash
// UNKNOWN counts as a crash
static bool isAbnormalReset(RP2040::resetReason_t r)
{
  return r == RP2040::WDT_RESET || r == RP2040::GLITCH_RESET ||
         r == RP2040::BROWNOUT_RESET || r == RP2040::UNKNOWN_RESET;
}
#endif
// ----------------------------------------------------------------------------

#define MAX_LINE_LEN 512
#define HIST_SIZE 10

static String line = "";
static String prompt_str = "> ";
static size_t cursor_pos = 0;

static String history[HIST_SIZE];
static int hist_count = 0;
static int hist_index = -1;
static String pending_line = "";
String console_logs = "";
volatile bool current_break_on_error = false;

// --- Ctrl-Break ---------------------------------------------------------------
static volatile bool ctrl_break_requested = false;
static bool ctrl_break_cleaned = false;
static volatile int lua_call_depth = 0;
volatile TraceLevel current_trace_level = TL_INFO;

void vtDelay(uint32_t ms)
{
// vTaskDelay yields to the RTOS and feeds the task watchdog
#if defined(ARDUINO_ARCH_ESP32)
  vTaskDelay(pdMS_TO_TICKS(ms));
#else
  delay(ms);
#endif
}

static void trimConsoleLogs()
{
  if (console_logs.length() > 4096)
    console_logs = console_logs.substring(console_logs.length() - 2048);
}

void printConsole(const String &msg)
{
  Serial.print(msg);
  if (ide_started())
  {
    trimConsoleLogs();
    console_logs += msg;
  }
}

void printConsole(char c)
{
  Serial.print(c);
  if (ide_started())
  {
    trimConsoleLogs();
    console_logs += c;
  }
}

void printlnConsole(const String &msg)
{
  printConsole(msg + "\r\n");
}

// Formats on the stack when possible, else allocates the exact size
static String vformatString(const char *format, va_list args)
{
  char buf[256];
  va_list copy;
  va_copy(copy, args);
  int n = vsnprintf(buf, sizeof(buf), format, copy);
  va_end(copy);
  if (n < 0)
    return String();
  if ((size_t)n < sizeof(buf))
    return String(buf);

  char *big = (char *)malloc((size_t)n + 1);
  if (!big)
    return String(buf); // out of memory: truncated
  vsnprintf(big, (size_t)n + 1, format, args);
  String s(big);
  free(big);
  return s;
}

void printfConsole(const char *format, ...)
{
  va_list args;
  va_start(args, format);
  String s = vformatString(format, args);
  va_end(args);
  printConsole(s);
}

void trace(TraceLevel level,const char *format, ...)
{
  if (level<=current_trace_level && current_trace_level!=TL_OFF )
  {
    va_list args;
    va_start(args, format);
    String s = vformatString(format, args);
    va_end(args);
    printlnConsole(s);
  }
}

lua_State *get_global_lua_state()
{
  return L;
}

void setNil(lua_State *L, const char *tableName, const char *fieldName)
{
  lua_getglobal(L, tableName);
  if (lua_istable(L, -1))
  {
    lua_pushnil(L);
    lua_setfield(L, -2, fieldName);
  }
  lua_pop(L, 1);
}

int push_error_result(lua_State *L, const char *msg)
{
  if (current_break_on_error)
  {
    luaL_error(L, "[API] %s", msg);
    return 0;
  }
  TRACE(TL_ERROR, "%s", msg);
  lua_pushboolean(L, false);
  lua_pushstring(L, msg);
  return 2;
}

int push_success_result(lua_State *L)
{
  lua_pushboolean(L, true);
  return 1;
}

void requestCtrlBreak()
{
  ctrl_break_requested = true;
}

bool ctrlBreakPending()
{
  return ctrl_break_requested;
}

// Called between tasks and by ctrlBreak(): stops all tasks and removes user tasks once per request,
// never in the middle of a callback. The flag stays up while nested Lua is running.
void ctrlBreakPoll()
{
  if (!ctrl_break_requested)
    return;

  if (!ctrl_break_cleaned)
  {
    ctrl_break_cleaned = true;
    stopAllAndRemoveUserTasks(L);
    printlnConsole("Breaked");
  }

  if (lua_call_depth == 0)
  {
    ctrl_break_requested = false;
    ctrl_break_cleaned = false;
  }
}

void ctrlBreak()
{
  ctrl_break_requested = true;
  ctrlBreakPoll();
}

// Reads the serial port (Ctrl-B = 0x02); other bytes are dropped
static void pollSerialBreakKey()
{
  while (Serial.available())
  {
    if (Serial.read() == 0x02)
      ctrl_break_requested = true;
  }
}

// Called by sys.delay() (C loop, not interrupted by the hook): raises "Breaked" on break
void luaCheckBreak(lua_State *L)
{
  pollSerialBreakKey();
  if (ctrl_break_requested)
    luaL_error(L, "Breaked");
}

static void luaDebugHook(lua_State *L, lua_Debug *ar);

// The hook is installed on the first nested Lua call and removed when back at depth 0
static inline void luaEnter(lua_State *L)
{
  lua_call_depth = lua_call_depth + 1;
  lua_sethook(L, luaDebugHook, LUA_MASKCOUNT, 100);
}

static inline void luaLeave(lua_State *L)
{
  if (lua_call_depth > 0)
    lua_call_depth = lua_call_depth - 1;
  if (lua_call_depth == 0)
    lua_sethook(L, NULL, 0, 0);
}

static void luaDebugHook(lua_State *L, lua_Debug *ar)
{
  (void)ar;

  // Serves the console WebSocket (throttled), even during a blocking Lua loop
  static unsigned long lastWeditServiceMs = 0;
  unsigned long now = millis();
  if (now - lastWeditServiceMs >= 30)
  {
    ideServiceDuringLuaHook();
    lastWeditServiceMs = now;
  }

  // Serial Ctrl-B or IDE Stop: the error is raised at each hook call until Lua has fully unwound,
  // so a user pcall cannot swallow the break
  pollSerialBreakKey();
  if (ctrl_break_requested)
    luaL_error(L, "Breaked");
}

String getLuaError(lua_State *L)
{
  const char *msg = lua_tostring(L, -1);
  String raw = msg ? msg : "unknown error";
  lua_pop(L, 1);
  return raw;
}

void reportLuaError(const String &raw)
{
  TRACE(TL_FATAL,"\r\nERROR: %s\r\n", raw.c_str());
}

bool callLuaFunction(lua_State *L, int nargs, int nresults, String *err_msg)
{
  luaEnter(L);
  int res = lua_pcall(L, nargs, nresults, 0);
  luaLeave(L);
  if (res != LUA_OK)
  {
    String raw = getLuaError(L);
    if (err_msg)
      *err_msg = raw;
    else
      reportLuaError(raw);
    return false;
  }
  return true;
}

// Pushes package.loaded.sh[name]; false (stack unchanged) if sh is not loaded
static bool pushShellFunc(const char *name)
{
  lua_getglobal(L, "package");
  if (!lua_istable(L, -1))
  {
    lua_pop(L, 1);
    return false;
  }
  lua_getfield(L, -1, "loaded");
  lua_remove(L, -2);
  if (!lua_istable(L, -1))
  {
    lua_pop(L, 1);
    return false;
  }
  lua_getfield(L, -1, "sh");
  lua_remove(L, -2);
  if (!lua_istable(L, -1))
  {
    lua_pop(L, 1);
    return false;
  }
  lua_getfield(L, -1, name);
  lua_remove(L, -2);
  if (!lua_isfunction(L, -1))
  {
    lua_pop(L, 1);
    return false;
  }
  return true;
}

// true if the line was a shell command (otherwise it runs as Lua)
bool shellExec(const String &ln)
{
  if (!pushShellFunc("exec"))
    return false;
  lua_pushstring(L, ln.c_str());
  if (!callLuaFunction(L, 1, 1, nullptr))
    return true; // error already reported
  bool handled = lua_toboolean(L, -1);
  lua_pop(L, 1);
  return handled;
}

static void updatePrompt()
{
  prompt_str = "> ";
  if (!pushShellFunc("prompt"))
    return;
  if (callLuaFunction(L, 0, 1, nullptr))
  {
    const char *s = lua_tostring(L, -1);
    if (s)
      prompt_str = s;
    lua_pop(L, 1);
  }
}

bool runLuaCode(lua_State *L, const char *code, const char *chunk_name, String *err_msg, size_t code_len)
{
  if (!L || !code)
    return false;

  luaEnter(L);

  String chunk_id = String("@") + chunk_name;

  // code_len == (size_t)-1: text, length by strlen. Otherwise explicit length (precompiled bytecode contains NUL bytes).
  if (code_len == (size_t)-1)
    code_len = strlen(code);
  int res = luaL_loadbuffer(L, code, code_len, chunk_id.c_str());

  if (res == LUA_OK)
    res = lua_pcall(L, 0, LUA_MULTRET, 0);

  luaLeave(L);

  if (res != LUA_OK)
  {
    String raw = getLuaError(L);
    if (err_msg)
      *err_msg = raw;
    else
      reportLuaError(raw);
    return false;
  }

  return true;
}

struct LuaFileSource
{
  fs::File *file;
  char buf[256];
};

static const char *readLuaFileBlock(lua_State *, void *ud, size_t *size)
{
  LuaFileSource *s = (LuaFileSource *)ud;
  int n = s->file->read((uint8_t *)s->buf, sizeof(s->buf));
  *size = (n > 0) ? (size_t)n : 0;
  return (n > 0) ? s->buf : nullptr;
}

int loadLuaFile(lua_State *L, fs::File &file, const char *chunk_id)
{
  LuaFileSource src;
  src.file = &file;
  return lua_load(L, readLuaFileBlock, &src, chunk_id, nullptr);
}

bool runLuaFile(lua_State *L, fs::File &file, const char *chunk_name, String *err_msg)
{
  if (!L || !file)
    return false;

  luaEnter(L);

  String chunk_id = String("@") + chunk_name;
  int res = loadLuaFile(L, file, chunk_id.c_str());
  file.close(); // compiled: nothing of the file is needed while the script runs

  if (res == LUA_OK)
    res = lua_pcall(L, 0, LUA_MULTRET, 0);

  luaLeave(L);

  if (res != LUA_OK)
  {
    String raw = getLuaError(L);
    if (err_msg)
      *err_msg = raw;
    else
      reportLuaError(raw);
    return false;
  }

  return true;
}

void refreshLine()
{
  printConsole(String(ANSI_CURSOR_OFF "\r") + prompt_str + ANSI_ERASE_LINE);
  printConsole(line);

  size_t back = line.length() - cursor_pos;
  if (back > 0)
    printfConsole(ANSI_CURSOR_BACKWARD_N, (int)back);

  printConsole(ANSI_CURSOR_ON); 
}

void addHistory(const String &cmd)
{
  if (cmd.length() == 0)
    return;
  if (hist_count > 0 && history[(hist_count - 1) % HIST_SIZE] == cmd)
    return;
  history[hist_count % HIST_SIZE] = cmd;
  hist_count++;
}

void handleEnter()
{
  printlnConsole(ANSI_CURSOR_OFF);  
  if (line.length() > 0)
  {
    addHistory(line);
    if (!shellExec(line))
      runLuaCode(L, line.c_str(), "stdin", nullptr);
    updatePrompt();
    line = "";
    cursor_pos = 0;
  }
  hist_index = -1;
  pending_line = "";
  printConsole(prompt_str + ANSI_CURSOR_ON);
}

void handleBreak()
{ // Ctrl-B: stop all tasks, remove user tasks, clear the input line
  ctrlBreak();
  line = "";
  cursor_pos = 0;
  hist_index = -1;
  pending_line = "";
  printConsole(prompt_str);
}

void handleBackspace()
{
  if (cursor_pos > 0)
  {
    line.remove(cursor_pos - 1, 1);
    cursor_pos--;
    refreshLine();
  }
}

void handleDelete()
{
  if (cursor_pos < line.length())
  {
    line.remove(cursor_pos, 1);
    refreshLine();
  }
}

void handleChar(char c)
{
  if (line.length() < MAX_LINE_LEN)
  {
    if (cursor_pos == line.length())
    {
      line += c;
      cursor_pos++;
      printConsole(c);
    }
    else
    {
      line = line.substring(0, cursor_pos) + c + line.substring(cursor_pos);
      cursor_pos++;
      refreshLine();
    }
  }
}

void navigateHistory(int dir)
{
  if (hist_count == 0)
    return;
  if (hist_index == -1)
  {
    pending_line = line;
    hist_index = hist_count;
  }

  int new_index = hist_index + dir;
  int min_idx = (hist_count > HIST_SIZE) ? (hist_count - HIST_SIZE) : 0;

  if (new_index < min_idx)
    new_index = min_idx;
  if (new_index > hist_count)
    new_index = hist_count;
  if (new_index == hist_index)
    return;

  hist_index = new_index;
  line = (hist_index == hist_count) ? pending_line : history[hist_index % HIST_SIZE];
  cursor_pos = line.length();
  refreshLine();
}

// Reads one escape-sequence byte, waiting at most timeout_ms; returns -1 if nothing arrived
#define ESC_SEQ_TIMEOUT_MS 50
static int readSerialTimeout(uint32_t timeout_ms)
{
  uint32_t start = millis();
  while (!Serial.available())
  {
    if (millis() - start >= timeout_ms)
      return -1;
    vtDelay(1);
  }
  return Serial.read();
}

void handleEscapeSequence()
{
  int c1 = readSerialTimeout(ESC_SEQ_TIMEOUT_MS);
  if (c1 < 0)
    return;

  if (c1 == '[')
  {
    int c2 = readSerialTimeout(ESC_SEQ_TIMEOUT_MS);
    if (c2 < 0)
      return;
    switch (c2)
    {
    case 'A':
      navigateHistory(-1);
      break;
    case 'B':
      navigateHistory(1);
      break;
    case 'C':
      if (cursor_pos < line.length())
      {
        cursor_pos++;
        printConsole(ANSI_CURSOR_FORWARD);
      }
      break;
    case 'D':
      if (cursor_pos > 0)
      {
        cursor_pos--;
        printConsole(ANSI_CURSOR_BACKWARD);
      }
      break;
    case 'H':
      cursor_pos = 0;
      refreshLine();
      break;
    case 'F':
      cursor_pos = line.length();
      refreshLine();
      break;
    case '3':
      if (readSerialTimeout(ESC_SEQ_TIMEOUT_MS) == '~')
        handleDelete();
      break;
    }
  }
}

static void ensureDir(const char *path)
{
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return;

  if (fs->exists(rel_path))
    return;

  if (fs->mkdir(rel_path))
    printlnConsole(String(path) + " directory created.");
  else
    printlnConsole(String(path) + ": failed to create directory.");
}

// Creates the file with its default content only if missing (never overwrites)
static void ensureDefaultFile(const char *path, const char *content)
{
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return;

  if (fs->exists(rel_path))
    return;

  File file = fs->open(rel_path, "w");
  if (!file)
  {
    printlnConsole(String(path) + ": failed to create default file.");
    return;
  }
  file.print(content);
  file.close();
  printlnConsole(String(path) + " not found, created with default content.");
}

// Creates /bin with the example commands, only when /bin does not exist (sh itself is embedded, see lua_require).
void ensureShell(void)
{
  String binRel;
  fs::FS *binFs = get_fs_for_path("/bin", binRel);
  if (!binFs || binFs->exists(binRel))
    return;

  ensureDir("/bin");
  for (size_t i = 0; i < SH_BIN_COUNT; i++)
    ensureDefaultFile((String("/bin/") + SH_BIN_FILES[i].name + ".lua").c_str(), SH_BIN_FILES[i].content);
}static void autorun(void)
{ 
  String rel_path;
  fs::FS *fs = get_fs_for_path("/init.lua", rel_path);

  if ((fs && !fs->exists(rel_path)))
  {
    ensureDir("/www");
    ensureDefaultFile("/www/index.html", INDEX_HTML);
    ensureDefaultFile("/autoconnect.lua", AUTOCONNECT_LUA);
    ensureDefaultFile("/init.lua", INIT_LUA);
  }

  if (fs && fs->exists(rel_path))
  {
    printlnConsole("Running /init.lua...");

    File file = fs->open(rel_path, "r");
    if (file && !file.isDirectory())
    {
      String code = file.readString();
      file.close();

      runLuaCode(L, code.c_str(), "/init.lua", nullptr);
    }
  }
  else
    printlnConsole("/init.lua not found.");
}

// Task watchdog: 15 s timeout, no panic, only the core 0 idle task is watched
void configureTaskWatchdog()
{
#if defined(ARDUINO_ARCH_ESP32)
  esp_task_wdt_config_t twdt_config =
  {
      .timeout_ms = 15000,
      .idle_core_mask = (1 << 0),
      .trigger_panic = false,
  };
  // reconfigure() keeps subscribed tasks; init() only if the TWDT does not exist yet
  if (esp_task_wdt_reconfigure(&twdt_config) == ESP_ERR_INVALID_STATE)
    esp_task_wdt_init(&twdt_config);
#endif
}

void setup()
{
  configureTaskWatchdog();
  Serial.begin(115200);
  while (!Serial && millis() < 2000)
    ;
  printlnConsole("\r\n================================");
  printfConsole("ECBSpeed V%s\r\n",ECBSPEED_VERSION);
  printlnConsole("@copyright NEUTS JL 2026");
  printlnConsole("================================");

  bootPrefs.begin("boot_counter", false);
#if defined(ARDUINO_ARCH_ESP32)
  esp_reset_reason_t resetReason = esp_reset_reason();
#else
  RP2040::resetReason_t resetReason = rp2040.getResetReason();
#endif
  printfConsole("Reset reason: %s (%d)\r\n", resetReasonName(resetReason), (int)resetReason);
  int bootCount = isAbnormalReset(resetReason) ? bootPrefs.getInt("count", 0) + 1 : 0;
  bootPrefs.putInt("count", bootCount);
  bootPrefs.end();

  printfConsole("Boot count since last stable run: %d\r\n", bootCount);
  bool skip_autorun = (bootCount > BOOT_LOOP_THRESHOLD);

  L = luaL_newstate();
  if (!L)
    return;
  luaL_openlibs(L);

  luaRegisterSys(L);
  markModuleLoaded(L, "sys");

  luaRegisterTask(L);
  markModuleLoaded(L, "task");

  if (fs_mount_system("internal", "/"))
  {
    printlnConsole("Internal storage mounted successfully on /");
    if (skip_autorun)
    {
      printlnConsole("!!! Boot loop detected: too many resets in a row.");
      printlnConsole("!!! Skipping /init.lua this time to avoid crashing again.");
    }
    else
      { autorun(); updatePrompt(); }
  }
  else
    printlnConsole("Failed to mount internal storage");
  printlnConsole("Ready.");
}

void verifyBootCounter()
{
  // Clear the boot counter after 10 s of stability
  if (!bootCountCleared && millis() > BOOT_LOOP_STABLE_MS)
  {
    bootCountCleared = true;

    bootPrefs.begin("boot_counter", false);
    bootPrefs.putInt("count", 0);
    bootPrefs.end();

    TRACE(TL_INFO,"Boot-loop counter cleared from NVS (board has been stable).");
  }
}

bool runTasks(void)
{
  static bool is_running = false;
  if (is_running)
    return false;

  is_running = true;
  verifyBootCounter();
  runAllTasks(L);
  vtDelay(1);
  is_running = false;
  return true;
}

// clang-format off
void loop() {
    while (Serial.available()) 
    {
        char c = Serial.read();
        if (c == 0x02) handleBreak();
        else if (c == 0x1B) handleEscapeSequence();
        else if (c == '\n' || c == '\r') handleEnter();
        else if (c == '\b' || c == 0x7F) handleBackspace();
        else if (c == 0x01) { cursor_pos = 0; refreshLine(); }
        else if (c == 0x05) { cursor_pos = line.length(); refreshLine(); }
        else if (isprint(c) || (uint8_t)c > 127) handleChar(c);
    }
    runTasks(); 
}
// clang-format on