#include "ecbspeed_webdav_server.h"
#include "ecbspeed_fs.h"
#include "ecbspeed_http_common.h"
#include <vector>
#include <time.h>

namespace
{

const uint32_t IO_TIMEOUT_MS = 5000; // max inactivity on read / write
const size_t IO_BUF = 1024;          // transfer block size (heap allocated)
const int MAX_TREE_DEPTH = 8;        // max depth of recursive deletes / copies

struct Request
{
  String method;
  String path;         // decoded, normalized path (never "..", no trailing "/")
  String destination;  // raw Destination header (COPY / MOVE)
  String ifToken;      // token read from the If header (LOCK refresh)
  long contentLength = -1;
  bool chunked = false;
  bool expectContinue = false;
  int depth = 1;       // PROPFIND: 0 or 1 (infinity is reduced to 1)
  bool overwrite = true;
};

// ---- Network I/O ----

// Waits for data: true if at least one byte is available.
bool waitData(WiFiClient &c, uint32_t timeoutMs)
{
  uint32_t t0 = millis();
  while (c.available() <= 0)
  {
    if (!c.connected())
      return c.available() > 0;
    if (millis() - t0 > timeoutMs)
      return false;
    delay(1);
  }
  return true;
}

// Reads a line ended by LF (trailing CR removed). Characters beyond maxLen are read but ignored.
bool readLine(WiFiClient &c, String &out, size_t maxLen = 2048)
{
  out = "";
  for (;;)
  {
    if (!waitData(c, IO_TIMEOUT_MS))
      return false;
    int ch = c.read();
    if (ch < 0)
      return false;
    if (ch == '\n')
    {
      if (out.endsWith("\r"))
        out.remove(out.length() - 1);
      return true;
    }
    if (out.length() < maxLen)
      out += (char)ch;
  }
}

bool writeAll(WiFiClient &c, const uint8_t *data, size_t len)
{
  size_t off = 0;
  uint32_t t0 = millis();
  while (off < len)
  {
    size_t w = c.write(data + off, len - off);
    if (w == 0)
    {
      if (!c.connected() || millis() - t0 > IO_TIMEOUT_MS)
        return false;
      delay(1);
      continue;
    }
    off += w;
    t0 = millis();
  }
  return true;
}

bool writeAll(WiFiClient &c, const String &s)
{
  return writeAll(c, (const uint8_t *)s.c_str(), s.length());
}

// Writes a response with "Transfer-Encoding: chunked" (size unknown in advance).
class ChunkedOut
{
public:
  explicit ChunkedOut(WiFiClient &c) : _c(c) {}

  void put(const String &s) { put(s.c_str(), s.length()); }

  void put(const char *p, size_t len)
  {
    while (len > 0)
    {
      size_t room = sizeof(_buf) - _n;
      size_t k = len < room ? len : room;
      memcpy(_buf + _n, p, k);
      _n += k;
      p += k;
      len -= k;
      if (_n == sizeof(_buf))
        flushChunk();
    }
  }

  void finish()
  {
    flushChunk();
    writeAll(_c, String("0\r\n\r\n"));
  }

private:
  void flushChunk()
  {
    if (_n == 0)
      return;
    String head = String((unsigned long)_n, HEX) + "\r\n";
    writeAll(_c, head);
    writeAll(_c, (const uint8_t *)_buf, _n);
    writeAll(_c, String("\r\n"));
    _n = 0;
  }

  WiFiClient &_c;
  char _buf[768];
  size_t _n = 0;
};

// Reads a request body: Content-Length or Transfer-Encoding: chunked.
class BodyReader
{
public:
  BodyReader(WiFiClient &c, const Request &rq)
      : _c(c), _chunked(rq.chunked), _left(rq.chunked ? 0 : (rq.contentLength > 0 ? rq.contentLength : 0)),
        _done(!rq.chunked && rq.contentLength <= 0) {}

  // >0: bytes read; 0: end of body; <0: error / timeout
  int read(uint8_t *buf, size_t maxLen)
  {
    if (_done)
      return 0;

    if (_chunked && _left == 0)
    {
      String line;
      if (!readLine(_c, line, 64))
        return -1;
      int semi = line.indexOf(';');
      if (semi >= 0)
        line = line.substring(0, semi);
      line.trim();
      long size = strtol(line.c_str(), nullptr, 16);
      if (size <= 0)
      {
        // final chunk: consume the trailers up to the empty line
        for (int i = 0; i < 32; i++)
        {
          if (!readLine(_c, line, 256))
            break;
          if (line.length() == 0)
            break;
        }
        _done = true;
        return 0;
      }
      _left = size;
    }

    if (!waitData(_c, IO_TIMEOUT_MS))
      return -1;
    size_t want = (size_t)_left < maxLen ? (size_t)_left : maxLen;
    int avail = _c.available();
    if (avail > 0 && (size_t)avail < want)
      want = (size_t)avail;
    int n = _c.read(buf, want);
    if (n <= 0)
      return -1;
    _left -= n;

    if (_left == 0)
    {
      if (_chunked)
      {
        String crlf;
        if (!readLine(_c, crlf, 8)) // CRLF after the chunk data
          return -1;
      }
      else
        _done = true;
    }
    return n;
  }

  // Reads and discards the remaining body (methods whose content is ignored).
  void drain()
  {
    uint8_t tmp[128];
    while (read(tmp, sizeof(tmp)) > 0)
    {
    }
  }

private:
  WiFiClient &_c;
  bool _chunked;
  long _left;
  bool _done;
};

// ---- Text utilities ----

int hexVal(char ch)
{
  if (ch >= '0' && ch <= '9')
    return ch - '0';
  if (ch >= 'a' && ch <= 'f')
    return ch - 'a' + 10;
  if (ch >= 'A' && ch <= 'F')
    return ch - 'A' + 10;
  return -1;
}

String urlDecode(const String &in)
{
  String out;
  out.reserve(in.length());
  for (unsigned i = 0; i < in.length(); i++)
  {
    char ch = in[i];
    if (ch == '%' && i + 2 < in.length() &&hexVal(in[i + 1]) >= 0 && hexVal(in[i + 2]) >= 0)
    {
      out += (char)(hexVal(in[i + 1]) * 16 + hexVal(in[i + 2]));
      i += 2;
    }
    else
      out += ch;
  }
  return out;
}

// Encoding for a <D:href>: everything except unreserved characters and '/'.
String urlEncodePath(const String &in)
{
  static const char *hex = "0123456789ABCDEF";
  String out;
  out.reserve(in.length() + 8);
  for (unsigned i = 0; i < in.length(); i++)
  {
    uint8_t ch = (uint8_t)in[i];
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
        ch == '-' || ch == '_' || ch == '.' || ch == '~' || ch == '/')
      out += (char)ch;
    else
    {
      out += '%';
      out += hex[ch >> 4];
      out += hex[ch & 15];
    }
  }
  return out;
}

String xmlEscape(const String &in)
{
  String out;
  out.reserve(in.length() + 8);
  for (unsigned i = 0; i < in.length(); i++)
  {
    char ch = in[i];
    if (ch == '&')
      out += "&amp;";
    else if (ch == '<')
      out += "&lt;";
    else if (ch == '>')
      out += "&gt;";
    else if (ch == '"')
      out += "&quot;";
    else
      out += ch;
  }
  return out;
}

String httpDate(time_t t)
{
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char b[40];
  strftime(b, sizeof(b), "%a, %d %b %Y %H:%M:%S GMT", &tmv);
  return String(b);
}

String isoDate(time_t t)
{
  struct tm tmv;
  gmtime_r(&t, &tmv);
  char b[32];
  strftime(b, sizeof(b), "%Y-%m-%dT%H:%M:%SZ", &tmv);
  return String(b);
}

const char *statusText(int code)
{
  switch (code)
  {
  case 100: return "Continue";
  case 200: return "OK";
  case 201: return "Created";
  case 204: return "No Content";
  case 207: return "Multi-Status";
  case 400: return "Bad Request";
  case 403: return "Forbidden";
  case 404: return "Not Found";
  case 405: return "Method Not Allowed";
  case 409: return "Conflict";
  case 412: return "Precondition Failed";
  case 500: return "Internal Server Error";
  case 501: return "Not Implemented";
  case 507: return "Insufficient Storage";
  default:  return "Error";
  }
}

const char *ALLOW_HEADER =
    "Allow: OPTIONS, GET, HEAD, PUT, DELETE, MKCOL, COPY, MOVE, PROPFIND, PROPPATCH, LOCK, UNLOCK\r\n";

// Full response with an in-memory body (small bodies only).
void sendResponse(WiFiClient &c, int code, const String &extraHeaders = "", const String &body = "",
                  const char *contentType = nullptr)
{
  String r = "HTTP/1.1 " + String(code) + " " + statusText(code) + "\r\n";
  r += "Server: ECBSpeed\r\nConnection: close\r\nDAV: 1, 2\r\nMS-Author-Via: DAV\r\n";
  if (contentType)
    r += String("Content-Type: ") + contentType + "\r\n";
  r += "Content-Length: " + String((unsigned long)body.length()) + "\r\n";
  r += extraHeaders;
  r += "\r\n";
  r += body;
  writeAll(c, r);
}

// ---- Filesystem ----

struct Node
{
  fs::FS *fs = nullptr;
  String rel;
  bool exists = false;
  bool isDir = false;
  size_t size = 0;
  time_t mtime = 0;
};

Node resolve(const String &path)
{
  Node n;
  n.fs = get_fs_for_path(path, n.rel);
  if (!n.fs)
    return n;
  if (n.rel == "/")
  {
    n.exists = true;
    n.isDir = true;
    return n;
  }
  File f = n.fs->open(n.rel, "r");
  if (f)
  {
    n.exists = true;
    n.isDir = f.isDirectory();
    n.size = f.size();
    n.mtime = f.getLastWrite();
    f.close();
  }
  return n;
}

String baseName(const String &n)
{
  int slash = n.lastIndexOf('/');
  return slash >= 0 ? n.substring(slash + 1) : n;
}

String joinPath(const String &dir, const String &name)
{
  return (dir == "/" ? String("") : dir) + "/" + name;
}

String parentPath(const String &path)
{
  int slash = path.lastIndexOf('/');
  if (slash <= 0)
    return "/";
  return path.substring(0, slash);
}

// Lists the names of a folder's direct children (the current file is closed before any change: never delete / copy while iterating).
std::vector<String> listChildren(fs::FS *fs, const String &rel)
{
  std::vector<String> names;
  File dir = fs->open(rel, "r");
  if (!dir || !dir.isDirectory())
  {
    if (dir)
      dir.close();
    return names;
  }
  File f = dir.openNextFile();
  while (f)
  {
    names.push_back(baseName(String(f.name())));
    f.close();
    f = dir.openNextFile();
  }
  dir.close();
  return names;
}

bool removeTree(fs::FS *fs, const String &rel, int depth)
{
  if (depth > MAX_TREE_DEPTH)
    return false;
  File f = fs->open(rel, "r");
  if (!f)
    return false;
  bool isDir = f.isDirectory();
  f.close();
  if (!isDir)
    return fs->remove(rel);

  std::vector<String> names = listChildren(fs, rel);
  for (size_t i = 0; i < names.size(); i++)
    if (!removeTree(fs, joinPath(rel, names[i]), depth + 1))
      return false;
  return fs->rmdir(rel);
}

bool copyTree(fs::FS *sfs, const String &srel, fs::FS *dfs, const String &drel, int depth)
{
  if (depth > MAX_TREE_DEPTH)
    return false;
  File src = sfs->open(srel, "r");
  if (!src)
    return false;

  if (src.isDirectory())
  {
    src.close();
    if (!dfs->mkdir(drel))
      return false;
    std::vector<String> names = listChildren(sfs, srel);
    for (size_t i = 0; i < names.size(); i++)
      if (!copyTree(sfs, joinPath(srel, names[i]), dfs, joinPath(drel, names[i]), depth + 1))
        return false;
    return true;
  }

  File dst = dfs->open(drel, "w");
  if (!dst)
  {
    src.close();
    return false;
  }
  uint8_t *buf = (uint8_t *)malloc(IO_BUF);
  if (!buf)
  {
    src.close();
    dst.close();
    return false;
  }
  bool ok = true;
  for (;;)
  {
    int n = src.read(buf, IO_BUF);
    if (n <= 0)
      break;
    if (dst.write(buf, n) != (size_t)n)
    {
      ok = false;
      break;
    }
  }
  free(buf);
  src.close();
  dst.close();
  if (!ok)
    dfs->remove(drel);
  return ok;
}

// ---- Request parsing ----

String targetToPath(String target)
{
  int p = target.indexOf("://"); // absolute form: http://host:port/path
  if (p >= 0)
  {
    int sl = target.indexOf('/', p + 3);
    target = (sl < 0) ? String("/") : target.substring(sl);
  }
  int q = target.indexOf('?');
  if (q >= 0)
    target = target.substring(0, q);
  return normalizePath(urlDecode(target).c_str());
}

bool parseRequest(WiFiClient &c, Request &rq)
{
  String line;
  if (!readLine(c, line))
    return false;
  int s1 = line.indexOf(' ');
  int s2 = line.lastIndexOf(' ');
  if (s1 <= 0 || s2 <= s1)
    return false;
  rq.method = line.substring(0, s1);
  rq.path = targetToPath(line.substring(s1 + 1, s2));

  for (int i = 0; i < 64; i++)
  {
    if (!readLine(c, line))
      return false;
    if (line.length() == 0)
      return true;
    int colon = line.indexOf(':');
    if (colon <= 0)
      continue;
    String name = line.substring(0, colon);
    name.toLowerCase();
    String value = line.substring(colon + 1);
    value.trim();

    if (name == "content-length")
      rq.contentLength = value.toInt();
    else if (name == "transfer-encoding")
    {
      value.toLowerCase();
      rq.chunked = value.indexOf("chunked") >= 0;
    }
    else if (name == "expect")
    {
      value.toLowerCase();
      rq.expectContinue = value.indexOf("100-continue") >= 0;
    }
    else if (name == "depth")
      rq.depth = (value == "0") ? 0 : 1;
    else if (name == "destination")
      rq.destination = value;
    else if (name == "overwrite")
      rq.overwrite = !(value == "F" || value == "f");
    else if (name == "if")
    {
      int a = value.indexOf('<');
      int b = value.indexOf('>', a + 1);
      if (a >= 0 && b > a)
        rq.ifToken = value.substring(a + 1, b);
    }
  }
  return true; // too many headers: process what was read
}

// ---- Methods ----

void doOptions(WiFiClient &c)
{
  sendResponse(c, 200, ALLOW_HEADER);
}

void writeEntry(ChunkedOut &o, const String &hrefPath, const String &name, bool isDir, size_t size,
                time_t mtime)
{
  o.put("<D:response><D:href>");
  o.put(urlEncodePath(hrefPath));
  o.put("</D:href><D:propstat><D:prop><D:displayname>");
  o.put(xmlEscape(name));
  o.put("</D:displayname>");
  if (isDir)
    o.put("<D:resourcetype><D:collection/></D:resourcetype>");
  else
  {
    o.put("<D:resourcetype/><D:getcontentlength>");
    o.put(String((unsigned long)size));
    o.put("</D:getcontentlength><D:getcontenttype>");
    o.put(xmlEscape(httpMimeTypeForPath(hrefPath)));
    o.put("</D:getcontenttype>");
  }
  o.put("<D:getlastmodified>");
  o.put(httpDate(mtime));
  o.put("</D:getlastmodified><D:creationdate>");
  o.put(isoDate(mtime));
  o.put("</D:creationdate><D:supportedlock><D:lockentry><D:lockscope><D:exclusive/></D:lockscope>"
        "<D:locktype><D:write/></D:locktype></D:lockentry></D:supportedlock>");
  o.put("</D:prop><D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>");
}

void doPropfind(WiFiClient &c, const Request &rq, BodyReader &body)
{
  body.drain(); // the body (requested property list) is ignored: everything is returned
  Node n = resolve(rq.path);
  if (!n.fs || !n.exists)
  {
    sendResponse(c, 404);
    return;
  }

  writeAll(c, String("HTTP/1.1 207 Multi-Status\r\nServer: ECBSpeed\r\nConnection: close\r\n"
                     "DAV: 1, 2\r\nMS-Author-Via: DAV\r\n"
                     "Content-Type: application/xml; charset=\"utf-8\"\r\n"
                     "Transfer-Encoding: chunked\r\n\r\n"));
  ChunkedOut o(c);
  o.put("<?xml version=\"1.0\" encoding=\"utf-8\"?><D:multistatus xmlns:D=\"DAV:\">");

  String selfHref = (n.isDir && rq.path != "/") ? rq.path + "/" : rq.path;
  writeEntry(o, selfHref, rq.path == "/" ? String("") : baseName(rq.path), n.isDir, n.size, n.mtime);

  if (n.isDir && rq.depth >= 1)
  {
    std::vector<String> seen;
    File dir = n.fs->open(n.rel, "r");
    if (dir && dir.isDirectory())
    {
      File f = dir.openNextFile();
      while (f)
      {
        String name = baseName(String(f.name()));
        bool isDir = f.isDirectory();
        String childPath = joinPath(rq.path, name);
        writeEntry(o, isDir ? childPath + "/" : childPath, name, isDir, f.size(), f.getLastWrite());
        seen.push_back(name);
        f.close();
        f = dir.openNextFile();
      }
    }
    if (dir)
      dir.close();

    // Other filesystems mounted directly under this folder (e.g. /sd)
    String mounts[4];
    int mc = getChildMountPoints(rq.path, mounts, 4);
    for (int i = 0; i < mc; i++)
    {
      bool dup = false;
      for (size_t j = 0; j < seen.size(); j++)
        if (seen[j] == mounts[i])
          dup = true;
      if (!dup)
        writeEntry(o, joinPath(rq.path, mounts[i]) + "/", mounts[i], true, 0, 0);
    }
  }

  o.put("</D:multistatus>");
  o.finish();
}

// Properties are not kept: answer that everything is accepted.
void doProppatch(WiFiClient &c, const Request &rq, BodyReader &body)
{
  body.drain();
  String xml = "<?xml version=\"1.0\" encoding=\"utf-8\"?><D:multistatus xmlns:D=\"DAV:\"><D:response><D:href>";
  xml += urlEncodePath(rq.path);
  xml += "</D:href><D:propstat><D:prop/><D:status>HTTP/1.1 200 OK</D:status></D:propstat></D:response>"
         "</D:multistatus>";
  sendResponse(c, 207, "", xml, "application/xml; charset=\"utf-8\"");
}

void doGet(WiFiClient &c, const Request &rq, bool headOnly)
{
  Node n = resolve(rq.path);
  if (!n.fs || !n.exists)
  {
    sendResponse(c, 404);
    return;
  }
  if (n.isDir)
  {
    sendResponse(c, 405, ALLOW_HEADER);
    return;
  }
  File f = n.fs->open(n.rel, "r");
  if (!f)
  {
    sendResponse(c, 500);
    return;
  }

  String h = "HTTP/1.1 200 OK\r\nServer: ECBSpeed\r\nConnection: close\r\nDAV: 1, 2\r\n";
  h += "Content-Type: " + httpMimeTypeForPath(rq.path) + "\r\n";
  h += "Content-Length: " + String((unsigned long)n.size) + "\r\n";
  h += "Last-Modified: " + httpDate(n.mtime) + "\r\n\r\n";
  writeAll(c, h);

  if (!headOnly)
  {
    uint8_t *buf = (uint8_t *)malloc(IO_BUF);
    if (buf)
    {
      for (;;)
      {
        int len = f.read(buf, IO_BUF);
        if (len <= 0 || !writeAll(c, buf, len))
          break;
      }
      free(buf);
    }
  }
  f.close();
}

void doPut(WiFiClient &c, const Request &rq, BodyReader &body)
{
  if (rq.path == "/")
  {
    sendResponse(c, 405, ALLOW_HEADER);
    return;
  }
  Node par = resolve(parentPath(rq.path));
  if (!par.fs || !par.exists || !par.isDir)
  {
    sendResponse(c, 409);
    return;
  }
  Node n = resolve(rq.path);
  if (!n.fs)
  {
    sendResponse(c, 500);
    return;
  }
  if (n.exists && n.isDir)
  {
    sendResponse(c, 405, ALLOW_HEADER);
    return;
  }

  if (rq.expectContinue)
    writeAll(c, String("HTTP/1.1 100 Continue\r\n\r\n"));

  bool existed = n.exists;
  File f = n.fs->open(n.rel, "w");
  if (!f)
  {
    sendResponse(c, 500);
    return;
  }
  uint8_t *buf = (uint8_t *)malloc(IO_BUF);
  if (!buf)
  {
    f.close();
    sendResponse(c, 500);
    return;
  }

  int failCode = 0;
  for (;;)
  {
    int len = body.read(buf, IO_BUF);
    if (len == 0)
      break;
    if (len < 0)
    {
      failCode = 400; // client dropped or timeout
      break;
    }
    if (f.write(buf, len) != (size_t)len)
    {
      failCode = 507; // flash memory full
      break;
    }
  }
  free(buf);
  f.close();

  if (failCode)
  {
    n.fs->remove(n.rel); // no truncated file
    sendResponse(c, failCode);
    return;
  }
  sendResponse(c, existed ? 204 : 201);
}

void doDelete(WiFiClient &c, const Request &rq, BodyReader &body)
{
  body.drain();
  if (rq.path == "/")
  {
    sendResponse(c, 403);
    return;
  }
  Node n = resolve(rq.path);
  if (!n.fs || !n.exists)
  {
    sendResponse(c, 404);
    return;
  }
  sendResponse(c, removeTree(n.fs, n.rel, 0) ? 204 : 500);
}

void doMkcol(WiFiClient &c, const Request &rq, BodyReader &body)
{
  body.drain();
  Node n = resolve(rq.path);
  if (!n.fs)
  {
    sendResponse(c, 500);
    return;
  }
  if (n.exists)
  {
    sendResponse(c, 405, ALLOW_HEADER);
    return;
  }
  Node par = resolve(parentPath(rq.path));
  if (!par.fs || !par.exists || !par.isDir)
  {
    sendResponse(c, 409);
    return;
  }
  sendResponse(c, n.fs->mkdir(n.rel) ? 201 : 500);
}

void doCopyMove(WiFiClient &c, const Request &rq, BodyReader &body, bool move)
{
  body.drain();
  if (rq.destination.length() == 0)
  {
    sendResponse(c, 400);
    return;
  }
  String dstPath = targetToPath(rq.destination);

  Node src = resolve(rq.path);
  if (!src.fs || !src.exists)
  {
    sendResponse(c, 404);
    return;
  }
  if (rq.path == "/" || dstPath == "/" || dstPath == rq.path)
  {
    sendResponse(c, 403);
    return;
  }
  // A folder cannot be copied into itself
  if (src.isDir && dstPath.startsWith(rq.path + "/"))
  {
    sendResponse(c, 403);
    return;
  }

  Node par = resolve(parentPath(dstPath));
  if (!par.fs || !par.exists || !par.isDir)
  {
    sendResponse(c, 409);
    return;
  }
  Node dst = resolve(dstPath);
  if (!dst.fs)
  {
    sendResponse(c, 500);
    return;
  }

  bool existed = dst.exists;
  if (existed)
  {
    if (!rq.overwrite)
    {
      sendResponse(c, 412);
      return;
    }
    if (!removeTree(dst.fs, dst.rel, 0))
    {
      sendResponse(c, 500);
      return;
    }
  }

  bool ok;
  if (move && src.fs == dst.fs)
    ok = src.fs->rename(src.rel, dst.rel);
  else
  {
    ok = copyTree(src.fs, src.rel, dst.fs, dst.rel, 0);
    if (ok && move)
      ok = removeTree(src.fs, src.rel, 0);
  }
  sendResponse(c, ok ? (existed ? 204 : 201) : 500);
}

// FAKE lock: a token is made up (or taken from the If header for a refresh) but nothing is locked.
void doLock(WiFiClient &c, const Request &rq, BodyReader &body)
{
  body.drain();
  String token = rq.ifToken;
  if (token.length() == 0)
  {
    char b[48];
    snprintf(b, sizeof(b), "opaquelocktoken:%08lx-%08lx", (unsigned long)millis(),
             (unsigned long)random(0x7fffffff));
    token = b;
  }
  String xml = "<?xml version=\"1.0\" encoding=\"utf-8\"?><D:prop xmlns:D=\"DAV:\"><D:lockdiscovery>"
               "<D:activelock><D:locktype><D:write/></D:locktype><D:lockscope><D:exclusive/></D:lockscope>"
               "<D:depth>0</D:depth><D:timeout>Second-3600</D:timeout><D:locktoken><D:href>";
  xml += xmlEscape(token);
  xml += "</D:href></D:locktoken><D:lockroot><D:href>";
  xml += urlEncodePath(rq.path);
  xml += "</D:href></D:lockroot></D:activelock></D:lockdiscovery></D:prop>";
  sendResponse(c, 200, "Lock-Token: <" + token + ">\r\n", xml, "application/xml; charset=\"utf-8\"");
}

void doUnlock(WiFiClient &c, BodyReader &body)
{
  body.drain();
  sendResponse(c, 204);
}

void handleRequest(WiFiClient &c)
{
  Request rq;
  if (!parseRequest(c, rq))
    return; // incomplete request: just close
  BodyReader body(c, rq);

  const String &m = rq.method;
  if (m == "OPTIONS")
  {
    body.drain();
    doOptions(c);
  }
  else if (m == "PROPFIND")
    doPropfind(c, rq, body);
  else if (m == "PROPPATCH")
    doProppatch(c, rq, body);
  else if (m == "GET")
    doGet(c, rq, false);
  else if (m == "HEAD")
    doGet(c, rq, true);
  else if (m == "PUT")
    doPut(c, rq, body);
  else if (m == "DELETE")
    doDelete(c, rq, body);
  else if (m == "MKCOL")
    doMkcol(c, rq, body);
  else if (m == "COPY")
    doCopyMove(c, rq, body, false);
  else if (m == "MOVE")
    doCopyMove(c, rq, body, true);
  else if (m == "LOCK")
    doLock(c, rq, body);
  else if (m == "UNLOCK")
    doUnlock(c, body);
  else
    sendResponse(c, 501);
}

} // namespace

// ---- Public class ----

bool EcbWebDav::begin(uint16_t port)
{
  end();
  _srv = new WiFiServer(port);
  if (!_srv)
    return false;
  _srv->begin();
  _port = port;
  return true;
}

void EcbWebDav::end()
{
  if (!_srv)
    return;
#if defined(ARDUINO_ARCH_ESP32)
  _srv->end();
#else
  _srv->close();
#endif
  delete _srv;
  _srv = nullptr;
}

void EcbWebDav::handleClient()
{
  if (!_srv)
    return;
#if defined(ARDUINO_ARCH_ESP32)
  WiFiClient c = _srv->available(); // accept() does not exist on all ESP32 cores
#else
  WiFiClient c = _srv->accept();    // available() is deprecated on arduino-pico
#endif
  if (!c)
    return;
  handleRequest(c);
  c.flush();
  c.stop();
}
