# SH — Mini shell (Linux style)
# Lua Module Guide

The `sh` module adds a small Linux-like shell on the console. You type `ls -al /www` instead of `fs.showDir("/www", true)`, and `cd`, `cat`, `rm`... work as expected. Anything that is not a shell command is executed as Lua, exactly as before.

```lua
require("sh")        -- shell installed and enabled only when this is called (the default /init.lua has it commented out)
```

The prompt then shows the current directory (`/www> `).

## How a line is interpreted

1. `/script` or `./script` (or `../script`): runs a Lua script, like `fs.run`, **with arguments** (`./backup a b` → `...` = `a`, `b`). The `.lua` extension may be omitted.
2. First word is a command: `/bin/<word>.lua` if it exists, otherwise the built-in command of that name.
3. Otherwise the line is executed as Lua.

A word is a command only if `/bin/<word>.lua` or a built-in of that name exists; both take priority over a Lua global of the same name (so `/bin/ls.lua` overrides the built-in `ls`, and a built-in such as `cls` wins over the global `cls()`). A word is **not** treated as a command if it is directly followed by something other than a space (`ls.x`, `ls(1)`, `ls:x`), or if the next word starts with `=`, `(`, `,` or `{` (assignment or call). So `ls = 5` and `print("x")` stay Lua.

Quotes group arguments: `cp "my file.txt" /backup`.

## Built-in commands

| Command | Description |
|---|---|
| `ls [-a] [-l] [path]` | Lists a directory. `-a` shows hidden (dot) files. `-l` gives a long listing. Both forms use `fs.showDir`: short (names only) by default, long with `-l`. |
| `cd [path]` | Changes the current directory (`/` without argument). |
| `pwd` | Prints the current directory. |
| `cat file...` | Prints files. |
| `rm path...` | Removes files or empty directories. |
| `mkdir path...` | Creates directories. |
| `cp src dst` | Copies a file (`dst` may be a directory). |
| `mv src dst` | Moves or renames (same filesystem only; `dst` may be a directory). |
| `ps` | Lists tasks (`task.showAll()`). |
| `cls` | Clears the screen (calls the global `cls()`). |
| `help` | Lists the built-in commands and those found in `/bin`. |

## User commands: `/bin/*.lua`

A file `/bin/<name>.lua` becomes the command `<name>`. It is loaded, run with its arguments in `...`, then freed (it keeps no RAM). A file in `/bin` **overrides** a built-in command of the same name.

```lua
-- /bin/hello.lua
local name = ...
print("Hello " .. (name or "world") .. " !")
```

```
/> hello Jean
Hello Jean !
```

Helpers for command scripts (`local sh = require("sh")`):

| Function | Description |
|---|---|
| `sh.resolve(path)` | Absolute normalized path, relative to the current directory (handles `.` and `..`). |
| `sh.parse(args)` | Splits options from arguments: `flags, positional = sh.parse({...})`. `-al` sets `flags.a` and `flags.l`. |
| `sh.runFile(path, args)` | Runs a Lua file with arguments. |
| `sh.cwd` | The current directory (string). |

### Example commands installed on first boot

| Command | Description |
|---|---|
| `hello [name]` | Minimal example. |
| `tree [-a] [path]` | Directory tree. |
| `grep [-i] [-n] pattern file` | Searches a Lua pattern in a file. |
| `head [-n N] file` / `tail [-n N] file` | First / last N lines (10 by default). |
| `free` | Free RAM and filesystem usage. |
| `ifconfig` | WiFi state, IP, signal. |

They are created together with `/bin` (on the first `require("sh")`), only when `/bin` does not exist. A file you delete is not recreated.

## Files and updates

The shell itself is embedded in the firmware: `require("sh")` loads it straight from flash, nothing is copied to the file system, and it always matches the firmware version. Only `/bin` and its example commands are created (once, when `/bin` does not exist). An old `/sh.lua` or `/bin/sh.lua` from previous versions is no longer used: delete it.

To enable the shell at boot, add `require("sh")` to `/init.lua` (commented out in the default one). `help("sh")` works even before that.
## Limits

- No pipes (`|`), no redirection (`>`), no Tab completion.
- `rm` does not remove non-empty directories.
- The shell works on the serial console and in the IDE console (both go through `sh.exec`). The prompt of the IDE console stays `>`.
