#ifndef ECBSPEED_HCSR04_H
#define ECBSPEED_HCSR04_H

#include "../../ecbspeed.h"

#define ECBSPEED_HCSR04_HANDLE "ECBSpeed.HCSR04"

struct LuaHcsr04Handle {
    int pin_trig;
    int pin_echo;
    float ambient_temp;
    float filter_factor;
    float last_distance;
};

extern const char *hcsr04_help_text;

void luaRegisterHcsr04(lua_State *L);

#endif // ECBSPEED_HCSR04_H