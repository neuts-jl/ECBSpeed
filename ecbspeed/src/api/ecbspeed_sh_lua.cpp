#include "ecbspeed_sh_lua.h"

const char *sh_help_text =
    "sh         : Mini shell (ls, cd, cat, ... and /bin commands); enable with require(\"sh\")\r\n"
    "  help       : list the shell commands, type it at the prompt\r\n"
    "  /script    : run a Lua script (./script, with arguments)\r\n";

const char SH_LUA[] = R"rawliteral(-- Mini shell: require("sh") loads it from firmware flash. User commands go in /bin/<name>.lua
require("fs")

local unpack = table.unpack or unpack
local sh = { cwd = "/" }

function sh.resolve(p)
  p = p or "."
  if p:sub(1, 1) ~= "/" then
    p = sh.cwd .. (sh.cwd:sub(-1) == "/" and "" or "/") .. p
  end
  local parts = {}
  for seg in p:gmatch("[^/]+") do
    if seg == ".." then
      parts[#parts] = nil
    elseif seg ~= "." then
      parts[#parts + 1] = seg
    end
  end
  return "/" .. table.concat(parts, "/")
end

function sh.prompt()
  return sh.cwd .. "> "
end

-- returns flags, positional (e.g. -al sets flags.a and flags.l)
function sh.parse(args)
  local flags, pos = {}, {}
  for _, a in ipairs(args) do
    if a:sub(1, 1) == "-" and #a > 1 then
      for ch in a:sub(2):gmatch(".") do flags[ch] = true end
    else
      pos[#pos + 1] = a
    end
  end
  return flags, pos
end

function sh.runFile(path, args)
  local code, err = fs.read(path)
  if not code then
    print(path .. ": " .. tostring(err))
    return false
  end
  if code == "" then
    print(path .. ": File is empty")
    return false
  end
  local f, e = load(code, "@" .. path)
  if not f then
    print(e)
    return false
  end
  local ok, e2 = pcall(f, unpack(args or {}))
  if not ok then print(e2) end
  return ok
end

local function isDir(path)
  if path == "/" then return true end
  if not fs.exists(path) then return false end
  local i = fs.info(path)
  return i and (i.type == "dir" or i.type == "fs") or false
end

local function split(s)
  local args, i, n = {}, 1, #s
  while i <= n do
    local c = s:sub(i, i)
    if c:match("%s") then
      i = i + 1
    elseif c == '"' or c == "'" then
      local j = s:find(c, i + 1, true) or (n + 1)
      args[#args + 1] = s:sub(i + 1, j - 1)
      i = j + 1
    else
      local j = s:find("%s", i) or (n + 1)
      args[#args + 1] = s:sub(i, j - 1)
      i = j
    end
  end
  return args
end

-- if dst is a directory, keep the source name
local function target(src, dst)
  if isDir(dst) then
    return dst .. (dst == "/" and "" or "/") .. (src:match("[^/]+$") or "")
  end
  return dst
end

local cmds, helps = {}, {}
local function def(name, usage, fn)
  cmds[name] = fn
  helps[#helps + 1] = usage
end

def("ls", "ls [-a] [-l] [path]    list a directory (-a hidden files, -l long)", function(args)
  local f, pos = sh.parse(args)
  local path = sh.resolve(pos[1])
  local ok, err = fs.showDir(path, f.a or false, f.l or false)
  if not ok then print("ls: " .. path .. ": " .. tostring(err)) end
end)

def("cd", "cd [path]             change directory (no argument: /)", function(args)
  local p = sh.resolve(args[1] or "/")
  if isDir(p) then
    sh.cwd = p
  else
    print("cd: " .. p .. ": no such directory")
  end
end)

def("pwd", "pwd                  print the current directory", function()
  print(sh.cwd)
end)

def("cat", "cat file...          print files", function(args)
  for _, a in ipairs(args) do
    local p = sh.resolve(a)
    local data, err = fs.read(p)
    if data then print((data:gsub("\r?\n", "\r\n"))) else print("cat: " .. p .. ": " .. tostring(err)) end
  end
end)

def("rm", "rm path...           remove files or empty directories", function(args)
  for _, a in ipairs(args) do
    local p = sh.resolve(a)
    local ok, err
    if isDir(p) then ok, err = fs.rmdir(p) else ok, err = fs.remove(p) end
    if not ok then print("rm: " .. p .. ": " .. tostring(err)) end
  end
end)

def("mkdir", "mkdir path...        create directories", function(args)
  for _, a in ipairs(args) do
    local p = sh.resolve(a)
    local ok, err = fs.mkdir(p)
    if not ok then print("mkdir: " .. p .. ": " .. tostring(err)) end
  end
end)

def("cp", "cp src dst            copy a file", function(args)
  if #args < 2 then print("usage: cp src dst") return end
  local src = sh.resolve(args[1])
  local ok, err = fs.copy(src, target(src, sh.resolve(args[2])))
  if not ok then print("cp: " .. tostring(err)) end
end)

def("mv", "mv src dst            move or rename (same filesystem)", function(args)
  if #args < 2 then print("usage: mv src dst") return end
  local src = sh.resolve(args[1])
  local ok, err = fs.rename(src, target(src, sh.resolve(args[2])))
  if not ok then print("mv: " .. tostring(err)) end
end)

def("ps", "ps                   list tasks", function()
  task.showAll()
end)

def("cls", "cls                  clear the screen", function()
  cls()
end)

def("help", "help                 this list", function()
  print("Built-in commands:")
  local rows, w = {}, 0
  for _, h in ipairs(helps) do
    local u, d = h:match("^(.-)%s%s+(%S.*)$")
    rows[#rows + 1] = { u or h, d or "" }
  end
  rows[#rows + 1] = { "/script, ./script", "run a Lua script (arguments available as ...)" }
  for _, r in ipairs(rows) do if #r[1] > w then w = #r[1] end end
  for _, r in ipairs(rows) do print("  " .. r[1] .. string.rep(" ", w - #r[1] + 2) .. r[2]) end
  local items = fs.dir("/bin")
  if items then
    local names = {}
    for _, it in ipairs(items) do
      local n = it.name:match("^(.+)%.lua$")
      if n and n ~= "sh" and not it.isDir then names[#names + 1] = n end
    end
    table.sort(names)
    if #names > 0 then print("User commands (/bin): " .. table.concat(names, " ")) end
  end
end)

-- returns true if the line was a shell command, false to run it as Lua
function sh.exec(line)
  local s = line:match("^%s*(.-)%s*$")
  if s == "" then return false end

  if s:sub(1, 1) == "/" or s:sub(1, 2) == "./" or s:sub(1, 3) == "../" then
    local args = split(s)
    local path = sh.resolve(table.remove(args, 1))
    if not (path:match("[^/]+$") or ""):find(".", 1, true) then path = path .. ".lua" end
    sh.runFile(path, args)
    return true
  end

  local tok, rest = s:match("^([%a_][%w_%-]*)(.*)$")
  if not tok then return false end
  if rest ~= "" and not rest:match("^%s") then return false end
  local nxt = rest:match("^%s*(.)")
  if nxt and nxt:find("[=%(,{]") then return false end

  local bin = "/bin/" .. tok .. ".lua"
  local isBin = tok ~= "sh" and fs.exists(bin)
  if not isBin and not cmds[tok] then return false end
  local args = split(rest)
  if isBin then
    sh.runFile(bin, args)
    return true
  end
  if cmds[tok] then
    cmds[tok](args)
    return true
  end
  return false
end

return sh
)rawliteral";

static const char BIN_HELLO[] = R"rawliteral(-- hello [name]
local name = ...
print("Hello " .. (name or "world") .. " !")
)rawliteral";

static const char BIN_TREE[] = R"rawliteral(-- tree [-a] [path]
require("fs")
local sh = require("sh")
local flags, pos = sh.parse({...})
local root = sh.resolve(pos[1])
local nd, nf = 0, 0

local function walk(path, prefix)
  local items = fs.dir(path, flags.a or false)
  if not items then return end
  table.sort(items, function(a, b) return a.name:lower() < b.name:lower() end)
  for i, it in ipairs(items) do
    local last = (i == #items)
    print(prefix .. (last and "`-- " or "|-- ") .. it.name .. (it.isDir and "/" or ""))
    if it.isDir then
      nd = nd + 1
      walk((path == "/" and "" or path) .. "/" .. it.name, prefix .. (last and "    " or "|   "))
    else
      nf = nf + 1
    end
  end
end

print(root)
walk(root, "")
print(nd .. " directories, " .. nf .. " files")
)rawliteral";

static const char BIN_GREP[] = R"rawliteral(-- grep [-i] [-n] pattern file  (Lua patterns)
require("fs")
local sh = require("sh")
local flags, pos = sh.parse({...})
local pattern, file = pos[1], pos[2]
if not pattern or not file then
  print("usage: grep [-i] [-n] pattern file")
  return
end

local path = sh.resolve(file)
local data, err = fs.read(path)
if not data then
  print("grep: " .. path .. ": " .. tostring(err))
  return
end

if flags.i then 
  pattern = pattern:lower() 
end
local n = 0
for line in (data .. "\n"):gmatch("(.-)\r?\n") do
  n = n + 1
  local hay = flags.i and line:lower() or line
  if hay:find(pattern) then
    print(flags.n and (n .. ":" .. line) or line)
  end
end
)rawliteral";

static const char BIN_HEAD[] = R"rawliteral(-- head [-n N] file
require("fs")
local sh = require("sh")
local args = {...}
local n, file, i = 10, nil, 1
while i <= #args do
  if args[i] == "-n" then
    n = tonumber(args[i + 1]) or 10
    i = i + 2
  else
    file = args[i]
    i = i + 1
  end
end
if not file then
  print("usage: head [-n N] file")
  return
end

local path = sh.resolve(file)
local data, err = fs.read(path)
if not data then
  print("head: " .. path .. ": " .. tostring(err))
  return
end

local count = 0
for line in (data .. "\n"):gmatch("(.-)\r?\n") do
  count = count + 1
  if count > n then break end
  print(line)
end
)rawliteral";

static const char BIN_TAIL[] = R"rawliteral(-- tail [-n N] file
require("fs")
local sh = require("sh")
local args = {...}
local n, file, i = 10, nil, 1
while i <= #args do
  if args[i] == "-n" then
    n = tonumber(args[i + 1]) or 10
    i = i + 2
  else
    file = args[i]
    i = i + 1
  end
end
if not file then
  print("usage: tail [-n N] file")
  return
end

local path = sh.resolve(file)
local data, err = fs.read(path)
if not data then
  print("tail: " .. path .. ": " .. tostring(err))
  return
end

local lines = {}
for line in data:gmatch("(.-)\r?\n") do 
  lines[#lines + 1] = line 
end
if #data > 0 and data:sub(-1) ~= "\n" then
  lines[#lines + 1] = data:match("[^\n]*$")
end
for k = math.max(1, #lines - n + 1), #lines do print(lines[k]) end
)rawliteral";

static const char BIN_FREE[] = R"rawliteral(-- free
require("fs")
print(string.format("RAM : %d bytes free", sys.freemem()))
local v = fs.info("/")
if v then
  print(string.format("FS  : %d / %d bytes used (%d free)", v.used, v.total, v.free))
end
)rawliteral";

static const char BIN_IFCONFIG[] = R"rawliteral(-- ifconfig
require("wifi")
local _,s = wifi.status()
if type(s) ~= "table" then
  print("wifi: status unavailable")
  return
end
print("connected : " .. tostring(s.connected))
if s.connected then
  print("ssid      : " .. tostring(s.ssid))
  print("ip        : " .. tostring(s.ip))
  print("rssi      : " .. tostring(s.rssi) .. " dBm")
end
print("mac       : " .. tostring(s.mac))
)rawliteral";

const ShellBinFile SH_BIN_FILES[] = {
    {"hello", BIN_HELLO}, {"tree", BIN_TREE}, {"grep", BIN_GREP},     {"head", BIN_HEAD},
    {"tail", BIN_TAIL},   {"free", BIN_FREE}, {"ifconfig", BIN_IFCONFIG},
};
const size_t SH_BIN_COUNT = sizeof(SH_BIN_FILES) / sizeof(SH_BIN_FILES[0]);
