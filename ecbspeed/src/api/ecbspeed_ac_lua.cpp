#include "ecbspeed_ac_lua.h"

const char AUTOCONNECT_LUA[]  = R"rawliteral(
---------------------------------------------------------------------
-- Script to customize
---------------------------------------------------------------------

require("wifi")
require("httpd")
require("httputils")
require("fs")

local CONFIG_FILE = "/.wifi.cfg"
local AP_SSID = "ESP32-Config"
local AP_PASS = "12345678"

local cached_ssid_options = '<option value="__other__">Other (enter manually)...</option>'

local function update_scan_cache()
  print("Scanning Wi-Fi networks...")
  local ok, results = wifi.scan()
  if not ok or not results then return end

  table.sort(results, function(a, b) return (a.rssi or 0) > (b.rssi or 0) end)

  local seen = {}
  local options_tbl = {}
  for _, net in ipairs(results) do
    if net.ssid and net.ssid ~= "" and not seen[net.ssid] then
      seen[net.ssid] = true
      local esc = httputils.escapeHtml(net.ssid)
      table.insert(options_tbl, '<option value="' .. esc .. '">' .. esc .. '</option>\n')
    end
  end
  table.insert(options_tbl, '<option value="__other__">Other (enter manually)...</option>\n')
  cached_ssid_options = table.concat(options_tbl)
  print("Wi-Fi scan completed.")
end

local function build_config_page()
  local html_parts = {
    '<!DOCTYPE html><html><head>',
    '<meta name="viewport" content="width=device-width, initial-scale=1">',
    '<title>Wi-Fi Setup</title>',
    '<style>',
    'body { font-family: sans-serif; padding: 20px; background: #222; color: #fff; }',
    'input, select { width: 100%; padding: 10px; margin: 8px 0; box-sizing: border-box; }',
    'input[type=submit] { background-color: #4CAF50; color: white; border: none; cursor: pointer; }',
    'label { font-size: 14px; }',
    '.checkbox-row { display: flex; align-items: center; gap: 8px; margin: 8px 0; }',
    '.checkbox-row input { width: auto; margin: 0; }',
    '#manual_ssid { display: none; }',
    '</style></head><body>',
    '<h2>Wi-Fi Setup</h2>',
    '<form action="/save" method="POST">',
    '<label>Network (SSID):</label>',
    '<select name="ssid_select" id="ssid_select" onchange="toggleManual()">',
    cached_ssid_options,
    '</select>',
    '<input type="text" name="ssid_manual" id="manual_ssid" placeholder="Enter SSID manually">',
    '<label>Password:</label>',
    '<input type="password" name="password" id="password">',
    '<div class="checkbox-row">',
    '<input type="checkbox" id="show_pw" onchange="togglePassword()">',
    '<label for="show_pw">Show password</label>',
    '</div>',
    '<input type="submit" value="Save">',
    '</form>',
    '<script>',
    'function toggleManual() {',
    '  var sel = document.getElementById("ssid_select");',
    '  var manual = document.getElementById("manual_ssid");',
    '  manual.style.display = (sel.value === "__other__") ? "block" : "none";',
    '}',
    'function togglePassword() {',
    '  var pw = document.getElementById("password");',
    '  var box = document.getElementById("show_pw");',
    '  pw.type = box.checked ? "text" : "password";',
    '}',
    'toggleManual();',
    '</script></body></html>'
  }

  return table.concat(html_parts)
end

function start_ap_server()
  print("Starting Access Point mode: " .. AP_SSID)
  wifi.disconnect()
  update_scan_cache()
  wifi.ap(AP_SSID, AP_PASS)

  httpd.get("/", function(req)
    return { code = 200, type = "text/html", body = build_config_page() }
  end)

  httpd.post("/save", function(req)
    local body = req.body or ""

    local form = httputils.parseQuery(body)

    local ssid_select = form.ssid_select or ""
    local ssid_manual = form.ssid_manual or ""
    local password    = form.password or ""

    local new_ssid
    if ssid_select == "__other__" or ssid_select == "" then
      new_ssid = ssid_manual
    else
      new_ssid = ssid_select
    end

    local message
    if new_ssid and password ~= "" then
      fs.writeTable(CONFIG_FILE, { WIFI_SSID = new_ssid, WIFI_PASS = password })
      message = "<html><body><h3>Credentials saved. Restarting...</h3></body></html>"
      task.add(function()
        sys.reboot()
      end, 3000)
    else
      message = "<html><body><h3>Error: invalid SSID.</h3><a href='/'>Back</a></body></html>"
    end

    return { code = 200, type = "text/html", body = message }
  end)

  local ok, err = httpd.start()
  if ok then
    print("Configuration server active at http://192.168.4.1")
  else
    print("Failed to start httpd server: " .. (err or "unknown error"))
  end
end

print("Init and stop http server")
wifi.disconnect()
httpd.stop()
local cfg = fs.exists(CONFIG_FILE) and fs.readTable(CONFIG_FILE) or {}

if cfg.WIFI_SSID and cfg.WIFI_SSID ~= "" and cfg.WIFI_PASS and cfg.WIFI_PASS ~= "" then
  print("Attempting to connect to: " .. cfg.WIFI_SSID)
  local ok = wifi.connect(cfg.WIFI_SSID, cfg.WIFI_PASS)
  if ok and wifi.isConnected() then
    print("Connected IP: " .. (select(2, wifi.ip()) or ""))
  else
    print("Failed to connect using saved Wi-Fi credentials.")
    start_ap_server()
  end
else
  print("No saved credentials found.")
  start_ap_server()
end
)rawliteral";
