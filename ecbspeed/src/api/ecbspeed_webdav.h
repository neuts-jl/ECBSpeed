#ifndef ECBSPEED_WEBDAV_H
#define ECBSPEED_WEBDAV_H

// Lua module "webdav": shared by ESP32 / RP2040 (engine in ecbspeed_webdav_server.*)

#include "../../ecbspeed.h"
#include <LittleFS.h>
#include <WiFi.h>

extern const char* webdav_help_text;

bool processWebdav(void);
void stopWebdav(void); // stops the WebDAV server (= webdav.stop())
void luaRegisterWebdav(lua_State *L);

#endif
