#ifndef ECBSPEED_BLUETOOTH_H
#define ECBSPEED_BLUETOOTH_H
#include "../../ecbspeed.h"
#include "../../ecbspeed_config.h"

#if defined(USE_BLUETOOTH) && !defined(CONFIG_IDF_TARGET_ESP32C6)

#define ECBSPEED_BLUETOOTH_HANDLE "ECBSpeed.BluetoothHandle"

extern const char *bluetooth_help_text;

#if defined(ESP32)
#include "BluetoothSerial.h"
#elif defined(ARDUINO_ARCH_RP2040)
// SerialBT comes from the arduino-pico core; enable Tools -> IP/Bluetooth Stack -> Bluetooth for the Pico W.
#include <SerialBT.h>
#endif

struct LuaBluetoothHandle
{
#if defined(ESP32)
  BluetoothSerial *bt = nullptr;
#endif
  // SerialBT is a global instance: is_open tells whether THIS Lua handle opened it.
  bool is_open = false;
};
void luaRegisterBluetooth(lua_State *L);

#endif
#endif