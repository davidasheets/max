# Batch: item 42, follow another unit

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; game_manager.cpp, units_manager.cpp,
unitinfo.*, README are CRLF, others may be LF; JSON edited as text with `open(p, newline='')`; README in binary mode;
`git add`, `git clang-format`, `git add`, then `git checkout -- assets/*.json` because clang-format touches them in the
working tree only; do NOT let clang-format reflow files you did not otherwise change). Build in the background (2
cores, a tool call times out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1; echo done=$? >>
/tmp/b.log) &`, poll; tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push, or touch
cmake/versions.cmake. New language keys start at **dde7** (check each with `grep -c '"ddxx"' assets/language.json` = 0),
en-US only.

**The design is in docs/plans/items-40-43.md, section "42 Follow another unit": implement it as written** (player side,
mechanics, stop conditions, loop check, save extension `follow`). Decisions for the open points:
- **Model to copy**: the auto repair / auto supply work of items 52/53 is the closest: `src/taskautorepair.cpp/.hpp`
  (task driven from `UnitsManager_PerformAutoRepair` in units_manager.cpp, claims, `OrderMove` that does not repeat the
  same move, reachability with `TransporterMap`, `AutoUnits_GetCautionLevel`), its popup button
  (`UnitsManager_Popup_InitRepair`, `UnitsManager_RegisterButton`, `buttons->popup_count <
  UNITINFO_MAX_POPUP_BUTTON_COUNT`), its stop calls everywhere a player order ends auto modes (search for
  `AutoRepair_Stop(` and add `Follow_Stop(` next to every call), save state (`AutoRepair_SaveState/LoadState`, the
  `auto_repair` extension in saveload.cpp, clears in `Ai_Init` and the saveload clear paths), the UnitInfo fields
  (constructor, copy constructor, `ChangeTeam`), the task type enum (task.hpp, append `TaskType_TaskFollow = 51` and
  its name "Follow" in the `Task_TaskNames` table of task.cpp; a static_assert checks the table size).
- New files `src/taskfollow.cpp/.hpp` (add to src/CMakeLists.txt). UnitInfo fields: `uint16_t follow_target_id`
  (0xFFFF none), `int16_t follow_dx`, `follow_dy`, and a `bool follow_pick` (the player is picking the target, not
  saved).
- **Popup button** "Follow" for mobile units (land, sea, air) of a human player (`TEAM_TYPE_PLAYER`), not in network
  games, not while building, clearing or stored, only when `follow_button` is on and there is room in the popup. Find
  the common popup init that every mobile unit gets (`UnitsManager_Popup_InitCommons` or similar) and add it there; use
  a key that is free in every mobile unit's popup (check all popup init functions for the keys in use; a letter such as
  'F' is fine if digits are taken; say which). A unit already following shows the button pressed; clicking it then
  stops following.
- **Picking**: like the work area picking of item 54 (`area_mode`, `AutoUnits_AreaClick`, the branch in
  `GameManager_ProcessInput` before the cursor switch, the cursor in `GameManager_GetWindowCursor`): while
  `follow_pick` is set, the cursor over an own mobile unit that is a valid target is CURSOR_FRIEND (or another existing
  "go" cursor), elsewhere CURSOR_UNIT_NO_GO; a left click on a valid target starts following, a click elsewhere,
  a right click or Escape cancels (Escape: the Escape handler in `GameManager_ProcessKey` already cancels area picking
  through `area_mode`, do the same). Valid target: own team, mobile, alive, not the follower, not stored, and no loop
  (walk the chain of follow targets from the target; if it reaches the follower, refuse with a message). Air follows
  anything; land/sea follow land/sea units and air units (no extra checks, the path search decides).
- Offset at the click: target square - follower square, shortened along the same direction to at most 6 squares
  (Chebyshev).
- **Status line** "Following <name>" (the `GameManager_GetUnitStatusMessage` auto status block of items 52/53).
- **Line** to the target while the follower is selected: a thin line from the follower's centre to the target's
  centre on the map, drawn like `GameManager_RenderAutoAreaIndicator` (item 54) draws its rectangle (call next to it in
  `GameManager_RenderMap`, add the draw bounds); colour COLOR_YELLOW.
- **Switch** `follow_button` (PREFERENCES, default 1): off hides the button and the line; units already following keep
  following. Actions and displays page 2 is full (14 rows): give `ActionsModel` a third page "Commands" (PageCount 3;
  check every place that assumes two pages: page names, `GetValueIndex`, row counts, `GetRowCount`) and put the switch
  there, plus move the "Move units button" switch (`move_units_button`) to that page too (then page 2 has 13 rows).
  Keep Defaults working for all pages.
- The follower moves with `ORDER_MOVE` + `move_to_grid_x/y` (`UnitsManager_SetNewOrder(unit, ORDER_MOVE,
  ORDER_STATE_INIT)`), like the auto tasks; respect the caution level of `AutoUnits_GetCautionLevel` only if the
  avoid-danger switch applies to it: do NOT add follow to `AutoUnits_IsAuto` (a follower escorts into fire on purpose).
- A unit moved by the Move Units button (item 43, `UnitsManager_ResumePath`) or by a player order stops following
  (player order: yes via the stop calls; the resume is the unit's own path, leave it alone).
- AI log lines (AILOG) for start, every move decision and every stop with its reason.

Docs: README section "Follow" (how to start, offset, stop conditions, the switch, not in network games), Actions table
row, help.json hover text if the popup buttons have hover help entries (check), language keys.

## Report
Concisely: what you did, the popup key, the hooks (perform function, stop calls added, save extension), anything you
did differently and why, the Actions page change, language keys, `git diff --cached --stat`. Leave everything staged,
not committed.
