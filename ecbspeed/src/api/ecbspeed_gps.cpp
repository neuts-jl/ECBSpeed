#include "ecbspeed_gps.h"
#include <TinyGPS++.h>

const char *gps_help_text =
    "gps        : Hardware GPS module driver (NMEA)\r\n"
    "gps.setup(rx_pin, tx_pin, [baud=9600], [uart_nr=2]) : Initialize GPS UART\r\n"
    "gps.onData(callback)       : Register event callback called on valid GPS NMEA sentence\r\n"
    "gps.read()                 : Return table {lat, lng, alt, speed, course, sats, hdop, valid}\r\n"
    "gps.getFix()               : Return true if location is valid\r\n"
    "gps.close()                : Stop GPS UART interface\r\n"
    "\r\n"
    "Example:\r\n"
    "  gps.setup(16, 17, 9600)\r\n"
    "  gps.onData(function(datas)\r\n"
    "    if datas.valid then\r\n"
    "      print(string.format('Lat: %.6f, Lng: %.6f, Speed: %.1f km/h',\r\n"
    "         datas.lat, datas.lng, datas.speed))\r\n"
    "    end\r\n"
    "  end)\r\n";

static TinyGPSPlus tinyGps;
static HardwareSerial *gpsSerial = nullptr;
static bool gpsInitialized = false;
static int gpsCbRef = LUA_NOREF;

static void push_gps_data_table(lua_State *L)
{
  lua_newtable(L);

  bool isValid = tinyGps.location.isValid();
  lua_pushboolean(L, isValid);
  lua_setfield(L, -2, "valid");

  lua_pushnumber(L, isValid ? tinyGps.location.lat() : 0.0);
  lua_setfield(L, -2, "lat");

  lua_pushnumber(L, isValid ? tinyGps.location.lng() : 0.0);
  lua_setfield(L, -2, "lng");

  lua_pushnumber(L, tinyGps.altitude.isValid() ? tinyGps.altitude.meters() : 0.0);
  lua_setfield(L, -2, "alt");

  lua_pushnumber(L, tinyGps.speed.isValid() ? tinyGps.speed.kmph() : 0.0);
  lua_setfield(L, -2, "speed");

  lua_pushnumber(L, tinyGps.course.isValid() ? tinyGps.course.deg() : 0.0);
  lua_setfield(L, -2, "course");

  lua_pushinteger(L, tinyGps.satellites.isValid() ? tinyGps.satellites.value() : 0);
  lua_setfield(L, -2, "sats");

  lua_pushnumber(L, tinyGps.hdop.isValid() ? tinyGps.hdop.hdop() : 99.9);
  lua_setfield(L, -2, "hdop");
}

static int lua_gps_on_data(lua_State *L)
{
  if (lua_isfunction(L, 1))
  {
    if (gpsCbRef != LUA_NOREF)
      luaL_unref(L, LUA_REGISTRYINDEX, gpsCbRef);
    lua_pushvalue(L, 1);
    gpsCbRef = luaL_ref(L, LUA_REGISTRYINDEX);
  }
  else if (lua_isnil(L, 1))
  {
    if (gpsCbRef != LUA_NOREF)
    {
      luaL_unref(L, LUA_REGISTRYINDEX, gpsCbRef);
      gpsCbRef = LUA_NOREF;
    }
  }
  return push_success_result(L);
}

static int lua_gps_setup(lua_State *L)
{
  int rxPin = (int)luaL_checkinteger(L, 1);
  int txPin = (int)luaL_checkinteger(L, 2);
  uint32_t baud = (uint32_t)luaL_optinteger(L, 3, 9600);
  int uartNr = (int)luaL_optinteger(L, 4, 2);

  if (gpsSerial != nullptr)
  {
    gpsSerial->end();
#if defined(ARDUINO_ARCH_ESP32)
    delete gpsSerial;
#endif
    gpsSerial = nullptr;
  }

#if defined(ARDUINO_ARCH_ESP32)
  gpsSerial = new HardwareSerial(uartNr);
  gpsSerial->begin(baud, SERIAL_8N1, rxPin, txPin);
#elif defined(ARDUINO_ARCH_RP2040)
#if defined(ARDUINO_ARCH_MBED)
  // Core Mbed RP2040
  if (uartNr == 1)
    gpsSerial = &Serial1;
  else
    gpsSerial = &Serial2;
  gpsSerial->begin(baud);
#else
  // Core Earle Philhower RP2040 (pico:pico)
  if (uartNr == 1)
  {
    Serial1.setRX(rxPin);
    Serial1.setTX(txPin);
    gpsSerial = &Serial1;
  }
  else
  {
    Serial2.setRX(rxPin);
    Serial2.setTX(txPin);
    gpsSerial = &Serial2;
  }
  gpsSerial->begin(baud);
#endif
#else
  // Generic Arduino fallback
  if (uartNr == 1)
    gpsSerial = &Serial1;
  else
    gpsSerial = &Serial2;
  gpsSerial->begin(baud);
#endif

  gpsInitialized = true;
  return push_success_result(L);
}

static int lua_gps_read(lua_State *L)
{
  if (!gpsInitialized || gpsSerial == nullptr)
    return push_error_result(L, "GPS not initialized");
  push_gps_data_table(L);
  return 1;
}

static int lua_gps_get_fix(lua_State *L)
{
  lua_pushboolean(L, gpsInitialized && tinyGps.location.isValid());
  return 1;
}

void stopGps(void)
{
  if (gpsCbRef != LUA_NOREF)
  {
    lua_State *L_global = get_global_lua_state();
    if (L_global)
      luaL_unref(L_global, LUA_REGISTRYINDEX, gpsCbRef);
    gpsCbRef = LUA_NOREF;
  }
  if (gpsSerial != nullptr)
  {
    gpsSerial->end();
#if defined(ARDUINO_ARCH_ESP32)
    delete gpsSerial;
#endif
    gpsSerial = nullptr;
  }
  gpsInitialized = false;
}

static int lua_gps_close(lua_State *L)
{
  stopGps();
  return push_success_result(L);
}

bool processGps(void)
{
  if (!gpsInitialized || gpsSerial == nullptr)
    return false;
 
  bool newData = false;
  while (gpsSerial->available() > 0)
  {
    char c = gpsSerial->read();
    if (tinyGps.encode(c))
      newData = true;
  }

  if (newData && gpsCbRef != LUA_NOREF)
  {
    lua_State *L = get_global_lua_state();
    if (L != nullptr)
    {
      lua_rawgeti(L, LUA_REGISTRYINDEX, gpsCbRef);
      push_gps_data_table(L);
      callLuaFunction(L, 1, 0);
    }
  }

  return true;
}

// clang-format off
static const luaL_Reg gps_lib[] = 
{
    {"setup",   lua_gps_setup},
    {"onData",  lua_gps_on_data},
    {"read",    lua_gps_read},
    {"getFix",  lua_gps_get_fix},
    {"close",   lua_gps_close},
    {NULL, NULL}
};
// clang-format on

void luaRegisterGps(lua_State *L)
{
  gpsCbRef = LUA_NOREF;
  luaL_newlib(L, gps_lib);
  lua_setglobal(L, "gps");
}