# Batch: top bar and cycle button looks, checklist cursor, non-generator cycle category, auto units re-check danger

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`, check every touched file with `git ls-files --eol`; JSON edited as text with
`open(p, newline='')`; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build in the
background (2 cores, a tool call times out after 10 min): `(cmake --build build/linux-x64-debug -j2 > /tmp/b.log 2>&1;
echo done=$? >> /tmp/b.log) &`, poll; tests `build/linux-x64-debug/test/max_tests`. Do NOT run the game, commit, push,
or touch cmake/versions.cmake. New language keys start at **ddf6** (check each = 0 occurrences), en-US only.
All requests are David's (2026-11-16).

## 1. Top bar buttons look like End Turn (game_manager.cpp, `MoveUnits_CreateButton`, `Checklist_CreateButton`)
David: "Move" and "Remaining tasks" look very different from Files / Preferences / End Turn; copy the End Turn button and
just put other text in it with a similar font, so it looks built into the header (the Files/Preferences style is an
acceptable fallback).
How End Turn is made (`GameManager_MenuInitButtons`): `Button(ENDTRN_U, ENDTRN_U + 1, ulx, uly)` (the images are blank,
no text; ENDTRN_U is resized for the screen scale by `WindowManager_ResizeSimpleImage` in window_manager.cpp ~167), its
caption in `GNW_TEXT_FONT_5` with `FontColor(0xA0, 0xA2, 0xE6)` for up and down, flags 0x20|0x4 (find what 0x4 does and
whether the two new buttons need it). Do the same for both buttons: build the up and down pictures from the ENDTRN_U and
ENDTRN_U + 1 pictures at the size of the button's window: keep the left and right edge columns (the bevel, about 6-8
pixels, check the picture) and repeat a middle column for the rest of the width; if the window height differs from the
picture height, scale vertically (nearest pixel). Look at how the game reads a simple image resource (width/height
header + pixels: `WindowManager_ResizeSimpleImage`, `ResourceManager_LoadResource`) and how `Button::CopyUp/CopyDown`
take a pixel buffer of the button size (used by the checklist rows). Caption: font 5, the End Turn colours, centred;
texts: "Move" and "Tasks" (David: "move" and "tasks"; change the dde6 text from "Remaining tasks" to "Tasks").
Window sizes: Move (196,2)-(247,22) and the checklist button (250,2)-(387,22) were sized for the longer text; End Turn is
(390,2)-(461,22), 72x21: make both new buttons 72x21 like End Turn if they fit: checklist (314,2)-(385,22), Move
(238,2)-(309,22) (window_manager.cpp `windows[]`; leave a gap of a few pixels like between Files and Preferences). The
checklist panel drops down under the checklist button (its left edge at the button's, already so).
Remove `GameManager_SetTopBarCaption` and the bevel drawing if nothing uses them any more (the checklist rows keep
`Checklist_DrawRowImage`).

## 2. Cursor over the open checklist panel (game_manager.cpp `GameManager_ProcessInput`, ~8000)
David: with the Remaining tasks panel open, the cursor over its lines changes with the units under them; it must be
the hand. After `window_cursor` is computed: if the checklist panel is open (`GameManager_ChecklistPanel.open`) and the
mouse (`GameManager_MouseX/Y`, screen coordinates) is inside `GameManager_ChecklistPanel.bounds`, use CURSOR_HAND. Also
make sure a click there does not reach the map (it is a button click; check that the map click handling does not also
act on it: if it does, skip the map click handling while the mouse is over the open panel).

## 3. Cycle buttons look like Play and Pause (game_manager.cpp, `GameManager_DrawCycleButtonImage`,
`GameManager_CreateCycleButton`)
David: the three cycle buttons next to the unit portrait should look closer to the Play and Pause buttons there
(`PLAY_OF`/`PLAY_OF + 1`, `PAUSE_OF`/`PAUSE_OF + 1`, windows (146,123)-(164,140) and (146,143)-(164,161); resources scaled by
`WindowManager_ScaleButtonResource`). Their pictures have a glyph baked in. Build the cycle button pictures from the
Play pictures: copy the up/down picture, scaled to the cycle button's window size (nearest pixel), paint over the glyph
area (the inside of the bevel) with the face colour of the picture (take the most frequent colour of the inside), and
draw the cycle glyphs (category letter, up and down arrows) in the colour the Play glyph uses (the most frequent
non-face colour of the inside), centred. Keep the button behaviour unchanged.

## 4. Cycle category "non-generators switched off" (cyclebuttons.cpp/.hpp)
Add `CYCLE_CATEGORY_OFF_NON_GENERATORS` at the END of the category enum (before `CYCLE_CATEGORY_COUNT`, so the saved
`cycle_category` values 0-5 keep their meaning): buildings of the player that are switched off
(`DrawMap_IsBuildingOff`) and are not POWGEN / POWERSTN. Letter "N", name "Non-generators switched off", empty message
(reuse the checklist's dde4 / dde5 texts). The category button cycles W B S D M O N. Then make the checklist use the
category instead of its own `Checklist_IsOffNonGenerator` / count / find functions (row kind = the new category;
remove the special code; keep it out of the confirm count as now). README: the cycle buttons section and the category
list. Check `cycle_category` clamping (0-6 now).

## 5. Auto units re-check enemy fire before they move (David)
"A unit set to auto, with avoid enemy fire on, will still move to a selected square to perform its action before
checking if the selected square is in enemy range. Once there it will then decide to escape. Even if a unit with auto
on has selected a square to move to in a previous turn, it should re-evaluate that before beginning its actual move if
avoid enemy fire is on."
Today: the targets are filtered with a `TransporterMap` with caution when they are picked (`AutoUnits_GetCautionLevel`,
autounits.cpp) and `AutoUnits_LeaveDanger` moves a unit out once it stands in fire. A target or stand square chosen
earlier (kept in the task: `target`/`stand_square` in TaskAutoRepair / TaskAutoSupply, the bulldozer's target and stand
square in TaskAutoBulldozer, the survey destination in TaskAutoSurvey) is driven to without a new check, and a move
order left from an earlier turn (order ORDER_MOVE, state ORDER_STATE_EXECUTING_ORDER, `path` kept, see
`UnitsManager_ResumePath` in units_manager.cpp) continues to its old end.
Change, only when `AutoUnits_AvoidsDanger(unit)` (autounits.hpp) is true:
- In every auto task, wherever it orders a move (`OrderMove`, `UnitsManager_SetNewOrder(..., ORDER_MOVE, ...)`) or
  continues to a target it picked earlier: check the destination square, and the square of the job (the debris, the
  unit to repair/supply, the survey square) with `EnemyRange_IsSquareThreatened(unit, square)` (enemyrange.hpp; a 2x2
  building's stand square check is enough for the stand square). Threatened: do not move; drop the target (release its
  claim), mark it unreachable for this turn (each task has that list) and pick again; AILOG "skipped, enemy fire
  reaches it".
- An auto unit (`AutoUnits_IsAuto`) of a human team with a path left from an earlier move (ORDER_MOVE +
  EXECUTING_ORDER + path, or a move that is just starting: ORDER_MOVE with ORDER_STATE_INIT / MOVE_INIT /
  NEW_ORDER issued by a task) whose path end (`path->GetEndX/GetEndY` or `move_to_grid_x/y`) is threatened: cancel
  that move before it starts (clear the path, `UnitsManager_SetNewOrder(unit, ORDER_AWAIT,
  ORDER_STATE_EXECUTING_ORDER)`), release the task's target so it picks again. Put this check in one function
  `AutoUnits_CheckMoveDanger(UnitInfo* unit)` (autounits.cpp) and call it from the perform hooks of the auto kinds in
  units_manager.cpp (`UnitsManager_PerformAutoSurvey/AutoBulldozer/AutoRepair/AutoSupply`) before they schedule the task,
  and at the start of the player's turn for every auto unit if the perform hooks do not run then (check where the auto
  tasks get their first call in a turn).
- Followers (item 42) are not auto units and are not affected.
README: the "Auto units avoid fire" section: they also re-check targets and moves left from earlier turns.

## Report
Concisely per part: what you did, where, anything you could not do or did differently and why (picture sizes, the
colours you found), language keys, `git diff --cached --stat`. Leave everything staged, not committed.
