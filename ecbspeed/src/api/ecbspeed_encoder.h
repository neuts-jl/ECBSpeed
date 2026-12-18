#ifndef ECBSPEED_ENCODER_H
#define ECBSPEED_ENCODER_H

#include <Arduino.h>
#include "../../ecbspeed.h"

extern const char *encoder_help_text;

void luaRegisterEncoder(lua_State *L);

#endif 