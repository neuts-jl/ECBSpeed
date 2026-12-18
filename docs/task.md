# TASK — Unified task scheduler
# Lua Module Guide

A cooperative scheduler that runs both **system tasks** (the `process` function of native modules, registered automatically when the module is loaded) and **user tasks** (Lua functions or Lua code strings added with `task.add`). It also collects timing statistics for every task, can stop tasks individually or all at once (without removing them), and is what **Ctrl-Break** (Ctrl+B / the IDE Stop button) acts on.

## Concepts

- **Cooperative, not preemptive.** Tasks are dispatched one after the other from the firmware main loop (and from `sys.delay()` while it waits). A task that blocks delays every other task and the console.
- **One shared table of 32 slots.** System and user tasks share the same table (`MAX_TASKS = 32`). A system task is created **when its module is loaded with `require()`** (once per module: requiring it again does not create a duplicate), and takes one slot. A module that has not been required has no task. Fewer slots are therefore left for user tasks than 32. A stopped user task still occupies its slot until it is removed.
- **Remove, stop, start.** The three verbs have distinct meanings:
  - `task.remove` **deletes** a user task (frees its slot);
  - `task.stop` / `task.stopAll` **stop** a task without deleting it (user task: paused; system task: its module is stopped);
  - `task.start` **restarts** a stopped user task.
  - `task.stopUserTasks` / `task.startUserTasks` do the same for **all user tasks at once**, and never touch system tasks.
- **System tasks** (`module.process`) are managed by the firmware. They cannot be added, removed or started from Lua, but they can be **stopped** (`task.stop`, `task.stopAll`, Ctrl-Break) unless they are **protected**. A stopped system task stays in the table and becomes active again when its module is restarted (for example `httpd.start()`).
- **System task state.** A system task is `running` while its module is started (for example a server that is listening) and `idle` otherwise.
- **User tasks** are created by `task.add`. A user task is `running`, or `stopped` after `task.stop()` / `task.stopAll()`, or when created with `task.add(..., false)` (it is then skipped by the scheduler until `task.start()`).
- **Protected tasks.** Each system task has a *protected* flag. A protected task is ignored by `task.stopAll()`, by Ctrl-Break and by `task.stop("name")`. Only the `ide` task is protected by default, so the Stop button never shuts the IDE down. Change the flag with `task.protect` / `task.unprotect`. The flag does not apply to user tasks.
- **Task IDs** are unique integers that start at 1 and are never reused, even after a task is removed. Only the table slot is reused.
- **Interval.** A task with `time > 0` runs when at least `time` ms have elapsed since its previous run (or since it was added or started). `time` is a minimum interval, not an exact period: it also depends on how long the loop and the other tasks take. `0` means "run at every scheduler pass".

## `task.add(fn_or_code, [time], [name], [running])`

Adds a user task.

- `fn_or_code` (function or string): a Lua function, or a **string of Lua code** executed at each run.
- `time` (integer, optional): interval in milliseconds. Default `0` (every loop). A negative value behaves like `0`.
- `name` (string, optional): a unique name for the task. It replaces `function()` / the code string in the `Name` column of `task.showAll()` and in the IDE task list, and can be passed to `task.stop`, `task.start` and `task.remove` instead of the ID. An empty string means "no name".
- `running` (boolean, optional): initial state. Default `true`. With `false` the task is created **stopped**: it occupies a slot and is listed as `stopped`, but does not run until `task.start(id_or_name)`.

`task.add(fn_or_code, running)` and `task.add(fn_or_code, time, running)` are also accepted: a boolean in second position means "no interval" with that initial state, and a boolean in third position is read as `running` when no name is given. A name may also follow a boolean second argument: `task.add(fn, false, "poll")`.

```lua
-- String code, run at every loop
task.add("gui.process()")

-- Function, run every second
local id = task.add(function() print("every second") end, 1000)

-- Created stopped, started later
local poll = task.add(function() read_sensor() end, 500, false)
task.add("led_step()", false)    -- same, no interval
task.start(poll)                 -- first run 500 ms after this call

-- Named task: visible in task.showAll() and usable instead of the ID
task.add(function() print("tick") end, 1000, "blink")
task.stop("blink")
task.start("blink")
task.remove("blink")

-- Named and created stopped
task.add(function() read_sensor() end, 500, "sensor", false)
```

**Returns:** an integer task ID (usable with `task.remove`, `task.stop` and `task.start`).

**Errors** (returned as `false, "reason"`):

- `"task table full"` — no free slot among the 32 (checked first, even if the first argument is invalid).
- `"task name already used"` — another user task, or a system task (`"httpd"`, `"httpd.process"`…), already has this name.
- `"boolean expected"` — the argument after the optional name is neither a boolean nor `nil`, or an extra argument was given after a boolean second argument (checked after `"task table full"`).
- `"string or function expected"` — the first argument is neither.

**Behavior:**

- The new task is `running` unless `running = false` was passed. A timed task does **not** run immediately: its first run happens once `time` ms have elapsed after `task.add` (or after `task.start` for a task created stopped). A task with `time = 0` runs on the next scheduler pass.
- A task created with `running = false` is `stopped`: it is skipped by the scheduler, is shown as `stopped` by `task.showAll()` and in the IDE, and is deleted by `task.remove`, `task.removeUserTasks()` and Ctrl-Break like any other user task.
- Functions are called without arguments and their return values are ignored.
- Strings are compiled and executed at each run, using the code itself as the chunk name in error messages.
- If a task raises an error, the error is reported on the console as `[Task ID <id> (<code>)] <message>` and the task is **removed automatically** (it is not retried). Use `pcall` inside the task if it must survive errors.

---

## `task.remove(id_or_code)`

Removes (deletes) a **user** task. System tasks cannot be removed: use `task.stop()`.

- `id_or_code` (integer or string):
  - an integer: the task ID (returned by `task.add`, or shown by `task.showAll`);
  - a string: the name given to `task.add`, or the exact code string of a user task.

```lua
task.remove(id)                 -- user task by ID
task.remove("blink")            -- user task by name
task.remove("gui.process()")    -- user task by code string
```

The task is deleted and its slot is freed, whether it was running or stopped.

**Returns:** `true` on success, or `false, "reason"`:

- `"task not found"` — no user task matches.
- `"system task cannot be removed (use task.stop())"` — the ID or name designates a system task.

Notes:

- A task created from a function is named `"function()"`. Passing that string removes the first function task found, whichever it is. Always remove function tasks by **ID**.
- A number is always treated as an ID, including a numeric string such as `"12"`.
- A task may remove itself from inside its own code.

---

## `task.removeUserTasks()`

Removes every **user** task (running or stopped) and releases the Lua references held for function tasks. System tasks are not affected.

```lua
task.removeUserTasks()
```

**Returns:** `true`.

---

## `task.stop(id_or_name_or_code)`

Stops **any** task **without removing it**.

- `id_or_name_or_code` (integer or string):
  - an integer: the task ID of a user or system task;
  - a string: the name given to `task.add`, the exact code string of a user task, **or** the name of a system task, either the module name (`"httpd"`) or the full task name (`"httpd.process"`).

```lua
task.stop(id)                   -- pause a user task by ID
task.stop("gui.process()")      -- pause a user task by code string
task.stop("httpd")              -- stop the httpd system task
```

- **User task:** paused. It stays listed as `stopped`, is skipped by the scheduler, and keeps its statistics. Restart it with `task.start()`.
- **System task:** the stop function of its module is called: `task.stop("httpd")` does the same as `httpd.stop()`. The task stays listed (as `idle`) and runs again when the module is restarted. To **fully** shut a protected system task down, unprotect it first, or use the native function of the module (`ide.stop()`).

Stopping a task that is already stopped is not an error.

**Returns:** `true` on success, or `false, "reason"`:

- `"task not found"` — no user task or system task matches. A system task only exists once its module has been loaded with `require()`.
- `"system task is protected (task.unprotect(name) first)"` — the system task is protected. Unprotect it with `task.unprotect(name)` first.

Notes:

- A number is always treated as an ID, including a numeric string such as `"12"`.
- When a string matches both a user task and a system task, the user task wins.
- A task may stop itself from inside its own code: the current run finishes, and the task is not run again until `task.start()`.

---

## `task.stopAll()`

Stops **every task**, without removing anything:

- every **user** task is paused (state `stopped`);
- every system task that is **not protected** is stopped (each module's stop function is called: servers closed, callbacks released, interrupts detached...).

Protected system tasks keep running.

```lua
task.stopAll()
```

Use `task.start(id)` (or `task.startUserTasks()` for all of them) to restart paused user tasks. System tasks restart with their module. To pause **only** your own tasks, use `task.stopUserTasks()`.

**Returns:** `true`.

> `task.removeAll()` no longer exists. The equivalent is `task.stopAll()` followed by `task.removeUserTasks()`, which is exactly what **Ctrl-Break** does (see below).

---

## `task.start(id_or_code)`

Restarts a **stopped user task**. System tasks cannot be started from Lua: restart their module instead (for example `httpd.start()`).

- `id_or_code` (integer or string): the task ID, or the exact code string of a user task.

```lua
task.stop(id)       -- pause
task.start(id)      -- resume
```

A restarted timed task does **not** run immediately: its interval counts again from the moment of `task.start()`. Its statistics (`Avg`, `Runs`) are kept. Starting a task that is already running is not an error and changes nothing.

**Returns:** `true` on success, or `false, "reason"`:

- `"task not found"` — no user task matches.
- `"system task cannot be started (start its module instead)"` — the ID or name designates a system task.

---

## `task.stopUserTasks()`

Pauses **every user task** at once (state `stopped`), without removing anything. System tasks are not affected, protected or not.

```lua
task.stopUserTasks()
```

Statistics and intervals are kept. Tasks that are already stopped are left as they are. Restart them with `task.startUserTasks()` (all) or `task.start(id)` (one). A task may call `task.stopUserTasks()` from its own code: it pauses itself along with the others.

**Returns:** `true`.

---

## `task.startUserTasks()`

Restarts **every stopped user task** at once. System tasks are not affected: they restart with their module.

```lua
task.startUserTasks()
```

This includes tasks that were created stopped with `task.add(fn, time, false)`. As with `task.start`, a timed task does **not** run immediately: its interval counts again from the moment of `task.startUserTasks()`. Statistics are kept. Tasks that are already running are left unchanged.

**Returns:** `true`.

---

## `task.protect(name_or_id)`

Protects a **system** task: it is no longer stopped by `task.stopAll()`, Ctrl-Break or `task.stop("name")`.

- `name_or_id` (string or integer): module name (`"ide"`), full task name (`"ide.process"`) or task ID.

```lua
task.protect("httpd")             -- httpd now survives task.stopAll() and Ctrl-Break
```

**Returns:** `true`. On failure: `false, "system task not found"`, `false, "only system tasks can be protected"` (the ID of a user task was given) or `false, "task id or name expected"`.

For compatibility, the old form `task.protect(name, bool)` is still accepted (`task.protect(name, false)` = `task.unprotect(name)`).

---

## `task.unprotect(name_or_id)`

Removes the protection of a **system** task.

```lua
task.unprotect("ide")             -- the ide can now be stopped by task.stop("ide")
```

**Returns:** `true`, or the same errors as `task.protect`.

---

## `task.isProtected(name_or_id)`

Returns the *protected* flag of a **system** task.

```lua
print(task.isProtected("ide"))    -- true (the ide task is protected by default)
```

**Returns:** a boolean, or the same errors as `task.protect`.

The flag lives in RAM: it is back to its default after a reboot. Put your `task.protect(...)` / `task.unprotect(...)` calls in `init.lua` if you want them permanently. Protected tasks are shown as `system*` in `task.showAll()` and with a lock in the IDE **Tasks** tab.

---

## Ctrl-Break

**Ctrl-Break** is the emergency stop of the firmware. It is triggered by:

- `Ctrl+B` (0x02) on the serial console;
- the **Stop** button (or `Ctrl+B`) of the IDE.

It does two things:

1. **Interrupts the Lua code that is running** with a `"Breaked"` error. This works in the main script, in **user tasks** and in **callbacks** called by system tasks (gpio buttons, mqtt messages, hx711 reads, http routes...), and in `sys.delay()`. A `pcall` in your code cannot swallow it: the interruption is raised again until all the Lua code has unwound.
2. **Runs `task.stopAll()` then `task.removeUserTasks()`**: all unprotected system tasks are stopped and all user tasks are deleted. The clean-up is done between two tasks, never in the middle of a callback.

Notes:

- A loop written in C that never returns to Lua (a long blocking native call) cannot be interrupted until it returns.
- To keep a service alive across Ctrl-Break, protect it: `task.protect("httpd")`.
- At the console prompt, Ctrl-B also clears the line being typed.

### Modules with a system task

| Module | `module.process` stopped by `task.stop("module")` / `task.stopAll()` / Ctrl-Break | Protected by default |
|---|---|---|
| `dio` | Receive interrupt detached, callback released | no |
| `espnow` | Same as `espnow.stop()` | no |
| `gpio` | Same as `gpio.releaseButtons()`: all button listeners released | no |
| `gps` | Same as `gps.close()` | no |
| `gui` | Same as `gui.stop()` | no |
| `httpd` | Same as `httpd.stop()` | no |
| `hx711` | Pending asynchronous reads cancelled (callbacks released); the sensor objects stay valid | no |
| `ide` | Same as `ide.stop()` | **yes** |
| `mqtt` | Disconnected from the broker, `onMessage` callback released | no |
| `rcswitch` | Receive interrupt detached, callback released | no |
| `servo` | Same as `servo.detachAll()` | no |
| `udp` | Same as `udp.stop()` | no |
| `webdav` | Same as `webdav.stop()` | no |

Stopping is silent when the module is not started.

---

## `task.showAll()`

Prints a table of every task (system and user, including idle and stopped ones) with its state, interval and run-time statistics. It shows the same information as the **Tasks** tab of the IDE.

```lua
task.showAll()
```

Example output (values are illustrative):

```
ID   Type    Name                           State   Delay      Avg          Max          Runs
---- ------- ------------------------------ ------- ---------- ------------ ------------ --------
1    system* ide.process                    running every loop      0.012ms      0.140ms    48211
2    system  httpd.process                  idle    every loop      0.001ms      0.004ms    48211
3    system  gpio.process                   idle    every loop      0.001ms      0.003ms    48211
7    user    function()                     running     1000ms      0.310ms      0.842ms       57
8    user    gui.process()                  running every loop      1.204ms      6.310ms    48211
9    user    function()                     stopped      500ms      0.205ms      0.310ms       12
---- ------- ------------------------------ ------- ---------- ------------ ------------ --------
                TOTAL                                             0.021ms      6.310ms   144705
```

**Columns**

| Column | Meaning |
|--------|---------|
| `ID`    | Task ID. |
| `Type`  | `user`, `system`, or `system*` for a protected system task. |
| `Name`  | The name given to `task.add` if any; otherwise `module.process` for system tasks, the code string for string tasks, `function()` for function tasks. |
| `State` | `running`, `idle` or `stopped`. A system task is `idle` while its module is not started; a user task is `stopped` after `task.stop()` / `task.stopAll()`. |
| `Delay` | The task interval (`Nms`), or `every loop`. |
| `Avg`   | Average run time: total time divided by the number of runs. |
| `Max`   | Longest single run (peak-hold, see below). |
| `Runs`  | Number of runs counted for this task. |

Durations are printed as `X.YYYms` (milliseconds with three decimals, so microsecond resolution).

**Rules**

- **Every task is listed**, idle system tasks and stopped user tasks included.
- **`Max` is peak-hold.** After being displayed, each task's `Max` is reset to 0, so every call shows the peak reached since the previous `task.showAll()`. `Avg` and `Runs` are cumulative and are not reset.
- **`TOTAL` row.** Total average, overall peak, and total number of runs, over all the listed tasks.

**Returns:** `true`.

---

## Full Example

```lua
-- A counter that prints every second
local n = 0
local counter
counter = task.add(function()
    n = n + 1
    print("count =", n)
    if n >= 5 then task.remove(counter) end   -- a task can remove itself
end, 1000)

-- A string task that runs at every loop
local led = task.add("led_step()")

-- Let the scheduler work
sys.delay(6000)

-- Pause the LED task, look at the table, then resume it
task.stop(led)
task.showAll()          -- led_step() is shown as "stopped"
task.start(led)

-- Look at what is running and how long it takes
task.showAll()

-- Pause every user task at once, then resume them all
task.stopUserTasks()
task.startUserTasks()

-- Clean up all user tasks (system tasks keep running)
task.removeUserTasks()
```

## Notes & Tips

- **Keep tasks short.** They run inside the main loop: a long task delays every other task, the console and the IDE. Use `task.showAll()` and look at the `Max` column to find slow tasks.
- **Avoid `sys.delay()` inside a task.** `sys.delay` runs the scheduler while it waits, so it can re-enter the task table from within a task. It is interrupted by Ctrl-Break.
- **Errors remove the task.** A failing user task is reported once and freed. Wrap the body in `pcall` if you need it to keep running.
- **Function vs. string tasks.** A function keeps its upvalues and local state between runs. A string is re-executed as a fresh chunk each time, so use globals to keep state.
- **Declare once, enable on demand.** `task.add(fn, time, false)` reserves the slot and the ID without running the task; switch it with `task.start(id)` / `task.stop(id)`, or switch all your tasks together with `task.startUserTasks()` / `task.stopUserTasks()`. This avoids the add/remove cycle and the "task table full" surprise at start time.
- **Table full.** If `task.add` returns `false, "task table full"`, remove tasks you no longer use with `task.remove` or `task.removeUserTasks`. A stopped task still holds its slot.
- **`stopAll` is not "pause my tasks".** It also stops servers and listeners (httpd, mqtt, udp, gpio buttons...) that are not protected. To pause only your own tasks, use `task.stopUserTasks()` (and `task.startUserTasks()` to resume them), or `task.stop(id)` for a single one. Use `task.removeUserTasks()` for a simple clean-up.
- **Migrating from `task.removeAll()` / `task.remove("module")`.** `task.removeAll()` has been replaced by `task.stopAll()` + `task.removeUserTasks()`, and `task.remove("httpd")` by `task.stop("httpd")`. `task.remove` now only accepts user tasks.
- **Keep a service across Ctrl-Break.** Protect it with `task.protect("httpd")`. The `ide` task is protected by default.
- **IDE.** The **Tasks** tab shows this table live. A right-click on a row offers *Stop*, *Start* (stopped user task), *Remove* (user task) and *Protect / Unprotect* (system task). A right-click anywhere in the tab offers *Stop all*, *Remove user tasks*, *Stop all + remove user tasks* (same as Ctrl-Break), and shows or hides idle system tasks (see [`ide`](ide.md)). The `ide` task itself is never stopped from the IDE.
