#include "ecbspeed_dht.h"
#include <cstring>
#include <Wire.h> // I2C (DHT20 / AHTxx)
#include "../lib/ecb_platform.h" // ECB_RP2 + ecb_rp2_pin_ok() / ecb_rp2_i2c_bus()

const char *dht_help_text =
    "dht        : DHTxx temperature/humidity sensor module (1-Wire & I2C)\r\n"
    "obj = dht.new(pin_or_sda, type, [scl])          : Creates a sensor object (scl is required for I2C types)\r\n"
    "dht.read(obj, [fahrenheit], [force])            : Reads temperature and humidity together\r\n"
    "dht.readTemperature(obj, [fahrenheit], [force]) : Reads temperature only\r\n"
    "dht.readHumidity(obj, [force])                  : Reads humidity only\r\n"
    "dht.close(obj)                                  : Releases the sensor resource\r\n"
    "1-Wire types:\r\n"
    "  dht.DHT11\r\n"
    "  dht.DHT22\r\n"
    "  dht.DHT21\r\n"
    "  dht.AM2301\r\n"
    "  dht.AM2302\r\n"
    "  dht.AM2305\r\n"
    "  dht.AM2306\r\n"
    "  dht.AM2320\r\n"
    "I2C types:\r\n"
    "  dht.DHT20\r\n"
    "  dht.AHT10\r\n"
    "  dht.AHT20\r\n"
    "  dht.AHT21";

#define MAX_DHT 8

#define DHT_TYPE_1WIRE_11 11
#define DHT_TYPE_1WIRE_22 22
#define DHT_TYPE_I2C_20   20

#define DHT11_MIN_INTERVAL_MS 1000UL
#define DHT22_MIN_INTERVAL_MS 2000UL
#define DHT20_MIN_INTERVAL_MS 1000UL

#define DHT20_I2C_ADDR 0x38

typedef struct
{
  int pin;       // GPIO (1-Wire) or SDA (I2C)
  int scl_pin;   // SCL (I2C only, -1 for 1-Wire)
  uint8_t type;  // 11, 22 or 20
  bool is_i2c;
  TwoWire *wire; // I2C bus (Wire or Wire1 on Pico), nullptr for 1-Wire
  bool active;

  bool last_ok;
  float last_temp_c;
  float last_humidity;
  uint32_t last_read_ms;
} DhtBinding;

static DhtBinding dht_slots[MAX_DHT];

typedef struct
{
  int slot;
} LuaDhtHandle;

static LuaDhtHandle *check_dht_handle(lua_State *L, int arg)
{
  LuaDhtHandle *dh = (LuaDhtHandle *)luaL_checkudata(L, arg, ECBSPEED_DHT_HANDLE);
  if (!dh)
  {
    luaL_error(L, "invalid dht object");
    return nullptr;
  }
  return dh;
}

#define CHECK_DHT_ACTIVE(dh)                           \
  if ((dh)->slot < 0 || !dht_slots[(dh)->slot].active) \
  return push_error_result(L, "dht object closed. Call dht.new(...) again.")

static bool dht_read_raw_1wire(DhtBinding *dh, uint8_t data[5])
{
  pinMode(dh->pin, OUTPUT);
  digitalWrite(dh->pin, LOW);
  delay(dh->type == DHT_TYPE_1WIRE_11 ? 18 : 2);
  digitalWrite(dh->pin, HIGH);
  delayMicroseconds(dh->type == DHT_TYPE_1WIRE_11 ? 30 : 40);
  pinMode(dh->pin, INPUT_PULLUP);

  if (pulseIn(dh->pin, LOW, 1000) == 0)
    return false;
  if (pulseIn(dh->pin, HIGH, 1000) == 0)
    return false;

  memset(data, 0, 5);
  for (int i = 0; i < 40; i++)
  {
    unsigned long lo = pulseIn(dh->pin, LOW, 1000);
    if (lo == 0)
      return false;
    unsigned long hi = pulseIn(dh->pin, HIGH, 1000);
    if (hi == 0)
      return false;

    data[i / 8] <<= 1;
    if (hi > lo)
      data[i / 8] |= 1;
  }

  uint8_t checksum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
  return checksum == data[4];
}

static void dht_decode_1wire(uint8_t type, const uint8_t data[5], float *humidity, float *temperature)
{
  if (type == DHT_TYPE_1WIRE_11)
  {
    *humidity = data[0] + data[1] * 0.1f;
    float t = data[2] + (data[3] & 0x0f) * 0.1f;
    if (data[2] & 0x80)
      t = -((data[2] & 0x7f) + (data[3] & 0x0f) * 0.1f);
    *temperature = t;
  }
  else
  {
    *humidity = ((data[0] << 8) | data[1]) * 0.1f;
    int16_t raw_temp = ((data[2] & 0x7f) << 8) | data[3];
    *temperature = raw_temp * 0.1f;
    if (data[2] & 0x80)
      *temperature = -(*temperature);
  }
}

// Starts the I2C bus on the given pins (Pico: Wire or Wire1 by pins; setSDA/setSCL before begin()).
static bool dht_begin_bus(DhtBinding *dh, const char **err)
{
#if defined(ECB_RP2)
  int bus = ecb_rp2_i2c_bus(dh->pin, dh->scl_pin);
  if (bus < 0)
  {
    *err = "invalid I2C pins (SDA/SCL must belong to the same I2C bus, GP23-25 are reserved)";
    return false;
  }
  dh->wire = (bus == 1) ? &Wire1 : &Wire;
  dh->wire->end(); // setSDA/setSCL only apply before begin()
  dh->wire->setSDA(dh->pin);
  dh->wire->setSCL(dh->scl_pin);
  dh->wire->begin();
  dh->wire->setClock(400000);
#else
  dh->wire = &Wire;
  if (!dh->wire->begin(dh->pin, dh->scl_pin, 400000))
  {
    *err = "I2C bus initialization failed";
    return false;
  }
#endif
  return true;
}

static bool dht20_init_i2c(DhtBinding *dh, const char **err)
{
  *err = "DHT20/AHTxx I2C initialization failed";
  if (!dht_begin_bus(dh, err))
    return false;

  TwoWire *w = dh->wire;
  delay(100); // sensor needs ~100 ms after power-up

  w->beginTransmission(DHT20_I2C_ADDR);
  w->write((uint8_t)0x71); // read status register
  if (w->endTransmission() != 0)
  {
    *err = "DHT20/AHTxx I2C sensor not found at address 0x38 (check wiring and pull-ups)";
    return false;
  }

  if (w->requestFrom((uint16_t)DHT20_I2C_ADDR, (size_t)1, true) < 1 || w->available() < 1)
    return false;

  uint8_t status = (uint8_t)w->read();
  if ((status & 0x18) != 0x18)
  {
    // Uncalibrated sensor: init sequence of registers 0x1B/0x1C/0x1E
    static const uint8_t regs[3] = {0x1B, 0x1C, 0x1E};
    for (int i = 0; i < 3; i++)
    {
      w->beginTransmission(DHT20_I2C_ADDR);
      w->write(regs[i]);
      w->write((uint8_t)0x00);
      w->write((uint8_t)0x00);
      w->endTransmission();
    }
    delay(10);
  }
  return true;
}

static bool dht_read_raw_i2c(DhtBinding *dh, float *humidity, float *temperature)
{
  TwoWire *w = dh->wire;
  if (!w)
    return false;

  w->beginTransmission(DHT20_I2C_ADDR);
  w->write((uint8_t)0xAC); // measure command
  w->write((uint8_t)0x33);
  w->write((uint8_t)0x00);
  if (w->endTransmission() != 0)
    return false;

  delay(80); // measurement time (datasheet: >= 80 ms)

  if (w->requestFrom((uint16_t)DHT20_I2C_ADDR, (size_t)7, true) < 7 || w->available() < 7)
    return false;

  uint8_t data[7];
  for (int i = 0; i < 7; i++)
    data[i] = (uint8_t)w->read();

  if ((data[0] & 0x80) != 0) // "busy" bit: measurement not finished
    return false;

  uint32_t raw_hum = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
  uint32_t raw_temp = (((uint32_t)data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];

  *humidity = ((float)raw_hum / 1048576.0f) * 100.0f;
  *temperature = ((float)raw_temp / 1048576.0f) * 200.0f - 50.0f;

  return true;
}

static bool dht_ensure_fresh(DhtBinding *dh, bool force)
{
  uint32_t now = millis();
  uint32_t min_interval = DHT22_MIN_INTERVAL_MS;
  if (dh->type == DHT_TYPE_1WIRE_11)
    min_interval = DHT11_MIN_INTERVAL_MS;
  else if (dh->type == DHT_TYPE_I2C_20)
    min_interval = DHT20_MIN_INTERVAL_MS;

  if (!force && dh->last_read_ms != 0 && (now - dh->last_read_ms) < min_interval)
    return dh->last_ok;

  bool ok = false;
  if (dh->is_i2c)
  {
    ok = dht_read_raw_i2c(dh, &dh->last_humidity, &dh->last_temp_c);
  }
  else
  {
    uint8_t data[5];
    ok = dht_read_raw_1wire(dh, data);
    if (ok)
      dht_decode_1wire(dh->type, data, &dh->last_humidity, &dh->last_temp_c);
  }

  dh->last_read_ms = now;
  dh->last_ok = ok;
  return ok;
}

static int lua_dht_read(lua_State *L)
{
  LuaDhtHandle *dh_h = check_dht_handle(L, 1);
  CHECK_DHT_ACTIVE(dh_h);
  bool fahrenheit = lua_isboolean(L, 2) ? lua_toboolean(L, 2) : false;
  bool force = lua_isboolean(L, 3) ? lua_toboolean(L, 3) : false;

  DhtBinding *dh = &dht_slots[dh_h->slot];
  if (!dht_ensure_fresh(dh, force))
  {
    return push_error_result(L, "DHT read failed (timeout or checksum)");
  }

  float t = dh->last_temp_c;
  if (fahrenheit)
    t = t * 9.0f / 5.0f + 32.0f;

  lua_pushboolean(L, true);
  lua_pushnumber(L, t);
  lua_pushnumber(L, dh->last_humidity);
  return 3;
}

static int lua_dht_readTemperature(lua_State *L)
{
  LuaDhtHandle *dh_h = check_dht_handle(L, 1);
  CHECK_DHT_ACTIVE(dh_h);
  bool fahrenheit = lua_isboolean(L, 2) ? lua_toboolean(L, 2) : false;
  bool force = lua_isboolean(L, 3) ? lua_toboolean(L, 3) : false;

  DhtBinding *dh = &dht_slots[dh_h->slot];
  if (!dht_ensure_fresh(dh, force))
  {
    return push_error_result(L, "DHT read failed (timeout or checksum)");
  }

  float t = dh->last_temp_c;
  if (fahrenheit)
    t = t * 9.0f / 5.0f + 32.0f;

  lua_pushboolean(L, true);
  lua_pushnumber(L, t);
  return 2;
}

static int lua_dht_readHumidity(lua_State *L)
{
  LuaDhtHandle *dh_h = check_dht_handle(L, 1);
  CHECK_DHT_ACTIVE(dh_h);
  bool force = lua_isboolean(L, 2) ? lua_toboolean(L, 2) : false;

  DhtBinding *dh = &dht_slots[dh_h->slot];
  if (!dht_ensure_fresh(dh, force))
  {
    return push_error_result(L, "DHT read failed (timeout or checksum)");
  }

  lua_pushboolean(L, true);
  lua_pushnumber(L, dh->last_humidity);
  return 2;
}

static void release_dht_slot(LuaDhtHandle *dh_h)
{
  if (dh_h->slot >= 0 && dht_slots[dh_h->slot].active)
  {
    if (!dht_slots[dh_h->slot].is_i2c)
      pinMode(dht_slots[dh_h->slot].pin, INPUT);
    dht_slots[dh_h->slot].active = false;
  }
  dh_h->slot = -1;
}

static int lua_dht_close(lua_State *L)
{
  LuaDhtHandle *dh_h = check_dht_handle(L, 1);
  release_dht_slot(dh_h);
  return push_success_result(L);
}

static int lua_dht_gc(lua_State *L)
{
  LuaDhtHandle *dh_h = (LuaDhtHandle *)luaL_checkudata(L, 1, ECBSPEED_DHT_HANDLE);
  if (dh_h)
    release_dht_slot(dh_h);
  return 0;
}

static int lua_dht_tostring(lua_State *L)
{
  LuaDhtHandle *dh_h = (LuaDhtHandle *)luaL_checkudata(L, 1, ECBSPEED_DHT_HANDLE);
  if (dh_h && dh_h->slot >= 0 && dht_slots[dh_h->slot].active)
  {
    DhtBinding *dh = &dht_slots[dh_h->slot];
    if (dh->is_i2c)
      lua_pushfstring(L, "dht (I2C, sda=%d, scl=%d, type=DHT20/AHTxx)", dh->pin, dh->scl_pin);
    else
      lua_pushfstring(L, "dht (1-Wire, pin=%d, type=DHT%d)", dh->pin, (int)dh->type);
  }
  else
  {
    lua_pushstring(L, "dht (closed)");
  }
  return 1;
}

// dht.new(pin_or_sda, type, [scl])

static int lua_dht_new(lua_State *L)
{
  int pin_or_sda = (int)luaL_checkinteger(L, 1);
  int type = (int)luaL_checkinteger(L, 2);
  int scl = lua_isnoneornil(L, 3) ? -1 : (int)luaL_checkinteger(L, 3);

  if (type != DHT_TYPE_1WIRE_11 && type != DHT_TYPE_1WIRE_22 && type != DHT_TYPE_I2C_20)
  {
    return push_error_result(L, "Invalid sensor type specified");
  }

  bool is_i2c = (type == DHT_TYPE_I2C_20);
  if (is_i2c && (pin_or_sda < 0 || scl < 0))
    return push_error_result(L, "I2C sensors require both SDA and SCL: dht.new(sda, type, scl)");
  if (!is_i2c && pin_or_sda < 0)
    return push_error_result(L, "invalid pin");
#if defined(ECB_RP2)
  if (!is_i2c && !ecb_rp2_pin_ok(pin_or_sda))
    return push_error_result(L, "invalid pin (GP23-25 are reserved for the Wi-Fi chip)");
#endif

  int slot = -1;
  for (int i = 0; i < MAX_DHT; i++)
  {
    if (!dht_slots[i].active)
    {
      slot = i;
      break;
    }
  }

  if (slot == -1)
  {
    return push_error_result(L, "Maximum number of DHT objects reached");
  }

  dht_slots[slot].pin = pin_or_sda;
  dht_slots[slot].scl_pin = scl;
  dht_slots[slot].type = (uint8_t)type;
  dht_slots[slot].is_i2c = is_i2c;
  dht_slots[slot].wire = nullptr;
  dht_slots[slot].active = true;
  dht_slots[slot].last_ok = false;
  dht_slots[slot].last_temp_c = 0.0f;
  dht_slots[slot].last_humidity = 0.0f;
  dht_slots[slot].last_read_ms = 0;

  if (dht_slots[slot].is_i2c)
  {
    const char *err = "DHT20/AHTxx I2C initialization failed";
    if (!dht20_init_i2c(&dht_slots[slot], &err))
    {
      dht_slots[slot].active = false;
      return push_error_result(L, err);
    }
  }
  else
  {
    pinMode(pin_or_sda, INPUT_PULLUP);
  }

  LuaDhtHandle *dh_h = (LuaDhtHandle *)lua_newuserdata(L, sizeof(LuaDhtHandle));
  dh_h->slot = slot;

  luaL_getmetatable(L, ECBSPEED_DHT_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

// clang-format off
static const luaL_Reg dht_methods[] = {
    {"read",            lua_dht_read},
    {"readTemperature", lua_dht_readTemperature},
    {"readHumidity",    lua_dht_readHumidity},
    {"close",           lua_dht_close},
    {"__gc",            lua_dht_gc},
    {"__tostring",      lua_dht_tostring},
    {NULL, NULL}};

static const luaL_Reg dht_module[] = {
    {"new",             lua_dht_new},
    {"read",            lua_dht_read},
    {"readTemperature", lua_dht_readTemperature},
    {"readHumidity",    lua_dht_readHumidity},
    {"close",           lua_dht_close},
    {NULL, NULL}};

// clang-format on

void luaRegisterDht(lua_State *L)
{
  for (int i = 0; i < MAX_DHT; i++)
    dht_slots[i].active = false;

  luaL_newmetatable(L, ECBSPEED_DHT_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, dht_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, dht_module);

  lua_pushinteger(L, DHT_TYPE_1WIRE_11);
  lua_setfield(L, -2, "DHT11");

  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "DHT22");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "DHT21");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "AM2301");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "AM2302");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "AM2305");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "AM2306");
  lua_pushinteger(L, DHT_TYPE_1WIRE_22);
  lua_setfield(L, -2, "AM2320");

  lua_pushinteger(L, DHT_TYPE_I2C_20);
  lua_setfield(L, -2, "DHT20");
  lua_pushinteger(L, DHT_TYPE_I2C_20);
  lua_setfield(L, -2, "AHT10");
  lua_pushinteger(L, DHT_TYPE_I2C_20);
  lua_setfield(L, -2, "AHT20");
  lua_pushinteger(L, DHT_TYPE_I2C_20);
  lua_setfield(L, -2, "AHT21");

  lua_setglobal(L, "dht");
}