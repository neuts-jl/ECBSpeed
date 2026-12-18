#include "ecbspeed_max7219.h"
#include <SPI.h>

const char *max7219_help_text =
    "max7219    : MAX7219 LED matrix control module\r\n"
    "max7219.new(din, clk, cs, [num_dev])  : Initialize SPI and MAX7219, return object (default num_dev=1)\r\n"
    "obj = max7219.new(din, clk, cs, [n])  : Returns a max7219 object\r\n"
    "max7219.write(obj, dev, row, data)    : Send 8-bit row data (row 0-7) to a device (0-indexed)\r\n"
    "max7219.brightness(obj, level)        : Set intensity (0-15)\r\n"
    "max7219.rotate(obj, angle)            : Set software rotation angle (0, 90, 180, 270)\r\n"
    "max7219.flip(obj, h, v)               : Flip display (h: horizontal, v: vertical bools)\r\n"
    "max7219.inverse(obj, enable)          : Invert colors/pixels (bool)";

static Max7219Handle *check_max7219_handle(lua_State *L, int arg)
{
  Max7219Handle *mh = (Max7219Handle *)luaL_checkudata(L, arg, ECBSPEED_MAX7219_HANDLE);
  if (!mh)
  {
    luaL_error(L, "invalid max7219 object");
    return nullptr;
  }
  return mh;
}

// MAX7219 registers
#define REG_NOOP 0x00
#define REG_DIGIT0 0x01
#define REG_DECODEMODE 0x09
#define REG_INTENSITY 0x0A
#define REG_SCANLIMIT 0x0B
#define REG_SHUTDOWN 0x0C
#define REG_DISPLAYTEST 0x0F

static void max7219_send_raw(Max7219Handle *mh, uint8_t reg, uint8_t data)
{
  if (mh->pin_cs < 0)
    return;
  digitalWrite(mh->pin_cs, LOW);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  for (int i = 0; i < mh->num_devices; i++)
  {
    SPI.transfer(reg);
    SPI.transfer(data);
  }
  SPI.endTransaction();
  digitalWrite(mh->pin_cs, HIGH);
}

static void max7219_send_device(Max7219Handle *mh, int dev_idx, uint8_t reg, uint8_t data)
{
  if (mh->pin_cs < 0 || dev_idx < 0 || dev_idx >= mh->num_devices)
    return;
  digitalWrite(mh->pin_cs, LOW);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  for (int i = mh->num_devices - 1; i >= 0; i--)
  {
    if (i == dev_idx)
    {
      SPI.transfer(reg);
      SPI.transfer(data);
    }
    else
    {
      SPI.transfer(REG_NOOP);
      SPI.transfer(0x00);
    }
  }
  SPI.endTransaction();
  digitalWrite(mh->pin_cs, HIGH);
}

// ---- max7219 object methods ----

static int lua_max7219_brightness(lua_State *L)
{
  Max7219Handle *mh = check_max7219_handle(L, 1);
  int level = (int)luaL_checkinteger(L, 2);
  if (level < 0)
    level = 0;
  if (level > 15)
    level = 15;
  max7219_send_raw(mh, REG_INTENSITY, (uint8_t)level);
  return push_success_result(L);
}

static int lua_max7219_rotate(lua_State *L)
{
  Max7219Handle *mh = check_max7219_handle(L, 1);
  int angle = (int)luaL_checkinteger(L, 2);
  if (angle == 0 || angle == 90 || angle == 180 || angle == 270)
  {
    mh->rotation_angle = angle;
    return push_success_result(L);
  }
  return push_error_result(L, "Invalid rotation angle. Must be 0, 90, 180, or 270");
}

static int lua_max7219_flip(lua_State *L)
{
  Max7219Handle *mh = check_max7219_handle(L, 1);
  mh->flip_h = lua_toboolean(L, 2);
  mh->flip_v = lua_toboolean(L, 3);
  return push_success_result(L);
}

static int lua_max7219_inverse(lua_State *L)
{
  Max7219Handle *mh = check_max7219_handle(L, 1);
  mh->invert_display = lua_toboolean(L, 2);
  return push_success_result(L);
}

static int lua_max7219_write(lua_State *L)
{
  Max7219Handle *mh = check_max7219_handle(L, 1);
  int dev = (int)luaL_checkinteger(L, 2);
  int row = (int)luaL_checkinteger(L, 3);
  uint8_t data = (uint8_t)luaL_checkinteger(L, 4);

  if (row < 0 || row > 7)
  {
    return push_error_result(L, "Row index out of range (0-7)");
  }

  if (mh->invert_display)
  {
    data = ~data;
  }

  uint8_t target_row = row;
  uint8_t target_data = data;

  if (mh->flip_v)
  {
    target_row = 7 - target_row;
  }

  if (mh->flip_h)
  {
    uint8_t rev = 0;
    for (int i = 0; i < 8; i++)
    {
      if ((target_data >> i) & 0x01)
      {
        rev |= (1 << (7 - i));
      }
    }
    target_data = rev;
  }

  max7219_send_device(mh, dev, REG_DIGIT0 + target_row, target_data);
  return push_success_result(L);
}

static int lua_max7219_gc(lua_State *L)
{
  Max7219Handle *mh = (Max7219Handle *)luaL_checkudata(L, 1, ECBSPEED_MAX7219_HANDLE);
  if (mh && mh->pin_cs >= 0)
  {
    // Switch the display off cleanly and release the CS pin
    max7219_send_raw(mh, REG_SHUTDOWN, 0x00);
    pinMode(mh->pin_cs, INPUT);
  }
  return 0;
}

static int lua_max7219_tostring(lua_State *L)
{
  Max7219Handle *mh = (Max7219Handle *)luaL_checkudata(L, 1, ECBSPEED_MAX7219_HANDLE);
  if (mh)
  {
    lua_pushfstring(L, "max7219 (cs=%d, devices=%d)", mh->pin_cs, mh->num_devices);
  }
  else
  {
    lua_pushstring(L, "max7219 (invalid)");
  }
  return 1;
}

// ---- `max7219` module ----

static int lua_max7219_new(lua_State *L)
{
  int pin_din = (int)luaL_checkinteger(L, 1);
  int pin_clk = (int)luaL_checkinteger(L, 2);
  int cs = (int)luaL_checkinteger(L, 3);
  int num_dev = (int)luaL_optinteger(L, 4, 1);

  void *mem = lua_newuserdata(L, sizeof(Max7219Handle));
  Max7219Handle *mh = new (mem) Max7219Handle();

  mh->pin_cs = cs;
  mh->num_devices = num_dev;
  mh->rotation_angle = 0;
  mh->flip_h = false;
  mh->flip_v = false;
  mh->invert_display = false;

  pinMode(mh->pin_cs, OUTPUT);
  digitalWrite(mh->pin_cs, HIGH);

#if defined(ARDUINO_ARCH_ESP32)
  SPI.begin(pin_clk, -1, pin_din, mh->pin_cs);
#else
  // RP2040: SPI.begin() takes no pin arguments, so they are set beforehand via setSCK/setTX. MAX7219 does not use MISO.
  SPI.setSCK(pin_clk);
  SPI.setTX(pin_din);
  SPI.begin();
#endif

  max7219_send_raw(mh, REG_DISPLAYTEST, 0x00);
  max7219_send_raw(mh, REG_SCANLIMIT, 0x07);
  max7219_send_raw(mh, REG_DECODEMODE, 0x00);
  max7219_send_raw(mh, REG_INTENSITY, 0x07);
  max7219_send_raw(mh, REG_SHUTDOWN, 0x01);

  luaL_getmetatable(L, ECBSPEED_MAX7219_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

// clang-format off
static const luaL_Reg max7219_methods[] = 
{
    {"write",      lua_max7219_write},
    {"brightness", lua_max7219_brightness},
    {"rotate",     lua_max7219_rotate},
    {"flip",       lua_max7219_flip},
    {"inverse",    lua_max7219_inverse},
    {"__gc",       lua_max7219_gc},
    {"__tostring", lua_max7219_tostring},
    {NULL, NULL}
};
// clang-format on

static const luaL_Reg max7219_module[] = {
    {"new", lua_max7219_new},
    {"write",      lua_max7219_write},
    {"brightness", lua_max7219_brightness},
    {"rotate",     lua_max7219_rotate},
    {"flip",       lua_max7219_flip},
    {"inverse",    lua_max7219_inverse},
    {NULL, NULL}};

void luaRegisterMax7219(lua_State *L)
{
  luaL_newmetatable(L, ECBSPEED_MAX7219_HANDLE);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  luaL_setfuncs(L, max7219_methods, 0);
  lua_pop(L, 1);

  luaL_newlib(L, max7219_module);
  lua_setglobal(L, "max7219");
}