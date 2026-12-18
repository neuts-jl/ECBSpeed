#ifndef ECBSPEED_UDP_H
#define ECBSPEED_UDP_H

#include "../../ecbspeed.h"

extern const char *udp_help_text;

void luaRegisterUdp(lua_State *L);
bool processUdp(void);
void stopUdp(void); // arrete l'ecoute UDP (= udp.stop())

#endif