#include "../lib/ecb_platform.h"
#if defined(ECB_HAS_DISPLAY)
#ifndef ECBSPEED_LCD_H
#define ECBSPEED_LCD_H

#include "../lib/ILI9341.h"
#include "../lib/SSD1306.h"
#include "../lib/SH1106.h"
//ST7789
//ST7735

#include "../lib/font/font3x5.h"
#include "../lib/font/neatoFont5x7.h"
#include "../lib/font/fixedFont5x8.h"
#include "../lib/font/ballyFont5x8.h"
#include "../lib/font/robotronFont7x11.h"
#include "../../ecbspeed.h"

extern DriverLCD* tft;
extern const char *lcd_help_text;

void luaRegisterLcd(lua_State* L);

#endif
#endif
