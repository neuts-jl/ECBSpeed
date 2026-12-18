#include <FS.h>
#include <LittleFS.h>
#include "ecbspeed_httpd.h"
#include "ecbspeed_http_common.h"

const char *httpd_help_text =
    "httpd      : Mini Web Server for ESP32\r\n"
    "httpd.start([port])         : Start server\r\n"
    "httpd.stop()                : Stop the web server\r\n"
    "httpd.root(path)            : Set the static files root directory\r\n"
    "httpd.get(path, cb)         : Register a GET route callback\r\n"
    "httpd.post(path, cb)        : Register a POST route callback\r\n"
    "Callback signature:\r\n"
    "  function(req)\r\n"
    "    return \"HTML string\"\r\n"
    "    -- OR --\r\n"
    "    return { code = 200, type = \"application/json\", body = \"{...}\" }\r\n"
    "  end\r\n\r\n"
    "Example:\r\n"
    "  gpio.mode(2, gpio.OUTPUT)\r\n"
    "  httpd.get(\"/led/on\", function(req) gpio.write(2, 1) return \"LED ON\" end)\r\n"
    "  httpd.get(\"/led/off\", function(req) gpio.write(2, 0) return \"LED OFF\" end)\r\n"
    "  httpd.start(80)";

static WiFiServer server(80);
static bool server_started = false;
static String root_dir = "";

// ---- State of in-flight requests: non-blocking state machine (see processHttpd()) ----
enum HttpClientPhase
{
  HTTPD_READING_HEADERS,
  HTTPD_READING_BODY,
  HTTPD_DONE
};

struct HttpClientState
{
  WiFiClient client;
  bool active = false;
  HttpClientPhase phase = HTTPD_READING_HEADERS;
  String buf; // raw accumulator until the headers are complete
  String method;
  String path;
  String body;
  int contentLength = 0;
  unsigned long headerDeadline = 0;
  unsigned long bodyDeadline = 0;
};

static const int MAX_HTTP_CLIENTS = 4;
static HttpClientState http_clients[MAX_HTTP_CLIENTS];
static const unsigned long HTTP_HEADER_TIMEOUT_MS = 1000;
static const unsigned long HTTP_BODY_TIMEOUT_MS = 500;
// Largest accepted request body: the body is accumulated in a String (+ a Lua copy for the route), so a huge
// Content-Length must not be able to exhaust the heap.
static const int HTTP_MAX_BODY = 16384;

static int register_route(lua_State *L, const char *method)
{
  const char *path = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);

  lua_getglobal(L, "httpd");
  lua_getfield(L, -1, "_routes");
  if (lua_isnil(L, -1))
  {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, "_routes");
  }

  lua_getfield(L, -1, method);
  if (lua_isnil(L, -1))
  {
    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, method);
  }

  lua_pushstring(L, path);
  lua_pushvalue(L, 2);
  lua_settable(L, -3);

  lua_pop(L, 3);
  return 0;
}

static int lua_http_get(lua_State *L)
{
  return register_route(L, "GET");
}

static int lua_http_post(lua_State *L)
{
  return register_route(L, "POST");
}

static int lua_http_root(lua_State *L)
{
  if (lua_isstring(L, 1))
  {
    root_dir = lua_tostring(L, 1);
    if (!root_dir.startsWith("/"))
      root_dir = "/" + root_dir;
    if (root_dir.endsWith("/"))
      root_dir.remove(root_dir.length() - 1);
  }
  else
  {
    root_dir = "";
  }
  return 0;
}

// Call whenever the server stops or restarts: in-flight clients (requests span several processHttpd() calls)
// would otherwise keep a socket that is never served again, leaking connections.
static void closeAllHttpClients()
{
  for (int i = 0; i < MAX_HTTP_CLIENTS; i++)
  {
    if (http_clients[i].active)
    {
      http_clients[i].client.stop();
      http_clients[i] = HttpClientState();
    }
  }
}

static int lua_http_start(lua_State *L)
{
  int port = luaL_optinteger(L, 1, 80);

  // WiFi.getMode() returns different types per core (wifi_mode_t on ESP32, WiFiMode_t on rp2040): auto resolves it.
  auto mode = WiFi.getMode();
  bool sta_ok = (mode == WIFI_STA || mode == WIFI_AP_STA) && WiFi.status() == WL_CONNECTED;
  bool ap_ok = (mode == WIFI_AP || mode == WIFI_AP_STA) && (uint32_t)WiFi.softAPIP() != 0;

  if (!sta_ok && !ap_ok)
    return push_error_result(L, "Network not connected.");

  if (server_started)
  {
    server_started = false;
    server.end();
  }
  closeAllHttpClients();

  server = WiFiServer(port);
  server.begin();
  server_started = true;
  
  TRACE(TL_INFO,"[httpd] Server started on port %d", port);
  return push_success_result(L);
}

void stopHttpd(void)
{
  bool was_started = server_started;
  if (server_started)
  {
    server_started = false;
    server.end();
  }
  closeAllHttpClients();
  if (was_started)
    TRACE(TL_INFO,"[httpd] Server stopped.");
}

static int lua_http_stop(lua_State *L)
{
  stopHttpd();
  return push_success_result(L);
}

// ---- Request reading: non-blocking state machine ----
// Each connection is a small HttpClientState advanced one step per processHttpd() call: only bytes already
// available are consumed, never waiting in place, so a slow client cannot freeze the main loop.
// Timeouts (1000 ms headers, 500 ms body) are checked at each call.

// Splits method/path/Content-Length once "\r\n\r\n" is found in st.buf. The body may already be partly or fully present.
static void parseHttpHeaders(HttpClientState &st, int headerEnd)
{
  String headerPart = st.buf.substring(0, headerEnd);

  int lineEnd = headerPart.indexOf("\r\n");
  String firstLine = (lineEnd == -1) ? headerPart : headerPart.substring(0, lineEnd);

  int space1 = firstLine.indexOf(' ');
  int space2 = firstLine.indexOf(' ', space1 + 1);
  st.method = "GET";
  st.path = "/";
  if (space1 != -1 && space2 != -1)
  {
    st.method = firstLine.substring(0, space1);
    st.path = firstLine.substring(space1 + 1, space2);
  }

  int queryIndex = st.path.indexOf('?');
  if (queryIndex != -1)
    st.path = st.path.substring(0, queryIndex);

  st.contentLength = 0;
  int searchPos = 0;
  while (true)
  {
    int idx = headerPart.indexOf("\r\n", searchPos);
    String line = (idx == -1) ? headerPart.substring(searchPos) : headerPart.substring(searchPos, idx);
    if (line.startsWith("Content-Length:") || line.startsWith("content-length:"))
      st.contentLength = line.substring(line.indexOf(':') + 1).toInt();
    if (idx == -1)
      break;
    searchPos = idx + 2;
  }

  st.body = st.buf.substring(headerEnd + 4);
  st.buf = ""; // release the raw buffer
}

static bool handleStaticFile(WiFiClient &client, String path)
{
  if (root_dir.length() == 0)
    return false;

  if (path.endsWith("/"))
    path += "index.html";
  String fullPath = root_dir + path;

  if (!LittleFS.exists(fullPath))
    return false;

  File f = LittleFS.open(fullPath, "r");
  if (!f)
    return false;

  String contentType = httpMimeTypeForPath(fullPath);
  client.printf("HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n",
                contentType.c_str(), f.size());

  uint8_t buffer[512];
  while (f.available())
  {
    int bytesRead = f.read(buffer, sizeof(buffer));
    client.write(buffer, bytesRead);
  }
  f.close();
  return true;
}

// Routes and answers a fully received request, then closes the connection.
static void dispatchHttpResponse(lua_State *L, HttpClientState &st)
{
  WiFiClient &client = st.client;
  bool route_found = false;

  lua_getglobal(L, "httpd");
  lua_getfield(L, -1, "_routes");
  if (lua_istable(L, -1))
  {
    lua_getfield(L, -1, st.method.c_str());
    if (lua_istable(L, -1))
    {
      lua_getfield(L, -1, st.path.c_str());
      if (lua_isfunction(L, -1))
      {
        route_found = true;

        lua_newtable(L);
        lua_pushstring(L, st.method.c_str());
        lua_setfield(L, -2, "method");
        lua_pushstring(L, st.path.c_str());
        lua_setfield(L, -2, "path");
        lua_pushstring(L, st.body.c_str());
        lua_setfield(L, -2, "body");

        String err_msg;
        if (!callLuaFunction(L, 1, 1, &err_msg))
        {
          client.println("HTTP/1.1 500 Internal Server Error\r\nContent-Type: text/plain\r\nConnection: close\r\n");
          client.println(err_msg);
          client.flush();
          client.stop();
          st.active = false;
          lua_pop(L, 3);
          return;
        }

        int status_code = 200;
        String content_type = "text/html; charset=utf-8";
        String response_body = "";

        if (lua_istable(L, -1))
        {
          lua_getfield(L, -1, "code");
          if (!lua_isnil(L, -1))
            status_code = lua_tointeger(L, -1);
          lua_pop(L, 1);

          lua_getfield(L, -1, "type");
          if (!lua_isnil(L, -1))
            content_type = lua_tostring(L, -1);
          lua_pop(L, 1);

          lua_getfield(L, -1, "body");
          if (!lua_isnil(L, -1))
            response_body = lua_tostring(L, -1);
          lua_pop(L, 1);
        }
        else if (lua_isstring(L, -1))
        {
          response_body = lua_tostring(L, -1);
        }

        client.printf("HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-cache, no-store, must-revalidate\r\nPragma: no-cache\r\nExpires: 0\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n",
                      status_code, httpReasonPhrase(status_code), content_type.c_str(), response_body.length());
        client.print(response_body);
        lua_pop(L, 1);
      }
    }
  }

  lua_settop(L, 0);

  if (!route_found)
  {
    if (!handleStaticFile(client, st.path))
    {
      client.println("HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nCache-Control: no-cache\r\nConnection: close\r\n\r\n404 Not Found");
    }
  }

  client.flush();
  client.stop();
  st.active = false;
}

// Advances 'st' one step without ever blocking on the network; a client that is too slow is closed once its timeout expires.
static void serviceHttpClient(lua_State *L, HttpClientState &st)
{
  if (st.phase == HTTPD_READING_HEADERS)
  {
    while (st.client.available() && st.buf.length() <= 4096)
      st.buf += (char)st.client.read();

    int headerEnd = st.buf.indexOf("\r\n\r\n");
    if (headerEnd != -1)
    {
      parseHttpHeaders(st, headerEnd);
      if (st.contentLength > HTTP_MAX_BODY || st.contentLength < 0)
      {
        st.client.print("HTTP/1.1 413 Payload Too Large\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        st.client.stop();
        st.active = false;
        return;
      }
      if (st.contentLength > 0)
        st.body.reserve(st.contentLength); // one allocation instead of growing byte by byte (fragmentation)
      st.phase = ((int)st.body.length() >= st.contentLength) ? HTTPD_DONE : HTTPD_READING_BODY;
      st.bodyDeadline = millis() + HTTP_BODY_TIMEOUT_MS;
    }
    else if (st.buf.length() > 4096)
    {
      // Safety: abnormally large headers, give up immediately.
      st.client.stop();
      st.active = false;
      return;
    }
    else if (!st.client.connected() && !st.client.available())
    {
      // The client closed before sending complete headers.
      st.client.stop();
      st.active = false;
      return;
    }
    else if (millis() > st.headerDeadline)
    {
      // Incomplete headers / timeout: close cleanly without answering, rather than routing a partial request.
      st.client.stop();
      st.active = false;
      return;
    }
    else
    {
      return; // not complete yet: retry on the next call
    }
  }

  if (st.phase == HTTPD_READING_BODY)
  {
    while (st.client.available() && (int)st.body.length() < st.contentLength)
      st.body += (char)st.client.read();

    if ((int)st.body.length() >= st.contentLength)
    {
      st.phase = HTTPD_DONE;
    }
    else if (!st.client.connected() && !st.client.available())
    {
      st.client.stop();
      st.active = false;
      return;
    }
    else if (millis() > st.bodyDeadline)
    {
      st.client.stop();
      st.active = false;
      return;
    }
    else
      return; // body not complete yet: retry on the next call
  }

  if (st.phase == HTTPD_DONE)
    dispatchHttpResponse(L, st);
}

bool processHttpd(void)
{
  if (!server_started)
    return false;

  // Accept new connections into free slots. server.accept() is already non-blocking.
  for (int i = 0; i < MAX_HTTP_CLIENTS; i++)
  {
    if (http_clients[i].active)
      continue;
    WiFiClient c = server.accept();
    if (!c)
      break;
    http_clients[i] = HttpClientState();
    http_clients[i].client = c;
    http_clients[i].active = true;
    http_clients[i].buf.reserve(512);
    http_clients[i].headerDeadline = millis() + HTTP_HEADER_TIMEOUT_MS;
  }

  lua_State *L = get_global_lua_state();
  for (int i = 0; i < MAX_HTTP_CLIENTS; i++)
  {
    if (!http_clients[i].active)
      continue;
    serviceHttpClient(L, http_clients[i]);
    // Finished or abandoned request: release its buffers (body, path...) and socket object now,
    // instead of keeping them allocated in the idle slot until the next connection.
    if (!http_clients[i].active)
      http_clients[i] = HttpClientState();
  }
  return true;
}

// clang-format off
static const luaL_Reg http_lib[] = {
    {"start",        lua_http_start},
    {"stop",         lua_http_stop},
    {"root",         lua_http_root},
    {"get",          lua_http_get},
    {"post",         lua_http_post},
    {NULL, NULL}
};
// clang-format on

void luaRegisterHttpd(lua_State *L)
{
  luaL_newlib(L, http_lib);
  lua_setglobal(L, "httpd");
}
