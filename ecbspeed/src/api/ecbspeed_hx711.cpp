#include "ecbspeed_hx711.h"

const char *hx711_help_text =
    "hx711      : Load Cell Amplifier (HX711) Driver Manager (non-blocking)\r\n"
    "hx711.new({dout, sck, [gain]})                          : Creates an HX711 object and inits GPIOs\r\n"
    "obj = hx711.new({dout, sck, [gain]})                    : Returns an hx711 object\r\n"
    "hx711.isReady(obj)                                      : Non-blocking readiness check\r\n"
    "hx711.isBusy(obj)                                       : True while an async read is in progress\r\n"
    "hx711.read(obj, callback, [timeout_ms])                 : Async single raw reading\r\n"
    "hx711.readAverage(obj, callback, [times], [timeout_ms]) : Async averaged raw reading\r\n"
    "hx711.getValue(obj, callback, [times], [timeout_ms])    : Async averaged reading minus offset\r\n"
    "hx711.getUnits(obj, callback, [times], [timeout_ms])    : Async averaged reading minus offset, divided by scale\r\n"
    "hx711.tare(obj, callback, [times], [timeout_ms])        : Async zero calibration\r\n"
    "hx711.setScale(obj, scale)\r\n"
    "hx711.getScale(obj)\r\n"
    "hx711.setOffset(obj, offset)\r\n"
    "hx711.getOffset(obj)\r\n"
    "hx711.powerDown(obj)\r\n"
    "hx711.powerUp(obj)\r\n"
    "hx711.close(obj)                                         : Powers down and releases the underlying device\r\n"
    "NOTE: read/readAverage/getValue/getUnits/tare never block. They schedule the\r\n"
    "reading and invoke callback(ok, value_or_err) once it completes; processHx711()\r\n";

#define MAX_HX711 8

typedef enum
{
  HX711_OP_NONE = 0,
  HX711_OP_READ,
  HX711_OP_READ_AVERAGE,
  HX711_OP_GET_VALUE,
  HX711_OP_GET_UNITS,
  HX711_OP_TARE,
} Hx711Op;

// Internal bit-banging HX711 driver
class RawHX711
{
private:
  int pin_dout;
  int pin_sck;
  uint8_t gain_pulses; // 1 = gain 128 (channel A), 3 = gain 64 (A), 2 = gain 32 (B)
  long offset;
  float scale;

public:
  RawHX711() : pin_dout(-1), pin_sck(-1), gain_pulses(1), offset(0), scale(1.0f) {}

  void begin(int dout, int sck, int gain = 128)
  {
    pin_dout = dout;
    pin_sck = sck;

    pinMode(pin_dout, INPUT);
    pinMode(pin_sck, OUTPUT);
    digitalWrite(pin_sck, LOW);

    set_gain(gain);
  }

  void set_gain(int gain)
  {
    switch (gain)
    {
    case 128:
      gain_pulses = 1;
      break;
    case 64:
      gain_pulses = 3;
      break;
    case 32:
      gain_pulses = 2;
      break;
    default:
      gain_pulses = 1;
      break;
    }

    // Dummy read to apply the new gain setting
    if (is_ready())
    {
      read();
    }
  }

  bool is_ready() const
  {
    return digitalRead(pin_dout) == LOW;
  }

  long read()
  {
    // Read the signed 24-bit two's complement value
    unsigned long value = 0;

    // Mask interrupts to keep the clock timing stable
    noInterrupts();

    for (int i = 0; i < 24; i++)
    {
      digitalWrite(pin_sck, HIGH);
      delayMicroseconds(1);
      value = (value << 1) | digitalRead(pin_dout);
      digitalWrite(pin_sck, LOW);
      delayMicroseconds(1);
    }

    // Extra pulses to set the gain of the NEXT measurement
    for (int i = 0; i < gain_pulses; i++)
    {
      digitalWrite(pin_sck, HIGH);
      delayMicroseconds(1);
      digitalWrite(pin_sck, LOW);
      delayMicroseconds(1);
    }

    interrupts();

    // Sign-extend 24 bits to a signed 32-bit 'long'
    if (value & 0x800000)
    {
      value |= 0xFF000000;
    }

    return (long)value;
  }

  void set_scale(float s) { scale = (s != 0.0f) ? s : 1.0f; }
  float get_scale() const { return scale; }

  void set_offset(long o) { offset = o; }
  long get_offset() const { return offset; }

  void power_down()
  {
    digitalWrite(pin_sck, LOW);
    digitalWrite(pin_sck, HIGH);
    delayMicroseconds(60); // HIGH for >60 us puts the HX711 to sleep
  }

  void power_up()
  {
    digitalWrite(pin_sck, LOW);
  }
};

typedef struct
{
  RawHX711 *dev;
  int pin_dout;
  int pin_sck;
  bool active;

  Hx711Op pending_op;
  int callback_ref;
  int times_target;
  int times_done;
  long sum;
  uint32_t deadline_ms;
} Hx711Slot;

static Hx711Slot hx711_slots[MAX_HX711];

typedef struct
{
  int slot;
} LuaHx711Handle;

static LuaHx711Handle *check_hx711_handle(lua_State *L, int arg)
{
  LuaHx711Handle *hh = (LuaHx711Handle *)luaL_checkudata(L, arg, ECBSPEED_HX711_HANDLE);
  if (!hh)
  {
    luaL_error(L, "invalid hx711 object");
    return nullptr;
  }
  return hh;
}

#define CHECK_HX711_ACTIVE(hh)                                                           \
  if ((hh)->slot < 0 || !hx711_slots[(hh)->slot].active)                                 \
  return push_error_result(L, "HX711 object closed. Call hx711.new({...}) again.")

static int lua_hx711_isReady(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  bool ready = hx711_slots[hh->slot].dev->is_ready();

  lua_pushboolean(L, true);
  lua_pushboolean(L, ready);
  return 2;
}

static int lua_hx711_isBusy(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  bool busy = hx711_slots[hh->slot].pending_op != HX711_OP_NONE;

  lua_pushboolean(L, true);
  lua_pushboolean(L, busy);
  return 2;
}

static int lua_hx711_setScale(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  float scale = (float)luaL_checknumber(L, 2);
  hx711_slots[hh->slot].dev->set_scale(scale);
  return push_success_result(L);
}

static int lua_hx711_getScale(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  float scale = hx711_slots[hh->slot].dev->get_scale();

  lua_pushboolean(L, true);
  lua_pushnumber(L, scale);
  return 2;
}

static int lua_hx711_setOffset(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  long offset = (long)luaL_checkinteger(L, 2);
  hx711_slots[hh->slot].dev->set_offset(offset);
  return push_success_result(L);
}

static int lua_hx711_getOffset(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  long offset = hx711_slots[hh->slot].dev->get_offset();

  lua_pushboolean(L, true);
  lua_pushinteger(L, offset);
  return 2;
}

static int lua_hx711_powerDown(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  hx711_slots[hh->slot].dev->power_down();
  return push_success_result(L);
}

static int lua_hx711_powerUp(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  hx711_slots[hh->slot].dev->power_up();
  return push_success_result(L);
}

static void cancel_pending_op(lua_State *L, Hx711Slot *sl)
{
  if (sl->callback_ref != LUA_NOREF)
  {
    luaL_unref(L, LUA_REGISTRYINDEX, sl->callback_ref);
    sl->callback_ref = LUA_NOREF;
  }
  sl->pending_op = HX711_OP_NONE;
}

static void release_hx711_slot(lua_State *L, LuaHx711Handle *hh)
{
  if (hh->slot >= 0 && hx711_slots[hh->slot].active)
  {
    Hx711Slot *sl = &hx711_slots[hh->slot];
    cancel_pending_op(L, sl);
    if (sl->dev)
    {
      sl->dev->power_down();
      delete sl->dev;
      sl->dev = nullptr;
    }
    sl->active = false;
  }
  hh->slot = -1;
}

// Stops the hx711 system task: cancels all pending async reads (callbacks released). hx711 objects stay valid.
void stopHx711(void)
{
  lua_State *L = get_global_lua_state();
  if (!L)
    return;
  for (int i = 0; i < MAX_HX711; i++)
  {
    if (hx711_slots[i].active && hx711_slots[i].pending_op != HX711_OP_NONE)
      cancel_pending_op(L, &hx711_slots[i]);
  }
}

static int lua_hx711_close(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  release_hx711_slot(L, hh);
  return push_success_result(L);
}

static int lua_hx711_gc(lua_State *L)
{
  LuaHx711Handle *hh = (LuaHx711Handle *)luaL_checkudata(L, 1, ECBSPEED_HX711_HANDLE);
  if (hh)
    release_hx711_slot(L, hh);
  return 0;
}

static int lua_hx711_tostring(lua_State *L)
{
  LuaHx711Handle *hh = (LuaHx711Handle *)luaL_checkudata(L, 1, ECBSPEED_HX711_HANDLE);
  if (hh && hh->slot >= 0 && hx711_slots[hh->slot].active)
  {
    lua_pushfstring(L, "hx711 (dout=%d, sck=%d)", hx711_slots[hh->slot].pin_dout, hx711_slots[hh->slot].pin_sck);
  }
  else
  {
    lua_pushstring(L, "hx711 (closed)");
  }
  return 1;
}

static int start_async_op(lua_State *L, LuaHx711Handle *hh, Hx711Op op, int times_target, uint32_t timeout_ms)
{
  Hx711Slot *sl = &hx711_slots[hh->slot];

  if (sl->pending_op != HX711_OP_NONE)
  {
    return push_error_result(L, "HX711 read already in progress on this object");
  }

  if (!lua_isfunction(L, 2))
  {
    return push_error_result(L, "hx711 async read requires a callback function");
  }

  lua_pushvalue(L, 2);
  sl->callback_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  sl->pending_op = op;
  sl->times_target = times_target > 0 ? times_target : 1;
  sl->times_done = 0;
  sl->sum = 0;
  sl->deadline_ms = millis() + timeout_ms;

  return push_success_result(L);
}

static int lua_hx711_read(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 3, 1000);
  return start_async_op(L, hh, HX711_OP_READ, 1, timeout_ms);
}

static int lua_hx711_readAverage(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  int times = (int)luaL_optinteger(L, 3, 10);
  uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 4, 1000);
  return start_async_op(L, hh, HX711_OP_READ_AVERAGE, times, timeout_ms);
}

static int lua_hx711_getValue(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  int times = (int)luaL_optinteger(L, 3, 1);
  uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 4, 1000);
  return start_async_op(L, hh, HX711_OP_GET_VALUE, times, timeout_ms);
}

static int lua_hx711_getUnits(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  int times = (int)luaL_optinteger(L, 3, 1);
  uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 4, 1000);
  return start_async_op(L, hh, HX711_OP_GET_UNITS, times, timeout_ms);
}

static int lua_hx711_tare(lua_State *L)
{
  LuaHx711Handle *hh = check_hx711_handle(L, 1);
  CHECK_HX711_ACTIVE(hh);
  int times = (int)luaL_optinteger(L, 3, 10);
  uint32_t timeout_ms = (uint32_t)luaL_optinteger(L, 4, 1000);
  return start_async_op(L, hh, HX711_OP_TARE, times, timeout_ms);
}

static int lua_hx711_new(lua_State *L)
{
  int dout = -1, sck = -1, gain = 128;

  if (lua_istable(L, 1))
  {
    auto get_opt = [L](const char *key, int def_val)
    {
      lua_getfield(L, 1, key);
      int val = lua_isnil(L, -1) ? def_val : lua_tointeger(L, -1);
      lua_pop(L, 1);
      return val;
    };

    dout = get_opt("dout", -1);
    sck = get_opt("sck", -1);
    gain = get_opt("gain", 128);
  }

  if (dout < 0 || sck < 0)
  {
    return push_error_result(L, "hx711.new requires both 'dout' and 'sck' pins");
  }

  int slot = -1;
  for (int i = 0; i < MAX_HX711; i++)
  {
    if (!hx711_slots[i].active)
    {
      slot = i;
      break;
    }
  }

  if (slot == -1)
  {
    return push_error_result(L, "Maximum number of HX711 objects reached");
  }

  RawHX711 *dev = new RawHX711();
  if (!dev)
  {
    return push_error_result(L, "Failed to allocate HX711 instance");
  }

  dev->begin(dout, sck, gain);

  hx711_slots[slot].dev = dev;
  hx711_slots[slot].pin_dout = dout;
  hx711_slots[slot].pin_sck = sck;
  hx711_slots[slot].active = true;
  hx711_slots[slot].pending_op = HX711_OP_NONE;
  hx711_slots[slot].callback_ref = LUA_NOREF;
  hx711_slots[slot].times_target = 0;
  hx711_slots[slot].times_done = 0;
  hx711_slots[slot].sum = 0;
  hx711_slots[slot].deadline_ms = 0;

  LuaHx711Handle *hh = (LuaHx711Handle *)lua_newuserdata(L, sizeof(LuaHx711Handle));
  hh->slot = slot;

  luaL_getmetatable(L, ECBSPEED_HX711_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

static const luaL_Reg hx711_methods[] = {
    {"isReady",      lua_hx711_isReady},
    {"isBusy",       lua_hx711_isBusy},
    {"read",         lua_hx711_read},
    {"readAverage",  lua_hx711_readAverage},
    {"getValue",     lua_hx711_getValue},
    {"getUnits",     lua_hx711_getUnits},
    {"tare",         lua_hx711_tare},
    {"setScale",     lua_hx711_setScale},
    {"getScale",     lua_hx711_getScale},
    {"setOffset",    lua_hx711_setOffset},
    {"getOffset",    lua_hx711_getOffset},
    {"powerDown",    lua_hx711_powerDown},
    {"powerUp",      lua_hx711_powerUp},
    {"close",        lua_hx711_close},
    {"__gc",         lua_hx711_gc},
    {"__tostring",   lua_hx711_tostring},
    {NULL, NULL}
};

static const luaL_Reg hx711_module[] = {
    {"new",  lua_hx711_new},
    {"isReady",      lua_hx711_isReady},
    {"isBusy",       lua_hx711_isBusy},
    {"read",         lua_hx711_read},
    {"readAverage",  lua_hx711_readAverage},
    {"getValue",     lua_hx711_getValue},
    {"getUnits",     lua_hx711_getUnits},
    {"tare",         lua_hx711_tare},
    {"setScale",     lua_hx711_setScale},
    {"getScale",     lua_hx711_getScale},
    {"setOffset",    lua_hx711_setOffset},
    {"getOffset",    lua_hx711_getOffset},
    {"powerDown",    lua_hx711_powerDown},
    {"powerUp",      lua_hx711_powerUp},
    {"close",        lua_hx711_close},
    {NULL, NULL}};

void luaRegisterHx711(lua_State *L)
{
  for (int i = 0; i < MAX_HX711; i++)
  {
    hx711_slots[i].active = false;
    hx711_slots[i].dev = nullptr;
    hx711_slots[i].pending_op = HX711_OP_NONE;
    hx711_slots[i].callback_ref = LUA_NOREF;
  }

  luaL_newmetatable(L, ECBSPEED_HX711_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, hx711_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, hx711_module);
  lua_setglobal(L, "hx711");
}

static void finish_op_success(lua_State *L, Hx711Slot *sl)
{
  long avg = sl->sum / sl->times_target;
  int callback_ref = sl->callback_ref;

  lua_rawgeti(L, LUA_REGISTRYINDEX, callback_ref);
  lua_pushboolean(L, true);

  switch (sl->pending_op)
  {
  case HX711_OP_READ:
  case HX711_OP_READ_AVERAGE:
    lua_pushinteger(L, avg);
    break;
  case HX711_OP_GET_VALUE:
    lua_pushinteger(L, avg - sl->dev->get_offset());
    break;
  case HX711_OP_GET_UNITS:
  {
    float scale = sl->dev->get_scale();
    lua_pushnumber(L, (avg - sl->dev->get_offset()) / scale);
    break;
  }
  case HX711_OP_TARE:
    sl->dev->set_offset(avg);
    lua_pushnil(L);
    break;
  default:
    lua_pushnil(L);
    break;
  }

  // The slot is released BEFORE the call: the callback may call task.stopAll() (-> stopHx711) or restart a read.
  sl->callback_ref = LUA_NOREF;
  sl->pending_op = HX711_OP_NONE;
  callLuaFunction(L, 2, 0);
  luaL_unref(L, LUA_REGISTRYINDEX, callback_ref);
}

static void finish_op_timeout(lua_State *L, Hx711Slot *sl)
{
  int callback_ref = sl->callback_ref;

  lua_rawgeti(L, LUA_REGISTRYINDEX, callback_ref);
  lua_pushboolean(L, false);
  lua_pushstring(L, "HX711 not ready (timeout)");
  sl->callback_ref = LUA_NOREF;
  sl->pending_op = HX711_OP_NONE;
  callLuaFunction(L, 2, 0);
  luaL_unref(L, LUA_REGISTRYINDEX, callback_ref);
}

bool processHx711(void)
{
  bool active = false;
  uint32_t now = millis();
  lua_State *L = get_global_lua_state();

  for (int i = 0; i < MAX_HX711; i++)
  {
    Hx711Slot *sl = &hx711_slots[i];

    if (!sl->active || sl->pending_op == HX711_OP_NONE)
      continue;

    active = true;
    if (sl->dev->is_ready())
    {
      sl->sum += sl->dev->read();
      sl->times_done++;

      if (sl->times_done >= sl->times_target)
      {
        finish_op_success(L, sl);
        continue;
      }
    }

    if ((int32_t)(now - sl->deadline_ms) >= 0)
      finish_op_timeout(L, sl);
  }
  return active;
}