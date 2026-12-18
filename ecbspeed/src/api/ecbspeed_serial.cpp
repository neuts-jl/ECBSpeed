#include "ecbspeed_serial.h"
#include <new>
#include <string.h>
#include <strings.h>

const char *serial_help_text =
    "serial     : Serial UART stream Operations\r\n"
    "serial.open(uartNum, [baud, rx, tx, format]) : Opens UART and returns handle (format e.g. \"8N1\", \"7E1\")\r\n"
    "obj = serial.open(uartNum....)      : Opens UART port (0=Serial, 1=Serial1, 2=Serial2)\r\n"
    "serial.close(obj)                   : Closes UART connection (returns true if closed)\r\n"
    "serial.read(obj, [bytes])           : Reads available bytes or up to specified length\r\n"
    "serial.readLine(obj, [timeoutMs])   : Reads until '\\n' or timeout\r\n"
    "serial.write(obj, data)             : Writes binary/text buffer to UART\r\n"
    "serial.available(obj)               : Returns number of bytes ready to read\r\n"
    "serial.clear(obj)                   : Flushes RX buffer (discards incoming data)\r\n"
    "serial.flush(obj)                   : Forces write buffer out / waits for TX completion\r\n"
    "serial.isOpen(obj)                 : Checks UART open state";

static Stream *resolve_uart_port(int uart_num)
{
  switch (uart_num)
  {
  case 0:
    return &Serial;

#if defined(ESP32) || defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  case 1:
  // Serial1 is an extern object, not a macro, on both arduino-pico and ESP32 (where it is declared under
  // "#if SOC_UART_NUM > 1"): #ifdef Serial1 would always be false.
#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350) || (defined(ESP32) && SOC_UART_NUM > 1)
    return &Serial1;
#else
    return nullptr;
#endif
#endif

  // Serial2 also exists on RP2040/RP2350 (2nd hardware UART of arduino-pico: uart0 -> Serial1, uart1 -> Serial2).
#if defined(ESP32) || defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
  case 2:
#if defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350) || (defined(ESP32) && SOC_UART_NUM > 2)
    return &Serial2;
#else
    return nullptr;
#endif
#endif

  default:
    return nullptr;
  }
}

static LuaSerialHandle *check_serial_handle(lua_State *L, int arg)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, arg, ECBSPEED_SERIAL_HANDLE);
  if (!sh || !sh->is_open || !sh->port)
  {
    luaL_error(L, "attempt to use a closed serial handle");
    return nullptr;
  }
  return sh;
}

static int lua_serial_close(lua_State *L)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, 1, ECBSPEED_SERIAL_HANDLE);
  if (sh && sh->is_open)
  {
    if (sh->port)
    {
      sh->port->flush();

      // Only secondary hardware UARTs (uart_num > 0) must call .end()
      if (sh->uart_num > 0)
      {
        HardwareSerial *hw_port = static_cast<HardwareSerial *>(sh->port);
        hw_port->end();
      }
    }
    sh->is_open = false;
    return push_success_result(L);
  }
  return push_error_result(L, "serial port is already closed");
}

static int lua_serial_read(lua_State *L)
{
  LuaSerialHandle *sh = check_serial_handle(L, 1);

  int available_bytes = sh->port->available();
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

  size_t bytes_read = sh->port->readBytes(buffer, to_read);
  if (bytes_read == 0)
  {
    lua_pushnil(L);
    return 1;
  }

  lua_pushlstring(L, (const char *)buffer, bytes_read);
  return 1;
}

static int lua_serial_readLine(lua_State *L)
{
  LuaSerialHandle *sh = check_serial_handle(L, 1);
  int timeout_ms = (int)luaL_optinteger(L, 2, 1000);

  unsigned long start = millis();
  String line = "";

  while (millis() - start < (unsigned long)timeout_ms)
  {
    while (sh->port->available() > 0)
    {
      char c = (char)sh->port->read();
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

static int lua_serial_write(lua_State *L)
{
  LuaSerialHandle *sh = check_serial_handle(L, 1);
  size_t len = 0;
  const char *data = luaL_checklstring(L, 2, &len);

  if (len == 0)
  {
    lua_pushinteger(L, 0);
    return 1;
  }

  size_t written = sh->port->write((const uint8_t *)data, len);
  lua_pushinteger(L, written);
  return 1;
}

static int lua_serial_available(lua_State *L)
{
  LuaSerialHandle *sh = check_serial_handle(L, 1);
  lua_pushinteger(L, sh->port->available());
  return 1;
}

static int lua_serial_clear(lua_State *L)
{
  LuaSerialHandle *sh = check_serial_handle(L, 1);
  while (sh->port->available() > 0)
  {
    sh->port->read();
  }
  return push_success_result(L);
}

static int lua_serial_flush(lua_State *L)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, 1, ECBSPEED_SERIAL_HANDLE);
  if (!sh || !sh->is_open || !sh->port)
  {
    return push_error_result(L, "cannot flush closed serial port");
  }

  sh->port->flush();
  return push_success_result(L);
}

static int lua_serial_is_open(lua_State *L)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, 1, ECBSPEED_SERIAL_HANDLE);
  lua_pushboolean(L, sh && sh->is_open);
  return 1;
}

static int lua_serial_gc(lua_State *L)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, 1, ECBSPEED_SERIAL_HANDLE);
  if (sh)
  {
    if (sh->is_open)
    {
      if (sh->port)
      {
        sh->port->flush();

        if (sh->uart_num > 0)
        {
          HardwareSerial *hw_port = static_cast<HardwareSerial *>(sh->port);
          hw_port->end();
        }
      }
      sh->is_open = false;
    }
    sh->~LuaSerialHandle();
  }
  return 0;
}

static int lua_serial_tostring(lua_State *L)
{
  LuaSerialHandle *sh = (LuaSerialHandle *)luaL_checkudata(L, 1, ECBSPEED_SERIAL_HANDLE);
  if (sh && sh->is_open)
    lua_pushfstring(L, "serial (UART %d)", sh->uart_num);
  else
    lua_pushstring(L, "serial (closed)");
  return 1;
}

// Frame format "<bits><parity><stop>": bits 5-8, parity N/E/O, stop 1/2 (e.g. "8N1", "7E1"). SERIAL_xyz come from ArduinoCore-API.
struct SerialFrame
{
  const char *name;
  uint32_t cfg;
};
#define SERIAL_FRAME(x) {#x, (uint32_t)SERIAL_##x}
static const SerialFrame serial_frames[] = {
    SERIAL_FRAME(5N1), SERIAL_FRAME(6N1), SERIAL_FRAME(7N1), SERIAL_FRAME(8N1),
    SERIAL_FRAME(5N2), SERIAL_FRAME(6N2), SERIAL_FRAME(7N2), SERIAL_FRAME(8N2),
    SERIAL_FRAME(5E1), SERIAL_FRAME(6E1), SERIAL_FRAME(7E1), SERIAL_FRAME(8E1),
    SERIAL_FRAME(5E2), SERIAL_FRAME(6E2), SERIAL_FRAME(7E2), SERIAL_FRAME(8E2),
    SERIAL_FRAME(5O1), SERIAL_FRAME(6O1), SERIAL_FRAME(7O1), SERIAL_FRAME(8O1),
    SERIAL_FRAME(5O2), SERIAL_FRAME(6O2), SERIAL_FRAME(7O2), SERIAL_FRAME(8O2),
};

static bool parse_serial_format(const char *s, uint32_t &cfg)
{
  for (size_t i = 0; i < sizeof(serial_frames) / sizeof(serial_frames[0]); i++)
  {
    if (strcasecmp(s, serial_frames[i].name) == 0)
    {
      cfg = serial_frames[i].cfg;
      return true;
    }
  }
  return false;
}

static int lua_serial_open(lua_State *L)
{
  int uart_num = (int)luaL_checkinteger(L, 1);
  long baud = (long)luaL_optinteger(L, 2, 115200);
  int rx_pin = (int)luaL_optinteger(L, 3, -1);
  int tx_pin = (int)luaL_optinteger(L, 4, -1);
  const char *format = luaL_optstring(L, 5, "8N1");

  uint32_t frame_cfg = (uint32_t)SERIAL_8N1;
  if (!parse_serial_format(format, frame_cfg))
    return push_error_result(L, "invalid serial format (expected e.g. \"8N1\", \"7E1\")");

  Stream *stream_port = resolve_uart_port(uart_num);
  if (!stream_port)
    return push_error_result(L, "invalid or unsupported UART port number");

  // Port-specific initialization
  if (uart_num == 0)
  {
    // Serial (UART0 or USB CDC)
    Serial.begin(baud);
  }
  else
  {
    // Secondary hardware ports (Serial1, Serial2)
#if defined(ESP32)
    HardwareSerial *hw_port = static_cast<HardwareSerial *>(stream_port);
    if (rx_pin >= 0 && tx_pin >= 0)
      hw_port->begin(baud, frame_cfg, rx_pin, tx_pin);
    else
      hw_port->begin(baud, frame_cfg);
#elif defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350)
    // setRX()/setTX() only exist on the concrete SerialUART class of the arduino-pico core, not on
    // arduino::HardwareSerial: cast to the concrete type and call them before begin() (ignored once started).
    SerialUART *uart_port = static_cast<SerialUART *>(stream_port);
    if (rx_pin >= 0)
      uart_port->setRX(rx_pin);
    if (tx_pin >= 0)
      uart_port->setTX(tx_pin);
    uart_port->begin(baud, (uint16_t)frame_cfg);
#else
    HardwareSerial *hw_port = static_cast<HardwareSerial *>(stream_port);
    hw_port->begin(baud, (uint16_t)frame_cfg);
#endif
  }

  void *mem = lua_newuserdata(L, sizeof(LuaSerialHandle));
  LuaSerialHandle *sh = new (mem) LuaSerialHandle();
  sh->port = stream_port;
  sh->uart_num = uart_num;
  sh->is_open = true;

  luaL_getmetatable(L, ECBSPEED_SERIAL_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

static const luaL_Reg serial_methods[] = {
    {"close", lua_serial_close},
    {"read", lua_serial_read},
    {"readLine", lua_serial_readLine},
    {"write", lua_serial_write},
    {"available", lua_serial_available},
    {"clear", lua_serial_clear},
    {"flush", lua_serial_flush},
    {"isOpen", lua_serial_is_open},
    {"__gc", lua_serial_gc},
    {"__tostring", lua_serial_tostring},
    {NULL, NULL}};

static const luaL_Reg serial_module[] = {
    {"open", lua_serial_open},
    {"close", lua_serial_close},
    {"read", lua_serial_read},
    {"readLine", lua_serial_readLine},
    {"write", lua_serial_write},
    {"available", lua_serial_available},
    {"clear", lua_serial_clear},
    {"flush", lua_serial_flush},
    {"isOpen", lua_serial_is_open},
    {NULL, NULL}};

// clang-format off
void luaRegisterSerial(lua_State *L) {
    luaL_newmetatable(L, ECBSPEED_SERIAL_HANDLE);
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, serial_methods, 0);
    lua_pop(L, 1);

    luaL_newlib(L, serial_module);
    lua_setglobal(L, "serial");
}
// clang-format on