#ifndef ECBSPEED_RCSWITCH_H
#define ECBSPEED_RCSWITCH_H

#include <Arduino.h>
#include "../../ecbspeed.h"

extern const char *rcswitch_help_text;

void luaRegisterRcswitch(lua_State *L);
bool processRcswitch(void);
void stopRcswitch(void); // detaches the RX interrupt and releases the Lua callback (= rcswitch.close())

#endif // ECBSPEED_RCSWITCH_H
