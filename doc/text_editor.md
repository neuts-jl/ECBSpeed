# TEXT EDITOR — Terminal Text Editor
# Lua Module Guide

`fs.edit(path)` launches a full-screen, keyboard-driven text editor directly over the serial console — a small nano-style editor for viewing and modifying files on the mounted filesystem without leaving the terminal.

## Overview

Unlike other modules, there's no set of Lua functions to call here: `fs.edit(path)` opens the editor, and control stays inside it (reading raw key presses from `Serial`) until you quit. It's meant for quick edits over a serial connection — config files, small scripts — not scripted from within a Lua program.

The editor auto-detects your terminal's size (rows/columns) via an ANSI cursor-position query, so it adapts to whatever terminal emulator you're connected with (PuTTY, minicom, the Arduino Serial Monitor with ANSI support, etc.).

## Usage

### `fs.edit(path)`

Opens `path` in the full-screen editor.

- `path` (string): path to the file to edit, on the mounted filesystem. If the file doesn't exist yet, the editor opens with a single empty line — saving will create it.

```lua
fs.edit("/init.lua")
fs.edit("/www/index.html")
fs.edit("/new_script.lua")   -- doesn't exist yet: created on first save
```

This call blocks — the script (or console) doesn't continue until you quit the editor (`Ctrl+X`).

## Keyboard Reference

| Key | Action |
|---|---|
| `Ctrl+S` / `Ctrl+O` | Save file |
| `Ctrl+X` | Quit (prompts **Y/N/C** to save if the file has unsaved changes) |
| `Ctrl+F` | Find text |
| `Ctrl+N` | Find next (repeats the last search) |
| `Ctrl+R` | Replace text (prompts for search term, then replacement; replaces every occurrence in the file) |
| `Ctrl+K` | Cut current line (stored in a one-line clipboard) |
| `Ctrl+C` | Copy current line |
| `Ctrl+V` | Paste the clipboard line below the cursor |
| `Ctrl+L` | Refresh screen and re-detect terminal size |
| `Ctrl+G` | Show in-editor help screen |
| `Ctrl+B` | Break / abort the editor immediately (no save prompt) |
| `Home` | Beginning of current line |
| `End` | End of current line |
| `Ctrl+Home` | Beginning of file |
| `Ctrl+End` | End of file |
| `↑ ↓ ← →` | Move cursor (wraps to previous/next line at line boundaries) |
| `Page Up` / `Page Down` | Scroll by one screen height |
| `Delete` | Delete character under cursor (or merge with next line at end-of-line) |
| `Backspace` | Delete character before cursor (or merge with previous line at start-of-line) |
| `Enter` | Split the line at the cursor |
| Printable characters | Inserted at the cursor position |

## Full Example

```lua
require("fs")

-- Quickly tweak the boot script from the serial console
fs.edit("/init.lua")

-- Create and edit a brand-new file
fs.edit("/notes.txt")
```

Typical session: connect over serial, run `fs.edit("/init.lua")`, make changes, `Ctrl+S` to save, `Ctrl+X` to quit back to the console/script.

## Notes & Tips

- **Blocking, single-user.** The editor takes over `Serial` input until you quit — nothing else in your script runs while it's open, and it's meant to be driven interactively by a person at a terminal, not by another script.
- **`Ctrl+X` checks for unsaved changes.** If the buffer was modified, it prompts `Save modified file? (Y: Yes, N: No, C: Cancel)` before actually closing — `C` returns you to editing.
- **`Ctrl+B` is a hard abort**, unlike `Ctrl+X` — it exits immediately without any save prompt, discarding unsaved changes. Use it if the editor gets into a bad state (e.g. terminal size detection failed) rather than fighting with it.
- **Terminal size auto-detection.** On start (and on `Ctrl+L`), the editor sends an ANSI "report cursor position" escape sequence to measure your terminal; if your terminal doesn't answer within ~300 ms, it falls back to a default of 80 columns × 24 rows.
- **One-line clipboard.** `Ctrl+C`/`Ctrl+K`/`Ctrl+V` operate on a single whole line at a time — there's no multi-line or partial-line selection.
- **`Ctrl+R` replaces every match in the file** in one pass, not just the current line or a single occurrence — there's no per-occurrence confirmation.
- **Line endings.** Files are read tolerating both `\n` and `\r\n` line endings; on save, lines are written with `println()`, so saved files use the platform's standard line ending.
- **No syntax highlighting or line numbers** — it's a plain-text editor, useful for quick fixes rather than heavy editing. For larger changes, editing over WebDAV or the web IDE from a PC is usually more comfortable.
