#include "ecbspeed_file.h"
#include "ecbspeed_fs.h"
#include <new>

const char *file_help_text =
    "file       : File module stream Operations\r\n"
    "file.open(path, [mode])       : Opens file and return object\r\n"
    "obj = file.open(path, [mode]) : Opens file using active mount ('r','w','a','r+','w+','a+')\r\n"
    "file.close(obj)               : Closes stream handle (returns true if closed)\r\n"
    "file.read(obj,[bytes])        : Reads binary/text block or full file if omitted\r\n"
    "file.write(obj,data)          : Writes binary/text buffer to stream\r\n"
    "file.seek(obj,whence,[offset]): Moves offset ('set', 'cur', 'end')\r\n"
    "file.tell(obj)                : Returns current byte offset\r\n"
    "file.size(obj)                : Returns file length in bytes\r\n"
    "file.flush(obj)               : Forces write buffer out to flash/SD (returns true or false, msg)\r\n"
    "file.isOpen(obj)             : Checks open state";

static LuaFileHandle *check_file_handle(lua_State *L, int arg)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, arg, ECBSPEED_FILE_HANDLE);
  if (!fh || !fh->is_open || !fh->file)
  {
    luaL_error(L, "attempt to use a closed file handle");
    return nullptr;
  }
  return fh;
}

static int lua_file_close(lua_State *L)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, 1, ECBSPEED_FILE_HANDLE);
  if (fh && fh->is_open)
  {
    fh->file.flush();
    fh->file.close();
    fh->is_open = false;
    return push_success_result(L);
  }
  return push_error_result(L, "file is already closed");
}

static int lua_file_read(lua_State *L)
{
  LuaFileHandle *fh = check_file_handle(L, 1);

  size_t file_size = fh->file.size();
  size_t current_pos = fh->file.position();

  if (current_pos >= file_size)
  {
    lua_pushnil(L); // end of file
    return 1;
  }

  size_t to_read = 0;
  if (lua_isnumber(L, 2))
  {
    to_read = (size_t)luaL_checkinteger(L, 2);
  }
  else
  {
    to_read = file_size - current_pos;
  }

  if (to_read == 0)
  {
    lua_pushstring(L, "");
    return 1;
  }

  // Buffer owned by Lua (userdata, released by the GC): no leak if lua_pushlstring() below raises "not enough memory"
  uint8_t *buffer = (uint8_t *)lua_newuserdatauv(L, to_read, 0);

  size_t bytes_read = fh->file.read(buffer, to_read);
  if (bytes_read == 0)
  {
    lua_pushnil(L);
    return 1;
  }

  lua_pushlstring(L, (const char *)buffer, bytes_read);
  return 1;
}

static int lua_file_write(lua_State *L)
{
  LuaFileHandle *fh = check_file_handle(L, 1);
  size_t len = 0;
  const char *data = luaL_checklstring(L, 2, &len);

  if (len == 0)
  {
    lua_pushinteger(L, 0);
    return 1;
  }

  size_t written = fh->file.write((const uint8_t *)data, len);
  lua_pushinteger(L, written);
  return 1;
}

static int lua_file_seek(lua_State *L)
{
  LuaFileHandle *fh = check_file_handle(L, 1);
  const char *whence = luaL_optstring(L, 2, "cur");
  int offset = (int)luaL_optinteger(L, 3, 0);

  SeekMode mode = SeekSet;
  if (strcmp(whence, "set") == 0)
    mode = SeekSet;
  else if (strcmp(whence, "cur") == 0)
    mode = SeekCur;
  else if (strcmp(whence, "end") == 0)
    mode = SeekEnd;
  else
    return luaL_error(L, "invalid whence (expected 'set', 'cur', 'end')");

  if (!fh->file.seek(offset, mode))
  {
    lua_pushnil(L);
    return 1;
  }

  lua_pushinteger(L, fh->file.position());
  return 1;
}

static int lua_file_tell(lua_State *L)
{
  LuaFileHandle *fh = check_file_handle(L, 1);
  lua_pushinteger(L, fh->file.position());
  return 1;
}

static int lua_file_size(lua_State *L)
{
  LuaFileHandle *fh = check_file_handle(L, 1);
  lua_pushinteger(L, fh->file.size());
  return 1;
}

static int lua_file_flush(lua_State *L)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, 1, ECBSPEED_FILE_HANDLE);
  if (!fh || !fh->is_open || !fh->file)
  {
    return push_error_result(L, "cannot flush closed file");
  }

  fh->file.flush();
  return push_success_result(L);
}

static int lua_file_is_open(lua_State *L)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, 1, ECBSPEED_FILE_HANDLE);
  lua_pushboolean(L, fh && fh->is_open);
  return 1;
}

static int lua_file_gc(lua_State *L)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, 1, ECBSPEED_FILE_HANDLE);
  if (fh)
  {
    if (fh->is_open)
    {
      fh->file.flush();
      fh->file.close();
      fh->is_open = false;
    }
    fh->~LuaFileHandle();
  }
  return 0;
}

static int lua_file_tostring(lua_State *L)
{
  LuaFileHandle *fh = (LuaFileHandle *)luaL_checkudata(L, 1, ECBSPEED_FILE_HANDLE);
  if (fh && fh->is_open)
  {
    lua_pushfstring(L, "file (%s)", fh->file.name());
  }
  else
  {
    lua_pushstring(L, "file (closed)");
  }
  return 1;
}

static int lua_file_open(lua_State *L)
{
  String path = normalizePath(luaL_checkstring(L, 1));
  const char *mode = luaL_optstring(L, 2, "r");

  String rel_path;
  fs::FS *fs = get_fs_for_path(path, rel_path);
  if (!fs)
  {
    return push_error_result(L, "no mounted filesystem for path");
  }

  const char *fs_mode = FILE_READ;
  if (strchr(mode, 'w'))
  {
    fs_mode = FILE_WRITE;
  }
  else if (strchr(mode, 'a'))
  {
    fs_mode = FILE_APPEND;
  }
  else
  {
    fs_mode = FILE_READ;
  }

  fs::File f = fs->open(rel_path, fs_mode);
  if (!f || f.isDirectory())
  {
    if (f)
      f.close();
    return push_error_result(L, "failed to open file");
  }

  void *mem = lua_newuserdata(L, sizeof(LuaFileHandle));
  LuaFileHandle *fh = new (mem) LuaFileHandle(); // placement new : construit proprement fs::File
  fh->file = f;
  fh->is_open = true;

  luaL_getmetatable(L, ECBSPEED_FILE_HANDLE);
  lua_setmetatable(L, -2);

  return 1;
}

static const luaL_Reg file_methods[] = {
    {"close", lua_file_close},
    {"read", lua_file_read},
    {"write", lua_file_write},
    {"seek", lua_file_seek},
    {"tell", lua_file_tell},
    {"size", lua_file_size},
    {"flush", lua_file_flush},
    {"isOpen", lua_file_is_open},
    {"__gc", lua_file_gc},
    {"__tostring", lua_file_tostring},
    {NULL, NULL}};

static const luaL_Reg file_module[] = {
    {"open", lua_file_open},
    {"close", lua_file_close},
    {"read", lua_file_read},
    {"write", lua_file_write},
    {"seek", lua_file_seek},
    {"tell", lua_file_tell},
    {"size", lua_file_size},
    {"flush", lua_file_flush},
    {"isOpen", lua_file_is_open},
    {NULL, NULL}};

// clang-format off
void luaRegisterFile(lua_State *L) {
    luaL_newmetatable(L, ECBSPEED_FILE_HANDLE);
    lua_pushvalue(L, -1);
    lua_setfield(L, -2, "__index");
    luaL_setfuncs(L, file_methods, 0);
    lua_pop(L, 1);

    luaL_newlib(L, file_module);
    lua_setglobal(L, "file");
}
// clang-format on