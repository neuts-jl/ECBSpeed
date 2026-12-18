#ifndef ECBSPEED_MQTT_H
#define ECBSPEED_MQTT_H

#include "../../ecbspeed.h"

extern const char *mqtt_help_text;

void luaRegisterMqtt(lua_State *L);
bool processMqtt(void);
void stopMqtt(void); // disconnects from the broker and releases the onMessage callback

#endif // ECBSPEED_MQTT_H