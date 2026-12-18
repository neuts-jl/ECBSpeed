#ifndef ECBSPEED_SH_LUA_H
#define ECBSPEED_SH_LUA_H

#include <stddef.h>

// Lua source of the sh module, loaded from flash by require("sh"), and its help text
extern const char SH_LUA[];
extern const char *sh_help_text;

struct ShellBinFile
{
  const char *name; // command name, without ".lua"
  const char *content;
};

// Example commands copied to /bin when /bin does not exist
extern const ShellBinFile SH_BIN_FILES[];
extern const size_t SH_BIN_COUNT;

#endif
