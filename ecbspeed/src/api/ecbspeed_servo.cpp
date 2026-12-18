#include "ecbspeed_servo.h"

const char *servo_help_text =
    "servo      : Software-driven RC servo module\r\n"
    "servo.new(pin, [min_us=544], [max_us=2400]) : Creates a servo object and inits its GPIO\r\n"
    "obj = servo.new(pin, [min_us], [max_us])    : Returns a servo object\r\n"
    "servo.write(obj, angle)             : Move to angle in degrees (0-180, mapped to min_us..max_us)\r\n"
    "servo.writeMicroseconds(obj, us)    : Set the pulse width directly, in microseconds\r\n"
    "servo.read(obj)                     : Return the last commanded angle in degrees\r\n"
    "servo.readMicroseconds(obj)         : Return the last commanded pulse width in microseconds\r\n"
    "servo.detach(obj)                   : Stop driving the pin and release the servo slot\r\n"
    "servo.detachAll()                   : Stop all objetx and release all servos slot\r\n"
    "servo.attached(obj)                 : Return whether the object is still attached\r\n"
    "NOTE: every function above also works as obj:method(...) (e.g. obj:write(90)).";

#define MAX_SERVOS 8
#define SERVO_PERIOD_US 20000UL // 50 Hz, standard RC servo rate
#define SERVO_DEFAULT_MIN_US 544
#define SERVO_DEFAULT_MAX_US 2400

// No Servo library nor dedicated hardware timer: each servo is a pin + a target pulse width. The signal is bit-banged
// in processServo(), called periodically from the main loop (see below).
typedef struct
{
  int pin;
  uint16_t min_us;
  uint16_t max_us;
  uint16_t pulse_us;
  uint32_t cycle_start_us;
  bool pin_state; // current pin state during the running 20 ms cycle
  bool active;
} ServoBinding;

static ServoBinding servos[MAX_SERVOS];

typedef struct
{
  int slot; // index in servos[], -1 if detached
} LuaServoHandle;

static LuaServoHandle *check_servo_handle(lua_State *L, int arg)
{
  LuaServoHandle *sh = (LuaServoHandle *)luaL_checkudata(L, arg, ECBSPEED_SERVO_HANDLE);
  if (!sh)
  {
    luaL_error(L, "invalid servo object");
    return nullptr;
  }
  return sh;
}

// An object whose slot was detached (or never allocated) must not touch servos[]: every method checks this first.
#define CHECK_SERVO_ACTIVE(sh)                                                     \
  if ((sh)->slot < 0 || !servos[(sh)->slot].active)                                \
  return push_error_result(L, "servo object detached. Call servo.new(...) again.")

static uint16_t angle_to_us(const ServoBinding *sv, int angle)
{
  angle = constrain(angle, 0, 180);
  return (uint16_t)map(angle, 0, 180, sv->min_us, sv->max_us);
}

static int us_to_angle(const ServoBinding *sv, uint16_t us)
{
  return map(us, sv->min_us, sv->max_us, 0, 180);
}

// ---- servo object methods ----
// Each function reads its handle from argument 1 (check_servo_handle(L, 1)), so it works for BOTH call forms: obj:write(90)
// and servo.write(obj, 90). That is why the same function pointers are registered in servo_methods (metatable, for ':')
// and in servo_module (global table 'servo', for direct calls) below.

static int lua_servo_write(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  CHECK_SERVO_ACTIVE(sh);
  int angle = (int)luaL_checkinteger(L, 2);

  ServoBinding *sv = &servos[sh->slot];
  sv->pulse_us = angle_to_us(sv, angle);
  TRACE(TL_DEBUG, "Servo pin %d: angle %d (%u us).", sv->pin, angle, (unsigned int)sv->pulse_us);

  return push_success_result(L);
}

static int lua_servo_writeMicroseconds(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  CHECK_SERVO_ACTIVE(sh);
  int us = (int)luaL_checkinteger(L, 2);

  ServoBinding *sv = &servos[sh->slot];
  sv->pulse_us = (uint16_t)constrain(us, sv->min_us, sv->max_us);
  TRACE(TL_DEBUG, "Servo pin %d: pulse %u us.", sv->pin, (unsigned int)sv->pulse_us);

  return push_success_result(L);
}

static int lua_servo_read(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  CHECK_SERVO_ACTIVE(sh);

  ServoBinding *sv = &servos[sh->slot];
  lua_pushboolean(L, true);
  lua_pushinteger(L, us_to_angle(sv, sv->pulse_us));
  return 2;
}

static int lua_servo_readMicroseconds(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  CHECK_SERVO_ACTIVE(sh);

  ServoBinding *sv = &servos[sh->slot];
  lua_pushboolean(L, true);
  lua_pushinteger(L, sv->pulse_us);
  return 2;
}

static void release_servo_slot(LuaServoHandle *sh)
{
  if (sh->slot >= 0 && servos[sh->slot].active)
  {
    digitalWrite(servos[sh->slot].pin, LOW);
    pinMode(servos[sh->slot].pin, INPUT);
    servos[sh->slot].active = false;
    TRACE(TL_INFO, "Servo detached (pin %d).", servos[sh->slot].pin);
  }
  sh->slot = -1;
}

static int lua_servo_detach(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  release_servo_slot(sh);
  return push_success_result(L);
}

// Detaches all servos (= servo.detachAll()). Returns the number of servos released.
static int detachAllServos()
{
  int released = 0;
  for (int i = 0; i < MAX_SERVOS; i++)
  {
    if (servos[i].active)
    {
      digitalWrite(servos[i].pin, LOW);
      pinMode(servos[i].pin, INPUT);
      servos[i].active = false;
      released++;
    }
  }
  return released;
}

void stopServo(void)
{
  int released = detachAllServos();
  if (released > 0)
    TRACE(TL_INFO, "All servos detached (%d released).", released);
}

static int lua_servo_detachAll(lua_State *L)
{
  int released = detachAllServos();
  TRACE(TL_INFO, "All servos detached (%d released).", released);
  return push_success_result(L);
}

static int lua_servo_attached(lua_State *L)
{
  LuaServoHandle *sh = check_servo_handle(L, 1);
  bool attached = (sh->slot >= 0 && servos[sh->slot].active);

  lua_pushboolean(L, true);
  lua_pushboolean(L, attached);
  return 2;
}

static int lua_servo_gc(lua_State *L)
{
  LuaServoHandle *sh = (LuaServoHandle *)luaL_checkudata(L, 1, ECBSPEED_SERVO_HANDLE);
  if (sh)
    release_servo_slot(sh);
  return 0;
}

static int lua_servo_tostring(lua_State *L)
{
  LuaServoHandle *sh = (LuaServoHandle *)luaL_checkudata(L, 1, ECBSPEED_SERVO_HANDLE);
  if (sh && sh->slot >= 0 && servos[sh->slot].active)
    lua_pushfstring(L, "servo (pin=%d, us=%d)", servos[sh->slot].pin, (int)servos[sh->slot].pulse_us);
  else
    lua_pushstring(L, "servo (detached)");
  return 1;
}

// ---- `servo` module ----

static int lua_servo_new(lua_State *L)
{
  int pin = (int)luaL_checkinteger(L, 1);
  int min_us = (int)luaL_optinteger(L, 2, SERVO_DEFAULT_MIN_US);
  int max_us = (int)luaL_optinteger(L, 3, SERVO_DEFAULT_MAX_US);

  if (min_us <= 0 || max_us <= min_us)
    return push_error_result(L, "servo.new requires 0 < min_us < max_us");

  int slot = -1;
  for (int i = 0; i < MAX_SERVOS; i++)
  {
    if (!servos[i].active)
    {
      slot = i;
      break;
    }
  }

  if (slot == -1)
    return push_error_result(L, "Maximum number of servos reached");

  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);

  servos[slot].pin = pin;
  servos[slot].min_us = (uint16_t)min_us;
  servos[slot].max_us = (uint16_t)max_us;
  servos[slot].pulse_us = (uint16_t)((min_us + max_us) / 2); // neutral position at startup
  servos[slot].cycle_start_us = micros();
  servos[slot].pin_state = false;
  servos[slot].active = true;
  TRACE(TL_INFO, "Servo attached on pin %d (slot %d, %d-%d us).", pin, slot, min_us, max_us);

  LuaServoHandle *sh = (LuaServoHandle *)lua_newuserdata(L, sizeof(LuaServoHandle));
  sh->slot = slot;

  luaL_getmetatable(L, ECBSPEED_SERVO_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

// clang-format off
static const luaL_Reg servo_methods[] = {
    {"write",             lua_servo_write},
    {"writeMicroseconds", lua_servo_writeMicroseconds},
    {"read",              lua_servo_read},
    {"readMicroseconds",  lua_servo_readMicroseconds},
    {"detach",            lua_servo_detach},
    {"attached",          lua_servo_attached},
    {"__gc",              lua_servo_gc},
    {"__tostring",        lua_servo_tostring},
    {NULL, NULL}
};

static const luaL_Reg servo_module[] = {
    {"new",                lua_servo_new},
    {"detachAll",          lua_servo_detachAll},
    {"write",              lua_servo_write},
    {"writeMicroseconds",  lua_servo_writeMicroseconds},
    {"read",               lua_servo_read},
    {"readMicroseconds",   lua_servo_readMicroseconds},
    {"detach",             lua_servo_detach},
    {"attached",           lua_servo_attached},
    {NULL, NULL}
};
// clang-format on

void luaRegisterServo(lua_State *L)
{
  for (int i = 0; i < MAX_SERVOS; i++)
    servos[i].active = false;

  luaL_newmetatable(L, ECBSPEED_SERVO_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, servo_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, servo_module);
  lua_setglobal(L, "servo");
}

bool processServo(void)
{
  bool active = false;
  uint32_t now = micros();

  for (int i = 0; i < MAX_SERVOS; i++)
  {
    if (!servos[i].active)
      continue;

    active = true;
    uint32_t elapsed = now - servos[i].cycle_start_us; // unsigned subtraction: robust to micros() wrap

    if (elapsed >= SERVO_PERIOD_US)
    {
      // New 20 ms cycle: start the pulse
      servos[i].cycle_start_us = now;
      digitalWrite(servos[i].pin, HIGH);
      servos[i].pin_state = true;
    }
    else if (servos[i].pin_state && elapsed >= servos[i].pulse_us)
    {
      // Pulse width elapsed: bring the pin low
      digitalWrite(servos[i].pin, LOW);
      servos[i].pin_state = false;
    }
  }
  return active;
}