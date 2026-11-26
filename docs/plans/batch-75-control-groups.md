# Batch: item 75, control groups (Ctrl+1-9 stores, Alt+1-9 recalls)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON (language.json, help.json)
edited as text with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`,
`git add`; undo any reflow clang-format makes in code you did not otherwise touch; leave assets/*.json out of
clang-format). Builds: `build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and
`build/linux-x64-relwithdebinfo`; start a build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call
times out after 10 min). Do NOT run the GUI game (the reviewer tests it), commit, push, or touch cmake/versions.cmake.
New language keys: the next free ones after de59 (check each = 0 occurrences), en-US only.

## What David asked
Control groups: Ctrl+1..9 stores the current selection as group N; Alt+1..9 selects group N, and a second Alt+N
centres the map on it. (Plain digits stay as they are: they press the buttons of the selected unit's popup menu, see
`GameManager_ProcessPopupMenuInput`, and Shift+digit picks auto work areas, item 54.) Keys on the Keys page, switchable
off.

## Design
- **What a group is:** the units of the human player's current selection: the selected unit
  (`GameManager_SelectedUnit`) and, when a group of units is selected (the rubber-band selection the game has for moving
  several units together; find it: `GameManager_LockedUnits`, `UnitInfo::GetUnitList`, the drag-select code in
  game_manager.cpp), all units of that group. Only units of the player's team; mobile units and buildings both allowed
  (a single building is a fine group of one).
- **Store (Ctrl+N):** replaces group N of the player's team with the current selection (nothing selected: clears the
  group). A short message in the message line, e.g. "Group 3: 5 units" / "Group 3 cleared".
- **Recall (Alt+N):** selects group N: drops units that are destroyed, of another team now, or stored inside a
  transport/building (they stay in the group for later only if they are still alive and the player's); with one unit
  left it selects that unit, with several it makes them the selected group exactly as a rubber-band selection would
  (leader = the first unit still there) so a move order moves them together. If the group is already the selection
  (Alt+N pressed again, or pressed when it is selected), the map is centred on the leader
  (`GameManager_UpdateMainMapView(MAP_VIEW_CENTER, ...)`). Empty group: nothing happens (a short message "Group N is
  empty").
- **Per team:** groups belong to the player team (hot seat: each player has their own). Keep them in memory; save them
  with the game only if a per-team saved structure already exists that this fits into easily (e.g. how other per-team
  data of this port is saved; check the save format version handling) — otherwise do not save them and say so.
- **Keys page:** two rows, "Store group" (default Ctrl, the modifier held with a digit) and "Select group" (default
  Alt), in the style of the existing modifier rows (e.g. `hotkey_own_ground_range` with SDL scancodes, settings
  `hotkey_group_store`, `hotkey_group_select` in the HOTKEYS section); choosing None for a row switches that function
  off. Find how the game reads Ctrl/Alt with a digit (the input layer maps some Alt keys to -1 in input.h; you may need
  the SDL modifier state when a digit key arrives, like the Shift handling of item 54); make sure Ctrl+digit and
  Alt+digit no longer fall through to the popup menu or other digit handlers, and that typing in text fields (chat, save
  names, the test commands) is not affected.
- Not in network games? Selection is local, so it can work there too; check nothing is sent over the network.

## Docs
README (a short section near the other keys, and the Keys table rows), help.json (Keys page text if it lists rows),
language.json, changes.md (final state only).

## Check
Tests pass, no warnings in both builds. A unit test for the group bookkeeping (store, prune of dead units, recall
order) if it can be kept free of the GUI; else skip and say so.

## Report
Concisely: where the keys are read, how the group selection is made (which existing function), save or not and why,
language keys, settings keys, `git diff --cached --stat`. Leave everything staged, not committed.
