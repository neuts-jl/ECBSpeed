#ifndef ECBSPEED_TASK_H
#define ECBSPEED_TASK_H

#include "../../ecbspeed.h"

extern const char *task_help_text;

void luaRegisterTask(lua_State *L);

void registerSystemTask(const char *modname);

void removeUserTasks(lua_State *L);

void stopAllAndRemoveUserTasks(lua_State *L, bool from_ide = false);

void stopAllTasks(bool from_ide = false);

String tasksToJson();                                          
bool removeTaskById(lua_State *L, uint32_t id, String &msg);   
bool stopTaskById(uint32_t id, String &msg);                   
bool startTaskById(uint32_t id, String &msg);                  
bool setTaskProtectedById(uint32_t id, bool value, String &msg);

void runAllTasks(lua_State *L);

#endif // ECBSPEED_TASK_H
