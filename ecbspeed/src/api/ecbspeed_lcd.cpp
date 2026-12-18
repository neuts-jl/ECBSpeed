#include "ecbspeed_lcd.h"
#if defined(ECB_HAS_DISPLAY)
#include <cstring>
#include <strings.h>
#include "ecbspeed_fs.h"

// Default pins per platform.
//  ESP32: historical pinout.
//  RP2: Pico W / Pico 2 W. LCD on SPI0 (GP16..GP22), OLED on I2C0 (GP4/GP5); GP23/24/25/29 are reserved for Wi-Fi and refused.
#if defined(ECB_RP2)
  #define LCD_DEF_MOSI 19
  #define LCD_DEF_MISO 16
  #define LCD_DEF_SCLK 18
  #define LCD_DEF_CS   17
  #define LCD_DEF_DC   20
  #define LCD_DEF_RST  21
  #define LCD_DEF_BL   22
  #define LCD_DEF_SDA  4
  #define LCD_DEF_SCL  5
  #define LCD_HELP_ILI  "  ili9341 : mosi, miso, sclk, cs, dc, rst, bl (defaults 19,16,18,17,20,21,22 - SPI0)\r\n"
  #define LCD_HELP_OLED "  ssd1306 / sh1106 : sda, scl, addr, width, height (defaults 4,5,0x3C,128,32/64)\r\n" \
                        "  sh1106 : col_offset (default 2)\r\n"
#else
  #define LCD_DEF_MOSI 13
  #define LCD_DEF_MISO 12
  #define LCD_DEF_SCLK 14
  #define LCD_DEF_CS   15
  #define LCD_DEF_DC   2
  #define LCD_DEF_RST  -1
  #define LCD_DEF_BL   21
  #define LCD_DEF_SDA  21
  #define LCD_DEF_SCL  22
  #define LCD_HELP_ILI  "  ili9341 : mosi, miso, sclk, cs, dc, rst, bl (defaults 13,12,14,15,2,-1,21)\r\n"
  #define LCD_HELP_OLED "  ssd1306 / sh1106 : sda, scl, addr, width, height (defaults 21,22,0x3C,128,32/64)\r\n" \
                        "  sh1106 : col_offset (default 2)\r\n"
#endif

const char *lcd_help_text =
    "lcd        : LCD / OLED Display Manager\r\n"
    "lcd.init({[driver], [width], [height], [sda], [scl], [addr], [mosi], [miso], [sclk], [cs], [dc], [rst], [bl]})\r\n"
    LCD_HELP_ILI
    LCD_HELP_OLED
    "lcd.rgb(r, g, b) : Return color\r\n"
    "lcd.getScreenWidth() : Return display width\r\n"
    "lcd.getScreenHeight() : Return display height\r\n"
    "lcd.fillScreen(color)\r\n"
    "lcd.drawPixel(x, y, color)\r\n"
    "lcd.drawLine(x0, y0, x1, y1, color)\r\n"
    "lcd.drawRect(x, y, w, h, color)\r\n"
    "lcd.fillRect(x, y, w, h, color)\r\n"
    "lcd.drawRoundRect(x, y, w, h, r, color)\r\n"
    "lcd.fillRoundRect(x, y, w, h, r, color)\r\n"
    "lcd.drawTriangle(x0, y0, x1, y1, x2, y2, color)\r\n"
    "lcd.fillTriangle(x0, y0, x1, y1, x2, y2, color)\r\n"
    "lcd.drawCircle(x, y, r, color)\r\n"
    "lcd.fillCircle(x, y, r, color)\r\n"
    "lcd.drawString(text, x, y)\r\n"
    "lcd.setFont(font) : Select active font (lcd.FONT_3X5, ...)\r\n"
    "lcd.setFontSize(size) : Set text scaling factor (1, 2, ...)\r\n"
    "lcd.getTextWidth(text) : Return text width in pixels\r\n"
    "lcd.getTextHeight() : Return text height in pixels\r\n"
    "lcd.setTextColor(fg, [bg])\r\n"
    "lcd.setRotation(mode)\r\n"
    "lcd.setLight(percent)\r\n"
    "lcd.setOffset(x, y)\r\n"
    "lcd.display() : Refresh/flush frame buffer (SSD1306/SH1106 OLED)\r\n"
    "lcd.drawBmp(path, x, y) : 24-bit uncompressed BMP\r\n"
    "lcd.drawPng(path, x, y) : only if supported by the driver\r\n"
    "lcd.drawJpg(path, x, y) : only if supported by the driver\r\n\n"
    "Drivers :\r\n"
    "  ili9341\r\n"
    "  ssd1306\r\n"
    "  sh1106\r\n\n"
    "Fonts :\r\n"
    "  lcd.FONT_3X5\r\n"
    "  lcd.NEATO_FONT_5X7\r\n"
    "  lcd.FIXED_FONT_5X8\r\n"
    "  lcd.BALLY_FONT_5X8\r\n"
    "  lcd.ROBOTRON_FONT_7X11\r\n\n"
    "Colors :\r\n"
    "  lcd.BLACK\r\n"
    "  lcd.WHITE\r\n"
    "  lcd.RED\r\n"
    "  lcd.GREEN\r\n"
    "  lcd.BLUE\r\n"
    "  lcd.YELLOW\r\n"
    "  lcd.CYAN\r\n"
    "  lcd.MAGENTA\r\n"
    "  lcd.ORANGE\r\n"
    "  lcd.NAVY\r\n"
    "  lcd.DARKGREEN\r\n"
    "  lcd.DARKCYAN\r\n"
    "  lcd.MAROON\r\n"
    "  lcd.PURPLE\r\n"
    "  lcd.OLIVE\r\n"
    "  lcd.LIGHTGREY\r\n"
    "  lcd.DARKGREY\r\n";

enum LcdFontId
{
  LCD_FONT_3X5 = 0,
  LCD_NEATO_FONT_5X7 = 1,
  LCD_FIXED_FONT_5X8 = 2,
  LCD_BALLY_FONT_5X8 = 3,
  LCD_ROBOTRON_FONT_7X11 = 4,
};

static const Font *resolveFont(int fontId)
{
  switch (fontId)
  {
  case LCD_FONT_3X5:
    return &Font3x5;
  case LCD_NEATO_FONT_5X7:
    return &NeatoFont5x7;
  case LCD_FIXED_FONT_5X8:
    return &FixedFont5x8;
  case LCD_BALLY_FONT_5X8:
    return &BallyFont5x8;
  case LCD_ROBOTRON_FONT_7X11:
    return &RobotronFont7x11;
  default:
    return nullptr;
  }
}

#if __has_include(<PNGdec.h>)
#include <PNGdec.h>
#define HAVE_PNGDEC 1
#endif
#if __has_include(<JPEGDEC.h>)
#include <JPEGDEC.h>
#define HAVE_JPEGDEC 1
#endif

DriverLCD *tft = nullptr;

#define CHECK_TFT() \
  if (!tft)         \
  return push_error_result(L, "Display not initialized. Call lcd.init({...}) first.")

static int lua_lcd_init(lua_State *L)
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
  const char *driver_type = lua_isnil(L, -1) ? "ILI9341" : lua_tostring(L, -1);
  lua_pop(L, 1);

  if (tft != nullptr)
  {
    delete tft;
    tft = nullptr;
  }

  if (strcasecmp(driver_type, "ILI9341") == 0)
  {
    int mosi = get_opt("mosi", LCD_DEF_MOSI);
    int miso = get_opt("miso", LCD_DEF_MISO);
    int sclk = get_opt("sclk", LCD_DEF_SCLK);
    int cs = get_opt("cs", LCD_DEF_CS);
    int dc = get_opt("dc", LCD_DEF_DC);
    int rst = get_opt("rst", LCD_DEF_RST);
    int bl = get_opt("bl", LCD_DEF_BL);

    tft = new ILI9341Display(mosi, miso, sclk, cs, dc, rst, bl, 320, 240);
  }
  else if (strcasecmp(driver_type, "SSD1306") == 0)
  {
    int sda = get_opt("sda", LCD_DEF_SDA);
    int scl = get_opt("scl", LCD_DEF_SCL);
    int addr = get_opt("addr", 0x3C);
    int w = get_opt("width", 128);
    int h = get_opt("height", 32);

    tft = new SSD1306Display(sda, scl, (uint8_t)addr, (uint16_t)w, (uint16_t)h);
  }
  else if (strcasecmp(driver_type, "SH1106") == 0)
  {
    int sda = get_opt("sda", LCD_DEF_SDA);
    int scl = get_opt("scl", LCD_DEF_SCL);
    int addr = get_opt("addr", 0x3C);
    int w = get_opt("width", 128);
    int h = get_opt("height", 64);

    int col_offset = get_opt("col_offset", 2);

    tft = new SH1106Display(sda, scl, (uint8_t)addr, (uint16_t)w, (uint16_t)h, (uint8_t)col_offset);
  }
  else
    return push_error_result(L, "Unknown or unsupported LCD driver");

  if (!tft->init())
  {
    delete tft;
    tft = nullptr;
    return push_error_result(L, "Display init failed (check pins, wiring, I2C address)");
  }
  tft->setRotation(0);
  tft->fillScreen(0x0000);

  return push_success_result(L);
}

static int lua_lcd_display(lua_State *L)
{
  CHECK_TFT();
  tft->flush();
  return push_success_result(L);
}

static int lua_lcd_rgb(lua_State *L)
{
  uint8_t r = (uint8_t)luaL_checkinteger(L, 1);
  uint8_t g = (uint8_t)luaL_checkinteger(L, 2);
  uint8_t b = (uint8_t)luaL_checkinteger(L, 3);
  lua_pushinteger(L, color565(r, g, b));
  return 1;
}

static int lua_lcd_getScreenWidth(lua_State *L)
{
  CHECK_TFT();
  lua_pushinteger(L, tft->width());
  return 1;
}

static int lua_lcd_getScreenHeight(lua_State *L)
{
  CHECK_TFT();
  lua_pushinteger(L, tft->height());
  return 1;
}

static int lua_lcd_fillScreen(lua_State *L)
{
  CHECK_TFT();
  tft->fillScreen((uint16_t)luaL_checkinteger(L, 1));
  return push_success_result(L);
}

static int lua_lcd_drawPixel(lua_State *L)
{
  CHECK_TFT();
  tft->drawPixel(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), (uint16_t)luaL_checkinteger(L, 3));
  return push_success_result(L);
}

static int lua_lcd_drawLine(lua_State *L)
{
  CHECK_TFT();
  tft->drawLine(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkinteger(L, 4), (uint16_t)luaL_checkinteger(L, 5));
  return push_success_result(L);
}

static int lua_lcd_drawRect(lua_State *L)
{
  CHECK_TFT();
  tft->drawRect(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkinteger(L, 4), (uint16_t)luaL_checkinteger(L, 5));
  return push_success_result(L);
}

static int lua_lcd_fillRect(lua_State *L)
{
  CHECK_TFT();
  tft->fillRect(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkinteger(L, 4), (uint16_t)luaL_checkinteger(L, 5));
  return push_success_result(L);
}

static int lua_lcd_drawRoundRect(lua_State *L)
{
  CHECK_TFT();
  tft->drawRoundRect(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkinteger(L, 4), luaL_checkinteger(L, 5), (uint16_t)luaL_checkinteger(L, 6));
  return push_success_result(L);
}

static int lua_lcd_fillRoundRect(lua_State *L)
{
  CHECK_TFT();
  tft->fillRoundRect(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), luaL_checkinteger(L, 4), luaL_checkinteger(L, 5), (uint16_t)luaL_checkinteger(L, 6));
  return push_success_result(L);
}

static int lua_lcd_drawCircle(lua_State *L)
{
  CHECK_TFT();
  tft->drawCircle(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), (uint16_t)luaL_checkinteger(L, 4));
  return push_success_result(L);
}

static int lua_lcd_fillCircle(lua_State *L)
{
  CHECK_TFT();
  tft->fillCircle(luaL_checkinteger(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), (uint16_t)luaL_checkinteger(L, 4));
  return push_success_result(L);
}

static int lua_lcd_drawTriangle(lua_State *L)
{
  CHECK_TFT();
  tft->drawTriangle(
      luaL_checkinteger(L, 1), luaL_checkinteger(L, 2),
      luaL_checkinteger(L, 3), luaL_checkinteger(L, 4),
      luaL_checkinteger(L, 5), luaL_checkinteger(L, 6),
      (uint16_t)luaL_checkinteger(L, 7));
  return push_success_result(L);
}

static int lua_lcd_fillTriangle(lua_State *L)
{
  CHECK_TFT();
  tft->fillTriangle(
      luaL_checkinteger(L, 1), luaL_checkinteger(L, 2),
      luaL_checkinteger(L, 3), luaL_checkinteger(L, 4),
      luaL_checkinteger(L, 5), luaL_checkinteger(L, 6),
      (uint16_t)luaL_checkinteger(L, 7));
  return push_success_result(L);
}

static int lua_lcd_drawString(lua_State *L)
{
  CHECK_TFT();
  const char *str = luaL_checkstring(L, 1);
  int x = luaL_checkinteger(L, 2);
  int y = luaL_checkinteger(L, 3);
  tft->drawString(str, x, y);
  return push_success_result(L);
}

static int lua_lcd_setFont(lua_State *L)
{
  CHECK_TFT();
  int fontId = luaL_checkinteger(L, 1);
  const Font *font = resolveFont(fontId);
  if (!font)
    return push_error_result(L, "Unknown font");
  tft->setFont(font);
  return push_success_result(L);
}

static int lua_lcd_setFontSize(lua_State *L)
{
  CHECK_TFT();
  uint8_t size = (uint8_t)luaL_checkinteger(L, 1);
  tft->setFontSize(size);
  return push_success_result(L);
}

static int lua_lcd_getTextWidth(lua_State *L)
{
  CHECK_TFT();
  const char *str = luaL_checkstring(L, 1);
  lua_pushinteger(L, tft->getTextWidth(str));
  return 1;
}

static int lua_lcd_getTextHeight(lua_State *L)
{
  CHECK_TFT();
  lua_pushinteger(L, tft->getTextHeight());
  return 1;
}

static int lua_lcd_setTextColor(lua_State *L)
{
  CHECK_TFT();
  uint16_t fg = (uint16_t)luaL_checkinteger(L, 1);
  if (lua_gettop(L) >= 2)
    tft->setTextColor(fg, (uint16_t)luaL_checkinteger(L, 2));
  else
    tft->setTextColor(fg);
  return push_success_result(L);
}

static int lua_lcd_setRotation(lua_State *L)
{
  CHECK_TFT();
  tft->setRotation(luaL_checkinteger(L, 1));
  return push_success_result(L);
}

static int lua_lcd_setLight(lua_State *L)
{
  CHECK_TFT();
  tft->setLight((uint8_t)luaL_checkinteger(L, 1));
  return push_success_result(L);
}

static int lua_lcd_setOffset(lua_State *L)
{
  CHECK_TFT();
  tft->setOffset((int16_t)luaL_checkinteger(L, 1), (int16_t)luaL_checkinteger(L, 2));
  return push_success_result(L);
}

enum ImageType
{
  IMG_BMP,
  IMG_PNG,
  IMG_JPG
};

static bool render_image(const char *path, int x, int y, ImageType type)
{
  String norm_path = normalizePath(path);
  String rel_path;
  fs::FS *fs = get_fs_for_path(norm_path, rel_path);
  if (!fs)
    return false;

  fs::File file = fs->open(rel_path, "r");
  if (!file)
    return false;

  bool ok = false;
  switch (type)
  {
  case IMG_BMP:
    ok = tft->drawBmp(&file, x, y);
    break;
  case IMG_PNG:
    ok = tft->drawPng(&file, x, y);
    break;
  case IMG_JPG:
    ok = tft->drawJpg(&file, x, y);
    break;
  }
  file.close();
  return ok;
}

static int lua_lcd_drawBmp(lua_State *L)
{
  CHECK_TFT();
  bool ok = render_image(luaL_checkstring(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), IMG_BMP);
  return ok ? push_success_result(L) : push_error_result(L, "Failed to draw BMP image");
}
static int lua_lcd_drawPng(lua_State *L)
{
  CHECK_TFT();
  bool ok = render_image(luaL_checkstring(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), IMG_PNG);
  return ok ? push_success_result(L) : push_error_result(L, "Failed to draw PNG image");
}
static int lua_lcd_drawJpg(lua_State *L)
{
  CHECK_TFT();
  bool ok = render_image(luaL_checkstring(L, 1), luaL_checkinteger(L, 2), luaL_checkinteger(L, 3), IMG_JPG);
  return ok ? push_success_result(L) : push_error_result(L, "Failed to draw JPG image");
}

static const luaL_Reg lcd_lib[] = {
    {"init", lua_lcd_init},
    {"display", lua_lcd_display},
    {"rgb", lua_lcd_rgb},
    {"getScreenWidth", lua_lcd_getScreenWidth},
    {"getScreenHeight", lua_lcd_getScreenHeight},
    {"fillScreen", lua_lcd_fillScreen},
    {"drawPixel", lua_lcd_drawPixel},
    {"drawLine", lua_lcd_drawLine},
    {"drawRect", lua_lcd_drawRect},
    {"fillRect", lua_lcd_fillRect},
    {"drawRoundRect", lua_lcd_drawRoundRect},
    {"fillRoundRect", lua_lcd_fillRoundRect},
    {"drawTriangle", lua_lcd_drawTriangle},
    {"fillTriangle", lua_lcd_fillTriangle},
    {"drawCircle", lua_lcd_drawCircle},
    {"fillCircle", lua_lcd_fillCircle},
    {"drawString", lua_lcd_drawString},
    {"setFont", lua_lcd_setFont},
    {"setFontSize", lua_lcd_setFontSize},
    {"getTextWidth", lua_lcd_getTextWidth},
    {"getTextHeight", lua_lcd_getTextHeight},
    {"setTextColor", lua_lcd_setTextColor},
    {"setRotation", lua_lcd_setRotation},
    {"setLight", lua_lcd_setLight},
    {"setOffset", lua_lcd_setOffset},
    {"drawBmp", lua_lcd_drawBmp},
    {"drawPng", lua_lcd_drawPng},
    {"drawJpg", lua_lcd_drawJpg},
    {NULL, NULL}};

void luaRegisterLcd(lua_State *L)
{
  luaL_newlib(L, lcd_lib);

  struct ColorConst
  {
    const char *name;
    uint8_t r;
    uint8_t g;
    uint8_t b;
  };
  static const ColorConst colors[] = {
      {"BLACK", 0, 0, 0},
      {"WHITE", 255, 255, 255},
      {"RED", 255, 0, 0},
      {"GREEN", 0, 255, 0},
      {"BLUE", 0, 0, 255},
      {"YELLOW", 255, 255, 0},
      {"CYAN", 0, 255, 255},
      {"MAGENTA", 255, 0, 255},
      {"ORANGE", 255, 128, 0},
      {"NAVY", 0, 0, 128},
      {"DARKGREEN", 0, 128, 0},
      {"DARKCYAN", 0, 128, 128},
      {"MAROON", 128, 0, 0},
      {"PURPLE", 128, 0, 128},
      {"OLIVE", 128, 128, 0},
      {"LIGHTGREY", 192, 192, 192},
      {"DARKGREY", 128, 128, 128}};

  for (const auto &col : colors)
  {
    lua_pushinteger(L, color565(col.r, col.g, col.b));
    lua_setfield(L, -2, col.name);
  }

  lua_pushinteger(L, LCD_FONT_3X5);
  lua_setfield(L, -2, "FONT_3X5");
  lua_pushinteger(L, LCD_NEATO_FONT_5X7);
  lua_setfield(L, -2, "NEATO_FONT_5X7");
  lua_pushinteger(L, LCD_FIXED_FONT_5X8);
  lua_setfield(L, -2, "FIXED_FONT_5X8");
  lua_pushinteger(L, LCD_BALLY_FONT_5X8);
  lua_setfield(L, -2, "BALLY_FONT_5X8");
  lua_pushinteger(L, LCD_ROBOTRON_FONT_7X11);
  lua_setfield(L, -2, "ROBOTRON_FONT_7X11");

  lua_setglobal(L, "lcd");
}
#endif 