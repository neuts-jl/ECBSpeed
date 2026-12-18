#include "ecbspeed_hcsr04.h"

const char *hcsr04_help_text =
    "hcsr04     : HC-SR04 ultrasonic distance sensor module\r\n"
    "hcsr04.new(trig_pin, echo_pin)       : Creates a sensor object and inits GPIOs\r\n"
    "obj = hcsr04.new(trig_pin, echo_pin) : Returns an hcsr04 object\r\n"
    "hcsr04.read(obj, [timeout_us])       : Measure distance in cm (with optional EMA filtering)\r\n"
    "hcsr04.readMm(obj, [timeout_us])    : Measure distance in mm\r\n"
    "hcsr04.readRaw(obj, [timeout_us])   : Return raw pulse duration in microseconds\r\n"
    "hcsr04.setTemp(obj, temp_c)         : Set ambient temperature in °C (default 20.0)\r\n"
    "hcsr04.setFilter(obj, alpha)        : Set smoothing factor (0.0 < alpha <= 1.0, 1.0=off)\r\n"
    "hcsr04.resetFilter(obj)             : Reset the stored last distance";

static LuaHcsr04Handle *check_hcsr04_handle(lua_State *L, int arg)
{
  LuaHcsr04Handle *hh = (LuaHcsr04Handle *)luaL_checkudata(L, arg, ECBSPEED_HCSR04_HANDLE);
  if (!hh)
  {
    luaL_error(L, "invalid hcsr04 object");
    return nullptr;
  }
  return hh;
}

static unsigned long pulse_in_us(LuaHcsr04Handle *hh, uint32_t timeout_us)
{
  digitalWrite(hh->pin_trig, LOW);
  delayMicroseconds(2);
  digitalWrite(hh->pin_trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(hh->pin_trig, LOW);

  return pulseIn(hh->pin_echo, HIGH, timeout_us);
}

// ---- hcsr04 object methods ----

static int lua_hcsr04_set_temp(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  hh->ambient_temp = (float)luaL_checknumber(L, 2);
  return push_success_result(L);
}

static int lua_hcsr04_set_filter(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  float alpha = (float)luaL_checknumber(L, 2);
  if (alpha <= 0.0f || alpha > 1.0f)
    return push_error_result(L, "Filter factor must be > 0.0 and <= 1.0");
  hh->filter_factor = alpha;
  return push_success_result(L);
}

static int lua_hcsr04_reset_filter(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  hh->last_distance = -1.0f;
  return push_success_result(L);
}

static int lua_hcsr04_read(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  uint32_t timeout = (uint32_t)luaL_optinteger(L, 2, 30000);
  unsigned long duration = pulse_in_us(hh, timeout);

  if (duration == 0)
    return push_error_result(L, "Out of range or timeout");

  // Speed of sound (m/s) from the ambient temperature
  float speed_of_sound = 331.3f + (0.606f * hh->ambient_temp);
  // Raw distance in cm
  float raw_cm = (duration * (speed_of_sound / 10000.0f)) / 2.0f;

  // Exponential moving average from last_distance
  if (hh->last_distance < 0.0f || hh->filter_factor == 1.0f)
    hh->last_distance = raw_cm;
  else
    hh->last_distance = (hh->filter_factor * raw_cm) + ((1.0f - hh->filter_factor) * hh->last_distance);

  lua_pushboolean(L, 1);
  lua_pushnumber(L, hh->last_distance);
  return 2;
}

static int lua_hcsr04_read_mm(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  uint32_t timeout = (uint32_t)luaL_optinteger(L, 2, 30000);
  unsigned long duration = pulse_in_us(hh, timeout);

  if (duration == 0)
    return push_error_result(L, "Out of range or timeout");

  float speed_of_sound = 331.3f + (0.606f * hh->ambient_temp);
  float raw_mm = (duration * (speed_of_sound / 1000.0f)) / 2.0f;

  if (hh->last_distance < 0.0f || hh->filter_factor == 1.0f)
    hh->last_distance = raw_mm / 10.0f; // always keep the distance in cm in last_distance
  else
  {
    float raw_cm = raw_mm / 10.0f;
    hh->last_distance = (hh->filter_factor * raw_cm) + ((1.0f - hh->filter_factor) * hh->last_distance);
  }

  lua_pushboolean(L, 1);
  lua_pushinteger(L, (lua_Integer)(hh->last_distance * 10.0f));
  return 2;
}

static int lua_hcsr04_read_raw(lua_State *L)
{
  LuaHcsr04Handle *hh = check_hcsr04_handle(L, 1);
  uint32_t timeout = (uint32_t)luaL_optinteger(L, 2, 30000);
  unsigned long duration = pulse_in_us(hh, timeout);

  if (duration == 0)
    return push_error_result(L, "Out of range or timeout");

  lua_pushboolean(L, 1);
  lua_pushinteger(L, (lua_Integer)duration);
  return 2;
}

static int lua_hcsr04_gc(lua_State *L)
{
  LuaHcsr04Handle *hh = (LuaHcsr04Handle *)luaL_checkudata(L, 1, ECBSPEED_HCSR04_HANDLE);
  if (hh)
    pinMode(hh->pin_trig, INPUT);    // set the pins back to input to release the trig GPIO cleanly
  return 0;
}

static int lua_hcsr04_tostring(lua_State *L)
{
  LuaHcsr04Handle *hh = (LuaHcsr04Handle *)luaL_checkudata(L, 1, ECBSPEED_HCSR04_HANDLE);
  if (hh)
    lua_pushfstring(L, "hcsr04 (trig=%d, echo=%d)", hh->pin_trig, hh->pin_echo);
  else
    lua_pushstring(L, "hcsr04 (invalid)");
  return 1;
}

// ---- `hcsr04` module ----

static int lua_hcsr04_new(lua_State *L)
{
  int trig_pin = (int)luaL_checkinteger(L, 1);
  int echo_pin = (int)luaL_checkinteger(L, 2);

  void *mem = lua_newuserdata(L, sizeof(LuaHcsr04Handle));
  LuaHcsr04Handle *hh = new (mem) LuaHcsr04Handle();

  hh->pin_trig = trig_pin;
  hh->pin_echo = echo_pin;
  hh->ambient_temp = 20.0f;
  hh->filter_factor = 1.0f;
  hh->last_distance = -1.0f;

  pinMode(hh->pin_trig, OUTPUT);
  pinMode(hh->pin_echo, INPUT);
  digitalWrite(hh->pin_trig, LOW);

  luaL_getmetatable(L, ECBSPEED_HCSR04_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

// clang-format off
static const luaL_Reg hcsr04_methods[] = {
    {"read",         lua_hcsr04_read},
    {"readMm",      lua_hcsr04_read_mm},
    {"readRaw",     lua_hcsr04_read_raw},
    {"setTemp",     lua_hcsr04_set_temp},
    {"setFilter",   lua_hcsr04_set_filter},
    {"resetFilter", lua_hcsr04_reset_filter},
    {"__gc",         lua_hcsr04_gc},
    {"__tostring",   lua_hcsr04_tostring},
    {NULL, NULL}
};
// clang-format on

static const luaL_Reg hcsr04_module[] = {
    {"new", lua_hcsr04_new},
    {"read",         lua_hcsr04_read},
    {"readMm",      lua_hcsr04_read_mm},
    {"readRaw",     lua_hcsr04_read_raw},
    {"setTemp",     lua_hcsr04_set_temp},
    {"setFilter",   lua_hcsr04_set_filter},
    {"resetFilter", lua_hcsr04_reset_filter},
    {NULL, NULL}};

void luaRegisterHcsr04(lua_State *L)
{
  luaL_newmetatable(L, ECBSPEED_HCSR04_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, hcsr04_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, hcsr04_module);
  lua_setglobal(L, "hcsr04");
}