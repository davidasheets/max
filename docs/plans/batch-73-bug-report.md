# Batch: item 73, bug report key

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys start at **de16** (check each = 0 occurrences in assets/language.json), en-US
only.

## Goal
David reports bugs he sees in his games (items 62, 63 needed a screenshot and a save he did not have). One key press
collects everything needed to reproduce a bug in a new numbered folder.

## What the key does
- A new display hotkey action `HOTKEY_BUG_REPORT` in src/hotkeys.hpp/.cpp (setting key e.g. `hotkey_bug_report`, name
  "Bug report"), so it appears on the Keys dialog page "Displays" (the hotkey rows of the Keys dialog are built from the
  hotkey actions; check src/aisettingsmenu.cpp, the Keys model, and add the row there if it is not automatic). Default
  key: a key the game does not use (check `Hotkeys_IsAllowed` and the map key handling in game_manager.cpp; F11 or
  F12 if free, else pick one and say why). "None" switches it off (the Keys page already allows None).
  The existing hotkeys are held keys (`Hotkeys_IsActive`); this one acts once per key press: find where the map
  handles key presses (GameManager_ProcessKey or similar) and trigger there on the press, not while held.
- On the press, during a game on the map (not in menus, not in the site selection; anywhere the Files menu can save
  also counts, find its conditions in game_manager.cpp / saveloadmenu.cpp):
  1. Folder `<game pref path>/bugreports/NNN/` (`ResourceManager_FilePathGamePref`, NNN = 001, 002 ... the first free
     number).
  2. `screen.bmp`: the screen as the player sees it, taken FIRST (before any message box). `Svga_CaptureScreen` is
     declared in src/svga.h but not implemented: implement it (the 8-bit screen buffer of the game window and the
     current palette, written with SDL_SaveBMP; look at how svga.cpp keeps the screen surface and the palette,
     `Svga_GetPaletteSurfaceData`).
  3. `game.dta`: the game saved as the Files menu saves it (`SaveLoad_Save(path, name, rng_seed)`, see
     saveloadmenu.cpp ~733 for the arguments; name "Bug report NNN"). Not in network games (skip the save there, the
     other files are still written; info.txt says so).
  4. Copies of `stdout.txt`, `ai_log.txt`, `ai_log.prev.txt` (if they exist) and `settings.json` from the pref path.
     stdout.txt and ai_log.txt are open for writing: flush them first if the code keeps them open (check
     resource_manager.cpp ~1446 and ailog.cpp), then copy.
  5. `info.txt`: game version (the version string of the main menu), date and time, turn, map/world name, play mode,
     the teams with their type (human/computer, difficulty), the selected unit (type, id, position) and the mouse
     position on the map in grid squares, and the line "Describe what went wrong here:".
  Then a message box (MESSAGE_BOX_INFO, modeless like other short messages): "Bug report NNN written to <folder>".
  Errors (folder not writable) give a message box with the error, never a crash.
- A test command `[BUGREPORT]` (debug builds, src/debugcommands.cpp, add it to the [HELP] list) does the same.

## Loading a bug report save
The game loads saves from the save slots (saveN.dta). The README explains: copy `game.dta` into the save folder as
`save10.dta` (or another free slot) and load it from the Load menu. Check that a file saved by `SaveLoad_Save` to
another path loads like that (the name inside the file is what the Load menu shows).

## Docs
README: a short section "Bug reports" (the key, the folder and its files, how to load the save, how to send it) and the
row of the key in the Keys dialog table. help.json: if the Keys dialog has per-row help from language keys, add the
description of the new row (language key). docs/plans/ROADMAP.md: leave row 73 (the reviewer moves it).

## Check
The tests pass. Add a unit test if something is testable without the game window (e.g. the NNN folder numbering, kept
in a small function). Build without warnings.

## Report
Concisely: the key and why, where the press is handled, how the screen capture works, what the folder holds, what you
could not do or did differently and why, language keys, `git diff --cached --stat`. Leave everything staged, not
committed.
