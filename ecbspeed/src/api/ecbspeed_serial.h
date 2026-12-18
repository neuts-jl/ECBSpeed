#ifndef ECBSPEED_SERIAL_H
#define ECBSPEED_SERIAL_H
#include "../../ecbspeed.h"

#define ECBSPEED_SERIAL_HANDLE "ECBSpeed.SerialHandle"

extern const char *serial_help_text;

struct LuaSerialHandle
{
  Stream *port = nullptr; // Stream* to accept HardwareSerial, HWCDC, USBCDC, etc.
  int uart_num = 0;
  bool is_open = false;
};

void luaRegisterSerial(lua_State *L);

#endif