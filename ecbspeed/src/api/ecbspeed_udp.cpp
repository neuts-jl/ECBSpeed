#include <WiFi.h>
#include "ecbspeed_udp.h"

#if !defined(ARDUINO_ARCH_ESP32)
  #include <WiFiUdp.h>
#endif


const char *udp_help_text =
    "udp        : Direct UDP Peer-to-Peer Communication (ESP32 / Pico W)\r\n"
    "udp.start([port])                 : Starts UDP listener on specified port (default: 8888)\r\n"
    "udp.stop()                        : Stops UDP listener and frees resources\r\n"
    "udp.ip()                          : Returns current IP address\r\n"
    "udp.send(ip, port, data)          : Sends string/bytes to target IP and port\r\n"
    "udp.broadcast(port, data)         : Sends broadcast packet\r\n"
    "udp.onReceive(cb)                 : cb(ip, port, data) called on received message\r\n";

static const size_t UDP_MAX_PAYLOAD = 512;

static bool udp_started = false;
static WiFiUDP udpSocket;
static uint16_t local_port = 8888;
static uint8_t recv_buffer[UDP_MAX_PAYLOAD];

static bool doUdpStart(lua_State *L, uint16_t port, String &errOut)
{
  if (udp_started)
    return true;

  if (WiFi.status() != WL_CONNECTED)
  {
    errOut = "Wi-Fi not connected.";
    return false;
  }

  local_port = port;
  if (!udpSocket.begin(local_port))
  {
    errOut = "Failed to bind UDP port.";
    return false;
  }

  udp_started = true;
  TRACE(TL_INFO, "UDP started on port %d", local_port);

  lua_getglobal(L, "udp");
  lua_pushboolean(L, true);
  lua_setfield(L, -2, "_started");
  lua_pop(L, 1);

  return true;
}

static void doUdpStop(lua_State *L)
{
  if (!udp_started)
    return;

  udp_started = false;
  udpSocket.stop();

  lua_getglobal(L, "udp");
  lua_pushboolean(L, false);
  lua_setfield(L, -2, "_started");
  lua_pop(L, 1);

  TRACE(TL_INFO, "UDP stopped.");
}

static int lua_udp_start(lua_State *L)
{
  uint16_t port = (uint16_t)luaL_optinteger(L, 1, 8888);
  String err;
  if (!doUdpStart(L, port, err))
    return push_error_result(L, err.c_str());
  return push_success_result(L);
}

void stopUdp(void)
{
  lua_State *L = get_global_lua_state();
  if (L)
    doUdpStop(L);
}

static int lua_udp_stop(lua_State *L)
{
  doUdpStop(L);
  return push_success_result(L);
}

static int lua_udp_ip(lua_State *L)
{
  lua_pushstring(L, WiFi.localIP().toString().c_str());
  return 1;
}

static int lua_udp_send(lua_State *L)
{
  if (!udp_started)
    return push_error_result(L, "udp.start() before sending.");

  const char *ipStr = luaL_checkstring(L, 1);
  uint16_t port = (uint16_t)luaL_checkinteger(L, 2);
  size_t dataLen = 0;
  const char *data = luaL_checklstring(L, 3, &dataLen);

  IPAddress targetIP;
  if (!targetIP.fromString(ipStr))
    return push_error_result(L, "Invalid IP address format.");

  udpSocket.beginPacket(targetIP, port);
  udpSocket.write((const uint8_t *)data, dataLen);
  if (!udpSocket.endPacket())
    return push_error_result(L, "UDP send failed.");

  return push_success_result(L);
}

static int lua_udp_broadcast(lua_State *L)
{
  if (!udp_started)
    return push_error_result(L, "udp.start() before sending.");

  uint16_t port = (uint16_t)luaL_checkinteger(L, 1);
  size_t dataLen = 0;
  const char *data = luaL_checklstring(L, 2, &dataLen);
#if defined(ARDUINO_ARCH_RP2040)
  IPAddress ip = WiFi.localIP();
  IPAddress subnet = WiFi.subnetMask();
  IPAddress broadcastIP(
    ip[0] | ~subnet[0],
    ip[1] | ~subnet[1],
    ip[2] | ~subnet[2],
    ip[3] | ~subnet[3]
  );
#else
  IPAddress broadcastIP = WiFi.broadcastIP();
#endif
  udpSocket.beginPacket(broadcastIP, port);
  udpSocket.write((const uint8_t *)data, dataLen);
  if (!udpSocket.endPacket())
    return push_error_result(L, "UDP broadcast failed.");

  return push_success_result(L);
}

static int lua_udp_onReceive(lua_State *L)
{
  luaL_checktype(L, 1, LUA_TFUNCTION);
  lua_getglobal(L, "udp");
  lua_pushvalue(L, 1);
  lua_setfield(L, -2, "_onReceive");
  lua_pop(L, 1);
  TRACE(TL_INFO, "UDP receive callback registered.");
  return push_success_result(L);
}

// To be called regularly in the main C++ loop
bool processUdp(void)
{
  if (!udp_started)
    return false;

  int packetSize = udpSocket.parsePacket();
  if (packetSize > 0)
  {
    int readLen = udpSocket.read(recv_buffer, UDP_MAX_PAYLOAD);
    if (readLen > 0)
    {
      lua_State *L = get_global_lua_state();
      lua_getglobal(L, "udp");
      lua_getfield(L, -1, "_onReceive");
      if (lua_isfunction(L, -1))
      {
        lua_pushstring(L, udpSocket.remoteIP().toString().c_str());
        lua_pushinteger(L, udpSocket.remotePort());
        lua_pushlstring(L, (const char *)recv_buffer, readLen);
        callLuaFunction(L, 3, 0);
      }
      else
      {
        lua_pop(L, 1);
      }
      lua_pop(L, 1); // udp table
    }
  }
  return true;
}

static const luaL_Reg udp_lib[] = 
{
    {"start",       lua_udp_start},
    {"stop",        lua_udp_stop},
    {"ip",          lua_udp_ip},
    {"send",        lua_udp_send},
    {"broadcast",   lua_udp_broadcast},
    {"onReceive",   lua_udp_onReceive},
    {NULL, NULL}
};

void luaRegisterUdp(lua_State *L)
{
  luaL_newlib(L, udp_lib);
  lua_setglobal(L, "udp");
}
