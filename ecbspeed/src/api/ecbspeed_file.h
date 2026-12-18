#ifndef ECBSPEED_FILE_H
#define ECBSPEED_FILE_H

#include "FS.h"
#include "../../ecbspeed.h"

#define ECBSPEED_FILE_HANDLE "ECBSpeed.File"

struct LuaFileHandle {
    fs::File file;
    bool is_open;
};

extern const char *file_help_text;

void luaRegisterFile(lua_State *L);

#endif // ECBSPEED_FILE_H