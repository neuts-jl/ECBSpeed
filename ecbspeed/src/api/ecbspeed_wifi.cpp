#include "ecbspeed_wifi.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <esp_wifi.h>
#include <Preferences.h>   // last AP that worked (NVS)
#include <mbedtls/pkcs5.h> // PBKDF2: password -> raw PSK ("wpa2" mode)
#else
#include <pico/cyw43_arch.h> // cyw43_wifi_link_status(): precise cause of a failure
#include <LittleFS.h>        // last AP that worked (no Preferences on RP2040)
#endif

const char *wifi_help_text =
    "wifi       : Wifi and network management module\r\n"
    "wifi.connect(\"ssid\", [pwd], [timeout_s], [mode], [channel]) : Connects to this SSID (mesh: tries each AP,\r\n"
    "                               last good one first, then strongest), total timeout default 45s\r\n"
    "                               mode (ESP32): \"auto\" (default), \"wpa2\", \"wpa3\", \"h2e\" (WPA3 H2E+HnP)\r\n"
    "                               channel: 0 = any (default), 1..14 = only an AP on this channel\r\n"
    "wifi.disconnect()              : Disconnects from current Wi-Fi network\r\n"
    "wifi.showScan()                : Displays visible Wi-Fi networks\r\n"
    "wifi.scan()                    : Returns a table of visible Wi-Fi networks\r\n"
    "wifi.showStatus()              : Displays Wi-Fi connection status\r\n"
    "wifi.status()                  : Returns a table with connection metadata\r\n"
    "wifi.isConnected()             : Checks if Wi-Fi is connected (boolean)\r\n"
    "wifi.ip()                      : Returns local IP address string\r\n"
    "wifi.ap(\"ssid\", [pwd])         : Enables local Access Point mode (AP)\r\n"
    "wifi.setSleep([bool])          : Power save on (true) / off (false, faster); no arg = current setting\r\n"
    "wifi.hostname([name])          : Gets/sets the network name shown by the router (applied at next connect),\r\n"
    "                               default ECBSpeed-<version>-<cpu>";

bool wifiStaConnected()
{
#if defined(ARDUINO_ARCH_ESP32)
  return WiFi.status() == WL_CONNECTED;
#else
  WiFiMode_t m = WiFi.getMode();
  return (m == WIFI_STA || m == WIFI_AP_STA) && WiFi.status() == WL_CONNECTED;
#endif
}

#if defined(ARDUINO_ARCH_ESP32)
static const char *get_auth_mode_name(wifi_auth_mode_t authmode)
{
  switch (authmode)
  {
  case WIFI_AUTH_OPEN:
    return "Open";
  case WIFI_AUTH_WEP:
    return "WEP";
  case WIFI_AUTH_WPA_PSK:
    return "WPA";
  case WIFI_AUTH_WPA2_PSK:
    return "WPA2";
  case WIFI_AUTH_WPA_WPA2_PSK:
    return "WPA/WPA2";
  case WIFI_AUTH_WPA3_PSK:
    return "WPA3";
  case WIFI_AUTH_WPA2_WPA3_PSK:
    return "WPA2/WPA3";
  case WIFI_AUTH_WPA2_ENTERPRISE:
    return "WPA2-Ent";
  default:
    return "Protected";
  }
}
#else
// RP2040 (arduino-pico): WiFi.encryptionType() follows the wl_enc_type enum (WiFiNINA style), not the ESP32-only wifi_auth_mode_t.
static const char *get_auth_mode_name(uint8_t authmode)
{
  switch (authmode)
  {
  case ENC_TYPE_NONE:
    return "Open";
  case ENC_TYPE_WEP:
    return "WEP";
  case ENC_TYPE_TKIP: // == ENC_TYPE_WPA
    return "WPA";
  case ENC_TYPE_CCMP: // == ENC_TYPE_WPA2
    return "WPA2";
  case ENC_TYPE_AUTO:
    return "Auto";
  default:
    return "Protected";
  }
}
#endif

// ---- Mesh network: several access points (BSSID) share the same SSID. Scan, then try the APs one by one, best RSSI first:
// some mesh APs may refuse a client (e.g. AUTH_EXPIRE loop) while another AP of the same network accepts it.
struct ApInfo
{
  uint8_t bssid[6];
  int rssi;
  int channel;
};

#define WIFI_MAX_APS 8         // AP candidates kept per scan
#define WIFI_MIN_AP_RSSI -85   // below: too weak to try
#define WIFI_PER_AP_TIMEOUT 8  // s per AP when several candidates

// --- Last good connection ---
// SSID + BSSID + channel of the last AP that connected. ESP32: Preferences (NVS, namespace "wifi"). RP2040: file /.wifi_last
// on LittleFS (the RP2040 Preferences shim stores a single integer, already used by the boot counter).
// Written only when the value changes (flash wear).
struct LastGoodAp
{
  char ssid[33];
  uint8_t bssid[6];
  uint8_t channel;
};

static LastGoodAp lastGood;
static bool lastGoodValid = false;
static bool lastGoodLoaded = false;

#if !defined(ARDUINO_ARCH_ESP32)
static const char *LAST_GOOD_FILE = "/.wifi_last";
#endif

static void loadLastGoodAp()
{
  if (lastGoodLoaded)
    return;
  lastGoodLoaded = true;
  memset(&lastGood, 0, sizeof(lastGood));
#if defined(ARDUINO_ARCH_ESP32)
  Preferences p;
  if (p.begin("wifi", true)) // read-only: fails if the namespace does not exist yet
  {
    String s = p.getString("ssid", "");
    bool ok = s.length() > 0 && s.length() < sizeof(lastGood.ssid) &&
              p.getBytes("bssid", lastGood.bssid, 6) == 6;
    lastGood.channel = p.getUChar("ch", 0);
    p.end();
    if (ok)
    {
      strcpy(lastGood.ssid, s.c_str());
      lastGoodValid = true;
    }
  }
#else
  File f = LittleFS.open(LAST_GOOD_FILE, "r");
  if (f)
  {
    lastGoodValid = (f.read((uint8_t *)&lastGood, sizeof(lastGood)) == sizeof(lastGood)) &&
                    lastGood.ssid[0] && memchr(lastGood.ssid, 0, sizeof(lastGood.ssid));
    f.close();
  }
#endif
}

static void saveLastGoodAp(const char *ssid, const uint8_t *bssid, int channel)
{
  if (strlen(ssid) >= sizeof(lastGood.ssid))
    return;
  if (lastGoodValid && strcmp(lastGood.ssid, ssid) == 0 &&
      memcmp(lastGood.bssid, bssid, 6) == 0 && lastGood.channel == channel)
    return; // unchanged: no flash write
  memset(&lastGood, 0, sizeof(lastGood));
  strcpy(lastGood.ssid, ssid);
  memcpy(lastGood.bssid, bssid, 6);
  lastGood.channel = (uint8_t)channel;
  lastGoodValid = true;
#if defined(ARDUINO_ARCH_ESP32)
  Preferences p;
  if (p.begin("wifi", false))
  {
    p.putString("ssid", lastGood.ssid);
    p.putBytes("bssid", lastGood.bssid, 6);
    p.putUChar("ch", lastGood.channel);
    p.end();
  }
#else
  File f = LittleFS.open(LAST_GOOD_FILE, "w");
  if (f)
  {
    f.write((const uint8_t *)&lastGood, sizeof(lastGood));
    f.close();
  }
#endif
}

// Fills list (max entries) with the APs of this SSID, sorted by decreasing RSSI, except the last AP that worked for this SSID,
// placed first if visible. Returns the number kept.
// total (optional): number of APs of this SSID seen, all channels / RSSI.
// seen (optional): text list of the networks seen in the last scan, for diagnostics.
// channel > 0: keep only the APs of this SSID on that channel.
static int scanAps(const char *ssid, ApInfo *list, int max, int *total,
                   char *seen, size_t seenLen, int channel)
{
  int count = 0;
  if (total)
    *total = 0;
  if (seen && seenLen)
    seen[0] = 0;

  // The 1st scan after radio init is sometimes incomplete: 2 tries
  for (int attempt = 0; attempt < 2 && count == 0; attempt++)
  {
    if (attempt > 0)
      vtDelay(500);
    if (total)
      *total = 0;
    if (seen && seenLen)
      seen[0] = 0;

    int n = WiFi.scanNetworks();
    if (n < 0 && seen && seenLen)
      snprintf(seen, seenLen, "scan failed (%d)", n);
    for (int i = 0; i < n; i++)
    {
      if (seen && seenLen)
      {
        size_t used = strlen(seen);
        if (used + 1 < seenLen)
          snprintf(seen + used, seenLen - used, "%s[%s,%d,ch%d]", used ? " " : "",
                   String(WiFi.SSID(i)).c_str(), (int)WiFi.RSSI(i), (int)WiFi.channel(i));
      }
      if (String(WiFi.SSID(i)) != ssid)
        continue;
      if (total)
        (*total)++;
      if (channel > 0 && WiFi.channel(i) != channel)
        continue;
      // forced channel: try even a weak AP (explicit choice)
      if (channel == 0 && WiFi.RSSI(i) < WIFI_MIN_AP_RSSI)
        continue;

      ApInfo a;
      a.rssi = WiFi.RSSI(i);
      a.channel = WiFi.channel(i);
#if defined(ARDUINO_ARCH_ESP32)
      memcpy(a.bssid, WiFi.BSSID(i), 6);
#else
      WiFi.BSSID(i, a.bssid);
#endif
      // sorted insertion by decreasing RSSI
      int pos = count;
      while (pos > 0 && list[pos - 1].rssi < a.rssi)
        pos--;
      if (pos >= max)
        continue;
      int last = (count < max) ? count : max - 1;
      for (int k = last; k > pos; k--)
        list[k] = list[k - 1];
      list[pos] = a;
      if (count < max)
        count++;
    }
    WiFi.scanDelete();
  }

  // last AP that worked for this SSID: head of the list
  if (lastGoodValid && strcmp(lastGood.ssid, ssid) == 0)
  {
    for (int k = 1; k < count; k++)
    {
      if (memcmp(list[k].bssid, lastGood.bssid, 6) == 0)
      {
        ApInfo a = list[k];
        for (; k > 0; k--)
          list[k] = list[k - 1];
        list[0] = a;
        break;
      }
    }
  }
  return count;
}

// Readable cause of a connection failure
static const char *wifiFailReason(uint8_t st)
{
#if defined(ARDUINO_ARCH_ESP32)
  switch (st)
  {
  case WL_NO_SSID_AVAIL:
    return "SSID not found";
  case WL_CONNECT_FAILED:
    return "authentication/association refused (wrong password or security mode?)";
  case WL_CONNECTION_LOST:
    return "connection lost";
  case WL_DISCONNECTED:
    return "disconnected (no answer, or no IP from DHCP)";
  default:
    return "timeout";
  }
#else
  (void)st;
  switch (cyw43_wifi_link_status(&cyw43_state, CYW43_ITF_STA))
  {
  case CYW43_LINK_BADAUTH:
    return "authentication refused (wrong password or security mode?)";
  case CYW43_LINK_NONET:
    return "access point not found";
  case CYW43_LINK_FAIL:
    return "association failed";
  case CYW43_LINK_JOIN:
    return "associated but no IP address (DHCP)";
  default:
    return "timeout (no answer from access point)";
  }
#endif
}

// ---- Forced security mode (ESP32). On a WPA2/WPA3 (transition) AP the ESP32 picks WPA3-SAE by default; some APs / meshes
// do not answer (AUTH_EXPIRE).
//  "auto": driver default
//  "wpa2": pass the raw PSK (64 hex, PBKDF2) instead of the password: SAE (WPA3) needs the password, so the driver must stay in WPA2-PSK
//  "wpa3": WPA3-SAE mandatory (refuses WPA2), PWE H2E + hunting-and-pecking
//  "h2e" : like "auto" but SAE allows H2E + hunting-and-pecking
#if defined(ARDUINO_ARCH_ESP32)
enum SecMode
{
  SEC_AUTO,
  SEC_WPA2,
  SEC_WPA3,
  SEC_H2E
};

// WPA2 PSK = PBKDF2-HMAC-SHA1(pass, ssid, 4096, 32) as 64 hex characters
static bool wpa2PskHex(const char *ssid, const char *pass, char out[65])
{
  uint8_t pmk[32];
  if (mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA1, (const unsigned char *)pass, strlen(pass),
                                    (const unsigned char *)ssid, strlen(ssid), 4096, 32, pmk) != 0)
    return false;
  for (int i = 0; i < 32; i++)
    snprintf(out + 2 * i, 3, "%02x", pmk[i]);
  return true;
}

// After WiFi.begin(): forces the SAE PWE method (not exposed by the Arduino API)
static void forceSaePweBoth()
{
  wifi_config_t c;
  if (esp_wifi_get_config(WIFI_IF_STA, &c) != ESP_OK)
    return;
  c.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
  esp_wifi_disconnect();
  esp_wifi_set_config(WIFI_IF_STA, &c);
  esp_wifi_connect();
}
#endif

// --- Radio sleep (wifi.setSleep) ---
// -1: not chosen (driver default), 0: radio always on (minimum latency), 1: power saving (100-300 ms latency).
// Pico note: arduino-pico forces "no low power" at each begin(), hence the re-application after each connection.
static int8_t sleepWanted = -1;

static void applySleep()
{
  if (sleepWanted < 0)
    return;
#if defined(ARDUINO_ARCH_ESP32)
  WiFi.setSleep(sleepWanted == 1);
#else
  if (sleepWanted == 1)
    WiFi.defaultLowPowerMode();
  else
    WiFi.noLowPowerMode();
#endif
}

// --- Hostname (wifi.hostname) ---
// Sent to the DHCP server (name shown in the router). Must be set BEFORE the station starts: applied in wifiResetRadio(),
// so it takes effect at the next wifi.connect().
// Default: "ECBSpeed-<version>-<CPU model>", e.g. ECBSpeed-0-1-0-ESP32-S3 (characters other than letters/digits become '-').
static char hostName[33] = "";

static void buildDefaultHostname()
{
  char raw[64];
  snprintf(raw, sizeof(raw), "ECBSpeed-%s-%s", ECBSPEED_VERSION, ecbChipModel());
  size_t n = 0;
  for (const char *p = raw; *p && n < sizeof(hostName) - 1; p++)
  {
    char c = *p;
    bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (!alnum)
    {
      if (n == 0 || hostName[n - 1] == '-')
        continue; // no leading or duplicate '-'
      c = '-';
    }
    hostName[n++] = c;
  }
  while (n > 0 && hostName[n - 1] == '-')
    n--; // no trailing '-'
  hostName[n] = 0;
}

static void applyHostname()
{
  if (!hostName[0])
    buildDefaultHostname();
  WiFi.setHostname(hostName);
}

// Full station reset, like wifi.disconnect() + wifi.connect() by hand: a plain disconnect() sometimes leaves the driver
// still connecting ("sta is connecting, return error" at the next begin()).
static void wifiResetRadio()
{
#if defined(ARDUINO_ARCH_ESP32)
  WiFi.setAutoReconnect(false); // otherwise the driver restarts the previous attempt
#endif
  WiFi.disconnect(true); // radio off
  vtDelay(200);
  applyHostname();     // before the station starts (DHCP)
  WiFi.mode(WIFI_STA); // restarts it
  vtDelay(200);
}

// wifi.connect(ssid, [pwd], [timeout_s], [mode], [channel])
// timeout_s: global timeout, all APs together (each AP gets at most WIFI_PER_AP_TIMEOUT s)
static int lua_wifi_connect(lua_State *L)
{
  const char *ssid = luaL_checkstring(L, 1);
  const char *pass = luaL_optstring(L, 2, NULL);
  int timeout_s = (int)luaL_optinteger(L, 3, 45);
  static const char *const modeNames[] = {"auto", "wpa2", "wpa3", "h2e", NULL};
  int secMode = luaL_checkoption(L, 4, "auto", modeNames);
  int channel = (int)luaL_optinteger(L, 5, 0); // 0 = best AP, all channels
  if (channel < 0 || channel > 14)
    return luaL_argerror(L, 5, "channel must be 0 (auto) or 1..14");
  if (timeout_s < 5)
    timeout_s = 5;
  if (timeout_s > 120)
    timeout_s = 120;
  if (pass && !*pass)
    pass = NULL; // empty password = open network

  TRACE(TL_INFO, "Connecting to %s...", ssid);
  wifiResetRadio(); // start from a clean state (possible previous attempt)

  loadLastGoodAp();
  char seen[200];
  ApInfo aps[WIFI_MAX_APS];
  int total = 0;
  int nAps = scanAps(ssid, aps, WIFI_MAX_APS, &total, seen, sizeof(seen), channel);
  if (nAps > 0)
    TRACE(TL_INFO, "%d AP found for %s, %d candidate(s)%s", total, ssid, nAps,
          channel ? " on the requested channel" : "");
  else if (channel)
  {
    // forced channel: do not connect elsewhere silently
    TRACE(TL_WARN, "Networks seen [ssid,dBm,channel]: %s", seen[0] ? seen : "none");
    static char cmsg[96];
    snprintf(cmsg, sizeof(cmsg), "No AP for %s on channel %d (%d AP on other channels)", ssid, channel, total);
    return push_error_result(L, cmsg);
  }
  else
  {
    TRACE(TL_WARN, "%s not seen in scan (hidden, wrong name, or channel/region not supported?), trying anyway.", ssid);
    TRACE(TL_WARN, "Networks seen [ssid,dBm,channel]: %s", seen[0] ? seen : "none");
  }

#if defined(ARDUINO_ARCH_ESP32)
  const char *key = pass;
  char pskHex[65];
  if (pass)
  {
    // the setting persists in the WiFi object: always set it again
    WiFi.setMinSecurity(secMode == SEC_WPA3 ? WIFI_AUTH_WPA3_PSK : WIFI_AUTH_WPA2_PSK);
    if (secMode == SEC_WPA2)
    {
      if (strlen(pass) < 8 || strlen(pass) > 63)
        return push_error_result(L, "mode \"wpa2\": password must be 8..63 characters");
      if (!wpa2PskHex(ssid, pass, pskHex))
        return push_error_result(L, "mode \"wpa2\": PSK computation failed");
      key = pskHex;
    }
    if (secMode != SEC_AUTO)
      TRACE(TL_INFO, "Security mode forced: %s", modeNames[secMode]);
  }
#else
  const char *key = pass;
  if (secMode == 2 || secMode == 3) // wpa3 / h2e
    TRACE(TL_WARN, "Security mode \"%s\" not supported on this platform, using WPA2.", modeNames[secMode]);
#endif

  // Successive tries: each candidate AP (or a normal connection if none was seen in the scan), until timeout_s runs out.
  const uint32_t start = millis();
  const int attempts = nAps > 0 ? nAps : 1;
  uint8_t st = WL_IDLE_STATUS;
  const char *reason = "timeout";

  for (int a = 0; a < attempts; a++)
  {
    int elapsed_s = (int)((millis() - start) / 1000);
    int remaining = timeout_s - elapsed_s;
    if (remaining < 3)
      break;
    int attemptTimeout = (attempts > 1 && remaining > WIFI_PER_AP_TIMEOUT) ? WIFI_PER_AP_TIMEOUT : remaining;
    const ApInfo *ap = nAps > 0 ? &aps[a] : NULL;

    if (a > 0)
    {
      // stop the previous attempt before trying the next AP
      wifiResetRadio();
    }
    if (ap)
      TRACE(TL_INFO, "Trying AP %d/%d: %02X:%02X:%02X:%02X:%02X:%02X ch%d %d dBm%s",
            a + 1, attempts, ap->bssid[0], ap->bssid[1], ap->bssid[2],
            ap->bssid[3], ap->bssid[4], ap->bssid[5], ap->channel, ap->rssi,
            (lastGoodValid && strcmp(lastGood.ssid, ssid) == 0 &&
             memcmp(lastGood.bssid, ap->bssid, 6) == 0) ? " (last good)" : "");

    // non-blocking begin(): we follow the status ourselves
#if defined(ARDUINO_ARCH_ESP32)
    WiFi.setAutoReconnect(true); // the driver retries during the attempt
    if (ap)
      WiFi.begin(ssid, key, ap->channel, ap->bssid);
    else
      WiFi.begin(ssid, key);
    if (pass && (secMode == SEC_WPA3 || secMode == SEC_H2E))
      forceSaePweBoth();
#else
    WiFi.beginNoBlock(ssid, key, ap ? ap->bssid : nullptr);
#endif

    const int period_ms = 500;
    const int polls = attemptTimeout * 1000 / period_ms;
    int failPolls = 0; // consecutive failed polls
    st = WL_IDLE_STATUS;

    for (int i = 0; i < polls; i++)
    {
      st = WiFi.status();
      if (st == WL_CONNECTED)
        break;
      // persistent failure (5 s): no point waiting for the end of the timeout
      if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL)
      {
        if (++failPolls >= 10)
          break;
      }
      else
        failPolls = 0;
      vtDelay(period_ms);
    }

    if (st == WL_CONNECTED)
    {
      if (ap)
        saveLastGoodAp(ssid, ap->bssid, ap->channel);
      applySleep();
      TRACE(TL_INFO, "Connected to %s (IP %s, %d dBm, ch%d).", ssid, WiFi.localIP().toString().c_str(),
            WiFi.RSSI(), (int)WiFi.channel());
      return push_success_result(L);
    }
    reason = wifiFailReason(st);
    if (ap && a + 1 < attempts)
      TRACE(TL_WARN, "AP %d/%d failed (%s), trying next one...", a + 1, attempts, reason);
  }

#if defined(ARDUINO_ARCH_ESP32)
  WiFi.setAutoReconnect(false); // otherwise the driver keeps trying after the failure
#endif
  WiFi.disconnect(true); // stops any background attempt (radio off)
  static char msg[112];
  snprintf(msg, sizeof(msg), "Connection failed: %s", reason);
  return push_error_result(L, msg);
}

// wifi.setSleep([bool]): true = power saving, false = radio always on (maximum reactivity). Remembered and re-applied at
// each wifi.connect(). Without argument: returns (true, chosen state); nil if never chosen.
static int lua_wifi_setSleep(lua_State *L)
{
  if (lua_isnoneornil(L, 1))
  {
    lua_pushboolean(L, true);
    if (sleepWanted < 0)
      lua_pushnil(L);
    else
      lua_pushboolean(L, sleepWanted == 1);
    return 2;
  }
  luaL_checktype(L, 1, LUA_TBOOLEAN);
  sleepWanted = lua_toboolean(L, 1) ? 1 : 0;
  applySleep();
  TRACE(TL_INFO, "Wi-Fi power save %s.", sleepWanted ? "enabled" : "disabled");
  return push_success_result(L);
}

// wifi.hostname([name]): without argument, returns (true, current name). With an argument: 1..32 characters, letters,
// digits and '-' (not at the start/end). Takes effect at the next wifi.connect().
static int lua_wifi_hostname(lua_State *L)
{
  if (lua_isnoneornil(L, 1))
  {
    if (!hostName[0])
      buildDefaultHostname();
    lua_pushboolean(L, true);
    lua_pushstring(L, hostName);
    return 2;
  }
  size_t len;
  const char *name = luaL_checklstring(L, 1, &len);
  if (len < 1 || len >= sizeof(hostName))
    return push_error_result(L, "hostname must be 1..32 characters");
  for (size_t i = 0; i < len; i++)
  {
    char c = name[i];
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              (c == '-' && i > 0 && i < len - 1);
    if (!ok)
      return push_error_result(L, "hostname: only letters, digits and '-' (not first/last)");
  }
  memcpy(hostName, name, len + 1);
  TRACE(TL_INFO, "Hostname set to %s (applied at next wifi.connect).", hostName);
  return push_success_result(L);
}

static int lua_wifi_disconnect(lua_State *L)
{
  WiFi.disconnect(true);
  TRACE(TL_INFO, "Wi-Fi disconnected.");
  return push_success_result(L);
}

// wifi.showScan(): console output
static int lua_wifi_showScan(lua_State *L)
{
  if (wifiStaConnected())
    return push_error_result(L, "Wi-Fi is connected");
  printlnConsole("Scanning Wi-Fi...");

  WiFi.mode(WIFI_STA);
  vtDelay(100);

  int n = WiFi.scanNetworks();
  const int total_width = 70;

  if (n < 0)
  {
    WiFi.scanDelete();
    return push_error_result(L, "Wi-Fi scan failed");
  }

  if (n == 0)
    printlnConsole("No networks found.");
  else
  {
    String header = String("--- WIFI SCAN [") + n + " Found] ";
    int fill_len = total_width - header.length();
    if (fill_len < 3)
      fill_len = 3;

    printConsole(header);
    for (int i = 0; i < fill_len; i++)
      printConsole("-");
    printConsole("\r\n");

    for (int i = 0; i < n; ++i)
    {
      const char *auth_str = get_auth_mode_name(WiFi.encryptionType(i));
      printfConsole("  %2d: %-26.26s %4d dBm  Ch:%2d  %-10s\r\n",
                    i + 1,
                    String(WiFi.SSID(i)).c_str(),
                    WiFi.RSSI(i),
                    WiFi.channel(i),
                    auth_str);
    }

    for (int i = 0; i < total_width; i++)
      printConsole("-");
    printConsole("\r\n");
  }

  WiFi.scanDelete();
  TRACE(TL_INFO, "Wi-Fi scan completed: %d network(s) found.", n);
  return push_success_result(L);
}

// wifi.scan(): returns a Lua table (true, table)
static int lua_wifi_scan(lua_State *L)
{
  if (wifiStaConnected())
    return push_error_result(L, "Wi-Fi is connected");
  WiFi.mode(WIFI_STA);
  vtDelay(100);

  int n = WiFi.scanNetworks();
  if (n < 0)
  {
    WiFi.scanDelete();
    return push_error_result(L, "Wi-Fi scan failed");
  }

  lua_pushboolean(L, true);
  lua_createtable(L, n, 0);

  for (int i = 0; i < n; ++i)
  {
    lua_createtable(L, 0, 4);

    lua_pushstring(L, String(WiFi.SSID(i)).c_str());
    lua_setfield(L, -2, "ssid");

    lua_pushinteger(L, WiFi.RSSI(i));
    lua_setfield(L, -2, "rssi");

    lua_pushinteger(L, WiFi.channel(i));
    lua_setfield(L, -2, "channel");

    lua_pushstring(L, get_auth_mode_name(WiFi.encryptionType(i)));
    lua_setfield(L, -2, "auth");

    lua_rawseti(L, -2, i + 1);
  }

  WiFi.scanDelete();
  TRACE(TL_INFO, "Wi-Fi scan completed: %d network(s) found.", n);
  return 2;
}

// wifi.showStatus(): console output (ex-lua_wifi_status)
static int lua_wifi_showStatus(lua_State *L)
{
  bool connected = (wifiStaConnected());
  const int total_width = 70;

  String header = "--- WIFI STATUS ";
  int fill_len = total_width - header.length();
  if (fill_len < 3)
    fill_len = 3;

  printConsole(header);
  for (int i = 0; i < fill_len; i++)
    printConsole("-");
  printConsole("\r\n");

  if (connected)
  {
    printfConsole("  State:      CONNECTED\r\n");
    printfConsole("  SSID:       %-30s\r\n", WiFi.SSID().c_str());
    printfConsole("  IP Address: %-30s\r\n", WiFi.localIP().toString().c_str());
    printfConsole("  RSSI:       %d dBm\r\n", WiFi.RSSI());
    printfConsole("  Channel:    %d\r\n", (int)WiFi.channel());
  }
  else
  {
    printfConsole("  State:      DISCONNECTED\r\n");
  }

  printfConsole("  MAC:        %-30s\r\n", WiFi.macAddress().c_str());

  for (int i = 0; i < total_width; i++)
    printConsole("-");
  printConsole("\r\n");

  return push_success_result(L);
}

// wifi.status(): returns a Lua table (true, table) (ex-lua_wifi_info)
static int lua_wifi_status(lua_State *L)
{
  bool connected = (wifiStaConnected());

  lua_pushboolean(L, true);
  lua_createtable(L, 0, 6);
  lua_pushinteger(L, connected ? (int)WiFi.channel() : 0);
  lua_setfield(L, -2, "channel");

  lua_pushboolean(L, connected);
  lua_setfield(L, -2, "connected");

  lua_pushstring(L, connected ? WiFi.SSID().c_str() : "");
  lua_setfield(L, -2, "ssid");

  lua_pushstring(L, connected ? WiFi.localIP().toString().c_str() : "0.0.0.0");
  lua_setfield(L, -2, "ip");

  lua_pushinteger(L, connected ? WiFi.RSSI() : 0);
  lua_setfield(L, -2, "rssi");

  lua_pushstring(L, WiFi.macAddress().c_str());
  lua_setfield(L, -2, "mac");

  return 2;
}

// wifi.isConnected(): plain boolean function
static int lua_wifi_isconnected(lua_State *L)
{
  lua_pushboolean(L, wifiStaConnected());
  return 1;
}

static int lua_wifi_ip(lua_State *L)
{
  if (!wifiStaConnected())
    return push_error_result(L, "Wi-Fi not connected");

  lua_pushboolean(L, true);
  lua_pushstring(L, WiFi.localIP().toString().c_str());
  return 2;
}

static int lua_wifi_ap(lua_State *L)
{
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  const char *ssid = luaL_checkstring(L, 1);
  bool ok = WiFi.softAP(ssid, luaL_optstring(L, 2, NULL));
  if (!ok)
    return push_error_result(L, "Failed to start Access Point");
  TRACE(TL_INFO, "Access Point started: %s (IP %s).", ssid, WiFi.softAPIP().toString().c_str());
  return push_success_result(L);
}

// clang-format off
static const luaL_Reg wifi_lib[] = 
{
    {"connect",     lua_wifi_connect}, 
    {"disconnect",  lua_wifi_disconnect},
    {"showScan",    lua_wifi_showScan},       
    {"scan",        lua_wifi_scan},       
    {"showStatus",  lua_wifi_showStatus},
    {"status",      lua_wifi_status},
    {"isConnected", lua_wifi_isconnected},
    {"ip",          lua_wifi_ip},           
    {"ap",          lua_wifi_ap},
    {"setSleep",    lua_wifi_setSleep},
    {"hostname",    lua_wifi_hostname},
    {NULL, NULL}
};
// clang-format on

void luaRegisterWifi(lua_State *L)
{
  luaL_newlib(L, wifi_lib);
  lua_setglobal(L, "wifi");
}