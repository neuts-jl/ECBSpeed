#ifndef ECBSPEED_I2C_H
#define ECBSPEED_I2C_H

#include <Wire.h>
#include "../../ecbspeed.h"

extern TwoWire *i2c_bus;
extern const char *i2c_help_text;

void luaRegisterI2c(lua_State *L);

#endif // ECBSPEED_I2C_H
