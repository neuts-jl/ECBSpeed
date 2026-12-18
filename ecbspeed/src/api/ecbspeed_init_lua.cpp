#include "ecbspeed_init_lua.h"

const char INIT_LUA[]  = R"rawliteral(
require("fs")
require("wifi")
require("ide")
require("httpd")
require("webdav")
-- require("sh")

wifi.setSleep(false)
fs.run("/autoconnect.lua")
if wifi.isConnected() then
    ide.start() 
    httpd.root("/www/")
    httpd.start(80)
    webdav.start(88)
end
)rawliteral";
