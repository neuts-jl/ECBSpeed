#include "ecbspeed_http_common.h"

String httpMimeTypeForPath(const String &path)
{
  String p = path;
  p.toLowerCase();

  if (p.endsWith(".html") || p.endsWith(".htm"))
    return "text/html";
  if (p.endsWith(".css"))
    return "text/css";
  if (p.endsWith(".js"))
    return "application/javascript";
  if (p.endsWith(".json"))
    return "application/json";
  if (p.endsWith(".lua") || p.endsWith(".txt") || p.endsWith(".ini") || p.endsWith(".cfg"))
    return "text/plain";
  if (p.endsWith(".png"))
    return "image/png";
  if (p.endsWith(".jpg") || p.endsWith(".jpeg"))
    return "image/jpeg";
  if (p.endsWith(".gif"))
    return "image/gif";
  if (p.endsWith(".bmp"))
    return "image/bmp";
  if (p.endsWith(".ico"))
    return "image/x-icon";
  if (p.endsWith(".svg"))
    return "image/svg+xml";
  if (p.endsWith(".webp"))
    return "image/webp";

  return "application/octet-stream";
}

const char *httpReasonPhrase(int code)
{
  switch (code)
  {
  case 200:
    return "OK";
  case 201:
    return "Created";
  case 204:
    return "No Content";
  case 301:
    return "Moved Permanently";
  case 302:
    return "Found";
  case 400:
    return "Bad Request";
  case 401:
    return "Unauthorized";
  case 403:
    return "Forbidden";
  case 404:
    return "Not Found";
  case 500:
    return "Internal Server Error";
  default:
    return (code < 400) ? "OK" : "Error";
  }
}
