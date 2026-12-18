#if defined(ARDUINO_ARCH_ESP32)
#ifndef ECBSPEED_ESPNOW_H
#define ECBSPEED_ESPNOW_H

#include "../../ecbspeed.h"

extern const char *espnow_help_text;

void luaRegisterEspNow(lua_State *L);
bool processEspnow(void);
void stopEspnow(void); // stops ESP-NOW and releases resources (= espnow.stop())

#endif
#endif
