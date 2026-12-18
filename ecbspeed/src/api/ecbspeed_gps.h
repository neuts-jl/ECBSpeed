#ifndef ECBSPEED_GPS_H
#define ECBSPEED_GPS_H

#include <Arduino.h>
#include "../../ecbspeed.h"

extern const char *gps_help_text;

void luaRegisterGps(lua_State *L);
bool processGps(void);
void stopGps(void); // closes the GPS UART and releases the onData callback (= gps.close())

#endif // ECBSPEED_GPS_H