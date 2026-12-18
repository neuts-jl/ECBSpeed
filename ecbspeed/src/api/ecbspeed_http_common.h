#ifndef ECBSPEED_HTTP_COMMON_H
#define ECBSPEED_HTTP_COMMON_H

#include <Arduino.h>

// MIME type for a file extension, case-insensitive (merges the former lists of ecbspeed_httpd.cpp and ecbspeed_ide.cpp).
// Unknown types default to "application/octet-stream" (download instead of displaying binary as text).
String httpMimeTypeForPath(const String &path);

// Text for an HTTP status code (e.g. 404 -> "Not Found"), used to build status lines by hand in ecbspeed_httpd.cpp.
// Generic text if the code is unknown.
const char *httpReasonPhrase(int code);

#endif // ECBSPEED_HTTP_COMMON_H
