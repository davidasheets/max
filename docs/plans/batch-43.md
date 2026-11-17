# Batch: item 43, "Move Units" button left of End Turn

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; game_manager.cpp, units_manager.cpp,
window_manager.* are CRLF; JSON edited as text with `open(p, newline='')`; README in binary mode, all CRLF; `git add`,
`git clang-format`, `git add`, then `git checkout -- assets/*.json`). Build in the background (2 cores, a tool call
times out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1; echo done=$? >> /tmp/b.log) &`,
poll; tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push, or touch cmake/versions.cmake.
New language keys start at **dddd** (check each with `grep -c '"ddxx"' assets/language.json` = 0), en-US only.

## What it does (David): a button left of End Turn makes the units that still have a move to finish move now; it only
moves, End Turn stays separate. A switch in Actions and displays turns the button off.

## Which units (found by the reviewer)
A player unit that ran out of movement keeps its path: the path code (groundpath.cpp ~247) sets it to
`ORDER_STATE_EXECUTING_ORDER` and keeps `unit->path`. The original game continues such a path when the player uses the
unit's action ("Done"/action key): `UnitsManager_PerformAction` (units_manager.cpp ~1025-1053):
`if (unit->path != nullptr && unit->speed > 0 && order != ORDER_CLEAR && order != ORDER_BUILD && !unit->GetUnitList())`
restores the prior order/state and calls `UnitsManager_SetNewOrder(unit, ORDER_MOVE or ORDER_MOVE_TO_ATTACK,
ORDER_STATE_INIT)`. Extract that block into `bool UnitsManager_ResumePath(UnitInfo* unit)` (declared in
units_manager.hpp, returns true when it resumed; PerformAction calls it, behaviour unchanged, including its
`GameManager_UpdateDrawBounds()`).
The button resumes every unit of `GameManager_PlayerTeam` in `UnitsManager_MobileLandSeaUnits` and
`UnitsManager_MobileAirUnits` that is waiting with a path: `GetOrderState() == ORDER_STATE_EXECUTING_ORDER`, order
ORDER_MOVE / ORDER_MOVE_TO_ATTACK (the orders the resume restarts; check what order such a stopped unit actually has:
the prior-order logic of PerformAction suggests the order may still be ORDER_MOVE or the prior one, follow the code),
`path != nullptr`, `speed > 0`, not stored in another unit (ORDER_IDLE + ORDER_STATE_STORE excluded), hits > 0, not
ORDER_CLEAR/ORDER_BUILD, no unit list (group moves are left alone), and the move is not to its own square. Auto units
(survey, bulldozer, repair, supply) are included automatically when their task left them in that state; do not touch
their tasks.
Count them; none: message "No units have a move left to finish." (MESSAGE_BOX_INFO, modeless). Some: resume them all,
message "N units continue their moves." Not while the turn is finished, not in network games (`Remote_IsNetworkGame`:
the button is not created), not while `Access_AreTaskEventsPending()` (units are still moving: the click does nothing
but the info message "Units are still moving."). Only during the player's own active turn (same checks as the End Turn
key in `GameManager_ProcessKey`: `GameManager_IsMainMenuEnabled`, not `finished_turn`, turn-based active team).

## The button
Like the end of turn checklist button (item 50, see `Checklist_CreateButton`, `Checklist_UpdateButton`,
`MENU_GUI_ITEM_CHECKLIST_BUTTON`, `WINDOW_CHECKLIST_BUTTON` at (365,2)-(388,22) in window_manager.cpp): new window
`WINDOW_MOVE_UNITS_BUTTON` appended at the END of the window enum and `windows[]`, at (318,2)-(362,22) (left of the
checklist button), scaled like the checklist button in `WindowManager_ScaleWindows`; a new menu item at the end of
`GameManager_MenuItems` (and its `GameManager_MenuItemLabelOffsets` entry) created in the init loop of
`GameManager_MenuInitButtons` the same way; picture drawn with the checklist bevel images (`Checklist_DrawRowImage`)
with the caption "Move" centred (font 2, the panel button colours used by the checklist rows); key value
1000 + window id handled in `GameManager_ProcessKey`. If the checklist button is off, the Move button stays at its
place. Setting `move_units_button` (PREFERENCES, default 1), a new row on page 2 of `ActionsModel`
(aisettingsmenu.cpp, "Move units button", description) applied live like the checklist switch (the preferences flow
calls `Checklist_UpdateButton`; add the same for this button). Check that x 318-362 at y 2-22 is free panel art (the
top bar between the map frame and End Turn); if something is drawn there, say so and pick the nearest free spot.

## Docs
help.json hot-spot for the main game screen next to the End Turn / checklist entries (find them), README section and
Actions table row.

## Report
Concisely: what you did, the resume conditions you ended up with (and what order a stopped unit has), the button
place, anything different and why, language keys, `git diff --cached --stat`. Leave everything staged, not committed.
