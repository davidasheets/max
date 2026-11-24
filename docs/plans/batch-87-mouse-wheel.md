# Batch: item 87, the mouse wheel scrolls lists, text and sliders (Controls switch)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`, then `git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise
touch). Build `build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys: the next free ones after the highest de3x key in assets/language.json (check
each = 0 occurrences), en-US only.

The work is done in two parts by two agents. The part you do is named in your prompt. Part 1 makes the helper and
the switch; part 2 uses them.

## What exists
- SDL wheel events are added in src/input.cpp (`mouse_add_wheel_event`), read and cleared with
  `mouse_get_wheel_delta(&x, &y)` (src/mouse.c; the delta is notches x `mouse_get_wheel_sensitivity()`, default 3),
  `mouse_reset_wheel_events()`.
- The map zooms with the wheel in game_manager.cpp ~8214. `CustomMapMenu::Run` (src/custommapmenu.cpp ~436) is the
  model for a list: reset on entry, each loop pass read the delta, turn it into notches (at least 1), wheel up = towards
  the top, then its own `Scroll()`.
- Every menu runs its own `get_input()` loop. The pointer position: `mouse_get_position(&x, &y)` (check the name in
  mouse.h), in screen coordinates; window/button rects are in the same space (check how the menu's window offsets
  them, e.g. `window->window.ulx`).

## Part 1: the helper and the switch
- Controls switch `wheel_scrolls_lists`, default on, in the PREFERENCES section of src/settings.cpp, with a row on the
  Controls page of src/aisettingsmenu.cpp (see how `fast_computer_turns` is done: `SettingsRow_Switch`, its text keys,
  README Controls table, help.json, changes.md). Label e.g. "Wheel scrolls lists" (check the width), description: the
  mouse wheel scrolls lists, text and amounts in menus when the pointer is over them; off = the original game, where the
  wheel does nothing in menus. The map zoom is not affected.
- A small helper, e.g. src/mousewheel.hpp/.cpp (add to CMakeLists like the other sources), LF line endings:
  - `int32_t MouseWheel_TakeNotches()`: reads `mouse_get_wheel_delta`, returns whole notches (positive = wheel up,
    at least +-1 when the delta is not 0), 0 when the switch is off (still clearing the delta so it does not reach the
    map later).
  - `bool MouseWheel_IsOver(const Rect& r)` (or x/y/w/h): the pointer is inside.
  - `void MouseWheel_Reset()`: calls `mouse_reset_wheel_events()`; menus call it on entry and on exit, so a wheel turn
    in a menu never zooms the map after it closes.
- A unit test for the notch arithmetic if it can be done without SDL (split a pure function out); otherwise skip and say
  so.
- Then do the first group of menus below (Part 1 menus).

## The menus
For each: find the loop, call `MouseWheel_Reset()` on entry/exit, each pass `n = MouseWheel_TakeNotches()`, and when
`n != 0` and the pointer is over the list (or the window, when the menu has one list), do exactly what the list's
up/down arrow button does, `|n|` times (or the list's own scroll by rows, like CustomMapMenu, 1 row per notch unless
the arrows move by pages, then 1 page per notch). Wheel up = up arrow. Where a menu has two lists, the one under the
pointer scrolls. Respect the list's limits (the arrow code does). Redraw as the arrow does, without the click sound.
List every menu: file, function, what one notch does.

### Part 1 menus (in game, text, files)
1. Reports (src/reportmenu.cpp): the Messages log (MessageUp/MessageDown) and the Units list and every other report page
   that has the up/down buttons (`ReportMenu_OnClick_Up/Down`).
2. Build menus (src/buildmenu.cpp, src/unittypeselector.cpp): constructor/engineer list, factory list and the factory's
   build queue (two lists: pointer decides).
3. Upgrades menu (src/upgrademenu.cpp, src/abstractupgrademenu.cpp, unittypeselector).
4. Depot, dock, hangar, barracks (src/repairshopmenu.cpp): page through the stored units like its up/down buttons.
5. Help text (src/helpmenu.cpp) and scrolling text dialogs (src/dialogmenu.cpp): scroll the text like their arrows.
6. Save and Load menus (src/saveloadmenu.cpp): page the slots like its arrows/keys.

### Part 2 menus (setup, multiplayer, sliders)
7. Start-of-game purchase menu (src/cargomenu.cpp, purchasetypeselector.cpp, cargoselector.cpp): the unit type list and
   the bought-units list.
8. Loadout and Autosave menus (src/loadoutmenu.cpp, src/autosavemenu.cpp): as their up/down keys.
9. Settings dialogs with pages (src/aisettingsmenu.cpp: Rules, AI settings, Controls...; also gameconfigmenu /
   morepreferencesmenu if they page): wheel down = next page, wheel up = previous page, only when the dialog has
   pages, as its page buttons do. Check that a page change re-opening the dialog does not loop on the same notch.
10. Multiplayer menus (src/networkmenu.cpp and any host/player list there, chooseplayermenu if it has a list): where
    there is a list with arrows.
11. Sliders, when the pointer is over the slider (its scrollbar rect, including its +/- buttons): transfer amount
    (src/transfermenu.cpp), mining allocation (src/allocmenu.cpp, each slider separately), purchase cargo amount
    (cargomenu). One notch = the slider's own +1/-1 step (its arrow buttons), wheel up = more. Check `scrollbar.cpp`:
    if a method like the arrow click exists on the scrollbar, add the wheel there once and call it from the menus.

## Docs
README (Controls table row, and one line in the section on controls/menus), help.json (Controls page text),
language.json, changes.md (Controls table: the switch, what it covers; final state only, see DEV-NOTES). ROADMAP row 87:
"(in progress)" (part 1).

## Check
Tests pass, no warnings.

## Report
Concisely: the helper, the switch and its keys, a table of menus (file, function, one notch does), anything skipped and
why, `git diff --cached --stat`. Leave everything staged, not committed.
