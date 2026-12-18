#ifndef ECBSPEED_WEBDAV_SERVER_H
#define ECBSPEED_WEBDAV_SERVER_H

// Minimal WebDAV server shared by ESP32 / RP2040 (Pico W, Pico 2 W), built on WiFiServer / WiFiClient and fs::FS
// (through the ecbspeed_fs mount points), no third-party library.
//
// Methods: OPTIONS, PROPFIND, PROPPATCH (neutral answer), GET, HEAD, PUT (Content-Length or chunked), DELETE, MKCOL,
// COPY, MOVE, LOCK / UNLOCK. Locks are FAKE: LOCK returns a made-up token and UNLOCK accepts it, but nothing is really
// locked (enough for Windows and macOS to mount the folder read/write). No authentication, no Range, one request at a time.

#include <Arduino.h>
#include <WiFi.h>

class EcbWebDav
{
public:
  ~EcbWebDav() { end(); }

  bool begin(uint16_t port);   // starts listening on the port
  void end();                  // closes the server
  bool running() const { return _srv != nullptr; }
  uint16_t port() const { return _port; }

  // Call on every loop turn: handles at most ONE pending connection (blocking for the duration of the request,
  // with a maximum inactivity timeout of a few seconds).
  void handleClient();

private:
  WiFiServer *_srv = nullptr;
  uint16_t _port = 0;
};

#endif
