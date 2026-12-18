#include <WebServer.h>
#include <WebSocketsServer.h>
#include <string.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <SD.h>
#include "ecbspeed_fs.h"
#include "ecbspeed_httpd.h"
#include "ecbspeed_http_common.h"
#include "ecbspeed_ide_html.h"
#include "ecbspeed_ide.h"
#include "ecbspeed_task.h"

const char *ide_help_text =
    "ide        : Web-based code editor & manager module\r\n"
    "ide.start([port],[password]) : Starts ide server (default port 8080, WS console on port+1)\r\n"
    "                    password : optional, the browser then asks for user \"admin\" + this password\r\n"
    "                               (HTTP Basic Auth, not encrypted: use it on a trusted network)\r\n"
    "ide.stop()        : Stops ide server\r\n"
    "ide.status()      : Returns ide status table\r\n";

#define IDE_USER "admin"
#define IDE_CSRF_HEADER "X-ECB-IDE"

static WebServer *ide_server = nullptr;
static WebSocketsServer *ide_ws = nullptr;
static bool _ide_started = false;
static int ide_port = 8080;
static int ide_ws_port = 8081;
static String ide_password = "";                         // empty = no authentication
static String ide_ws_token = "";                         // token required on WebSocket connect
static bool ide_ws_authed[WEBSOCKETS_SERVER_CLIENT_MAX]; // validated WebSocket clients

bool ide_started(void)
{
  return _ide_started;
}

static String jsonEscapeStr(const String &s)
{
  String out;
  out.reserve(s.length() + 2);
  for (size_t i = 0; i < s.length(); i++)
  {
    char c = s[i];
    switch (c)
    {
    case '"':  out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    case '\n': out += "\\n"; break;
    case '\r': out += "\\r"; break;
    case '\t': out += "\\t"; break;
    default:
      if ((uint8_t)c < 0x20)
        out += ' ';
      else
        out += c;
    }
  }
  return out;
}

static uint32_t ideRandom32()
{
#if defined(ARDUINO_ARCH_ESP32)
  return esp_random();
#else
  return rp2040.hwrand32();
#endif
}

static String makeToken()
{
  char buf[33];
  for (int i = 0; i < 4; i++)
    snprintf(buf + i * 8, 9, "%08lx", (unsigned long)ideRandom32());
  return String(buf);
}

// Authentication only (no response sent): true if no password is set or the Basic Authorization header is correct.
static bool ideAuthOk()
{
  if (ide_password.length() == 0)
    return true;
  return ide_server->authenticate(IDE_USER, ide_password.c_str());
}

// CSRF protection: API routes require the X-ECB-IDE header added by the IDE JavaScript (other sites cannot send it).
static bool ideCsrfOk()
{
  return ide_server->header(IDE_CSRF_HEADER) == "1";
}

// Access control for a route: sends 401 (password prompt) or 403 and returns false if refused.
//   api = true: /ide/api/* route (anti-CSRF header required); false: static pages, image/download (<img>/<a>)
static bool ideAccessOk(bool api)
{
  if (!ide_server)
    return false;
  if (!ideAuthOk())
  {
    ide_server->requestAuthentication(BASIC_AUTH, "ECBSpeed IDE", "Authentication required");
    return false;
  }
  if (api && !ideCsrfOk())
  {
    ide_server->send(403, "text/plain", "Missing " IDE_CSRF_HEADER " header");
    return false;
  }
  return true;
}

static void handleRootRedirect()
{
  if (!ideAccessOk(false))
    return;
  ide_server->sendHeader("Location", "/ide", true);
  ide_server->send(302, "text/plain", "");
}

// Sends large flash content in 512-byte chunks instead of ide_server->send(code, type, content), which would need one
// contiguous heap allocation of the whole size (the embedded JS is tens of KB) and can fail when memory is fragmented.
static void sendLarge(const char *contentType, const char *content)
{
  if (!ide_server)
    return;
  size_t len = strlen(content);
  ide_server->setContentLength(len);
  ide_server->send(200, contentType, "");
  char buf[513];
  size_t sent = 0;
  while (sent < len)
  {
    size_t n = (len - sent < 512) ? (len - sent) : 512;
    memcpy(buf, content + sent, n);
    buf[n] = '\0';
    ide_server->sendContent(buf);
    sent += n;
  }
}

static void handleRoot()
{
  if (!ideAccessOk(false))
    return;
  sendLarge("text/html", IDE_INDEX_HTML);
}

static void handleCss()
{
  if (!ideAccessOk(false))
    return;
  sendLarge("text/css", IDE_INDEX_CSS);
}

static void handleJs()
{
  if (!ideAccessOk(false))
    return;
  sendLarge("application/javascript", IDE_INDEX_JS);
}

// Lua syntax check without running (compile only). Returns true if valid, else err holds Lua's message.
static bool checkLuaSyntax(const String &code, const String &path, String &err)
{
  lua_State *L = get_global_lua_state();
  if (!L)
    return true;   // no Lua state: do not block

  String chunk = String("@") + path;
  int top = lua_gettop(L);
  int r = luaL_loadbuffer(L, code.c_str(), code.length(), chunk.c_str());
  if (r != LUA_OK)
  {
    const char *m = lua_tostring(L, -1);
    err = m ? m : "syntax error";
  }
  lua_settop(L, top);   // drop the compiled function (or the error message)
  return r == LUA_OK;
}

static bool isLuaPath(const String &path)
{
  String lower = path;
  lower.toLowerCase();
  return lower.endsWith(".lua");
}

static void handleApiList()
{
  if (!ideAccessOk(true))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());
  bool showHidden = ide_server->hasArg("hidden") && ide_server->arg("hidden") == "1";
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
  {
    ide_server->send(400, "text/plain", "Filesystem not found");
    return;
  }

  File root = fs->open(rel_path, FILE_READ);

  String json = "[";
  bool first = true;
  String seenNames[16];
  int seenCount = 0;

  // Missing folder or a file: empty list (child mount points are still added below)
  File file;
  if (root && root.isDirectory())
    file = root.openNextFile();
  while (file)
  {
    String name = String(file.name());
    int slash = name.lastIndexOf('/');
    if (slash >= 0)
      name = name.substring(slash + 1);
    if (!showHidden && name.startsWith("."))   // hidden file, Linux style
    {
      file.close();
      file = root.openNextFile();
      continue;
    }
    if (!first)
      json += ",";
    json += "{\"name\":\"" + jsonEscapeStr(name) + "\",\"is_dir\":" + (file.isDirectory() ? "true" : "false") + ",\"size\":" + String(file.size()) + ",\"is_mount\":false}";
    first = false;
    if (seenCount < 16)
      seenNames[seenCount++] = name;
    file.close();
    file = root.openNextFile();
  }
  if (root)
    root.close();

  // Other filesystems (e.g. an SD card mounted at "/sd") can be mounted
  // directly under this directory even though they don't physically exist
  // as an entry of this filesystem: surface them as plain folders anyway,
  // flagged as mount points so the explorer can give them a distinct icon.
  String mountNames[4];
  int mountCount = getChildMountPoints(path, mountNames, 4);
  for (int i = 0; i < mountCount; i++)
  {
    // Possible duplicate if the folder also exists physically: check the volume directly (not only the first 16 names seen)
    bool dup = false;
    for (int j = 0; j < seenCount; j++)
    {
      if (seenNames[j] == mountNames[i])
      {
        dup = true;
        break;
      }
    }
    if (!dup)
    {
      String childRel = (rel_path == "/" ? String("") : rel_path) + "/" + mountNames[i];
      dup = fs->exists(childRel);
    }
    if (dup)
      continue;

    if (!first)
      json += ",";
    json += "{\"name\":\"" + jsonEscapeStr(mountNames[i]) + "\",\"is_dir\":true,\"size\":0,\"is_mount\":true}";
    first = false;
  }

  json += "]";

  ide_server->send(200, "application/json", json);
}

static void handleApiRead()
{
  if (!ideAccessOk(false))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs || !fs->exists(rel_path))
  {
    ide_server->send(404, "text/plain", "File not found");
    return;
  }

  File file = fs->open(rel_path, FILE_READ);
  if (!file || file.isDirectory())
  {
    if (file)
      file.close();
    ide_server->send(400, "text/plain", "Cannot read path");
    return;
  }

  if (ide_server->hasArg("download"))
  {
    String filename = path.substring(path.lastIndexOf('/') + 1);
    filename.replace("\"", "");
    ide_server->sendHeader("Content-Disposition", "attachment; filename=\"" + filename + "\"");
  }

  ide_server->streamFile(file, httpMimeTypeForPath(path));
  file.close();
}

static void handleApiWrite()
{
  if (!ideAccessOk(true))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());
  // No "content" argument at all = the POST body was not received/parsed (low heap, truncated upload):
  // refuse, otherwise the file would be truncated to 0 bytes and "OK" returned.
  if (!ide_server->hasArg("content"))
  {
    ide_server->send(400, "text/plain", "No content received (nothing written)");
    return;
  }
  String content = ide_server->arg("content");

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
  {
    ide_server->send(400, "text/plain", "Filesystem not found");
    return;
  }

  // Lua syntax check BEFORE writing: if the code does not compile and the client has not confirmed (force=1),
  // nothing is written and 409 is returned with the error; the client asks the user and resends with force=1.
  String syntax_err;
  bool syntax_ok = true;
  if (isLuaPath(path))
  {
    syntax_ok = checkLuaSyntax(content, path, syntax_err);
    if (!syntax_ok && !(ide_server->hasArg("force") && ide_server->arg("force") == "1"))
    {
      ide_server->send(409, "text/plain", syntax_err);
      return;
    }
  }

  File file = fs->open(rel_path, FILE_WRITE);
  if (!file)
  {
    ide_server->send(500, "text/plain", "Failed to open file for writing");
    return;
  }

  size_t written = file.write((const uint8_t *)content.c_str(), content.length());
  file.flush();
  file.close();

  // Verify: bytes written, and size on disk after close (the file was truncated by FILE_WRITE)
  size_t on_disk = 0;
  File chk = fs->open(rel_path, FILE_READ);
  if (chk)
  {
    on_disk = chk.size();
    chk.close();
  }
  if (written != content.length() || on_disk != content.length())
  {
    TRACE(TL_ERROR, "[ide] Save FAILED %s: wrote %u/%u, on disk %u", path.c_str(),
          (unsigned)written, (unsigned)content.length(), (unsigned)on_disk);
    ide_server->send(500, "text/plain", "Save failed: wrote " + String((unsigned)written) + "/" +
                     String((unsigned)content.length()) + " bytes (filesystem full?)");
    return;
  }

  TRACE(TL_INFO,"[ide] File saved: %s (%u bytes)", path.c_str(), (unsigned)content.length());

  // A saved .lua makes its precompiled .luac stale (fs.run("name") would run the old bytecode): delete it.
  if (isLuaPath(path))
  {
    String luac_rel = rel_path + "c";
    if (fs->exists(luac_rel) && fs->remove(luac_rel))
      TRACE(TL_INFO, "[ide] Stale bytecode deleted: %sc", path.c_str());
  }

  if (!syntax_ok)   // saved despite the error, after confirmation (force=1)
  {
    TRACE(TL_WARN,"[ide] Saved with syntax error (confirmed) %s: %s", path.c_str(), syntax_err.c_str());
    ide_server->send(200, "text/plain", "WARNING: " + syntax_err);
    return;
  }
  ide_server->send(200, "text/plain", "OK");
}

// ---- Editor save, without a full copy of the text in RAM ----
// POST /ide/api/save?path=P&size=N[&force=1], multipart body with ONE file part holding the text.
// (/ide/api/write receives the text as a form field: WebServer then holds several String copies of the whole file.)
// The bytes are written to a temporary file as they arrive, the syntax of a .lua is checked by reading that file in
// small blocks, and the temporary file replaces the target only when everything succeeded.
#define IDE_SAVE_TMP ".ide_save.tmp"

static File saveFile;
static fs::FS *saveFs = nullptr;
static String saveTmpRel;
static size_t saveBytes = 0;
static bool saveReceived = false; // the whole file part arrived and was written

// WebServer also calls an upload handler for a NON multipart body ("raw" mode), where upload() is not valid
// (null pointer): every upload handler must check the content type before touching it.
static bool ideIsMultipart()
{
  return ide_server->header("Content-Type").startsWith("multipart/");
}

static void discardSaveTmp()
{
  if (saveFile)
    saveFile.close();
  if (saveFs && saveTmpRel.length() && saveFs->exists(saveTmpRel))
    saveFs->remove(saveTmpRel);
  saveFs = nullptr;
  saveTmpRel = "";
  saveBytes = 0;
  saveReceived = false;
}

static void handleApiSaveData()
{
  if (!ide_server || !ideIsMultipart())
    return;
  HTTPUpload &upload = ide_server->upload();

  if (upload.status == UPLOAD_FILE_START)
  {
    discardSaveTmp();
    // Access control before opening anything for writing; the error response is sent by handleApiSaveComplete().
    if (!ideAuthOk() || !ideCsrfOk())
      return;
    String path = normalizePath(ide_server->arg("path").c_str());
    String rel_path;
    fs::FS *fs = get_fs_for_path(path, rel_path);
    if (!fs)
      return;
    saveFs = fs;
    saveTmpRel = rel_path.substring(0, rel_path.lastIndexOf('/') + 1) + IDE_SAVE_TMP; // same folder, same volume
    saveFile = fs->open(saveTmpRel, FILE_WRITE);
  }
  else if (upload.status == UPLOAD_FILE_WRITE)
  {
    if (!saveFile)
      return;
    if (saveFile.write(upload.buf, upload.currentSize) != upload.currentSize)
      discardSaveTmp(); // filesystem full
    else
      saveBytes += upload.currentSize;
  }
  else if (upload.status == UPLOAD_FILE_END)
  {
    if (saveFile)
    {
      saveFile.close();
      saveReceived = true;
    }
  }
  else if (upload.status == UPLOAD_FILE_ABORTED)
  {
    discardSaveTmp();
  }
}

// Same as checkLuaSyntax(), but reads the code from a file in small blocks instead of one String.
static bool checkLuaFileSyntax(fs::FS *fs, const String &rel, const String &path, String &err)
{
  lua_State *L = get_global_lua_state();
  if (!L)
    return true;   // no Lua state: do not block

  File file = fs->open(rel, FILE_READ);
  if (!file)
  {
    err = "cannot read the file to check it";
    return false;
  }
  String chunk = String("@") + path;
  int top = lua_gettop(L);
  int r = loadLuaFile(L, file, chunk.c_str());
  file.close();
  if (r != LUA_OK)
  {
    const char *m = lua_tostring(L, -1);
    err = m ? m : "syntax error";
  }
  lua_settop(L, top);   // drop the compiled function (or the error message)
  return r == LUA_OK;
}

static void handleApiSaveComplete()
{
  if (!ideAccessOk(true))
  {
    discardSaveTmp();
    return;
  }
  String path = normalizePath(ide_server->arg("path").c_str());
  size_t expected = (size_t)ide_server->arg("size").toInt();
  // Incomplete or missing body: refuse, the target file is left untouched.
  if (!saveReceived || !ide_server->hasArg("size") || saveBytes != expected)
  {
    discardSaveTmp();
    ide_server->send(500, "text/plain", "Save failed: content not fully received or written (filesystem full?)");
    return;
  }

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  size_t on_disk = 0;
  File chk = fs->open(saveTmpRel, FILE_READ);
  if (chk)
  {
    on_disk = chk.size();
    chk.close();
  }
  if (on_disk != expected)
  {
    TRACE(TL_ERROR, "[ide] Save FAILED %s: %u bytes expected, %u on disk", path.c_str(), (unsigned)expected, (unsigned)on_disk);
    discardSaveTmp();
    ide_server->send(500, "text/plain", "Save failed: wrote " + String((unsigned)on_disk) + "/" +
                     String((unsigned)expected) + " bytes (filesystem full?)");
    return;
  }

  // Lua syntax check BEFORE replacing the file (same 409 / force=1 protocol as /ide/api/write).
  String syntax_err;
  bool syntax_ok = true;
  if (isLuaPath(path))
  {
    syntax_ok = checkLuaFileSyntax(fs, saveTmpRel, path, syntax_err);
    if (!syntax_ok && !(ide_server->arg("force") == "1"))
    {
      discardSaveTmp();
      ide_server->send(409, "text/plain", syntax_err);
      return;
    }
  }

  File target = fs->open(rel_path, FILE_READ);
  bool is_dir = target && target.isDirectory();
  if (target)
    target.close();
  if (is_dir)
  {
    discardSaveTmp();
    ide_server->send(400, "text/plain", "Path is a folder");
    return;
  }

  // LittleFS replaces an existing file in one step; other filesystems (SD) need the target removed first.
  bool renamed = fs->rename(saveTmpRel, rel_path);
  if (!renamed && fs->exists(rel_path) && fs->remove(rel_path))
  {
    renamed = fs->rename(saveTmpRel, rel_path);
    if (!renamed) // the old file is gone: keep the temporary file, it is now the only copy
    {
      TRACE(TL_ERROR, "[ide] Save FAILED %s: content kept in %s", path.c_str(), saveTmpRel.c_str());
      ide_server->send(500, "text/plain", "Save failed: the content was kept in " + saveTmpRel);
      saveFs = nullptr;
      saveTmpRel = "";
      saveReceived = false;
      return;
    }
  }
  if (!renamed)
  {
    discardSaveTmp();
    ide_server->send(500, "text/plain", "Save failed: cannot replace the file");
    return;
  }
  saveFs = nullptr;
  saveTmpRel = "";
  saveReceived = false;

  TRACE(TL_INFO, "[ide] File saved: %s (%u bytes)", path.c_str(), (unsigned)expected);

  // A saved .lua makes its precompiled .luac stale (fs.run("name") would run the old bytecode): delete it.
  if (isLuaPath(path))
  {
    String luac_rel = rel_path + "c";
    if (fs->exists(luac_rel) && fs->remove(luac_rel))
      TRACE(TL_INFO, "[ide] Stale bytecode deleted: %sc", path.c_str());
  }

  if (!syntax_ok)   // saved despite the error, after confirmation (force=1)
  {
    TRACE(TL_WARN, "[ide] Saved with syntax error (confirmed) %s: %s", path.c_str(), syntax_err.c_str());
    ide_server->send(200, "text/plain", "WARNING: " + syntax_err);
    return;
  }
  ide_server->send(200, "text/plain", "OK");
}

// Deletes either a file or an (empty) directory, matching fs.remove/fs.rmdir semantics.
static void handleApiRemove()
{
  if (!ideAccessOk(true))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs || !fs->exists(rel_path))
  {
    ide_server->send(404, "text/plain", "File not found");
    return;
  }

  File check = fs->open(rel_path, FILE_READ);
  bool is_dir = check && check.isDirectory();
  if (check)
    check.close();

  if (is_dir)
  {
    if (fs->rmdir(rel_path))
    {
      TRACE(TL_INFO,"[ide] Folder removed: %s", path.c_str());
      ide_server->send(200, "text/plain", "OK");
    }
    else
    {
      ide_server->send(500, "text/plain", "Failed to remove folder (must be empty)");
    }
  }
  else
  {
    if (fs->remove(rel_path))
    {
      TRACE(TL_INFO,"[ide] File removed: %s", path.c_str());
      ide_server->send(200, "text/plain", "OK");
    }
    else
    {
      ide_server->send(500, "text/plain", "Failed to remove file");
    }
  }
}

static void handleApiMkdir()
{
  if (!ideAccessOk(true))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
  {
    ide_server->send(400, "text/plain", "Filesystem not found");
    return;
  }

  if (fs->exists(rel_path))
  {
    ide_server->send(400, "text/plain", "Path already exists");
    return;
  }

  if (fs->mkdir(rel_path))
  {
    TRACE(TL_INFO,"[ide] Folder created: %s", path.c_str());
    ide_server->send(200, "text/plain", "OK");
  }
  else
  {
    ide_server->send(500, "text/plain", "Failed to create folder");
  }
}

static void handleApiRun()
{
  if (!ideAccessOk(true))
    return;
  String path = normalizePath(ide_server->arg("path").c_str());

  String lowerPath = path;
  lowerPath.toLowerCase();
  bool is_bytecode = lowerPath.endsWith(".luac");
  if (!lowerPath.endsWith(".lua") && !is_bytecode)
  {
    ide_server->send(400, "text/plain", "Only .lua and .luac files can be run");
    return;
  }

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs || !fs->exists(rel_path))
  {
    ide_server->send(404, "text/plain", "Script not found");
    return;
  }

  File file = fs->open(rel_path, FILE_READ);
  if (!file || file.isDirectory())
  {
    if (file)
      file.close();
    ide_server->send(400, "text/plain", "Cannot open script");
    return;
  }

  String code = file.readString();
  file.close();

  // Syntax check before running: an invalid script is not run (422).
  // (not for precompiled bytecode: it is binary and already compiled)
  String syntax_err;
  if (code.length() == 0)
  {
    ide_server->send(400, "text/plain", "File is empty (0 bytes)");
    return;
  }
  if (!is_bytecode && !checkLuaSyntax(code, path, syntax_err))
  {
    TRACE(TL_ERROR,"[ide] Not executed, syntax error: %s", syntax_err.c_str());
    ide_server->send(422, "text/plain", "Syntax error (script not run): " + syntax_err);
    return;
  }

  lua_State *L = get_global_lua_state();
  String err_msg;

  TRACE(TL_INFO,"[ide] Executing: %s", path.c_str());
  bool ok = runLuaCode(L, code.c_str(), path.c_str(), &err_msg, code.length());

  if (ok)
  {
    TRACE(TL_INFO,"[ide] Execution successful");
    ide_server->send(200, "text/plain", "Execution finished successfully.");
  }
  else
  {
    TRACE(TL_ERROR,"[ide] Execution error: %s", err_msg.c_str());
    ide_server->send(500, "text/plain", "Lua Error:\n" + err_msg);
  }
}

// Executes a single line/snippet of Lua typed into the web console's
// command input. Any print() output or reported error surfaces through the
// normal console log stream, pushed to the client live over WebSocket.
static void handleApiExec()
{
  if (!ideAccessOk(true))
    return;
  String code = ide_server->arg("code");

  if (code.length() == 0)
  {
    ide_server->send(200, "text/plain", "");
    return;
  }

  // sh shell commands (ls, cd, cat...) first, as on the serial console; errors are reported through the console log
  if (shellExec(code))
  {
    ide_server->send(200, "text/plain", "");
    return;
  }

  lua_State *L = get_global_lua_state();
  String err_msg;
  bool ok = runLuaCode(L, code.c_str(), "web-console", &err_msg);

  if (ok)
  {
    ide_server->send(200, "text/plain", "");
  }
  else
  {
    ide_server->send(200, "text/plain", "Error: " + err_msg);
  }
}

// Returns the CURRENT trace level (TraceLevel integer, 0=Off ... 7=Verbose) as read by sys.getTrace(); -1 if unreadable.
//   GET /ide/api/trace -> plain text: "0".."7" or "-1"
static void handleApiTrace()
{
  if (!ideAccessOk(true))
    return;

  int level = -1;
  lua_State *L = get_global_lua_state();
  if (L)
  {
    int top = lua_gettop(L);
    lua_getglobal(L, "sys");
    if (lua_istable(L, -1))
    {
      lua_getfield(L, -1, "getTrace");
      if (lua_isfunction(L, -1) && lua_pcall(L, 0, 1, 0) == LUA_OK)
      {
        if (lua_isnumber(L, -1))
          level = (int)lua_tointeger(L, -1);
      }
    }
    lua_settop(L, top);
  }
  ide_server->sendHeader("Cache-Control", "no-store");
  ide_server->send(200, "text/plain", String(level));
}

// PC -> device file import (multipart upload). The target path is passed as
// a URL query argument; the file bytes arrive as the multipart body.
static File uploadFile;
static String uploadTargetPath;
static bool uploadOk = false;

static void handleApiUploadComplete()
{
  if (!ideAccessOk(true))
    return;
  if (uploadOk)
    ide_server->send(200, "text/plain", "OK");
  else
    ide_server->send(500, "text/plain", "Upload failed (cannot write file)");
}

static void handleApiUploadData()
{
  if (!ide_server || !ideIsMultipart()) // see ideIsMultipart()
    return;
  HTTPUpload &upload = ide_server->upload();

  if (upload.status == UPLOAD_FILE_START)
  {
    if (uploadFile)
      uploadFile.close();
    // Access control before opening anything for writing; the error response is sent by handleApiUploadComplete().
    if (!ideAuthOk() || !ideCsrfOk())
      return;
    uploadTargetPath = normalizePath(ide_server->arg("path").c_str());
    String rel_path;
    fs::FS *fs = get_fs_for_path(uploadTargetPath, rel_path);
    if (fs)
      uploadFile = fs->open(rel_path, FILE_WRITE);
    uploadOk = (bool)uploadFile;
  }
  else if (upload.status == UPLOAD_FILE_WRITE)
  {
    if (uploadFile && uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize)
      uploadOk = false;
  }
  else if (upload.status == UPLOAD_FILE_END)
  {
    if (uploadFile)
    {
      uploadFile.close();
      TRACE(TL_INFO,"[ide] File imported: %s", uploadTargetPath.c_str());

      // An imported .lua makes its precompiled .luac stale: delete it (same rule as a save).
      if (uploadOk && isLuaPath(uploadTargetPath))
      {
        String rel_path;
        fs::FS *fs = get_fs_for_path(uploadTargetPath, rel_path);
        String luac_rel = rel_path + "c";
        if (fs && fs->exists(luac_rel) && fs->remove(luac_rel))
          TRACE(TL_INFO, "[ide] Stale bytecode deleted: %sc", uploadTargetPath.c_str());
      }
    }
  }
  else if (upload.status == UPLOAD_FILE_ABORTED)
  {
    uploadOk = false;
    if (uploadFile)
      uploadFile.close();
    TRACE(TL_INFO,"[ide] Import aborted: %s", uploadTargetPath.c_str());
  }
}

// Kept for backward compatibility (unused by the client, which now gets console logs live over WebSocket).
static void handleApiConsole()
{
  if (!ideAccessOk(true))
    return;
  ide_server->send(200, "text/plain", console_logs);
  console_logs = "";
}

// "module.method" keywords for IDE autocompletion, built from each module's help (see buildModuleKeywordsJson()).
static void handleApiKeywords()
{
  if (!ideAccessOk(true))
    return;
  ide_server->send(200, "application/json", buildModuleKeywordsJson());
}

// Help for the IDE "help()" tab. Same logic as the Lua help() command (buildHelpText() in ecbspeed_sys.cpp),
// without going through the Lua interpreter.
//   GET /ide/api/help -> module titles; ?q=adc -> full help of "adc"; ?q=pattern -> all lines containing "pattern"
static void handleApiHelp()
{
  if (!ideAccessOk(true))
    return;
  String query = ide_server->arg("q");
  ide_server->send(200, "text/plain", buildHelpText(query));
}

// ---- IDE "Status" tab: network/storage/memory/versions grouped by theme, rebuilt on each call (no cache) ----
//   GET /ide/api/status -> JSON

// Adds a disk entry to the JSON "storage" array. The internal disk (LittleFS on "/") is always mounted; others
// (e.g. SD on "/sd") may be absent, in which case only "mounted:false" is returned.
static void appendDiskJson(String &json, bool &first, const String &name,
                            bool mounted, uint64_t total, uint64_t used)
{
  if (!first)
    json += ",";
  first = false;
  json += "{\"name\":\"" + jsonEscapeStr(name) + "\",\"mounted\":" + (mounted ? "true" : "false");
  if (mounted)
  {
    // 64-bit: an SD card > 4 GB does not fit in a uint32_t
    uint64_t freeBytes = (total >= used) ? (total - used) : 0;
    char buf[96];
    snprintf(buf, sizeof(buf), ",\"total\":%llu,\"used\":%llu,\"free\":%llu",
             (unsigned long long)total, (unsigned long long)used, (unsigned long long)freeBytes);
    json += buf;
  }
  json += "}";
}

static void handleApiStatus()
{
  if (!ideAccessOk(true))
    return;

  // --- Network ---
  bool wifiConnected = (WiFi.status() == WL_CONNECTED);
  String ip = wifiConnected ? WiFi.localIP().toString() : "0.0.0.0";
  String ssid = wifiConnected ? WiFi.SSID() : "";
  int32_t rssi = wifiConnected ? WiFi.RSSI() : 0;
  // RSSI (dBm, typically -30 to -90) converted to an indicative percentage.
  int quality = 0;
  if (wifiConnected)
    quality = constrain(map(rssi, -90, -30, 0, 100), 0, 100);

  // --- Storage ---
  // Assumes LittleFS on "/" (internal) and an optional SD card on "/sd" (see getChildMountPoints()).
  String disksJson = "[";
  bool firstDisk = true;
#if defined(ARDUINO_ARCH_ESP32)
  appendDiskJson(disksJson, firstDisk, "/", true, LittleFS.totalBytes(), LittleFS.usedBytes());
  {
    bool sdMounted = (SD.cardType() != CARD_NONE);
    appendDiskJson(disksJson, firstDisk, "/sd", sdMounted,
                   sdMounted ? SD.totalBytes() : 0,
                   sdMounted ? SD.usedBytes() : 0);
  }
#else
  // RP2040 core (earlephilhower): no direct totalBytes()/usedBytes(); use info(), which fills a 32-bit FSInfo.
  {
    FSInfo fsInfo;
    LittleFS.info(fsInfo);
    appendDiskJson(disksJson, firstDisk, "/", true, fsInfo.totalBytes, fsInfo.usedBytes);
  }
  {
    // No cardType()/CARD_NONE on this core (SD.h is SdFat based): just check that the root answers.
    // SD does not implement .info() here (SDFS is recommended), so only mounted/not mounted is reported for "/sd".
    bool sdMounted = SD.exists("/");
    appendDiskJson(disksJson, firstDisk, "/sd", sdMounted, 0, 0);
  }
#endif
  disksJson += "]";

  // --- Memory ---
#if defined(ARDUINO_ARCH_ESP32)
  uint32_t heapFree = ESP.getFreeHeap();
  uint32_t heapMinFree = ESP.getMinFreeHeap();
  uint32_t heapSize = ESP.getHeapSize();
#else
  // RP2040 tracks no "minimum since boot" (no getMinFreeHeap()): the current free heap is reported instead.
  uint32_t heapFree = rp2040.getFreeHeap();
  uint32_t heapMinFree = heapFree;
  uint32_t heapSize = rp2040.getTotalHeap();
#endif

  // --- System / versions ---
  uint32_t uptimeSec = (uint32_t)(millis() / 1000);

  String json = "{";
  json += "\"network\":{";
  json += "\"connected\":" + String(wifiConnected ? "true" : "false") + ",";
  json += "\"ip\":\"" + ip + "\",";
  json += "\"ssid\":\"" + jsonEscapeStr(ssid) + "\",";
  json += "\"mac\":\"" + WiFi.macAddress() + "\",";
  json += "\"rssi\":" + String(rssi) + ",";
  json += "\"channel\":" + String(wifiConnected ? (int)WiFi.channel() : 0) + ",";
  json += "\"quality\":" + String(quality);
  json += "},";
  json += "\"storage\":" + disksJson + ",";
  json += "\"memory\":{";
  json += "\"heapFree\":" + String(heapFree) + ",";
  json += "\"heapMinFree\":" + String(heapMinFree) + ",";
  json += "\"heapSize\":" + String(heapSize);
  json += "},";
  json += "\"versions\":{";
  json += "\"ecbspeed\":\"" + String(ECBSPEED_VERSION) + "\",";
  json += "\"lua\":\"" + String(LUA_RELEASE) + "\",";
#if defined(ARDUINO_ARCH_ESP32)
  json += "\"sdk\":\"" + String(ESP.getSdkVersion()) + "\"";
#else
  json += "\"sdk\":\"Pico SDK\"";
#endif
  json += "},";
  json += "\"system\":{";
#if defined(ARDUINO_ARCH_ESP32)
  json += "\"chipModel\":\"" + jsonEscapeStr(ecbChipModel()) + "\",";
  json += "\"chipRevision\":" + String(ESP.getChipRevision()) + ",";
  json += "\"chipCores\":" + String(ESP.getChipCores()) + ",";
  json += "\"cpuFreqMHz\":" + String(ESP.getCpuFreqMHz()) + ",";
  json += "\"flashSize\":" + String(ESP.getFlashChipSize()) + ",";
#else
  json += "\"chipModel\":\"" + String(ecbChipModel()) + "\",";
  // rp2040.getChipRevision() does not exist in this core's Arduino API (rp2350_chip_version() needs extern "C"): report 0.
  json += "\"chipRevision\":0,";
  json += "\"chipCores\":2,";
  json += "\"cpuFreqMHz\":" + String(F_CPU / 1000000) + ",";
  json += "\"flashSize\":" + String(PICO_FLASH_SIZE_BYTES) + ",";
#endif
  json += "\"uptimeSec\":" + String(uptimeSec) + ",";
  json += "\"idePort\":" + String(ide_port) + ",";
  json += "\"ideWsPort\":" + String(ide_ws_port);
  json += "}";
  json += "}";

  ide_server->send(200, "application/json", json);
}

// --- Tasks tab ---
static void handleApiTasks()
{
  if (!ideAccessOk(true))
    return;
  ide_server->send(200, "application/json", tasksToJson());
}

// POST /ide/api/tasks/remove?id=N: same as task.remove(id) (user tasks only)
static void handleApiTasksRemove()
{
  if (!ideAccessOk(true))
    return;
  String msg;
  if (removeTaskById(get_global_lua_state(), (uint32_t)ide_server->arg("id").toInt(), msg))
    ide_server->send(200, "text/plain", "OK");
  else
    ide_server->send(409, "text/plain", msg);
}

// POST /ide/api/tasks/stop?id=N: same as task.stop(id) (user: pause, system: module stopFunc)
static void handleApiTasksStop()
{
  if (!ideAccessOk(true))
    return;
  String msg;
  if (stopTaskById((uint32_t)ide_server->arg("id").toInt(), msg))
    ide_server->send(200, "text/plain", "OK");
  else
    ide_server->send(409, "text/plain", msg);
}

// POST /ide/api/tasks/start?id=N: same as task.start(id) (user tasks only)
static void handleApiTasksStart()
{
  if (!ideAccessOk(true))
    return;
  String msg;
  if (startTaskById((uint32_t)ide_server->arg("id").toInt(), msg))
    ide_server->send(200, "text/plain", "OK");
  else
    ide_server->send(409, "text/plain", msg);
}

// POST /ide/api/tasks/stopAll: same as task.stopAll() (the ide task is spared)
static void handleApiTasksStopAll()
{
  if (!ideAccessOk(true))
    return;
  stopAllTasks(true);
  ide_server->send(200, "text/plain", "OK");
}

// POST /ide/api/tasks/removeUser: same as task.removeUserTasks()
static void handleApiTasksRemoveUser()
{
  if (!ideAccessOk(true))
    return;
  removeUserTasks(get_global_lua_state());
  ide_server->send(200, "text/plain", "OK");
}

// POST /ide/api/tasks/removeAll: same as Ctrl-Break = task.stopAll() + task.removeUserTasks() (the ide task is spared)
static void handleApiTasksRemoveAll()
{
  if (!ideAccessOk(true))
    return;
  stopAllAndRemoveUserTasks(get_global_lua_state(), true);
  ide_server->send(200, "text/plain", "OK");
}

// POST /ide/api/tasks/protect?id=N&value=0|1: same as task.protect(name) / task.unprotect(name)
static void handleApiTasksProtect()
{
  if (!ideAccessOk(true))
    return;
  String msg;
  if (setTaskProtectedById((uint32_t)ide_server->arg("id").toInt(), ide_server->arg("value") == "1", msg))
    ide_server->send(200, "text/plain", "OK");
  else
    ide_server->send(409, "text/plain", msg);
}

// ---- On-board copy / move (binary, recursive for folders) ----
static String joinPath(const String &dir, const String &name)
{
  return (dir == "/" ? String("") : dir) + "/" + name;
}

static String baseName(const char *n)
{
  String s = n ? n : "";
  int slash = s.lastIndexOf('/');
  return (slash >= 0) ? s.substring(slash + 1) : s;
}

// Copies src (file or folder) to dst, paths relative to their volume.
static bool copyRecursive(fs::FS *sfs, const String &src, fs::FS *dfs, const String &dst)
{
  File s = sfs->open(src, FILE_READ);
  if (!s)
    return false;

  if (s.isDirectory())
  {
    if (!dfs->exists(dst) && !dfs->mkdir(dst))
    {
      s.close();
      return false;
    }
    bool ok = true;
    File child = s.openNextFile();
    while (child && ok)
    {
      String name = baseName(child.name());
      child.close();
      ok = copyRecursive(sfs, joinPath(src, name), dfs, joinPath(dst, name));
      child = s.openNextFile();
    }
    if (child)
      child.close();
    s.close();
    return ok;
  }

  File d = dfs->open(dst, FILE_WRITE);
  if (!d)
  {
    s.close();
    return false;
  }
  uint8_t buf[512];
  size_t n;
  bool ok = true;
  while ((n = s.read(buf, sizeof(buf))) > 0)
  {
    if (d.write(buf, n) != n)
    {
      ok = false;
      break;
    }
  }
  s.close();
  d.close();
  if (!ok)
    dfs->remove(dst);
  return ok;
}

static bool removeRecursive(fs::FS *fs, const String &path)
{
  File f = fs->open(path, FILE_READ);
  if (!f)
    return false;
  if (!f.isDirectory())
  {
    f.close();
    return fs->remove(path);
  }

  // Names are collected before deletion (do not modify a folder while iterating it)
  String names[32];
  bool more = true;
  bool ok = true;
  while (more && ok)
  {
    int count = 0;
    f.close();
    f = fs->open(path, FILE_READ);
    File child = f.openNextFile();
    while (child && count < 32)
    {
      names[count++] = baseName(child.name());
      child.close();
      child = f.openNextFile();
    }
    more = (bool)child; // more than 32 entries left: another pass
    if (child)
      child.close();
    for (int i = 0; i < count && ok; i++)
      ok = removeRecursive(fs, joinPath(path, names[i]));
    if (count == 0)
      more = false;
  }
  f.close();
  return ok && fs->rmdir(path);
}

// Checks the from/to parameters shared by move and copy; sends the error if needed.
static bool resolveFromTo(String &from, String &to, fs::FS *&sfs, String &srel, fs::FS *&dfs, String &drel)
{
  from = normalizePath(ide_server->arg("from").c_str());
  to = normalizePath(ide_server->arg("to").c_str());
  sfs = get_fs_for_path(from, srel);
  dfs = get_fs_for_path(to, drel);
  if (!sfs || !dfs)
  {
    ide_server->send(400, "text/plain", "Filesystem not found");
    return false;
  }
  if (from == "/" || srel == "/")
  {
    ide_server->send(400, "text/plain", "Cannot move/copy a volume root");
    return false;
  }
  if (!sfs->exists(srel))
  {
    ide_server->send(404, "text/plain", "Source not found");
    return false;
  }
  if (to == from || to.startsWith(from + "/"))
  {
    ide_server->send(400, "text/plain", "Destination is the source or inside it");
    return false;
  }
  if (dfs->exists(drel))
  {
    ide_server->send(409, "text/plain", "Destination already exists");
    return false;
  }
  return true;
}

// POST /ide/api/move (from, to): native rename on the same volume, otherwise copy + delete
static void handleApiMove()
{
  if (!ideAccessOk(true))
    return;
  String from, to, srel, drel;
  fs::FS *sfs, *dfs;
  if (!resolveFromTo(from, to, sfs, srel, dfs, drel))
    return;

  bool ok;
  if (sfs == dfs)
    ok = sfs->rename(srel, drel);
  else
    ok = copyRecursive(sfs, srel, dfs, drel) && removeRecursive(sfs, srel);

  if (ok)
  {
    TRACE(TL_INFO, "[ide] Moved: %s -> %s", from.c_str(), to.c_str());
    ide_server->send(200, "text/plain", "OK");
  }
  else
    ide_server->send(500, "text/plain", "Move failed");
}

// POST /ide/api/copy (from, to): binary copy (recursive for a folder)
static void handleApiCopy()
{
  if (!ideAccessOk(true))
    return;
  String from, to, srel, drel;
  fs::FS *sfs, *dfs;
  if (!resolveFromTo(from, to, sfs, srel, dfs, drel))
    return;

  if (copyRecursive(sfs, srel, dfs, drel))
  {
    TRACE(TL_INFO, "[ide] Copied: %s -> %s", from.c_str(), to.c_str());
    ide_server->send(200, "text/plain", "OK");
  }
  else
    ide_server->send(500, "text/plain", "Copy failed");
}

// GET /ide/api/wstoken: token to pass on the WebSocket connection (?token=...)
static void handleApiWsToken()
{
  if (!ideAccessOk(true))
    return;
  ide_server->sendHeader("Cache-Control", "no-store");
  ide_server->send(200, "text/plain", ide_ws_token);
}

// ---- WebSocket: live console broadcast ----

// The WebSocket is on another port (another origin), so HTTP auth is not forwarded: the client must pass the token
// from /ide/api/wstoken in the URL ("/?token=..."), otherwise it is disconnected.
static bool wsUrlHasValidToken(const uint8_t *payload, size_t length)
{
  if (ide_ws_token.length() == 0 || !payload)
    return false;
  String url((const char *)payload, length);
  int q = url.indexOf("token=");
  if (q < 0)
    return false;
  String tok = url.substring(q + 6);
  int amp = tok.indexOf('&');
  if (amp >= 0)
    tok = tok.substring(0, amp);
  return tok == ide_ws_token;
}

static void ideWsEvent(uint8_t num, WStype_t type, uint8_t *payload, size_t length)
{
  if (num >= WEBSOCKETS_SERVER_CLIENT_MAX)
    return;

  switch (type)
  {
  case WStype_CONNECTED:
    if (!wsUrlHasValidToken(payload, length))
    {
      ide_ws_authed[num] = false;
      TRACE(TL_WARN, "[ide] Console client rejected (invalid token)");
      ide_ws->disconnect(num);
      return;
    }
    ide_ws_authed[num] = true;
    TRACE(TL_INFO,"[ide] Console client connected");
    break;
  case WStype_DISCONNECTED:
    ide_ws_authed[num] = false;
    break;
  case WStype_TEXT:
  {
    if (!ide_ws_authed[num])
      break;
    // Only command for now: the web UI Stop button sends "break" on this connection (independent of the HTTP server,
    // so reachable even if a Lua script blocks a /ide/api/run or /ide/api/exec request).
    String msg((const char *)payload, length);
    msg.trim();
    if (msg.equalsIgnoreCase("break"))
    {
      requestCtrlBreak(); // same as serial Ctrl-B
    }
    break;
  }
  default:
    break;
  }
}

// Sends the console_logs accumulated since the last call to all connected WebSocket clients, then clears them.
static void pushConsoleOverWebSocket()
{
  if (!ide_ws || console_logs.length() == 0)
    return;
  // Only to authenticated clients (no broadcastTXT)
  for (uint8_t i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
    if (ide_ws_authed[i])
      ide_ws->sendTXT(i, console_logs);
  console_logs = "";
}

// WebSocket part only of the ide service: advances ide_ws->loop() and pushes the accumulated console logs.
// Kept apart from ide_server->handleClient(), which is NOT safe to call re-entrantly (see ideServiceDuringLuaHook).
static void serviceideWebSocket()
{
  if (!ide_ws || !_ide_started)
    return;
  ide_ws->loop();
  pushConsoleOverWebSocket();
}

// Called from the Lua debug hook (luaDebugHook in ecbspeed.ino) while a script runs, possibly from inside an ide HTTP
// handler (/ide/api/run, /ide/api/exec), where ide_server->handleClient() must not be re-entered (it would corrupt
// its state and the current response). Only the WebSocket, an independent server, is serviced here.
void ideServiceDuringLuaHook()
{
  serviceideWebSocket();
}

// ---- Lua module `ide` ----
// Destroys the HTTP/WebSocket servers (to restart on another port)
static void destroyIdeServers()
{
  if (ide_server)
  {
    ide_server->stop();
    delete ide_server;
    ide_server = nullptr;
  }
  if (ide_ws)
  {
    ide_ws->close();
    delete ide_ws;
    ide_ws = nullptr;
  }
  for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
    ide_ws_authed[i] = false;
}

static void registerIdeRoutes()
{
  // Typed exactly like the non-template overload (const char*[], size_t): on arduino-pico,
  // collectHeaders(tab, 1) would pick the variadic version.
  static const char *collected[] = {IDE_CSRF_HEADER, "Content-Type"};
  ide_server->collectHeaders((const char **)collected, (size_t)2);

  ide_server->on("/", handleRootRedirect);
  ide_server->on("/ide", handleRoot);
  ide_server->on("/ide/style.css", HTTP_GET, handleCss);
  ide_server->on("/ide/app.js", HTTP_GET, handleJs);
  ide_server->on("/ide/api/list", HTTP_GET, handleApiList);
  ide_server->on("/ide/api/read", HTTP_GET, handleApiRead);
  ide_server->on("/ide/api/write", HTTP_POST, handleApiWrite);
  ide_server->on("/ide/api/save", HTTP_POST, handleApiSaveComplete, handleApiSaveData);
  ide_server->on("/ide/api/remove", HTTP_DELETE, handleApiRemove);
  ide_server->on("/ide/api/mkdir", HTTP_POST, handleApiMkdir);
  ide_server->on("/ide/api/run", HTTP_GET, handleApiRun);
  ide_server->on("/ide/api/exec", HTTP_POST, handleApiExec);
  ide_server->on("/ide/api/trace", HTTP_GET, handleApiTrace);
  ide_server->on("/ide/api/upload", HTTP_POST, handleApiUploadComplete, handleApiUploadData);
  ide_server->on("/ide/api/console", HTTP_GET, handleApiConsole);
  ide_server->on("/ide/api/keywords", HTTP_GET, handleApiKeywords);
  ide_server->on("/ide/api/help", HTTP_GET, handleApiHelp);
  ide_server->on("/ide/api/status", HTTP_GET, handleApiStatus);
  ide_server->on("/ide/api/tasks", HTTP_GET, handleApiTasks);
  ide_server->on("/ide/api/tasks/remove", HTTP_POST, handleApiTasksRemove);
  ide_server->on("/ide/api/tasks/stop", HTTP_POST, handleApiTasksStop);
  ide_server->on("/ide/api/tasks/start", HTTP_POST, handleApiTasksStart);
  ide_server->on("/ide/api/tasks/stopAll", HTTP_POST, handleApiTasksStopAll);
  ide_server->on("/ide/api/tasks/removeUser", HTTP_POST, handleApiTasksRemoveUser);
  ide_server->on("/ide/api/tasks/removeAll", HTTP_POST, handleApiTasksRemoveAll);
  ide_server->on("/ide/api/tasks/protect", HTTP_POST, handleApiTasksProtect);
  ide_server->on("/ide/api/move", HTTP_POST, handleApiMove);
  ide_server->on("/ide/api/copy", HTTP_POST, handleApiCopy);
  ide_server->on("/ide/api/wstoken", HTTP_GET, handleApiWsToken);
}

// ide.start([port], [password])
static int lua_ide_start(lua_State *L)
{
  lua_Integer port = luaL_optinteger(L, 1, 8080);
  if (port < 1 || port > 65534)
    return push_error_result(L, "port must be 1..65534 (WebSocket uses port+1)");
  const char *pwd = luaL_optstring(L, 2, "");

  // Different port: recreate the servers (the old port used to stay active while ide.status() showed the new one)
  if (ide_server && (int)port != ide_port)
  {
    _ide_started = false;
    destroyIdeServers();
  }

  ide_port = (int)port;
  ide_ws_port = ide_port + 1;
  ide_password = pwd;
  ide_ws_token = makeToken(); // new token on each start

  // Routes are registered only when the server is created (not at each ide.start(), which duplicated handlers)
  if (!ide_server)
  {
    ide_server = new WebServer(ide_port);
    registerIdeRoutes();
  }
  if (!ide_ws)
  {
    ide_ws = new WebSocketsServer(ide_ws_port);
    ide_ws->onEvent(ideWsEvent);
  }

  // Disconnect existing WebSocket clients: they must present the new token
  if (_ide_started)
    ide_ws->disconnect();
  for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
    ide_ws_authed[i] = false;

  ide_server->begin();
  ide_ws->begin();
  _ide_started = true;

  TRACE(TL_INFO,"[ide] Server started on port %d (console WebSocket on port %d)%s", ide_port, ide_ws_port,
        ide_password.length() ? ", password protected" : "");
  if (ide_password.length() == 0)
    TRACE(TL_WARN, "[ide] No password: anyone on the network can use the ide (ide.start(port, password))");
  return push_success_result(L);
}

void stopIde(void)
{
  if (ide_server && _ide_started)
  {
    ide_server->stop();
    if (ide_ws)
      ide_ws->close();
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++)
      ide_ws_authed[i] = false;
    _ide_started = false;
    TRACE(TL_INFO,"[ide] Server stopped");
  }
}

static int lua_ide_stop(lua_State *L)
{
  stopIde();
  return push_success_result(L);
}

static int lua_ide_status(lua_State *L)
{
  lua_newtable(L);
  lua_pushboolean(L, _ide_started);
  lua_setfield(L, -2, "running");
  lua_pushinteger(L, ide_port);
  lua_setfield(L, -2, "port");
  lua_pushinteger(L, ide_ws_port);
  lua_setfield(L, -2, "wsPort");
  lua_pushboolean(L, ide_password.length() > 0);
  lua_setfield(L, -2, "passwordProtected");
  return 1;
}

static int lua_ide_printConsole(lua_State *L)
{
  const char *msg = luaL_optstring(L, 1, "");
  printConsole(msg);
  return push_success_result(L);
}

bool processIde(void)
{
  if (ide_server && _ide_started)
  {
    ide_server->handleClient();
    serviceideWebSocket();
    return true;
  }
  return false;  
}

// clang-format off
static const luaL_Reg ide_module[] = {
    {"start",        lua_ide_start},
    {"stop",         lua_ide_stop},
    {"status",       lua_ide_status},
    {"printConsole", lua_ide_printConsole},
    {NULL, NULL}
};
// clang-format on

void luaRegisterIde(lua_State *L)
{
  luaL_newlib(L, ide_module);
  lua_setglobal(L, "ide");
}