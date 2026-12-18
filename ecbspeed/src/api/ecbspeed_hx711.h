#ifndef ECBSPEED_HX711_H
#define ECBSPEED_HX711_H

#include "../../ecbspeed.h"

#define ECBSPEED_HX711_HANDLE "ECBSpeed.HX711"

extern const char *hx711_help_text;

void luaRegisterHx711(lua_State *L);

bool processHx711(void);

// Cancels pending async reads and releases their callbacks
void stopHx711(void);

#endif 