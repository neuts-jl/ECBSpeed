#ifndef ECBSPEED_DHT_H
#define ECBSPEED_DHT_H

#include <Arduino.h>
#include "../../ecbspeed.h"

#define ECBSPEED_DHT_HANDLE "ECBSpeed.DHT"

extern const char *dht_help_text;

void luaRegisterDht(lua_State *L);

#endif
