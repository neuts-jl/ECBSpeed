#ifndef ECBSPEED_HTTPD_H
#define ECBSPEED_HTTPD_H

#include <WiFi.h>
#if defined(ARDUINO_ARCH_ESP32)
  #include <Network.h>
#endif
#include "../../ecbspeed.h"

extern const char *httpd_help_text;

void luaRegisterHttpd(lua_State *L);
bool processHttpd(void);
void stopHttpd(void); // stops the server and closes the clients (= httpd.stop())

#endif // ECBSPEED_HTTP_SERVER_H