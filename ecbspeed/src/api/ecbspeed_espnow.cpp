#if defined(ARDUINO_ARCH_ESP32)
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "ecbspeed_espnow.h"

const char *espnow_help_text =
    "espnow     : ESP-NOW for ESP32\r\n"
    "espnow.init([channel])            : Initializes ESP-NOW (without automatic loop)\r\n"
    "espnow.start([channel])           : Initializes then starts\r\n"
    "espnow.stop()                     : Stops ESP-NOW and frees resources\r\n"
    "espnow.mac()                      : Returns the board's MAC address (\"AA:BB:CC:DD:EE:FF\")\r\n"
    "espnow.addPeer(mac, [channel], [encrypt]) : Registers a peer (mac in format \"AA:BB:CC:DD:EE:FF\")\r\n"
    "espnow.removePeer(mac)            : Removes a peer\r\n"
    "espnow.send(mac, data)            : Sends a string (250 bytes max) to a peer, or broadcast\r\n"
    "                                    with mac = \"FF:FF:FF:FF:FF:FF\"\r\n"
    "espnow.onReceive(cb)              : cb(mac, data, rssi) called on every received message\r\n"
    "espnow.onSent(cb)                 : cb(mac, success) called after every send\r\n\r\n"
    "Example:\r\n"
    "  espnow.onReceive(function(mac, data, rssi)\r\n"
    "    print(\"received from \" .. mac .. \": \" .. data .. \" (\" .. rssi .. \" dBm)\")\r\n"
    "  end)\r\n"
    "  espnow.addPeer(\"FF:FF:FF:FF:FF:FF\")\r\n"
    "  espnow.start()\r\n"
    "  espnow.send(\"FF:FF:FF:FF:FF:FF\", \"hello\")";

// Max ESP-NOW payload (protocol limit).
static const size_t ESPNOW_MAX_PAYLOAD = 250;

struct RecvMsg
{
  uint8_t mac[6];
  uint8_t data[ESPNOW_MAX_PAYLOAD];
  int len;
  int rssi;
};

struct SentMsg
{
  uint8_t mac[6];
  bool success;
};

static bool espnow_started = false;
static lua_State *g_L = nullptr;
static QueueHandle_t recvQueue = nullptr;
static QueueHandle_t sentQueue = nullptr;

static const int RECV_QUEUE_LEN = 16;
static const int SENT_QUEUE_LEN = 16;

static void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
  if (!recvQueue || !info)
    return;

  RecvMsg msg;
  memcpy(msg.mac, info->src_addr, 6);
  msg.len = (len > (int)ESPNOW_MAX_PAYLOAD) ? (int)ESPNOW_MAX_PAYLOAD : len;
  memcpy(msg.data, data, msg.len);
  msg.rssi = (info->rx_ctrl) ? info->rx_ctrl->rssi : 0;

  xQueueSend(recvQueue, &msg, 0);
}

static void onEspNowSent(const uint8_t *mac_addr, esp_now_send_status_t status)
{
  if (!sentQueue || !mac_addr)
    return;

  SentMsg msg;
  memcpy(msg.mac, mac_addr, 6);
  msg.success = (status == ESP_NOW_SEND_SUCCESS);

  xQueueSend(sentQueue, &msg, 0);
}

// --- MAC helpers ---

static bool parseMac(const char *str, uint8_t out[6])
{
  unsigned int b[6];
  if (!str)
    return false;
  if (sscanf(str, "%2x:%2x:%2x:%2x:%2x:%2x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6)
    return false;
  for (int i = 0; i < 6; i++)
    out[i] = (uint8_t)b[i];
  return true;
}

static void macToStr(const uint8_t mac[6], char out[18])
{
  snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static bool doEspNowInit(lua_State *L, int channel, String &errOut)
{
  if (espnow_started)
    return true;

  if (WiFi.getMode() == WIFI_MODE_NULL)
    WiFi.mode(WIFI_STA);

  // Needed on ESP32-C6: without an explicit disconnect() the Wi-Fi stack may silently drop ESP-NOW
  // reception. Skipped when already connected to a router.
  if (WiFi.status() != WL_CONNECTED)
    WiFi.disconnect();

  // Disable Wi-Fi power-save: it can drop ESP-NOW packets silently.
  esp_wifi_set_ps(WIFI_PS_NONE);

  // Align PHY protocols between mixed chips (ESP32-C6 Wi-Fi 6 <-> classic ESP32 b/g/n).
  esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);

  // Force the channel only when not connected to a router (it would break the connection).
  if (channel > 0 && WiFi.status() != WL_CONNECTED)
    esp_wifi_set_channel((uint8_t)channel, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK)
  {
    errOut = "esp_now_init failed.";
    return false;
  }

  recvQueue = xQueueCreate(RECV_QUEUE_LEN, sizeof(RecvMsg));
  sentQueue = xQueueCreate(SENT_QUEUE_LEN, sizeof(SentMsg));
  if (!recvQueue || !sentQueue)
  {
    esp_now_deinit();
    errOut = "Failed to create internal ESP-NOW queues";
    return false;
  }

  g_L = L;
  esp_now_register_recv_cb(onEspNowRecv);
  esp_now_register_send_cb(onEspNowSent);

  espnow_started = true;

  // Log the channel in use (helps diagnose a mismatch between boards).
  {
    uint8_t primaryChan = 0;
    wifi_second_chan_t secondChan;
    if (esp_wifi_get_channel(&primaryChan, &secondChan) == ESP_OK)
      printlnConsole(String("espnow: channel=") + primaryChan);
  }

  TRACE(TL_INFO, "ESP-NOW initialized.");

  lua_getglobal(L, "espnow");
  lua_pushboolean(L, true);
  lua_setfield(L, -2, "_started");
  lua_pop(L, 1);

  return true;
}

static void doEspNowStop(lua_State *L)
{
  if (!espnow_started)
    return;

  espnow_started = false;
  esp_now_unregister_recv_cb();
  esp_now_unregister_send_cb();
  esp_now_deinit();

  if (recvQueue)
  {
    vQueueDelete(recvQueue);
    recvQueue = nullptr;
  }
  if (sentQueue)
  {
    vQueueDelete(sentQueue);
    sentQueue = nullptr;
  }

  lua_getglobal(L, "espnow");
  lua_pushboolean(L, false);
  lua_setfield(L, -2, "_started");
  lua_pop(L, 1);

  TRACE(TL_INFO, "ESP-NOW stopped.");
}

static int lua_espnow_init(lua_State *L)
{
  int channel = luaL_optinteger(L, 1, 0);
  String err;
  if (!doEspNowInit(L, channel, err))
    return push_error_result(L, err.c_str());
  return push_success_result(L);
}

static int lua_espnow_start(lua_State *L)
{
  int channel = luaL_optinteger(L, 1, 0);

  String err;
  if (!doEspNowInit(L, channel, err))
    return push_error_result(L, err.c_str());

  return push_success_result(L);
}

void stopEspnow(void)
{
  lua_State *L = get_global_lua_state();
  if (L)
    doEspNowStop(L);
}

static int lua_espnow_stop(lua_State *L)
{
  doEspNowStop(L);
  return push_success_result(L);
}

static int lua_espnow_mac(lua_State *L)
{
  lua_pushstring(L, WiFi.macAddress().c_str());
  return 1;
}

static int lua_espnow_addPeer(lua_State *L)
{
  const char *macStr = luaL_checkstring(L, 1);
  int channel = luaL_optinteger(L, 2, 0);
  bool encrypt = lua_isboolean(L, 3) ? lua_toboolean(L, 3) : false;

  uint8_t mac[6];
  if (!parseMac(macStr, mac))
    return push_error_result(L, "Invalid MAC address (reduired format AA:BB:CC:DD:EE:FF).");

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = channel;
  peer.encrypt = encrypt;
  peer.ifidx = WIFI_IF_STA;

  esp_err_t err = esp_now_add_peer(&peer);
  if (err != ESP_OK && err != ESP_ERR_ESPNOW_EXIST)
    return push_error_result(L, "esp_now_add_peer failed.");

  if (err == ESP_ERR_ESPNOW_EXIST)
  {
    TRACE(TL_INFO, "Peer already registered: %s", macStr);
  }
  else
  {
    TRACE(TL_INFO, "Peer added: %s (channel %d, encrypt %s).", macStr, channel, encrypt ? "on" : "off");
  }

  return push_success_result(L);
}

static int lua_espnow_removePeer(lua_State *L)
{
  const char *macStr = luaL_checkstring(L, 1);

  uint8_t mac[6];
  if (!parseMac(macStr, mac))
    return push_error_result(L, "Invalid MAC address (expected format: AA:BB:CC:DD:EE:FF).");

  if (esp_now_del_peer(mac) == ESP_OK)
  {
    TRACE(TL_INFO, "Peer removed: %s", macStr);
  }
  return push_success_result(L);
}

static int lua_espnow_send(lua_State *L)
{
  if (!espnow_started)
    return push_error_result(L, "espnow.init() ou espnow.start() before.");

  const char *macStr = luaL_checkstring(L, 1);
  size_t dataLen = 0;
  const char *data = luaL_checklstring(L, 2, &dataLen);

  if (dataLen > ESPNOW_MAX_PAYLOAD)
    return push_error_result(L, "Message too long (250 bytes max in ESP-NOW).");

  uint8_t mac[6];
  if (!parseMac(macStr, mac))
    return push_error_result(L, "Invalid MAC address (expected format: AA:BB:CC:DD:EE:FF).");

  if (esp_now_send(mac, (const uint8_t *)data, dataLen) != ESP_OK)
    return push_error_result(L, "esp_now_send failed.");

  TRACE(TL_DEBUG, "ESP-NOW message queued for %s (%u bytes).", macStr, (unsigned int)dataLen);
  return push_success_result(L);
}

static int lua_espnow_onReceive(lua_State *L)
{
  luaL_checktype(L, 1, LUA_TFUNCTION);
  lua_getglobal(L, "espnow");
  lua_pushvalue(L, 1);
  lua_setfield(L, -2, "_onReceive");
  lua_pop(L, 1);
  TRACE(TL_INFO, "ESP-NOW receive callback registered.");
  return push_success_result(L);
}

static int lua_espnow_onSent(lua_State *L)
{
  luaL_checktype(L, 1, LUA_TFUNCTION);
  lua_getglobal(L, "espnow");
  lua_pushvalue(L, 1);
  lua_setfield(L, -2, "_onSent");
  lua_pop(L, 1);
  TRACE(TL_INFO, "ESP-NOW sent callback registered.");
  return push_success_result(L);
}

bool processEspnow(void)
{
  if (!espnow_started)
    return false;
  lua_State *L = get_global_lua_state();
  const int MAX_EVENTS_PER_CALL = 8;
  int handled = 0;
  char macStr[18];

  RecvMsg rmsg;
  while (handled < MAX_EVENTS_PER_CALL && xQueueReceive(recvQueue, &rmsg, 0) == pdTRUE)
  {
    printlnConsole("receive");
    handled++;
    macToStr(rmsg.mac, macStr);
    TRACE(TL_DEBUG, "ESP-NOW message received from %s (%d bytes, %d dBm).", macStr, rmsg.len, rmsg.rssi);
    lua_getglobal(L, "espnow");
    lua_getfield(L, -1, "_onReceive");
    if (lua_isfunction(L, -1))
    {
      macToStr(rmsg.mac, macStr);
      lua_pushstring(L, macStr);
      lua_pushlstring(L, (const char *)rmsg.data, rmsg.len);
      lua_pushinteger(L, rmsg.rssi);
      callLuaFunction(L, 3, 0);
    }
    else
      lua_pop(L, 1);
    lua_pop(L, 1); // espnow table
  }

  SentMsg smsg;
  while (handled < MAX_EVENTS_PER_CALL && xQueueReceive(sentQueue, &smsg, 0) == pdTRUE)
  {
    handled++;
    macToStr(smsg.mac, macStr);
    TRACE(TL_DEBUG, "ESP-NOW send to %s: %s.", macStr, smsg.success ? "success" : "failed");
    lua_getglobal(L, "espnow");
    lua_getfield(L, -1, "_onSent");
    if (lua_isfunction(L, -1))
    {
      macToStr(smsg.mac, macStr);
      lua_pushstring(L, macStr);
      lua_pushboolean(L, smsg.success);
      callLuaFunction(L, 2, 0);
    }
    else
      lua_pop(L, 1);
    lua_pop(L, 1);
  }
  return true;
}

// clang-format off
static const luaL_Reg espnow_lib[] = 
{
    {"init",        lua_espnow_init},
    {"start",       lua_espnow_start},
    {"stop",        lua_espnow_stop},
    {"mac",         lua_espnow_mac},
    {"addPeer",     lua_espnow_addPeer},
    {"removePeer",  lua_espnow_removePeer},
    {"send",        lua_espnow_send},
    {"onReceive",   lua_espnow_onReceive},
    {"onSent",      lua_espnow_onSent},
    {NULL, NULL}
};
// clang-format on

void luaRegisterEspNow(lua_State *L)
{
  luaL_newlib(L, espnow_lib);
  lua_setglobal(L, "espnow");
}
#endif