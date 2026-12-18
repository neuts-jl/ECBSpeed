#include "ecbspeed_touch.h"
#if defined(ECB_HAS_DISPLAY)
#include <cstring>
#include <strings.h>

XPT2046 *touch_dev = nullptr;

// ESP32: HSPI (independent of the VSPI used by the LCD).
// RP2: SPI or SPI1, chosen in touch.init() from the pins. Touch is wired to SPI1 by default to stay independent of the LCD (SPI0).
#if defined(ECB_ESP32)
static SPIClass touch_spi_obj(HSPI);
static EcbSPIClass *touch_spi = &touch_spi_obj;
  #define TOUCH_DEF_CS   33
  #define TOUCH_DEF_IRQ  36
  #define TOUCH_DEF_MOSI 32
  #define TOUCH_DEF_MISO 39
  #define TOUCH_DEF_SCLK 25
  #define TOUCH_HELP_DEFAULTS "  defaults: cs=33 irq=36 mosi=32 miso=39 sclk=25 (ESP32)\r\n"
#else
static EcbSPIClass *touch_spi = nullptr;
  #define TOUCH_DEF_CS   13
  #define TOUCH_DEF_IRQ  15
  #define TOUCH_DEF_MOSI 11
  #define TOUCH_DEF_MISO 12
  #define TOUCH_DEF_SCLK 10
  #define TOUCH_HELP_DEFAULTS "  defaults: cs=13 irq=15 mosi=11 miso=12 sclk=10 (Pico, SPI1)\r\n" \
                              "  Pico : sclk/mosi/miso doivent appartenir au meme SPI (SPI0: 2|6|18|22, 3|7|19, 0|4|16|20 ;\r\n" \
                              "         SPI1: 10|14|26, 11|15|27, 8|12|28). GPIO 23/24/25/29 reserves (Wi-Fi).\r\n"
#endif

const char *touch_help_text =
    "touch      : Touchscreen Manager\r\n"
    "touch.init({[driver], [cs], [irq], [mosi], [miso], [sclk], [width], [height], [swap_xy], [inv_x], [inv_y]})\r\n"
    "touch.read() : returns touched, x, y  (touched=false when no contact)\r\n"
    "touch.readRaw() : returns touched, rawX, rawY (avant calibration)\r\n"
    "touch.setCalib(xmin, xmax, ymin, ymax)\r\n"
    "touch.setRotation(mode)\r\n"
    "touch.setOrientation(swap_xy, [inv_x], [inv_y])\r\n\n"
    "Drivers :\r\n"
    "  xpt2046\r\n"
    TOUCH_HELP_DEFAULTS;

#define CHECK_TOUCH() \
  if (!touch_dev)     \
  return push_error_result(L, "Touch device not initialized.")

static int lua_touch_init(lua_State *L)
{
  if (!lua_istable(L, 1))
    return push_error_result(L, "Configuration table required as argument");

  auto get_opt = [L](const char *key, int def_val)
  {
    lua_getfield(L, 1, key);
    int val = lua_isnil(L, -1) ? def_val : lua_tointeger(L, -1);
    lua_pop(L, 1);
    return val;
  };

  lua_getfield(L, 1, "driver");
  const char *driver_type = lua_isnil(L, -1) ? "xpt2046" : lua_tostring(L, -1);
  lua_pop(L, 1);

  int cs = get_opt("cs", TOUCH_DEF_CS);
  int irq = get_opt("irq", TOUCH_DEF_IRQ);
  int width = get_opt("width", 320);
  int height = get_opt("height", 240);

  // Touch SPI pins: adapt to the real wiring in touch.init({...}).
  int mosi = get_opt("mosi", TOUCH_DEF_MOSI);
  int miso = get_opt("miso", TOUCH_DEF_MISO);
  int sclk = get_opt("sclk", TOUCH_DEF_SCLK);

  auto get_bool = [L](const char *key, bool def_val)
  {
    lua_getfield(L, 1, key);
    bool val = lua_isnil(L, -1) ? def_val : lua_toboolean(L, -1);
    lua_pop(L, 1);
    return val;
  };

  bool swap_xy = get_bool("swap_xy", false);
  bool inv_x = get_bool("inv_x", false);
  bool inv_y = get_bool("inv_y", false);

  if (touch_dev != nullptr)
  {
    delete touch_dev;
    touch_dev = nullptr;
  }

  if (strcasecmp(driver_type, "xpt2046") == 0)
  {
#if defined(ECB_RP2)
    int bus = ecb_rp2_spi_bus(sclk, mosi, miso);
    if (bus < 0)
      return push_error_result(L, "Invalid SPI pins for RP2 (sclk/mosi/miso must belong to the same SPI, GPIO 23/24/25/29 reserved)");
    if (!ecb_rp2_pin_ok(cs) || (irq >= 0 && !ecb_rp2_pin_ok(irq)))
      return push_error_result(L, "Invalid cs/irq pin for RP2");

    touch_spi = (bus == 1) ? &SPI1 : &SPI;
    touch_spi->end(); // setSCK/setTX/setRX require a stopped bus
    touch_spi->setSCK(sclk);
    touch_spi->setTX(mosi);
    touch_spi->setRX(miso);
    touch_spi->begin(false); // CS handled by the XPT2046 lib
#else
    // Initialize the HSPI bus (independent of the VSPI used by the LCD) with the real touch pins.
    touch_spi->begin(sclk, miso, mosi, cs);
#endif

    touch_dev = new XPT2046(*touch_spi, cs, irq);
    touch_dev->begin(width, height);
    touch_dev->setOrientation(swap_xy, inv_x, inv_y);
  }
  else
  {
    return push_error_result(L, "Unknown or unsupported Touch driver");
  }

  return push_success_result(L);
}

static int lua_touch_read(lua_State *L)
{
  CHECK_TOUCH();
  uint16_t x = 0, y = 0;
  bool touched = touch_dev->getTouch(x, y);

  lua_pushboolean(L, touched);
  if (touched)
  {
    lua_pushinteger(L, x);
    lua_pushinteger(L, y);
    return 3;
  }
  return 1;
}

static int lua_touch_readRaw(lua_State *L)
{
  CHECK_TOUCH();
  uint16_t rawX = 0, rawY = 0;
  bool touched = touch_dev->getRaw(rawX, rawY);

  lua_pushboolean(L, touched);
  if (touched)
  {
    lua_pushinteger(L, rawX);
    lua_pushinteger(L, rawY);
    return 3;
  }
  return 1;
}

static int lua_touch_setCalib(lua_State *L)
{
  CHECK_TOUCH();
  uint16_t xmin = luaL_checkinteger(L, 1);
  uint16_t xmax = luaL_checkinteger(L, 2);
  uint16_t ymin = luaL_checkinteger(L, 3);
  uint16_t ymax = luaL_checkinteger(L, 4);
  touch_dev->setCalib(xmin, xmax, ymin, ymax);
  return push_success_result(L);
}

static int lua_touch_setRotation(lua_State *L)
{
  CHECK_TOUCH();
  uint8_t rot = (uint8_t)luaL_checkinteger(L, 1);
  touch_dev->setRotation(rot);
  return push_success_result(L);
}

static int lua_touch_setOrientation(lua_State *L)
{
  CHECK_TOUCH();
  bool swap_xy = lua_toboolean(L, 1);
  bool inv_x = lua_gettop(L) >= 2 ? lua_toboolean(L, 2) : false;
  bool inv_y = lua_gettop(L) >= 3 ? lua_toboolean(L, 3) : false;
  touch_dev->setOrientation(swap_xy, inv_x, inv_y);
  return push_success_result(L);
}

// clang-format off
static const luaL_Reg touch_lib[] = {
    {"init",           lua_touch_init},
    {"read",           lua_touch_read},
    {"readRaw",        lua_touch_readRaw},
    {"setCalib",       lua_touch_setCalib},
    {"setRotation",    lua_touch_setRotation},
    {"setOrientation", lua_touch_setOrientation},
    {NULL, NULL}
};
// clang-format on

void luaRegisterTouch(lua_State *L)
{
  luaL_newlib(L, touch_lib);
  lua_setglobal(L, "touch");
}
#endif // ECB_HAS_DISPLAY
