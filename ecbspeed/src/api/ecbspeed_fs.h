#ifndef ECBSPEED_FS_H
#define ECBSPEED_FS_H

#include <Arduino.h>
#include "LittleFS.h"
#include "SD.h"
#include "SPI.h"
#include "../../ecbspeed.h"
#include "ecbspeed_text_editor.h"
#if !defined(ARDUINO_ARCH_ESP32)
  #undef FILE_READ
  #undef FILE_WRITE
  #undef FILE_APPEND
  #define FILE_READ "r"
  #define FILE_WRITE "w"
#define FILE_APPEND "a"
#endif

extern const char *fs_help_text;

void luaRegisterFs(lua_State *L);

String normalizePath(const char *path);
fs::FS* get_fs_for_path(const String &path, String &relative_path);
int getChildMountPoints(const String &dirPath, String outNames[], int maxOut);
// sck/miso/mosi < 0: board default SPI pins (SD on ESP32 only)
bool fs_mount_system(const char *target, const char *mount_point = "/", int cs_pin = 5,
                     int sck = -1, int miso = -1, int mosi = -1);

#endif // ECBSPEED_FS_H