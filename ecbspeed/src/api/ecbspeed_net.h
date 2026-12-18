#ifndef ECBSPEED_NET_H
#define ECBSPEED_NET_H

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiUdp.h>
#include <time.h>
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "../../ecbspeed.h"
#include "ecbspeed_fs.h"
#if defined(ARDUINO_ARCH_ESP32)
  #include "ping/ping_sock.h"
#endif

extern const char *net_help_text;

void luaRegisterNet(lua_State *L);

#endif