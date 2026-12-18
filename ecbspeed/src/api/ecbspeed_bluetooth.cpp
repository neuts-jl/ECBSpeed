// Arduino.h (via ecbspeed.h) must be included before the target test: it defines CONFIG_IDF_TARGET_ESP32C6.
#include "../../ecbspeed.h"
#include "../../ecbspeed_config.h"
#include "ecbspeed_bluetooth.h"
#if defined(USE_BLUETOOTH) && !defined(CONFIG_IDF_TARGET_ESP32C6)

const char *bluetooth_help_text =
    "bluetooth  : Bluetooth SPP Serial stream Operations\r\n"
    "bluetooth.open(deviceName)          : Starts Bluetooth SPP server and returns handle\r\n"
    "obj = bluetooth.open(name)          : Opens BT classic stream with local broadcast name\r\n"
    "bluetooth.close(obj)                : Stops Bluetooth connection (returns true if closed)\r\n"
    "bluetooth.read(obj, [bytes])        : Reads available bytes or up to specified length\r\n"
    "bluetooth.readLine(obj, [timeoutMs]): Reads until '\\n' or timeout\r\n"
    "bluetooth.write(obj, data)          : Writes binary/text buffer to Bluetooth\r\n"
    "bluetooth.available(obj)            : Returns number of bytes ready to read\r\n"
    "bluetooth.connected(obj)            : Checks if a remote device is actively connected\r\n"
    "bluetooth.clear(obj)                : Flushes RX buffer (discards incoming data)\r\n"
    "bluetooth.flush(obj)                : Forces write buffer out / waits for TX completion\r\n"
    "bluetooth.isOpen(obj)              : Checks Bluetooth driver active state\r\n"
    "NOTE (RP2040/Pico W): only one Bluetooth SPP stream at a time (SerialBT is a single global\r\n"
    "instance of the core). bluetooth.open() returns an error if already opened elsewhere.";

#if defined(ARDUINO_ARCH_RP2040)
// SerialBT is a single global instance: only one Lua handle may own it.
static bool s_rp2040_bt_in_use = false;
#endif

static LuaBluetoothHandle *check_bt_handle(lua_State *L, int arg)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, arg, ECBSPEED_BLUETOOTH_HANDLE);
  if (!bh || !bh->is_open)
  {
    luaL_error(L, "attempt to use a closed bluetooth handle");
    return nullptr;
  }
  return bh;
}

static int lua_bt_close(lua_State *L)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, 1, ECBSPEED_BLUETOOTH_HANDLE);
  if (bh && bh->is_open)
  {
#if defined(ESP32)
    if (bh->bt)
    {
      bh->bt->flush();
      bh->bt->end();
      delete bh->bt;
      bh->bt = nullptr;
    }
#elif defined(ARDUINO_ARCH_RP2040)
    SerialBT.flush();
    SerialBT.end();
    s_rp2040_bt_in_use = false;
#endif
    bh->is_open = false;
    return push_success_result(L);
  }
  return push_error_result(L, "bluetooth is already closed");
}

static int lua_bt_read(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);

#if defined(ESP32) || defined(ARDUINO_ARCH_RP2040)
#if defined(ESP32)
  int available_bytes = bh->bt->available();
#else
  int available_bytes = SerialBT.available();
#endif
  if (available_bytes <= 0)
  {
    lua_pushnil(L);
    return 1;
  }

  size_t to_read = available_bytes;
  if (lua_isnumber(L, 2))
  {
    size_t requested = (size_t)luaL_checkinteger(L, 2);
    if (requested < to_read)
    {
      to_read = requested;
    }
  }

  if (to_read == 0)
  {
    lua_pushstring(L, "");
    return 1;
  }

  // Buffer owned by Lua (userdata, released by the GC): no leak if lua_pushlstring() below raises "not enough memory"
  uint8_t *buffer = (uint8_t *)lua_newuserdatauv(L, to_read, 0);

  size_t bytes_read = 0;
#if defined(ESP32)
  bytes_read = bh->bt->readBytes(buffer, to_read);
#else
  // SerialBT has no non-blocking readBytes(): read byte by byte what is already available.
  while (bytes_read < to_read)
  {
    int c = SerialBT.read();
    if (c < 0)
    {
      break;
    }
    buffer[bytes_read++] = (uint8_t)c;
  }
#endif

  if (bytes_read == 0)
  {
    lua_pushnil(L);
    return 1;
  }

  lua_pushlstring(L, (const char *)buffer, bytes_read);
  return 1;
#else
  lua_pushnil(L);
  return 1;
#endif
}

static int lua_bt_readLine(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);
  int timeout_ms = (int)luaL_optinteger(L, 2, 1000);

  unsigned long start = millis();
  String line = "";

#if defined(ESP32)
  while (millis() - start < (unsigned long)timeout_ms)
  {
    while (bh->bt->available() > 0)
    {
      char c = (char)bh->bt->read();
      if (c == '\n')
      {
        if (line.endsWith("\r"))
        {
          line.remove(line.length() - 1);
        }
        lua_pushstring(L, line.c_str());
        return 1;
      }
      line += c;
    }
    yield();
  }
#elif defined(ARDUINO_ARCH_RP2040)
  while (millis() - start < (unsigned long)timeout_ms)
  {
    while (SerialBT.available() > 0)
    {
      char c = (char)SerialBT.read();
      if (c == '\n')
      {
        if (line.endsWith("\r"))
        {
          line.remove(line.length() - 1);
        }
        lua_pushstring(L, line.c_str());
        return 1;
      }
      line += c;
    }
    yield();
  }
#endif

  if (line.length() > 0)
  {
    lua_pushstring(L, line.c_str());
  }
  else
  {
    lua_pushnil(L);
  }
  return 1;
}

static int lua_bt_write(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);
  size_t len = 0;
  const char *data = luaL_checklstring(L, 2, &len);

  if (len == 0)
  {
    lua_pushinteger(L, 0);
    return 1;
  }

#if defined(ESP32)
  size_t written = bh->bt->write((const uint8_t *)data, len);
  lua_pushinteger(L, written);
  return 1;
#elif defined(ARDUINO_ARCH_RP2040)
  // SerialBT::write() blocks until sent and returns 0 if no client is connected.
  size_t written = SerialBT.write((const uint8_t *)data, len);
  lua_pushinteger(L, written);
  return 1;
#else
  lua_pushinteger(L, 0);
  return 1;
#endif
}

static int lua_bt_available(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);
#if defined(ESP32)
  lua_pushinteger(L, bh->bt->available());
#elif defined(ARDUINO_ARCH_RP2040)
  lua_pushinteger(L, SerialBT.available());
#else
  lua_pushinteger(L, 0);
#endif
  return 1;
}

static int lua_bt_connected(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);
#if defined(ESP32)
  lua_pushboolean(L, bh->bt->hasClient());
#elif defined(ARDUINO_ARCH_RP2040)
  // No hasClient(): availableForWrite() is 1 only when an RFCOMM channel is open.
  lua_pushboolean(L, SerialBT.availableForWrite() > 0);
#else
  lua_pushboolean(L, false);
#endif
  return 1;
}

static int lua_bt_clear(lua_State *L)
{
  LuaBluetoothHandle *bh = check_bt_handle(L, 1);
#if defined(ESP32)
  while (bh->bt->available() > 0)
  {
    bh->bt->read();
  }
#elif defined(ARDUINO_ARCH_RP2040)
  while (SerialBT.available() > 0)
  {
    SerialBT.read();
  }
#endif
  return push_success_result(L);
}

static int lua_bt_flush(lua_State *L)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, 1, ECBSPEED_BLUETOOTH_HANDLE);
  if (!bh || !bh->is_open)
  {
    return push_error_result(L, "cannot flush closed bluetooth stream");
  }

#if defined(ESP32)
  bh->bt->flush();
#elif defined(ARDUINO_ARCH_RP2040)
  SerialBT.flush();
#endif
  return push_success_result(L);
}

static int lua_bt_is_open(lua_State *L)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, 1, ECBSPEED_BLUETOOTH_HANDLE);
  lua_pushboolean(L, bh && bh->is_open);
  return 1;
}

static int lua_bt_gc(lua_State *L)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, 1, ECBSPEED_BLUETOOTH_HANDLE);
  if (bh)
  {
    if (bh->is_open)
    {
#if defined(ESP32)
      if (bh->bt)
      {
        bh->bt->flush();
        bh->bt->end();
        delete bh->bt;
        bh->bt = nullptr;
      }
#elif defined(ARDUINO_ARCH_RP2040)
      SerialBT.flush();
      SerialBT.end();
      s_rp2040_bt_in_use = false;
#endif
      bh->is_open = false;
    }
    bh->~LuaBluetoothHandle();
  }
  return 0;
}

static int lua_bt_tostring(lua_State *L)
{
  LuaBluetoothHandle *bh = (LuaBluetoothHandle *)luaL_checkudata(L, 1, ECBSPEED_BLUETOOTH_HANDLE);
  if (bh && bh->is_open)
  {
    lua_pushstring(L, "bluetooth (active)");
  }
  else
  {
    lua_pushstring(L, "bluetooth (closed)");
  }
  return 1;
}

static int lua_bt_open(lua_State *L)
{
  const char *dev_name = luaL_optstring(L, 1, "ECBSpeed-BT");

#if defined(ESP32)
  BluetoothSerial *bt_inst = new BluetoothSerial();
  if (!bt_inst->begin(dev_name))
  {
    delete bt_inst;
    return push_error_result(L, "failed to start Bluetooth SPP driver");
  }

  void *mem = lua_newuserdata(L, sizeof(LuaBluetoothHandle));
  LuaBluetoothHandle *bh = new (mem) LuaBluetoothHandle();
  bh->bt = bt_inst;
  bh->is_open = true;

  luaL_getmetatable(L, ECBSPEED_BLUETOOTH_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
#elif defined(ARDUINO_ARCH_RP2040)
  if (s_rp2040_bt_in_use)
  {
    return push_error_result(L, "Bluetooth SPP already open (single SerialBT instance on this board)");
  }

  // setName() must be called before begin().
  SerialBT.setName(dev_name);
  SerialBT.begin();

  void *mem = lua_newuserdata(L, sizeof(LuaBluetoothHandle));
  LuaBluetoothHandle *bh = new (mem) LuaBluetoothHandle();
  bh->is_open = true;
  s_rp2040_bt_in_use = true;

  luaL_getmetatable(L, ECBSPEED_BLUETOOTH_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
#else
  return push_error_result(L, "Bluetooth SPP not supported on this architecture");
#endif
}

static const luaL_Reg bluetooth_methods[] = {
    {"close", lua_bt_close},
    {"read", lua_bt_read},
    {"readLine", lua_bt_readLine},
    {"write", lua_bt_write},
    {"available", lua_bt_available},
    {"connected", lua_bt_connected},
    {"clear", lua_bt_clear},
    {"flush", lua_bt_flush},
    {"isOpen", lua_bt_is_open},
    {"__gc", lua_bt_gc},
    {"__tostring", lua_bt_tostring},
    {NULL, NULL}};

static const luaL_Reg bluetooth_module[] = {
    {"open", lua_bt_open},
    {"close", lua_bt_close},
    {"read", lua_bt_read},
    {"readLine", lua_bt_readLine},
    {"write", lua_bt_write},
    {"available", lua_bt_available},
    {"connected", lua_bt_connected},
    {"clear", lua_bt_clear},
    {"flush", lua_bt_flush},
    {"isOpen", lua_bt_is_open},
    {NULL, NULL}};

// clang-format off
void luaRegisterBluetooth(lua_State *L) {
    luaL_newmetatable(L, ECBSPEED_BLUETOOTH_HANDLE);
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, bluetooth_methods, 0);
    lua_pop(L, 1);

    luaL_newlib(L, bluetooth_module);
    lua_setglobal(L, "bluetooth");
}
// clang-format on
#endif
