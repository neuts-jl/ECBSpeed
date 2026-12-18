#ifndef ECBSPEED_DIO_H
#define ECBSPEED_DIO_H

#include <Arduino.h>
#include "../../ecbspeed.h"

extern const char *dio_help_text;

void luaRegisterDio(lua_State *L);
bool processDio(void);
void stopDio(void); // detaches the RX interrupt and releases the Lua callback (= dio.close())

#endif // ECBSPEED_DIO_H
