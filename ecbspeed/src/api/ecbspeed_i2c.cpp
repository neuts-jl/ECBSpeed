#include "ecbspeed_i2c.h"
#include <cstring>

const char *i2c_help_text =
    "i2c        : Hardware I2C Driver Manager\r\n"
    "i2c.begin({[sda], [scl], [bus_num], [freq]})\r\n"
    "i2c.end()\r\n"
    "i2c.setClock(freq)\r\n"
    "i2c.beginTransmission(address)\r\n"
    "i2c.write(data)\r\n"
    "i2c.endTransmission([stop])\r\n"
    "i2c.requestFrom(address, quantity, [stop])\r\n"
    "i2c.available()\r\n"
    "i2c.read()\r\n"
    "i2c.readBytes(count)\r\n"
    "i2c.scan()";

TwoWire *i2c_bus = nullptr;

#define CHECK_I2C() \
  if (!i2c_bus)     \
  return push_error_result(L, "I2C bus not initialized. Call i2c.begin({...}) first.")

static bool i2c_bus_owned = false; // true only if i2c_bus was allocated with 'new' (ESP32)

static int lua_i2c_begin(lua_State *L)
{
  int sda = -1, scl = -1;
  int bus_num = 0;
  uint32_t freq = 0; // 0 => platform default frequency (usually 100 kHz)

  if (lua_istable(L, 1))
  {
    auto get_opt = [L](const char *key, int def_val)
    {
      lua_getfield(L, 1, key);
      int val = lua_isnil(L, -1) ? def_val : lua_tointeger(L, -1);
      lua_pop(L, 1);
      return val;
    };

    sda = get_opt("sda", -1);
    scl = get_opt("scl", -1);
    bus_num = get_opt("bus_num", 0);
    freq = (uint32_t)get_opt("freq", 0);
  }

  if (i2c_bus != nullptr)
  {
    if (i2c_bus_owned)
      delete i2c_bus;
    i2c_bus = nullptr;
    i2c_bus_owned = false;
  }

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  // Pico / Pico W / Pico 2 W: only 2 hardware I2C buses, already instantiated (Wire / Wire1). bus_num == 1
  // selects Wire1, anything else Wire (bus 0). setSDA/setSCL must be called before begin().
  TwoWire *rp_i2c = (bus_num == 1) ? &Wire1 : &Wire;

  if (sda >= 0)
    rp_i2c->setSDA(sda);
  if (scl >= 0)
    rp_i2c->setSCL(scl);

  rp_i2c->begin();
  if (freq > 0)
    rp_i2c->setClock(freq);

  i2c_bus = rp_i2c;
  i2c_bus_owned = false;
#else
  // ESP32: TwoWire(bus_num) gives up to 2 independent hardware I2C controllers (0 and 1).
  i2c_bus = new TwoWire(bus_num);
  if (!i2c_bus)
  {
    return push_error_result(L, "Failed to allocate I2C instance");
  }
  i2c_bus_owned = true;

  bool ok;
  if (sda >= 0 && scl >= 0)
    ok = i2c_bus->begin(sda, scl, freq); // freq == 0 -> core default
  else
    ok = i2c_bus->begin();

  if (freq > 0 && !(sda >= 0 && scl >= 0))
    i2c_bus->setClock(freq);

  if (!ok)
  {
    delete i2c_bus;
    i2c_bus = nullptr;
    i2c_bus_owned = false;
    return push_error_result(L, "Failed to initialize I2C bus");
  }
#endif

  return push_success_result(L);
}

static int lua_i2c_end(lua_State *L)
{
  if (i2c_bus)
  {
    i2c_bus->end();
    if (i2c_bus_owned)
      delete i2c_bus;
    i2c_bus = nullptr;
    i2c_bus_owned = false;
  }
  return push_success_result(L);
}

static int lua_i2c_setClock(lua_State *L)
{
  CHECK_I2C();
  uint32_t freq = (uint32_t)luaL_checkinteger(L, 1);
  i2c_bus->setClock(freq);
  return push_success_result(L);
}

static int lua_i2c_beginTransmission(lua_State *L)
{
  CHECK_I2C();
  uint8_t address = (uint8_t)luaL_checkinteger(L, 1);
  i2c_bus->beginTransmission(address);
  return push_success_result(L);
}

// -------------------------------------------------------------------
// LUA API: DATA TRANSFER
// -------------------------------------------------------------------

static int lua_i2c_write(lua_State *L)
{
  CHECK_I2C();
  size_t written = 0;

  // Accepts an integer (one byte) or a binary-safe string (several bytes), like spi.transfer / spi.transferBytes.
  if (lua_type(L, 1) == LUA_TSTRING)
  {
    size_t len = 0;
    const char *buf = luaL_checklstring(L, 1, &len);
    written = i2c_bus->write((const uint8_t *)buf, len);
  }
  else
  {
    uint8_t data = (uint8_t)luaL_checkinteger(L, 1);
    written = i2c_bus->write(data);
  }

  lua_pushboolean(L, true);
  lua_pushinteger(L, (lua_Integer)written);
  return 2;
}

static int lua_i2c_endTransmission(lua_State *L)
{
  CHECK_I2C();
  bool stop = lua_isnoneornil(L, 1) ? true : (lua_toboolean(L, 1) != 0);
  uint8_t err = i2c_bus->endTransmission(stop);

  // err: 0 = success, 1 = data too long for the buffer, 2 = NACK on address, 3 = NACK on data, 4 = other, 5 = timeout.
  lua_pushboolean(L, true);
  lua_pushinteger(L, err);
  return 2;
}

static int lua_i2c_requestFrom(lua_State *L)
{
  CHECK_I2C();
  uint8_t address = (uint8_t)luaL_checkinteger(L, 1);
  size_t quantity = (size_t)luaL_checkinteger(L, 2);
  bool stop = lua_isnoneornil(L, 3) ? true : (lua_toboolean(L, 3) != 0);

  size_t received = i2c_bus->requestFrom((uint16_t)address, quantity, stop);

  lua_pushboolean(L, true);
  lua_pushinteger(L, (lua_Integer)received);
  return 2;
}

static int lua_i2c_available(lua_State *L)
{
  CHECK_I2C();
  int n = i2c_bus->available();

  lua_pushboolean(L, true);
  lua_pushinteger(L, n);
  return 2;
}

static int lua_i2c_read(lua_State *L)
{
  CHECK_I2C();
  if (i2c_bus->available() <= 0)
    return push_error_result(L, "No data available to read");

  int b = i2c_bus->read();

  lua_pushboolean(L, true);
  lua_pushinteger(L, b);
  return 2;
}

static int lua_i2c_readBytes(lua_State *L)
{
  CHECK_I2C();
  lua_Integer count = luaL_checkinteger(L, 1);
  if (count <= 0)
  {
    lua_pushboolean(L, true);
    lua_pushstring(L, "");
    return 2;
  }

  // Buffer owned by Lua (userdata, released by the GC): no leak if a push below raises "not enough memory"
  uint8_t *buf = (uint8_t *)lua_newuserdatauv(L, (size_t)count, 0);

  lua_Integer n = 0;
  while (n < count && i2c_bus->available())
  {
    buf[n++] = (uint8_t)i2c_bus->read();
  }

  lua_pushboolean(L, true);
  lua_pushlstring(L, (const char *)buf, (size_t)n);
  return 2;
}

static int lua_i2c_scan(lua_State *L)
{
  CHECK_I2C();

  lua_pushboolean(L, true);
  lua_newtable(L);
  int idx = 1;

  // Scans standard 7-bit addresses (1-126); 0 and 127 are reserved (general call / broadcast).
  for (uint8_t addr = 1; addr < 127; addr++)
  {
    i2c_bus->beginTransmission(addr);
    uint8_t err = i2c_bus->endTransmission();
    if (err == 0)
    {
      lua_pushinteger(L, addr);
      lua_rawseti(L, -2, idx++);
    }
  }

  return 2;
}

// clang-format off
static const luaL_Reg i2c_lib[] =
{
    {"begin",            lua_i2c_begin},
    {"end",              lua_i2c_end},
    {"setClock",         lua_i2c_setClock},
    {"beginTransmission",lua_i2c_beginTransmission},
    {"write",            lua_i2c_write},
    {"endTransmission",  lua_i2c_endTransmission},
    {"requestFrom",      lua_i2c_requestFrom},
    {"available",        lua_i2c_available},
    {"read",             lua_i2c_read},
    {"readBytes",        lua_i2c_readBytes},
    {"scan",             lua_i2c_scan},
    {NULL, NULL}
};
// clang-format on

void luaRegisterI2c(lua_State *L)
{
  luaL_newlib(L, i2c_lib);
  lua_setglobal(L, "i2c");
}
