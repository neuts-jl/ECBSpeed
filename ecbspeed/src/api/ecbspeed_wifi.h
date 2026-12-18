#ifndef ECBSPEED_WIFI_H
#define ECBSPEED_WIFI_H

#include <WiFi.h>
#include "../../ecbspeed.h"

extern const char *wifi_help_text;

void luaRegisterWifi(lua_State *L);

#endif // ECBSPEED_WIFI_H