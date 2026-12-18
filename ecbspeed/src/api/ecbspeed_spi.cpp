#include "ecbspeed_spi.h"
#include <cstring>

const char *spi_help_text =
    "spi        : Hardware SPI Driver Manager\r\n"
    "spi.begin({[sclk], [miso], [mosi], [ss], [bus_num]})\r\n"
    "spi.end()\r\n"
    "spi.beginTransaction([freq], [bitOrder], [dataMode])\r\n"
    "spi.endTransaction()\r\n"
    "spi.transfer(data)\r\n"
    "spi.transfer16(data)\r\n"
    "spi.transfer32(data)\r\n"
    "spi.transferBytes(write_bytes, read_count)";

SPIClass *spi_bus = nullptr;

#define CHECK_SPI() \
  if (!spi_bus)     \
  return push_error_result(L, "SPI bus not initialized. Call spi.begin({...}) first.")

static bool spi_bus_owned = false; // true only if spi_bus was allocated with 'new' (ESP32)

static int lua_spi_begin(lua_State *L)
{
  int sclk = -1, miso = -1, mosi = -1, ss = -1;
#if defined(ARDUINO_ARCH_ESP32)
  int bus_num = HSPI;
#else
  int bus_num = 0;
#endif

  if (lua_istable(L, 1))
  {
    auto get_opt = [L](const char *key, int def_val)
    {
      lua_getfield(L, 1, key);
      int val = lua_isnil(L, -1) ? def_val : lua_tointeger(L, -1);
      lua_pop(L, 1);
      return val;
    };

    sclk = get_opt("sclk", -1);
    miso = get_opt("miso", -1);
    mosi = get_opt("mosi", -1);
    ss = get_opt("ss", -1);
#if defined(ARDUINO_ARCH_ESP32)
    bus_num = get_opt("bus_num", HSPI);
#else
    bus_num = get_opt("bus_num", 0);
#endif
  }

  if (spi_bus != nullptr)
  {
    if (spi_bus_owned)
      delete spi_bus;
    spi_bus = nullptr;
    spi_bus_owned = false;
  }

#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  // Pico: only 2 hardware SPI buses, already instantiated (no "new SPIClass(bus_num)" as on ESP32). bus_num == 1 selects
  // SPI1, anything else SPI (bus 0). setSCK/setRX/setTX only exist on the concrete SPIClassRP2040 type, not on the generic
  // SPIClass*/HardwareSPI* pointer, so use a correctly typed local variable before storing the pointer in spi_bus.
  SPIClassRP2040 *rp_spi = (bus_num == 1) ? &SPI1 : &SPI;

  if (sclk >= 0)
    rp_spi->setSCK(sclk);
  if (miso >= 0)
    rp_spi->setRX(miso);
  if (mosi >= 0)
    rp_spi->setTX(mosi);
  if (ss >= 0)
  {
    pinMode(ss, OUTPUT);
    digitalWrite(ss, HIGH);
  }
  rp_spi->begin();

  spi_bus = rp_spi;
  spi_bus_owned = false;
#else
  spi_bus = new SPIClass(bus_num);
  if (!spi_bus)
  {
    return push_error_result(L, "Failed to allocate SPI instance");
  }
  spi_bus_owned = true;

  spi_bus->begin(sclk, miso, mosi, ss);
#endif

  return push_success_result(L);
}

static int lua_spi_end(lua_State *L)
{
  if (spi_bus)
  {
    spi_bus->end();
    if (spi_bus_owned)
      delete spi_bus;
    spi_bus = nullptr;
    spi_bus_owned = false;
  }
  return push_success_result(L);
}

static int lua_spi_beginTransaction(lua_State *L)
{
  CHECK_SPI();
  uint32_t freq = (uint32_t)luaL_optinteger(L, 1, 1000000);
  uint8_t bitOrder = (uint8_t)luaL_optinteger(L, 2, MSBFIRST);
  uint8_t dataMode = (uint8_t)luaL_optinteger(L, 3, SPI_MODE0);

#if defined(ARDUINO_ARCH_ESP32)
  // The Arduino-ESP32 core expects a raw uint8_t for bitOrder (no BitOrder type).
  spi_bus->beginTransaction(SPISettings(freq, bitOrder, dataMode));
#else
  // RP2040/mbed (ArduinoCore-API) expose bitOrder through the BitOrder enum.
  spi_bus->beginTransaction(SPISettings(freq, (BitOrder)bitOrder, dataMode));
#endif
  return push_success_result(L);
}

static int lua_spi_endTransaction(lua_State *L)
{
  CHECK_SPI();
  spi_bus->endTransaction();
  return push_success_result(L);
}

// -------------------------------------------------------------------
// LUA API: DATA TRANSFER
// -------------------------------------------------------------------

static int lua_spi_transfer(lua_State *L)
{
  CHECK_SPI();
  uint8_t data = (uint8_t)luaL_checkinteger(L, 1);
  uint8_t ret = spi_bus->transfer(data);

  lua_pushboolean(L, true);
  lua_pushinteger(L, ret);
  return 2;
}

static int lua_spi_transfer16(lua_State *L)
{
  CHECK_SPI();
  uint16_t data = (uint16_t)luaL_checkinteger(L, 1);
  uint16_t ret = spi_bus->transfer16(data);

  lua_pushboolean(L, true);
  lua_pushinteger(L, ret);
  return 2;
}

static int lua_spi_transfer32(lua_State *L)
{
  CHECK_SPI();
  uint32_t data = (uint32_t)luaL_checkinteger(L, 1);
#if defined(ARDUINO_ARCH_ESP32)
  uint32_t ret = spi_bus->transfer32(data);
#else
  // No native transfer32() on RP2040: rebuilt from four 8-bit transfers, MSB first (standard SPI.transfer32 behavior on ESP32).
  uint8_t b3 = spi_bus->transfer((uint8_t)((data >> 24) & 0xFF));
  uint8_t b2 = spi_bus->transfer((uint8_t)((data >> 16) & 0xFF));
  uint8_t b1 = spi_bus->transfer((uint8_t)((data >> 8) & 0xFF));
  uint8_t b0 = spi_bus->transfer((uint8_t)(data & 0xFF));
  uint32_t ret = ((uint32_t)b3 << 24) | ((uint32_t)b2 << 16) | ((uint32_t)b1 << 8) | b0;
#endif

  lua_pushboolean(L, true);
  lua_pushinteger(L, ret);
  return 2;
}

static int lua_spi_transferBytes(lua_State *L)
{
  CHECK_SPI();
  size_t write_len = 0;
  const char *write_buf = luaL_checklstring(L, 1, &write_len);
  size_t read_len = (size_t)luaL_optinteger(L, 2, write_len);

  size_t max_len = (write_len > read_len) ? write_len : read_len;
  if (max_len == 0)
  {
    lua_pushboolean(L, true);
    lua_pushstring(L, "");
    return 2;
  }

  // Buffers owned by Lua (userdata, released by the GC): no leak if a push below raises "not enough memory"
  uint8_t *tx_buffer = (uint8_t *)lua_newuserdatauv(L, max_len, 0);
  uint8_t *rx_buffer = (uint8_t *)lua_newuserdatauv(L, max_len, 0);

  memset(tx_buffer, 0, max_len);
  memcpy(tx_buffer, write_buf, write_len);

  // transferBytes(tx, rx, len) with two distinct buffers is ESP32-specific. The portable SPI API only has in-place
  // transfer(buf, len): copy tx -> rx, then transfer rx onto itself.
  memcpy(rx_buffer, tx_buffer, max_len);
  spi_bus->transfer(rx_buffer, max_len);

  lua_pushboolean(L, true);
  lua_pushlstring(L, (const char *)rx_buffer, read_len);
  return 2;
}

// clang-format off
static const luaL_Reg spi_lib[] = 
{
    {"begin",            lua_spi_begin},
    {"end",              lua_spi_end},
    {"beginTransaction", lua_spi_beginTransaction},
    {"endTransaction",   lua_spi_endTransaction},
    {"transfer",         lua_spi_transfer},
    {"transfer16",       lua_spi_transfer16},
    {"transfer32",       lua_spi_transfer32},
    {"transferBytes",    lua_spi_transferBytes},
    {NULL, NULL}
};
// clang-format on

void luaRegisterSpi(lua_State *L)
{
  luaL_newlib(L, spi_lib);
  lua_setglobal(L, "spi");
}