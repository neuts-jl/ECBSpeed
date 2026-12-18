#ifndef ECBSPEED_MAX7219_H
#define ECBSPEED_MAX7219_H

#include "../../ecbspeed.h"

#define ECBSPEED_MAX7219_HANDLE "ECBSpeed.MAX7219"

struct Max7219Handle {
    int pin_cs;
    int num_devices;
    int rotation_angle;
    bool flip_h;
    bool flip_v;
    bool invert_display;
};

extern const char *max7219_help_text;
void luaRegisterMax7219(lua_State *L);

#endif // ECBSPEED_MAX7219_H