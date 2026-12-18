#include "../lib/ecb_platform.h"
#if defined(ECB_HAS_DISPLAY)
#ifndef ECBSPEED_TOUCH_H
#define ECBSPEED_TOUCH_H

#include "../lib/xpt2046.h"
#include "../../ecbspeed.h"

extern XPT2046* touch_dev;
extern const char *touch_help_text;

void luaRegisterTouch(lua_State* L);

#endif
#endif
