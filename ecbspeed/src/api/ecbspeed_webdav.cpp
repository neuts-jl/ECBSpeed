#include "ecbspeed_webdav.h"
#include "ecbspeed_webdav_server.h"

const char *webdav_help_text =
    "webdav     : WebDav server management module\r\n"
    "webdav.start([port])       : Starts WebDav server (default port 80)\r\n"
    "webdav.stop()              : Stops WebDav server\r\n"
    "webdav.showStatus()        : Displays WebDav status in console\r\n"
    "webdav.status()            : Returns a table with WebDAV status metadata\r\n"
    "webdav.isrunning()         : Checks if WebDav server is running (boolean)";

static int dav_port = 80;
static EcbWebDav *dav = nullptr;
static bool dav_started = false;

bool processWebdav(void)
{
  if (!dav_started || dav == nullptr)
    return false;
  dav->handleClient();
  return true;
}

static int lua_webdav_start(lua_State *L)
{
  int port = luaL_optinteger(L, 1, 80);

  // WiFi.getMode() type differs between cores (ESP32 / rp2040): auto
  auto mode = WiFi.getMode();
  bool sta_ok = (mode == WIFI_STA || mode == WIFI_AP_STA) && WiFi.status() == WL_CONNECTED;
  bool ap_ok = (mode == WIFI_AP || mode == WIFI_AP_STA) && (uint32_t)WiFi.softAPIP() != 0;

  if (!sta_ok && !ap_ok)
    return push_error_result(L, "network not connected.");

  stopWebdav(); // clean restart if already active

  dav_port = port;

  // NOTE: the server has no authentication (open access to the filesystem).
  dav = new EcbWebDav();
  if (!dav->begin((uint16_t)dav_port))
  {
    delete dav;
    dav = nullptr;
    return push_error_result(L, "cannot start server.");
  }
  dav_started = true;

  TRACE(TL_INFO,"[webdav] Server started on port %d",port);
  return push_success_result(L);
}

void stopWebdav(void)
{
  if (dav_started)
  {
    if (dav)
    {
      dav->end();
      delete dav;
      dav = nullptr;
    }
    dav_started = false;
    TRACE(TL_INFO,"[webdav] Server stopped.");
  }
}

static int lua_webdav_stop(lua_State *L)
{
  stopWebdav();
  return push_success_result(L);
}

static int lua_webdav_showStatus(lua_State *L)
{
  const int total_width = 70;

  String header = "--- WEBDAV STATUS ";
  int fill_len = total_width - header.length();
  if (fill_len < 3)
    fill_len = 3;

  printConsole(header.c_str());
  for (int i = 0; i < fill_len; i++)
    printConsole("-");
  printConsole("\r\n");

  if (dav_started)
  {
    String ip = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
    printfConsole("  State:      RUNNING\r\n");
    printfConsole("  Port:       %d\r\n", dav_port);
    printfConsole("  URL:        http://%s:%d/\r\n", ip.c_str(), dav_port);
  }
  else
    printfConsole("  State:      STOPPED\r\n");

  for (int i = 0; i < total_width; i++)
    printConsole("-");
  printConsole("\r\n");

  return push_success_result(L);
}

static int lua_webdav_status(lua_State *L)
{
  lua_pushboolean(L, true);
  lua_createtable(L, 0, 3);

  lua_pushboolean(L, dav_started);
  lua_setfield(L, -2, "running");

  lua_pushinteger(L, dav_port);
  lua_setfield(L, -2, "port");

  String ip = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  lua_pushstring(L, ip.c_str());
  lua_setfield(L, -2, "ip");

  return 2;
}

static int lua_webdav_isrunning(lua_State *L)
{
  lua_pushboolean(L, dav_started);
  return 1;
}

// clang-format off
static const luaL_Reg webdav_lib[] = {
    {"start",      lua_webdav_start},
    {"stop",       lua_webdav_stop},
    {"showStatus", lua_webdav_showStatus},
    {"status",     lua_webdav_status},
    {"isrunning",  lua_webdav_isrunning},
    {NULL, NULL}
};
// clang-format on

void luaRegisterWebdav(lua_State *L)
{
  luaL_newlib(L, webdav_lib);
  lua_setglobal(L, "webdav");
}
