#ifndef ECBSPEED_SYS_H
#define ECBSPEED_SYS_H

#include "../../ecbspeed.h"

extern const char *sys_help_text;

void markModuleLoaded(lua_State *L, const char *modname);
void luaRegisterSys(lua_State *L);
String buildModuleKeywordsJson();
String buildHelpText(const String &query);


#endif // ECBSPEED_SYS_H