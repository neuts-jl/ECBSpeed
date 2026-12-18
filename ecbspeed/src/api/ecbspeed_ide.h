#ifndef ECBSPEED_IDE_H
#define ECBSPEED_IDE_H

#include "../../ecbspeed.h"

extern const char *ide_help_text;

extern String buildModuleKeywordsJson();
extern String buildHelpText(const String &query);

extern String console_logs; 

void luaRegisterIde(lua_State *L);
bool processIde(void);
void stopIde(void); // stops the ide server (= ide.stop()); protected task by default
bool ide_started(void);

#endif 