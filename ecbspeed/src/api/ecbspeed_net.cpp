#include "ecbspeed_net.h"
#include "ecbspeed_fs.h"

const char *net_help_text =
    "net        : Network and Internet management module\r\n"
#if defined(ARDUINO_ARCH_ESP32)
    "net.ping(host, [count])         : Displays ICMP ping output in terminal\r\n"
    "net.pings(host, [count])        : Returns ICMP ping results in a Lua table\r\n"
#endif
    "net.wget(url, [filepath])       : Downloads HTTP/HTTPS resource (to file or string)\r\n"
    "net.get(url)                    : Performs HTTP GET and returns content\r\n"
    "net.post(url, payload, [type])  : Performs HTTP POST request\r\n"
    "net.resolve(hostname)           : Resolves hostname to IP address string\r\n"
    "net.send(ip, port, data)        : Sends a fast UDP packet\r\n"
    "net.time([ntp_server])          : Synchronizes internal RTC via NTP";

#if defined(ARDUINO_ARCH_ESP32)
struct PingStats
{
  uint32_t sent;
  uint32_t received;
  uint32_t total_time_ms;
  uint32_t min_time_ms;
  uint32_t max_time_ms;
  uint32_t last_send_time;
  ip_addr_t target_ip;
};

static void cmd_ping_on_success(esp_ping_handle_t hdl, void *args)
{
  uint8_t ttl = 64;
  uint16_t seq = 0;
  ip_addr_t target_addr;

  PingStats *stats = (PingStats *)args;
  uint32_t elapsed_time = millis() - stats->last_send_time;

  esp_ping_get_profile(hdl, ESP_PING_PROF_SEQNO, &seq, sizeof(seq));
  esp_ping_get_profile(hdl, ESP_PING_PROF_TTL, &ttl, sizeof(ttl));
  esp_ping_get_profile(hdl, ESP_PING_PROF_IPADDR, &target_addr, sizeof(target_addr));

  stats->received++;
  stats->total_time_ms += elapsed_time;
  if (elapsed_time < stats->min_time_ms)
    stats->min_time_ms = elapsed_time;
  if (elapsed_time > stats->max_time_ms)
    stats->max_time_ms = elapsed_time;

  char ip_str[16];
  inet_ntoa_r(target_addr.u_addr.ip4, ip_str, sizeof(ip_str));
  printfConsole("Reply from %s: bytes=32 time=%dms TTL=%d seq=%d\r\n", ip_str, elapsed_time, ttl, seq);
}

static void cmd_ping_on_timeout(esp_ping_handle_t hdl, void *args)
{
  uint16_t seq = 0;
  esp_ping_get_profile(hdl, ESP_PING_PROF_SEQNO, &seq, sizeof(seq));
  printfConsole("Request timed out (seq=%d)\r\n", seq);
}

static void silent_ping_on_success(esp_ping_handle_t hdl, void *args)
{
  PingStats *stats = (PingStats *)args;
  uint32_t elapsed_time = millis() - stats->last_send_time;

  stats->received++;
  stats->total_time_ms += elapsed_time;
  if (elapsed_time < stats->min_time_ms)
    stats->min_time_ms = elapsed_time;
  if (elapsed_time > stats->max_time_ms)
    stats->max_time_ms = elapsed_time;
}

static void silent_ping_on_timeout(esp_ping_handle_t hdl, void *args) {}

static bool execute_ping(const char *host, int count, PingStats &stats, bool verbose)
{
  memset(&stats, 0, sizeof(PingStats));
  stats.min_time_ms = 999999;

  // Safe DNS resolution (avoids pointer access violation crashes)
  struct hostent *he = gethostbyname(host);
  if (!he || !he->h_addr_list || !he->h_addr_list[0])
  {
    return false;
  }

  ip_addr_t target_addr;
  target_addr.u_addr.ip4.addr = ((struct in_addr *)(he->h_addr_list[0]))->s_addr;
  target_addr.type = IPADDR_TYPE_V4;
  stats.target_ip = target_addr;

  esp_ping_config_t ping_config = ESP_PING_DEFAULT_CONFIG();
  ping_config.target_addr = target_addr;
  ping_config.count = 1;
  ping_config.interval_ms = 1000;
  ping_config.timeout_ms = 1000;

  esp_ping_callbacks_t cbs;
  memset(&cbs, 0, sizeof(cbs));
  cbs.cb_args = &stats;

  if (verbose)
  {
    cbs.on_ping_success = cmd_ping_on_success;
    cbs.on_ping_timeout = cmd_ping_on_timeout;
  }
  else
  {
    cbs.on_ping_success = silent_ping_on_success;
    cbs.on_ping_timeout = silent_ping_on_timeout;
  }

  stats.sent = count;

  for (int i = 0; i < count; i++)
  {
    esp_ping_handle_t ping_handle = NULL;
    if (esp_ping_new_session(&ping_config, &cbs, &ping_handle) == ESP_OK)
    {
      stats.last_send_time = millis();
      esp_ping_start(ping_handle);

      uint32_t start_wait = millis();
      while ((millis() - start_wait) < 1100)
      {
        vtDelay(10);

        uint32_t completed = 0;
        esp_ping_get_profile(ping_handle, ESP_PING_PROF_SEQNO, &completed, sizeof(completed));
        if (completed >= 1)
          break;
      }

      esp_ping_stop(ping_handle);
      esp_ping_delete_session(ping_handle);
    }

    // Pause to avoid flooding the network
    if (i < count - 1)
      vtDelay(500);
  }

  if (stats.received == 0)
    stats.min_time_ms = 0;
  return stats.received > 0;
}

static int lua_net_ping(lua_State *L)
{
  const char *host = luaL_checkstring(L, 1);
  int count = (int)luaL_optinteger(L, 2, 4);

  if (WiFi.status() != WL_CONNECTED)
  {
    return push_error_result(L, "Wi-Fi not connected");
  }

  // Safe resolution before printing
  struct hostent *he = gethostbyname(host);
  if (!he || !he->h_addr_list || !he->h_addr_list[0])
  {
    char err_msg[64];
    snprintf(err_msg, sizeof(err_msg), "Could not resolve host %s", host);
    return push_error_result(L, err_msg);
  }

  char ip_str[16];
  inet_ntoa_r(((struct in_addr *)(he->h_addr_list[0]))->s_addr, ip_str, sizeof(ip_str));
  printfConsole("\r\nPinging %s [%s] with 32 bytes of data:\r\n", host, ip_str);

  PingStats stats;
  bool ok = execute_ping(host, count, stats, true);

  uint32_t lost = stats.sent - stats.received;
  uint32_t loss_pct = (lost * 100) / (stats.sent > 0 ? stats.sent : 1);
  uint32_t avg_time = (stats.received > 0) ? (stats.total_time_ms / stats.received) : 0;

  printfConsole("\r\nPing statistics for %s:\r\n", ip_str);
  printfConsole("    Packets: Sent = %u, Received = %u, Lost = %u (%u%% loss)\r\n", stats.sent, stats.received, lost, loss_pct);
  if (stats.received > 0)
  {
    printfConsole("Approximate round trip times in milli-seconds:\r\n");
    printfConsole("    Minimum = %ums, Maximum = %ums, Average = %ums\r\n", stats.min_time_ms, stats.max_time_ms, avg_time);
  }
  printlnConsole();

  TRACE(TL_INFO, "Ping completed: %s [%s], %u/%u received.", host, ip_str,
        (unsigned int)stats.received, (unsigned int)stats.sent);

  if (!ok)
    return push_error_result(L, "Ping failed (100% loss)");

  return push_success_result(L);
}

static int lua_net_pings(lua_State *L)
{
  const char *host = luaL_checkstring(L, 1);
  int count = (int)luaL_optinteger(L, 2, 4);

  if (WiFi.status() != WL_CONNECTED)
    return push_error_result(L, "Wi-Fi not connected");

  PingStats stats;
  bool ok = execute_ping(host, count, stats, false);
  if (!ok)
    return push_error_result(L, "Ping failed or host unreachable");

  char ip_str[16] = "0.0.0.0";
  inet_ntoa_r(stats.target_ip.u_addr.ip4, ip_str, sizeof(ip_str));

  TRACE(TL_INFO, "Ping completed: %s [%s], %u/%u received.", host, ip_str,
        (unsigned int)stats.received, (unsigned int)stats.sent);

  lua_pushboolean(L, true);
  lua_createtable(L, 0, 8);

  lua_pushstring(L, host);
  lua_setfield(L, -2, "host");

  lua_pushstring(L, ip_str);
  lua_setfield(L, -2, "ip");

  lua_pushinteger(L, stats.sent);
  lua_setfield(L, -2, "sent");

  lua_pushinteger(L, stats.received);
  lua_setfield(L, -2, "received");

  uint32_t lost = stats.sent - stats.received;
  lua_pushinteger(L, lost);
  lua_setfield(L, -2, "lost");

  lua_pushinteger(L, (lost * 100) / (stats.sent > 0 ? stats.sent : 1));
  lua_setfield(L, -2, "loss");

  lua_pushinteger(L, (stats.received > 0) ? (stats.total_time_ms / stats.received) : 0);
  lua_setfield(L, -2, "avgTime");

  lua_pushboolean(L, true);
  lua_setfield(L, -2, "success");

  return 2;
}
#endif

static int lua_net_wget(lua_State *L)
{
  const char *url = luaL_checkstring(L, 1);
  const char *filepath = luaL_optstring(L, 2, NULL);

  if (WiFi.status() != WL_CONNECTED)
  {
    return push_error_result(L, "Wi-Fi not connected");
  }

  HTTPClient http;
  http.begin(url);
  http.setTimeout(10000);

  int httpCode = http.GET();
  if (httpCode <= 0)
  {
    String err = "HTTP request failed: " + http.errorToString(httpCode);
    http.end();
    return push_error_result(L, err.c_str());
  }

  if (httpCode != HTTP_CODE_OK)
  {
    char err_msg[32];
    snprintf(err_msg, sizeof(err_msg), "HTTP Error code: %d", httpCode);
    http.end();
    return push_error_result(L, err_msg);
  }

  if (filepath != NULL)
  {
    String path = normalizePath(filepath);
    String rel_path;
    fs::FS *fs = get_fs_for_path(path, rel_path);

    if (!fs)
    {
      http.end();
      char err_msg[128];
      snprintf(err_msg, sizeof(err_msg), "Destination filesystem not found for path '%s'", path.c_str());
      return push_error_result(L, err_msg);
    }

    File file = fs->open(rel_path, FILE_WRITE);
    if (!file)
    {
      http.end();
      char err_msg[128];
      snprintf(err_msg, sizeof(err_msg), "Cannot open target file '%s' for writing", path.c_str());
      return push_error_result(L, err_msg);
    }

    WiFiClient *stream = http.getStreamPtr();
    uint8_t buffer[512];
    int len = http.getSize();
    int totalWritten = 0;

    while (http.connected() && (len > 0 || len == -1))
    {
      size_t size = stream->available();
      if (size)
      {
        int c = stream->readBytes(buffer, ((size > sizeof(buffer)) ? sizeof(buffer) : size));
        file.write(buffer, c);
        totalWritten += c;
        if (len > 0)
          len -= c;
      }
      vtDelay(1);
    }

    file.close();
    http.end();

    TRACE(TL_INFO, "Download completed: %s -> %s (%d bytes).", url, path.c_str(), totalWritten);
    lua_pushboolean(L, true);
    lua_pushinteger(L, totalWritten);
    return 2;
  }

  String payload = http.getString();
  http.end();

  TRACE(TL_INFO, "HTTP GET completed: %s (%u bytes).", url, (unsigned int)payload.length());
  lua_pushboolean(L, true);
  lua_pushstring(L, payload.c_str());
  return 2;
}

static int lua_net_get(lua_State *L)
{
  return lua_net_wget(L);
}

static int lua_net_post(lua_State *L)
{
  const char *url = luaL_checkstring(L, 1);
  const char *payload = luaL_checkstring(L, 2);
  const char *content_type = luaL_optstring(L, 3, "text/plain");

  if (WiFi.status() != WL_CONNECTED)
  {
    return push_error_result(L, "Wi-Fi not connected");
  }

  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", content_type);

  int httpCode = http.POST(payload);
  if (httpCode > 0)
  {
    String response = http.getString();
    http.end();
    TRACE(TL_INFO, "HTTP POST completed: %s (code %d).", url, httpCode);
    lua_pushboolean(L, true);
    lua_pushstring(L, response.c_str());
    lua_pushinteger(L, httpCode);
    return 3;
  }

  http.end();
  return push_error_result(L, "POST request failed");
}

static int lua_net_resolve(lua_State *L)
{
  const char *hostname = luaL_checkstring(L, 1);
  char ip_str[16];

#if defined(ARDUINO_ARCH_ESP32)
  struct hostent *he = gethostbyname(hostname);
  if (!he || !he->h_addr_list || !he->h_addr_list[0])
  {
    return push_error_result(L, "Unable to resolve hostname");
  }
  inet_ntoa_r(((struct in_addr *)(he->h_addr_list[0]))->s_addr, ip_str, sizeof(ip_str));
#else
  // gethostbyname()/struct hostent do not exist on the rp2040 core: use the portable WiFi.hostByName() (ESP32 and RP2040).
  IPAddress resolved_ip;
  if (!WiFi.hostByName(hostname, resolved_ip))
  {
    return push_error_result(L, "Unable to resolve hostname");
  }
  snprintf(ip_str, sizeof(ip_str), "%s", resolved_ip.toString().c_str());
#endif

  TRACE(TL_INFO, "Resolved %s to %s.", hostname, ip_str);
  lua_pushboolean(L, true);
  lua_pushstring(L, ip_str);
  return 2;
}

static int lua_net_send(lua_State *L)
{
  const char *ip = luaL_checkstring(L, 1);
  int port = (int)luaL_checkinteger(L, 2);
  const char *data = luaL_checkstring(L, 3);

  WiFiUDP udp;
  udp.beginPacket(ip, port);
  size_t written = udp.write((const uint8_t *)data, strlen(data));
  bool ok = udp.endPacket();

  if (!ok || written == 0)
  {
    return push_error_result(L, "Failed to send UDP packet");
  }

  TRACE(TL_INFO, "UDP packet sent to %s:%d (%u bytes).", ip, port, (unsigned int)written);
  return push_success_result(L);
}

static int lua_net_time(lua_State *L)
{
  const char *ntp_server = luaL_optstring(L, 1, "pool.ntp.org");

#if defined(ARDUINO_ARCH_ESP32)
  configTime(0, 0, ntp_server);

  struct tm timeinfo;
  int timeout = 10;
  while (!getLocalTime(&timeinfo) && timeout > 0)
  {
    vtDelay(500);
    timeout--;
  }

  if (timeout == 0)
    return push_error_result(L, "NTP synchronization timeout");
#else
  // On the rp2040 core, configTime() is actually a 4-argument macro redirecting to NTP.begin(server1, server2, timeoutSec),
  // and there is no getLocalTime(). Start the sync, then wait until time() returns a plausible value (after 2020-01-01).
#if defined(ARDUINO_ARCH_ESP32)
  if (!NTP.begin(ntp_server, ntp_server, 10))
    return push_error_result(L, "Failed to start NTP synchronization");
#else
  NTP.begin(ntp_server, ntp_server, 10);
#endif
  int timeout = 20; // ~10 s (500 ms x 20)
  time_t probe = time(nullptr);
  while (probe < 1577836800L && timeout > 0) // 1577836800 = 2020-01-01 00:00:00 UTC
  {
    vtDelay(500);
    probe = time(nullptr);
    timeout--;
  }

  if (timeout == 0)
  {
    return push_error_result(L, "NTP synchronization timeout");
  }
#endif

  time_t now;
  time(&now);
  TRACE(TL_INFO, "NTP synchronization completed (%s).", ntp_server);
  lua_pushboolean(L, true);
  lua_pushinteger(L, (lua_Integer)now);
  return 2;
}

// clang-format off
static const luaL_Reg net_lib[] = 
{
#if defined(ARDUINO_ARCH_ESP32)
    {"ping",    lua_net_ping},
    {"pings",   lua_net_pings},
#endif    
    {"wget",    lua_net_wget},
    {"get",     lua_net_get},
    {"post",    lua_net_post},
    {"resolve", lua_net_resolve},
    {"send",    lua_net_send},
    {"time",    lua_net_time},
    {NULL, NULL}
};
// clang-format on

void luaRegisterNet(lua_State *L)
{
  luaL_newlib(L, net_lib);
  lua_setglobal(L, "net");
}