#include "ecbspeed_fs.h"

// clang-format off
#if defined(ARDUINO_ARCH_ESP32)
  #include <esp_task_wdt.h>
#endif
// clang-format on

const char *fs_help_text =
    "fs         : File system management module\r\n"
    "fs.mount(type, [point], [cs], [sck], [miso], [mosi]) : Mounts a volume ('internal', 'sd')\r\n"
    "                                 cs default 5, SPI pins default to the board SPI pins (ESP32 only for 'sd')\r\n"
    "fs.unmount([point])            : Unmounts a volume\r\n"
    "fs.format(type)                : Formats a volume ('internal')\r\n"
    "fs.showList()                  : Displays mounted file systems\r\n"
    "fs.list()                      : Returns a table of mounted file systems\r\n"
    "fs.showDir([path],[hidden],[long]) : Displays files in a directory (hidden = true : also show .dotfiles, long = false : names only)\r\n"
    "fs.dir([path],[hidden])        : Returns a table of files in a directory (hidden = true : also .dotfiles)\r\n"
    "fs.read(path)                  : Reads text content from a file\r\n"
    "fs.write(path, txt, [mode])    : Writes text to a file\r\n"
    "fs.readTable(path)             : Loads a Lua table from a file ('return { ... }')\r\n"
    "fs.writeTable(path, tbl)       : Saves a table to a file as Lua source\r\n"
    "fs.rename(src, dest)           : Renames or moves a file (same volume)\r\n"
    "fs.copy(src, dest)             : Copies a file\r\n"
    "fs.edit(path)                  : Opens the built-in text editor\r\n"
    "fs.run(path)                   : Executes a Lua script\r\n"
    "fs.exists(path)                : Checks if a file or directory exists\r\n"
    "fs.remove(path)                : Deletes a file\r\n"
    "fs.mkdir(path)                 : Creates a directory\r\n"
    "fs.rmdir(path)                 : Removes an empty directory\r\n"
    "fs.info([path])                : Returns metadata table for a path\r\n"
    "fs.freeSpace([path])           : Returns free space in bytes\r\n"
    "fs.hasSpace(size, [path])      : Checks if enough free space is available";

struct MountPoint
{
  String mount_path;
  fs::FS *fs;
  int cs_pin;
  bool is_internal;
};

#define MAX_MOUNTS 4
static MountPoint mounts[MAX_MOUNTS];
static int mount_count = 0;

// Canonical absolute path: leading '/', merged '/', resolves '.' and '..' (never above the root), no trailing '/'.
String normalizePath(const char *path)
{
  String in = path ? path : "";
  String segs[32];
  int n = 0;
  int i = 0;
  const int len = in.length();
  while (i <= len)
  {
    int j = in.indexOf('/', i);
    if (j < 0)
      j = len;
    String seg = in.substring(i, j);
    if (seg.length() == 0 || seg == ".")
    {
      // ignore
    }
    else if (seg == "..")
    {
      if (n > 0)
        n--;
    }
    else if (n < 32)
      segs[n++] = seg;
    i = j + 1;
  }

  if (n == 0)
    return String("/");
  String out;
  for (int k = 0; k < n; k++)
  {
    out += '/';
    out += segs[k];
  }
  return out;
}

fs::FS *get_fs_for_path(const String &path, String &relative_path)
{
  int best_match_len = -1;
  fs::FS *selected_fs = nullptr;

  for (int i = 0; i < mount_count; i++)
  {
    String m = mounts[i].mount_path;
    if (path == m || path.startsWith(m == "/" ? "/" : m + "/"))
    {
      if ((int)m.length() > best_match_len)
      {
        best_match_len = m.length();
        selected_fs = mounts[i].fs;

        if (m == "/")
        {
          relative_path = path;
        }
        else
        {
          relative_path = path.substring(m.length());
          if (!relative_path.startsWith("/"))
          {
            relative_path = "/" + relative_path;
          }
        }
      }
    }
  }
  return selected_fs;
}

int getChildMountPoints(const String &dirPath, String outNames[], int maxOut)
{
  String base = normalizePath(dirPath.c_str());
  if (base.length() > 1 && base.endsWith("/"))
  {
    base.remove(base.length() - 1);
  }

  String prefix = (base == "/") ? "/" : base + "/";
  int count = 0;

  for (int i = 0; i < mount_count && count < maxOut; i++)
  {
    String m = mounts[i].mount_path;
    if (m == base)
      continue; // that's the directory itself, not a child
    if (!m.startsWith(prefix))
      continue;

    String remainder = m.substring(prefix.length());
    if (remainder.length() == 0 || remainder.indexOf('/') >= 0)
      continue; // not a direct child

    outNames[count++] = remainder;
  }

  return count;
}

// Total/used space of a fs::FS* on any platform (RP2040 has no SD, so only LittleFS).
// Sizes are 64-bit: an SD card over 4 GB does not fit a 32-bit size_t.
static bool get_fs_totals(fs::FS *fs, uint64_t &total, uint64_t &used)
{
#if defined(ARDUINO_ARCH_ESP32)
  if (fs == &LittleFS)
  {
    total = LittleFS.totalBytes();
    used = LittleFS.usedBytes();
    return true;
  }
  else if (fs == &SD)
  {
    total = SD.totalBytes();
    used = SD.usedBytes();
    return true;
  }
#else
  if (fs == &LittleFS)
  {
    FSInfo info;
    if (!LittleFS.info(info))
      return false;
    total = info.totalBytes;
    used = info.usedBytes;
    return true;
  }
#endif
  return false;
}

// Lua integers are 32-bit (LUA_32BITS): above 2^31-1 bytes the value is returned as a float (approximate).
static void pushSize(lua_State *L, uint64_t v)
{
  if (v <= (uint64_t)LUA_MAXINTEGER)
    lua_pushinteger(L, (lua_Integer)v);
  else
    lua_pushnumber(L, (lua_Number)v);
}

static void pushFsTotalsFields(lua_State *L, fs::FS *fs)
{
  uint64_t total = 0, used = 0;
  get_fs_totals(fs, total, used);
  pushSize(L, total);
  lua_setfield(L, -2, "total");
  pushSize(L, used);
  lua_setfield(L, -2, "used");
  pushSize(L, (total >= used) ? total - used : 0);
  lua_setfield(L, -2, "free");
}

static const char *fsTypeName(fs::FS *fs)
{
  for (int i = 0; i < mount_count; i++)
    if (mounts[i].fs == fs)
      return mounts[i].is_internal ? "internal" : "sd";
  return "unknown";
}

bool fs_mount_system(const char *target, const char *mount_point, int cs_pin, int sck, int miso, int mosi)
{
  if (mount_count >= MAX_MOUNTS)
  {
    return false;
  }

  fs::FS *selectedFS = nullptr;
  bool is_internal = false;

  if (strcasecmp(target, "sd") == 0)
  {
#if defined(ARDUINO_ARCH_ESP32)
    // SPI pins: from the fs.mount() parameters, else the board's default SPI pins.
    if (sck < 0)
      sck = SCK;
    if (miso < 0)
      miso = MISO;
    if (mosi < 0)
      mosi = MOSI;
    SPI.begin(sck, miso, mosi, cs_pin);

    if (SD.begin(cs_pin, SPI, 20000000))
    {
      selectedFS = &SD;
    }
    else
    {
      if (SD.begin(cs_pin, SPI, 4000000))
      {
        selectedFS = &SD;
      }
    }
#else
    // SD not ported to RP2040: SDClass (SdFat) does not derive from fs::FS there, so mounts[i].fs cannot point to it.
    // Implement separately if SD support is needed on PICO-W2.
    (void)cs_pin;
    (void)sck;
    (void)miso;
    (void)mosi;
    selectedFS = nullptr;
#endif
  }
  else if (strcasecmp(target, "internal") == 0)
  {
#if defined(ARDUINO_ARCH_ESP32)
    if (LittleFS.begin(true))
#else
    if (LittleFS.begin())
#endif
    {
      selectedFS = &LittleFS;
      is_internal = true;
    }
  }
  if (!selectedFS)
  {
    return false;
  }

  String norm_mount = normalizePath(mount_point);
  if (norm_mount.length() > 1 && norm_mount.endsWith("/"))
  {
    norm_mount.remove(norm_mount.length() - 1);
  }

  for (int i = 0; i < mount_count; i++)
  {
    if (mounts[i].mount_path == norm_mount)
    {
      mounts[i].fs = selectedFS;
      mounts[i].cs_pin = cs_pin;
      mounts[i].is_internal = is_internal;
      TRACE(TL_INFO, "Filesystem remounted on %s.", norm_mount.c_str());
      return true;
    }
  }

  mounts[mount_count].mount_path = norm_mount;
  mounts[mount_count].fs = selectedFS;
  mounts[mount_count].cs_pin = cs_pin;
  mounts[mount_count].is_internal = is_internal;
  mount_count++;

  TRACE(TL_INFO, "Filesystem %s mounted on %s.", target, norm_mount.c_str());
  return true;
}

static int lua_fs_mount(lua_State *L)
{
  const char *target = luaL_optstring(L, 1, "");
  const char *mount_point = luaL_optstring(L, 2, "/");
  int cs_pin = (int)luaL_optinteger(L, 3, 5);
  int sck = (int)luaL_optinteger(L, 4, -1);
  int miso = (int)luaL_optinteger(L, 5, -1);
  int mosi = (int)luaL_optinteger(L, 6, -1);

  if (strlen(target) == 0)
  {
    return push_error_result(L, "Target specified is empty");
  }

  if (!fs_mount_system(target, mount_point, cs_pin, sck, miso, mosi))
  {
    return push_error_result(L, "Failed to mount filesystem");
  }

  return push_success_result(L);
}

bool fs_unmount_system(const char *mount_point)
{
  String norm_mount = normalizePath(mount_point);
  if (norm_mount.length() > 1 && norm_mount.endsWith("/"))
  {
    norm_mount.remove(norm_mount.length() - 1);
  }

  int target_idx = -1;
  for (int i = 0; i < mount_count; i++)
  {
    if (mounts[i].mount_path == norm_mount)
    {
      target_idx = i;
      break;
    }
  }

  if (target_idx == -1)
  {
    return false;
  }

  if (mounts[target_idx].fs == &LittleFS)
  {
    LittleFS.end();
  }
#if defined(ARDUINO_ARCH_ESP32)
  else if (mounts[target_idx].fs == &SD)
  {
    SD.end();
  }
#endif

  for (int i = target_idx; i < mount_count - 1; i++)
  {
    mounts[i] = mounts[i + 1];
  }
  mount_count--;

  TRACE(TL_INFO, "Filesystem unmounted from %s.", norm_mount.c_str());
  return true;
}

static int lua_fs_unmount(lua_State *L)
{
  const char *mount_point = luaL_optstring(L, 1, "/");
  if (!fs_unmount_system(mount_point))
  {
    return push_error_result(L, "Mount point not found");
  }

  return push_success_result(L);
}

static int lua_fs_format(lua_State *L)
{
  const char *storage = luaL_optstring(L, 1, "");

  if (strcmp(storage, "internal") == 0)
  {
#if defined(ARDUINO_ARCH_ESP32)
    // Formatting may exceed the Task Watchdog timeout: the current task is removed from the watchdog
    // only if it was subscribed, and re-subscribed only in that case.
    const bool wdt_subscribed = (esp_task_wdt_status(NULL) == ESP_OK);
    if (wdt_subscribed)
      esp_task_wdt_delete(NULL);
#endif
    bool success = LittleFS.format();
#if defined(ARDUINO_ARCH_ESP32)
    if (wdt_subscribed)
      esp_task_wdt_add(NULL);
#endif
    if (!success)
      return push_error_result(L, "Format failed");
    TRACE(TL_INFO, "Format of internal filesystem completed.");
  }
  else if (strcmp(storage, "sd") == 0)
    return push_error_result(L, "SD formatting not directly supported");
  else
    return push_error_result(L, "Unknown file system (use 'internal')");

  return push_success_result(L);
}

// Hidden file, Linux style: the name (without its folder) starts with a dot.
static bool isHiddenName(const char *name)
{
  const char *slash = strrchr(name, '/');
  const char *base = slash ? slash + 1 : name;
  return base[0] == '.';
}

// Reads the optional showHidden argument (2nd parameter, default false); false + error if not a boolean.
static bool getShowHiddenArg(lua_State *L, bool *showHidden, int *nres)
{
  *showHidden = false;
  if (lua_isnoneornil(L, 2))
    return true;
  if (!lua_isboolean(L, 2))
  {
    *nres = push_error_result(L, "boolean expected");
    return false;
  }
  *showHidden = lua_toboolean(L, 2) != 0;
  return true;
}

// Prints a directory listing to the console
static int lua_fs_showDir(lua_State *L)
{
  String path = normalizePath(luaL_optstring(L, 1, "/"));
  bool showHidden;
  int nres = 0;
  if (!getShowHiddenArg(L, &showHidden, &nres))
    return nres;

  bool longFmt = true;
  if (!lua_isnoneornil(L, 3))
  {
    if (!lua_isboolean(L, 3))
      return push_error_result(L, "boolean expected");
    longFmt = lua_toboolean(L, 3) != 0;
  }

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
    return push_error_result(L, "Filesystem not found");


  File root = fs->open(rel_path, FILE_READ);

  const int total_width = 70;

  if (!longFmt)
  {
    // Two passes over the directory (no name storage): the first finds the longest name, the second prints.
    size_t maxLen = 0;
    File sf = root.openNextFile();
    while (sf)
    {
      if (showHidden || !isHiddenName(sf.name()))
      {
        size_t n = strlen(sf.name()) + (sf.isDirectory() ? 1 : 0);
        if (n > maxLen)
          maxLen = n;
      }
      sf = root.openNextFile();
    }
    root.close();
    root = fs->open(rel_path, FILE_READ);

    const size_t colWidth = maxLen + 2;
    size_t perLine = total_width / colWidth;
    if (perLine < 1)
      perLine = 1;
    size_t idx = 0;
    sf = root.openNextFile();
    while (sf)
    {
      if (showHidden || !isHiddenName(sf.name()))
      {
        String n = sf.name();
        if (sf.isDirectory())
          n += "/";
        if (idx > 0)
        {
          if (idx % perLine == 0)
            printConsole("\r\n");
        }
        printConsole(n);
        for (size_t k = n.length(); k < colWidth; k++)
          printConsole(" ");
        idx++;
      }
      sf = root.openNextFile();
    }
    if (idx > 0)
      printConsole("\r\n");    return push_success_result(L);
  }

  String header = "--- FILES [" + path + "] ";
  int fill_len = total_width - header.length();
  if (fill_len < 3)
    fill_len = 3;

  printConsole(header);
  for (int i = 0; i < fill_len; i++)
    printConsole("-");
  printConsole("\r\n");

  int count = 0;
  File file = root.openNextFile();
  while (file)
  {
    if (!showHidden && isHiddenName(file.name()))
    {
      file = root.openNextFile();
      continue;
    }
    if (file.isDirectory())
      printfConsole("  [DIR]  %-38.38s\r\n", file.name());
    else
      printfConsole("  [FILE] %-38.38s %10d bytes\r\n", file.name(), (int)file.size());
    count++;
    file = root.openNextFile();
  }

  if (count == 0)
    printlnConsole("  (Empty directory)");

  for (int i = 0; i < total_width; i++)
    printConsole("-");
  printConsole("\r\n");

  return push_success_result(L);
}

// Returns a Lua table listing a directory's entries
static int lua_fs_dir(lua_State *L)
{
  String path = normalizePath(luaL_optstring(L, 1, "/"));
  bool showHidden;
  int nres = 0;
  if (!getShowHiddenArg(L, &showHidden, &nres))
    return nres;

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
  {
    return push_error_result(L, "Filesystem not found");
  }

  File root = fs->open(rel_path, FILE_READ);
  int idx = 1;

  lua_newtable(L);   // result table, placed before the entries
  File file = root.openNextFile();
  while (file)
  {
    if (!showHidden && isHiddenName(file.name()))
    {
      file = root.openNextFile();
      continue;
    }
    lua_createtable(L, 0, 3);

    lua_pushstring(L, file.name());
    lua_setfield(L, -2, "name");

    lua_pushinteger(L, file.size());
    lua_setfield(L, -2, "size");

    lua_pushboolean(L, file.isDirectory());
    lua_setfield(L, -2, "isDir");

    lua_rawseti(L, -2, idx++);
    file = root.openNextFile();
  }

  return 1;
}

// Prints the mount points to the console
static int lua_fs_showList(lua_State *L)
{
  const int total_width = 70;

  String header = "--- MOUNTED FILESYSTEMS ";
  int fill_len = total_width - header.length();
  if (fill_len < 3)
    fill_len = 3;

  printConsole(header);
  for (int i = 0; i < fill_len; i++)
    printConsole("-");
  printConsole("\r\n");

  if (mount_count == 0)
  {
    printlnConsole("  (No filesystems mounted)");
  }
  else
  {
    for (int i = 0; i < mount_count; i++)
    {
      uint64_t total = 0, used = 0;
      get_fs_totals(mounts[i].fs, total, used);
      const char *type_str = mounts[i].is_internal ? "internal" : "sd";
      printfConsole("  %-15s [%-8s]  Used: %12llu / %12llu bytes\r\n",
                    mounts[i].mount_path.c_str(),
                    type_str,
                    (unsigned long long)used,
                    (unsigned long long)total);
    }
  }

  for (int i = 0; i < total_width; i++)
    printConsole("-");
  printConsole("\r\n");

  return push_success_result(L);
}

// Returns a Lua table of the mounted filesystems
static int lua_fs_list(lua_State *L)
{
  lua_newtable(L);

  for (int i = 0; i < mount_count; i++)
  {
    lua_createtable(L, 0, 5);

    lua_pushstring(L, mounts[i].mount_path.c_str());
    lua_setfield(L, -2, "path");

    lua_pushstring(L, mounts[i].is_internal ? "internal" : "sd");
    lua_setfield(L, -2, "type");

    pushFsTotalsFields(L, mounts[i].fs);

    lua_rawseti(L, -2, i + 1);
  }

  return 1;
}

static int lua_fs_read(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
  {
    return push_error_result(L, "Path required");
  }

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
  {
    return push_error_result(L, "Filesystem not found");
  }
  if (!fs->exists(rel_path))
  {
    return push_error_result(L, "File does not exist");
  }

  File file = fs->open(rel_path, FILE_READ);
  if (!file)
  {
    return push_error_result(L, "Cannot open file");
  }
  if (file.isDirectory())
  {
    file.close();
    return push_error_result(L, "Path is a directory");
  }

  // Binary read: content may contain NUL bytes (lua_pushlstring via luaL_Buffer).
  luaL_Buffer b;
  luaL_buffinit(L, &b);
  uint8_t chunk[512];
  size_t n;
  while ((n = file.read(chunk, sizeof(chunk))) > 0)
    luaL_addlstring(&b, (const char *)chunk, n);
  file.close();

  luaL_pushresult(&b);
  return 1;
}

static int lua_fs_write(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  size_t content_len = 0;
  const char *content = luaL_optlstring(L, 2, "", &content_len); // binary accepted
  const char *mode_str = luaL_optstring(L, 3, "w");

  if (!p)
  {
    return push_error_result(L, "Path required");
  }
  if (mode_str[0] != 'w' && mode_str[0] != 'a')
  {
    return push_error_result(L, "Invalid mode (use 'w' or 'a')");
  }

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
  {
    return push_error_result(L, "Filesystem not found");
  }

  if (fs->exists(rel_path))
  {
    File check = fs->open(rel_path, FILE_READ);
    if (check && check.isDirectory())
    {
      check.close();
      return push_error_result(L, "Path is a directory");
    }
    if (check)
      check.close();
  }

  File file = fs->open(rel_path, (mode_str[0] == 'a') ? FILE_APPEND : FILE_WRITE);
  if (!file)
  {
    return push_error_result(L, "Failed to open file for writing");
  }

  size_t written = (content_len > 0) ? file.write((const uint8_t *)content, content_len) : 0;
  file.close();

  if (written != content_len)
  {
    return push_error_result(L, "Failed to write data");
  }

  TRACE(TL_INFO, "Write completed: %s (%u bytes).", path.c_str(), (unsigned int)written);
  return push_success_result(L);
}

// lua_Writer that streams the bytecode straight to the file (no big buffer in RAM).
struct CompileWriter
{
  File *file;
  size_t total;
  bool failed;
};

static int compile_writer(lua_State *, const void *p, size_t sz, void *ud)
{
  CompileWriter *w = (CompileWriter *)ud;
  if (w->failed)
    return 1;
  if (sz > 0 && w->file->write((const uint8_t *)p, sz) != sz)
  {
    w->failed = true;
    return 1;
  }
  w->total += sz;
  return 0;
}

// fs.compile(src [, dst [, strip]]) -> true | false, "reason"
// Compiles a .lua file into precompiled bytecode (run it with fs.run(dst)).
// dst defaults to src with ".luac" instead of ".lua". strip (default true) removes debug info
// (smaller, but errors no longer give line numbers / variable names).
static int lua_fs_compile(lua_State *L)
{
  const char *sp = luaL_optstring(L, 1, NULL);
  if (!sp)
    return push_error_result(L, "Source path required");
  const char *dp = luaL_optstring(L, 2, NULL);
  bool strip = lua_isnoneornil(L, 3) ? true : lua_toboolean(L, 3);

  String src_path = normalizePath(sp);
  String dst_path;
  if (dp && dp[0])
    dst_path = normalizePath(dp);
  else if (src_path.endsWith(".lua"))
    dst_path = src_path + "c";
  else
    dst_path = src_path + ".luac";

  if (dst_path == src_path)
    return push_error_result(L, "Destination must differ from source");

  String src_rel, dst_rel;
  fs::FS *src_fs = get_fs_for_path(src_path, src_rel);
  fs::FS *dst_fs = get_fs_for_path(dst_path, dst_rel);
  if (!src_fs || !dst_fs)
    return push_error_result(L, "Filesystem not found");
  if (!src_fs->exists(src_rel))
    return push_error_result(L, "File does not exist");

  String code;
  {
    File in = src_fs->open(src_rel, FILE_READ);
    if (!in)
      return push_error_result(L, "Cannot open file");
    if (in.isDirectory())
    {
      in.close();
      return push_error_result(L, "Path is a directory");
    }
    code = in.readString();
    in.close();
  }
  if (code.length() == 0)
    return push_error_result(L, "File is empty (0 bytes)");

  // Compile only (nothing is executed). A syntax error is reported before anything is written.
  String chunk_id = String("@") + src_path;
  if (luaL_loadbufferx(L, code.c_str(), code.length(), chunk_id.c_str(), "t") != LUA_OK)
  {
    String msg = lua_tostring(L, -1);
    lua_pop(L, 1);
    return push_error_result(L, msg.c_str());
  }
  code = ""; // free the source text before writing

  File out = dst_fs->open(dst_rel, FILE_WRITE);
  if (!out)
  {
    lua_pop(L, 1);
    return push_error_result(L, "Failed to open destination for writing");
  }
  CompileWriter w = {&out, 0, false};
  lua_dump(L, compile_writer, &w, strip ? 1 : 0);
  lua_pop(L, 1); // the compiled function
  out.close();

  if (w.failed || w.total == 0)
  {
    dst_fs->remove(dst_rel);
    return push_error_result(L, "Failed to write bytecode (no space left?)");
  }

  TRACE(TL_INFO, "Compile completed: %s -> %s (%u bytes).", src_path.c_str(), dst_path.c_str(), (unsigned int)w.total);
  return push_success_result(L);
}

static int lua_fs_rename(lua_State *L)
{
  const char *sp = luaL_optstring(L, 1, NULL);
  const char *dp = luaL_optstring(L, 2, NULL);

  if (!sp || !dp)
    return push_error_result(L, "Source and destination paths required");

  String src_path = normalizePath(sp);
  String dst_path = normalizePath(dp);

  String src_rel, dst_rel;
  fs::FS *src_fs = get_fs_for_path(src_path, src_rel);
  fs::FS *dst_fs = get_fs_for_path(dst_path, dst_rel);

  if (!src_fs || !dst_fs)
    return push_error_result(L, "Invalid filesystem path");
  if (src_fs != dst_fs)
    return push_error_result(L, "Cannot rename across different filesystems");

  if (!src_fs->exists(src_rel))
    return push_error_result(L, "Source file does not exist");
  if (dst_fs->exists(dst_rel))
    return push_error_result(L, "Destination file already exists");

  if (!src_fs->rename(src_rel, dst_rel))
    return push_error_result(L, "Rename failed");

  TRACE(TL_INFO, "Rename completed: %s -> %s", src_path.c_str(), dst_path.c_str());
  return push_success_result(L);
}

static int lua_fs_mkdir(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
  {
    return push_error_result(L, "Path required");
  }

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return push_error_result(L, "Filesystem not found");

  if (!fs->mkdir(rel_path))
    return push_error_result(L, "Failed to create directory");

  TRACE(TL_INFO, "Directory created: %s", path.c_str());
  return push_success_result(L);
}

static int lua_fs_rmdir(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
    return push_error_result(L, "Path required");

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return push_error_result(L, "Filesystem not found");

  if (!fs->rmdir(rel_path))
    return push_error_result(L, "Failed to remove directory");

  TRACE(TL_INFO, "Directory removed: %s", path.c_str());
  return push_success_result(L);
}

static int lua_fs_remove(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
    return push_error_result(L, "Path required");

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return push_error_result(L, "Filesystem not found");
  if (!fs->exists(rel_path))
    return push_error_result(L, "File does not exist");

  if (!fs->remove(rel_path))
    return push_error_result(L, "Failed to remove file");

  TRACE(TL_INFO, "File removed: %s", path.c_str());
  return push_success_result(L);
}

// Takes only true or false
static int lua_fs_exists(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
  {
    lua_pushboolean(L, false);
    return 1;
  }

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  lua_pushboolean(L, fs ? fs->exists(rel_path) : false);
  return 1;
}

static int lua_fs_run(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
    return push_error_result(L, "Path required");

  String path = normalizePath(p);

  String rel_path;
  fs::FS *fs = nullptr;

  // No extension given: look for the precompiled ".luac" first, then ".lua"
  int slash = path.lastIndexOf('/');
  String name = (slash >= 0) ? path.substring(slash + 1) : path;
  if (name.length() > 0 && name.indexOf('.') < 0)
  {
    String luac_path = path + ".luac";
    String luac_rel;
    fs::FS *luac_fs = get_fs_for_path(luac_path, luac_rel);
    if (luac_fs && luac_fs->exists(luac_rel))
      path = luac_path;
    else
      path += ".lua";
  }

  fs = get_fs_for_path(path, rel_path);

  if (!fs || !fs->exists(rel_path))
    return push_error_result(L, "File does not exist");

  File file = fs->open(rel_path, FILE_READ);
  if (!file)
    return push_error_result(L, "Cannot open file");
  if (file.isDirectory())
  {
    file.close();
    return push_error_result(L, "Path is a directory");
  }
  // Do not trust file.size() alone (can be 0 right after a write): what is really read decides.
  if (file.peek() < 0)
  {
    file.close();
    return push_error_result(L, "File is empty (0 bytes)");
  }

  String err_msg;
  // Loaded in small blocks: the script text does not stay in RAM while it runs (also works for a .luac).
  if (!runLuaFile(L, file, path.c_str(), &err_msg))
  {
    // API error (already prefixed "[API] " by push_error_result when current_break_on_error was true):
    // follow the usual current_break_on_error logic for fs.run() itself.
    if (err_msg.startsWith("[API] "))
      return push_error_result(L, err_msg.c_str());
    return luaL_error(L, "%s", err_msg.c_str());
  }

  TRACE(TL_DEBUG, "Script executed: %s", path.c_str());
  return push_success_result(L);
}

static int lua_fs_edit(lua_State *L)
{
  const char *p = luaL_optstring(L, 1, NULL);
  if (!p)
    return push_error_result(L, "Path required");

  String path = normalizePath(p);
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
    return push_error_result(L, "Filesystem not found");

  TextEditor editor(fs, rel_path);
  editor.run();
  TRACE(TL_DEBUG, "Editor closed: %s", path.c_str());
  return push_success_result(L);
}

static int lua_fs_info(lua_State *L)
{
  String path = normalizePath(luaL_optstring(L, 1, "/"));
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);

  if (!fs)
    return push_error_result(L, "Filesystem not found");

  if (path == "/" || rel_path == "" || rel_path == "/")
  {
    // Volume root: filesystem info
    lua_newtable(L);
    lua_pushboolean(L, true);
    lua_setfield(L, -2, "exists");
    lua_pushstring(L, path.c_str());
    lua_setfield(L, -2, "path");
    lua_pushstring(L, fsTypeName(fs));
    lua_setfield(L, -2, "type");
    pushFsTotalsFields(L, fs);
    return 1;
  }

  fs::File file = fs->open(rel_path.c_str(), "r");
  if (!file)
    return push_error_result(L, "File or directory not found");

  lua_newtable(L);
  lua_pushboolean(L, true);
  lua_setfield(L, -2, "exists");

  lua_pushstring(L, file.name());
  lua_setfield(L, -2, "name");

  lua_pushstring(L, path.c_str());
  lua_setfield(L, -2, "path");

  if (file.isDirectory())
  {
    lua_pushstring(L, "dir");
    lua_setfield(L, -2, "type");
  }
  else
  {
    lua_pushstring(L, "file");
    lua_setfield(L, -2, "type");

    lua_pushinteger(L, file.size());
    lua_setfield(L, -2, "size");

    lua_pushinteger(L, file.getLastWrite());
    lua_setfield(L, -2, "mtime");
  }

  file.close();
  return 1;
}

static int lua_fs_copy(lua_State *L)
{
  const char *sp = luaL_optstring(L, 1, NULL);
  const char *dp = luaL_optstring(L, 2, NULL);

  if (!sp || !dp)
    return push_error_result(L, "Source and destination paths required");

  String src_path = normalizePath(sp);
  String dst_path = normalizePath(dp);

  String src_rel, dst_rel;
  fs::FS *src_fs = get_fs_for_path(src_path, src_rel);
  fs::FS *dst_fs = get_fs_for_path(dst_path, dst_rel);

  if (!src_fs || !dst_fs)
    return push_error_result(L, "Invalid filesystem path");

  if (!src_fs->exists(src_rel))
    return push_error_result(L, "Source file does not exist");

  // Opening the destination for writing would truncate the source: explicit refusal
  if (src_fs == dst_fs && src_rel == dst_rel)
    return push_error_result(L, "Source and destination are the same file");

  File src_file = src_fs->open(src_rel, FILE_READ);
  if (!src_file || src_file.isDirectory())
  {
    if (src_file)
      src_file.close();
    return push_error_result(L, "Source is a directory or cannot be opened");
  }

  File dst_file = dst_fs->open(dst_rel, FILE_WRITE);
  if (!dst_file)
  {
    src_file.close();
    return push_error_result(L, "Cannot create destination file");
  }

  uint8_t buffer[512];
  size_t bytes_read = 0;
  bool success = true;

  while ((bytes_read = src_file.read(buffer, sizeof(buffer))) > 0)
  {
    if (dst_file.write(buffer, bytes_read) != bytes_read)
    {
      success = false;
      break;
    }
  }

  src_file.close();
  dst_file.close();

  if (!success)
  {
    dst_fs->remove(dst_rel);
    return push_error_result(L, "Write error during copy");
  }

  TRACE(TL_INFO, "Copy completed: %s -> %s", src_path.c_str(), dst_path.c_str());
  return push_success_result(L);
}

static bool get_fs_space(const String &path, uint64_t &total, uint64_t &used)
{
  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
    return false;

  return get_fs_totals(fs, total, used);
}

static int lua_fs_freespace(lua_State *L)
{
  String path = normalizePath(luaL_optstring(L, 1, "/"));

  uint64_t total = 0, used = 0;
  if (!get_fs_space(path, total, used))
  {
    return push_error_result(L, "Filesystem not found");
  }

  pushSize(L, (total >= used) ? total - used : 0);
  return 1;
}

static int lua_fs_hasspace(lua_State *L)
{
  lua_Integer needed = luaL_optinteger(L, 1, -1);
  String path = normalizePath(luaL_optstring(L, 2, "/"));

  if (needed < 0)
  {
    return push_error_result(L, "Invalid size parameter");
  }

  uint64_t total = 0, used = 0;
  if (!get_fs_space(path, total, used))
  {
    return push_error_result(L, "Filesystem not found");
  }

  uint64_t free_bytes = (total >= used) ? total - used : 0;
  lua_pushboolean(L, free_bytes >= (uint64_t)needed);
  return 1;
}
// ---- fs.readTable / fs.writeTable: Lua config file ("return { ... }") ----

#define FS_TABLE_MAX_DEPTH 16

static bool isLuaKeyword(const char *s)
{
  static const char *const kw[] = {"and",   "break", "do",    "else",     "elseif", "end",   "false", "for",
                                   "function", "goto", "if",  "in",       "local",  "nil",   "not",   "or",
                                   "repeat", "return", "then", "true",     "until",  "while", nullptr};
  for (int i = 0; kw[i]; i++)
    if (strcmp(s, kw[i]) == 0)
      return true;
  return false;
}

static bool isLuaIdentifier(const char *s, size_t len)
{
  if (len == 0 || !(isalpha((unsigned char)s[0]) || s[0] == '_'))
    return false;
  for (size_t i = 1; i < len; i++)
    if (!(isalnum((unsigned char)s[i]) || s[i] == '_'))
      return false;
  return !isLuaKeyword(s);
}

// Quoted string, binary-safe (like string.format("%q")).
static void appendQuoted(String &out, const char *s, size_t len)
{
  out += '"';
  for (size_t i = 0; i < len; i++)
  {
    unsigned char c = (unsigned char)s[i];
    if (c == '"' || c == '\\')
    {
      out += '\\';
      out += (char)c;
    }
    else if (c == '\n')
      out += "\\n";
    else if (c == '\r')
      out += "\\r";
    else if (c < 32 || c == 127)
    {
      char buf[8];
      snprintf(buf, sizeof(buf), "\\%03d", c); // 3 digits: no ambiguity with a following digit
      out += buf;
    }
    else
      out += (char)c;
  }
  out += '"';
}

static bool appendNumber(lua_State *L, int idx, String &out, const char **err)
{
  if (lua_isinteger(L, idx))
  {
    out += (long)lua_tointeger(L, idx);
    return true;
  }
  lua_Number n = lua_tonumber(L, idx);
  if (isnan(n) || isinf(n)) // not representable in Lua source
  {
    *err = "Cannot serialize NaN or infinite number";
    return false;
  }
  lua_pushvalue(L, idx);
  size_t len;
  const char *s = luaL_tolstring(L, -1, &len); // standard Lua formatting (adds ".0" if needed)
  out += s;
  lua_pop(L, 2);
  return true;
}

static bool appendValue(lua_State *L, int idx, String &out, int depth, const char **err);

static void appendIndent(String &out, int depth)
{
  for (int i = 0; i < depth; i++)
    out += "  ";
}

static bool appendTable(lua_State *L, int idx, String &out, int depth, const char **err)
{
  if (depth >= FS_TABLE_MAX_DEPTH)
  {
    *err = "Table too deep or circular";
    return false;
  }
  idx = lua_absindex(L, idx);
  out += "{\n";

  // Sequence part 1..n: positional values
  lua_Integer n = (lua_Integer)lua_rawlen(L, idx);
  for (lua_Integer i = 1; i <= n; i++)
  {
    lua_rawgeti(L, idx, i);
    appendIndent(out, depth + 1);
    bool ok = appendValue(L, -1, out, depth + 1, err);
    lua_pop(L, 1);
    if (!ok)
      return false;
    out += ",\n";
  }

  // Remaining keys
  lua_pushnil(L);
  while (lua_next(L, idx))
  {
    int kt = lua_type(L, -2);
    if (kt == LUA_TNUMBER && lua_isinteger(L, -2) && lua_tointeger(L, -2) >= 1 && lua_tointeger(L, -2) <= n)
    {
      lua_pop(L, 1); // already written in the sequence part
      continue;
    }

    appendIndent(out, depth + 1);
    if (kt == LUA_TSTRING)
    {
      size_t klen;
      const char *k = lua_tolstring(L, -2, &klen);
      if (isLuaIdentifier(k, klen))
        out += k;
      else
      {
        out += '[';
        appendQuoted(out, k, klen);
        out += ']';
      }
    }
    else if (kt == LUA_TNUMBER)
    {
      out += '[';
      if (!appendNumber(L, -2, out, err))
      {
        lua_pop(L, 2);
        return false;
      }
      out += ']';
    }
    else
    {
      *err = "Unsupported key type";
      lua_pop(L, 2);
      return false;
    }
    out += " = ";

    bool ok = appendValue(L, -1, out, depth + 1, err);
    if (!ok)
    {
      lua_pop(L, 2);
      return false;
    }
    out += ",\n";
    lua_pop(L, 1); // keep the key for lua_next
  }

  appendIndent(out, depth);
  out += '}';
  return true;
}

static bool appendValue(lua_State *L, int idx, String &out, int depth, const char **err)
{
  switch (lua_type(L, idx))
  {
  case LUA_TSTRING:
  {
    size_t len;
    const char *s = lua_tolstring(L, idx, &len);
    appendQuoted(out, s, len);
    return true;
  }
  case LUA_TNUMBER:
    return appendNumber(L, idx, out, err);
  case LUA_TBOOLEAN:
    out += lua_toboolean(L, idx) ? "true" : "false";
    return true;
  case LUA_TTABLE:
    return appendTable(L, idx, out, depth, err);
  default:
    *err = "Unsupported value type (only string, number, boolean, table)";
    return false;
  }
}

// fs.readTable(path) -> table | false, "reason"
// The file runs in an empty environment: it cannot call any function.
static int lua_fs_readTable(lua_State *L)
{
  lua_settop(L, 1);
  int n = lua_fs_read(L); // pushes the content, or (false, "reason")
  if (n != 1 || lua_type(L, -1) != LUA_TSTRING)
    return n;

  size_t len;
  const char *code = lua_tolstring(L, -1, &len);
  if (luaL_loadbufferx(L, code, len, "=table", "t") != LUA_OK)
    return push_error_result(L, lua_tostring(L, -1));

  lua_newtable(L);
  lua_setupvalue(L, -2, 1); // _ENV = {}

  if (lua_pcall(L, 0, 1, 0) != LUA_OK)
    return push_error_result(L, lua_tostring(L, -1));
  if (!lua_istable(L, -1))
    return push_error_result(L, "Invalid config file");
  return 1;
}

// fs.writeTable(path, table) -> true | false, "reason"
static int lua_fs_writeTable(lua_State *L)
{
  luaL_checkany(L, 1);
  luaL_checktype(L, 2, LUA_TTABLE);

  String out = "return ";
  const char *err = nullptr;
  if (!appendTable(L, 2, out, 0, &err))
    return push_error_result(L, err);
  out += "\n";

  lua_settop(L, 1);
  lua_pushlstring(L, out.c_str(), out.length());
  return lua_fs_write(L); // (path, content) -> true | false, "reason"
}

// clang-format off
static const luaL_Reg fs_module[] = {
    {"mount",     lua_fs_mount},
    {"unmount",   lua_fs_unmount},
    {"format",    lua_fs_format},
    {"showDir",   lua_fs_showDir},
    {"dir",       lua_fs_dir},
    {"showList",  lua_fs_showList},
    {"list",      lua_fs_list},
    {"read",      lua_fs_read},
    {"write",     lua_fs_write},
    {"readTable", lua_fs_readTable},
    {"writeTable",lua_fs_writeTable},
    {"rename",   lua_fs_rename},
    {"copy",      lua_fs_copy},
    {"mkdir",     lua_fs_mkdir},
    {"rmdir",     lua_fs_rmdir},
    {"remove",    lua_fs_remove},
    {"exists",    lua_fs_exists},
    {"run",       lua_fs_run},
    {"compile",   lua_fs_compile},
    {"edit",      lua_fs_edit},
    {"freeSpace", lua_fs_freespace},
    {"hasSpace",  lua_fs_hasspace},
    {"info",      lua_fs_info},
    {NULL, NULL}
};
// clang-format on

void luaRegisterFs(lua_State *L)
{
  luaL_newlib(L, fs_module);
  lua_setglobal(L, "fs");
}