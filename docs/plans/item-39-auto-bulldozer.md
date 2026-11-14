# Item 39: auto bulldozers

Repo `/home/claude/src/max`, branch `feature/eight-teams`. Read `docs/plans/DEV-NOTES.md` (editing rules) first.

## What David wants
A bulldozer of a human player gets an **Auto** toggle button in its popup menu, like the surveyor's Auto survey. With Auto
on the bulldozer:
1. stays where it is while there is nothing to do (no wandering);
2. when visible debris it can collect exists, drives to the closest one that would **not put it over its cargo capacity**,
   clears it, and keeps going to the next closest that fits;
3. an **empty** bulldozer may also take debris worth more than its whole capacity (it fills up, the rest is lost, as with
   a manual clear; no prompt);
4. when it is full, or no visible debris fits any more and it holds material, it drives to the **nearest complex** with
   room for raw material, transfers the material into storage, then looks for debris again;
5. when no complex has room / none can be reached it **waits where it is, keeps Auto on**, and retries every turn;
6. several auto bulldozers of a team **coordinate**: two never go for the same debris (claims).

Giving the bulldozer any manual order (move, sentry, remove, x-fer ...) turns Auto off, exactly where `auto_survey` is
cleared today (game_manager.cpp ~4684 `GameManager_SetUnitOrder`, units_manager.cpp ~390 Sentry, unitinfo.cpp ~4950 team
change, plus anywhere else `auto_survey = false` appears). Computer and remote teams never use it (like
`UnitsManager_PerformAutoSurvey` clears the flag for them). The AI's own TaskScavenge stays unchanged.

## Rule
New game rule **`auto_bulldozers`**, Rules dialog, **default on**, modelled exactly on item 18 `transport_builders`
(commit abc4b0f): `AutoBulldozers_IsOn()/SetOn()` next to `TransportBuilders_*` in repairupgrade.cpp/.hpp (IsOn includes
`!Remote_IsNetworkGame`; off in campaign/scenario/older saves via the existing RepairUpgrade state handling),
`RepairUpgrade_SaveState/LoadState` key `auto_bulldozers`, settings.cpp `{"auto_bulldozers", {1, "OPTIONS"}}`,
gameconfigmenu `ini_auto_bulldozers` save/restore, a new row in `EliminationModel` (aisettingsmenu.cpp) before
`repair_lost_units` with label + hover help strings, `RestoreDefaults` gets a 1 for it. Check the dialog still fits
(row count / layout constants; if rows have a maximum, report it).
With the rule off: no Auto button, and every auto bulldozer stops (flag cleared at its next turn processing, tasks
removed).

## Per-unit state
- `bool auto_bulldozer` in `UnitInfo` next to `auto_survey` (constructors, copy constructor). Do NOT change the unit
  file format. Persist it in the save **extensions** (saveload.cpp, next to `survey_claims`): key `auto_bulldozers` =
  JSON array of unit ids (`GetId()`) of bulldozers with the flag; on load set the flag on those units (after units are
  loaded; look at how other extensions that reference units do it). Missing key = none.
- Status line: where `auto_survey` shows `_(2a38)` "Surveying" (game_manager.cpp ~8709), an auto bulldozer that awaits
  or moves shows a new string "Auto clearing".

## Popup button
`UnitsManager_Popup_InitRemove` (units_manager.cpp ~1290): when `AutoBulldozers_IsOn()`, the unit belongs to a human
team (`TEAM_TYPE_PLAYER`) and it is not clearing (`ORDER_CLEAR`), register `_(0286)` "Auto" with its toggled state like
`UnitsManager_Popup_InitSurveyor` does, on a free position digit (look at `UnitsManager_RegisterButton` and the digits
the bulldozer popup and `UnitsManager_Popup_InitCommons` already use; it must not collide). The click handler mirrors
`UnitsManager_Popup_OnClick_Auto`: toggle, SENTRY -> AWAIT, on: `Ai_EnableAutoBulldozer(unit)`, off:
`unit->RemoveTasks()` and release its claim; `GameManager_UpdateInfoDisplay`.
Per-turn driver: an `UnitsManager_PerformAutoBulldozer(unit)` called next to every `UnitsManager_PerformAutoSurvey`
call (units_manager.cpp ~2799-2953), same structure (rule off or non-human team -> flag cleared; no task -> enable;
`ScheduleDelayedTasks`).

## The task: `TaskAutoBulldozer` (new src/taskautobulldozer.cpp/.hpp, add to src/CMakeLists.txt)
Model on `TaskAutoSurvey` (owner of one unit, `Init` adds itself) and `TaskRemoveRubble` (clear + `DumpMaterials`).
New `TaskType_TaskAutoBulldozer` (append to the enum in task.hpp; check every switch/array over task types, e.g. type
names for logs / TaskDebugger, compile warnings tell) and priority equal to `TASK_PRIORITY_AUTO_SURVEY`.
`Execute(unit)` only when `unit->IsReadyForOrders(this)`, `GameManager_IsActiveTurn(m_team)`, the flag and the rule are
on. Decision each time:
1. **Standing on its claimed target** that is still removable (`Access_GetRemovableRubble`) and (fits or bulldozer
   empty): `SetParent(rubble)`, `build_time = (rubble->flags & BUILDING) ? 4 : 1`, `ORDER_CLEAR` / `ORDER_STATE_INIT`
   (exactly as TaskRemoveRubble; never the overflow prompt).
2. **Pick a target** when storage < capacity: all `UnitsManager_GroundCoverUnits` SMLRUBLE/LRGRUBLE visible to the team,
   `storage > 0`, removable, not claimed by another auto bulldozer of the team, with material
   `m` = what this bulldozer would collect there (use `UnitInfo::GetDebrisMaterial` semantics, which depend on
   `bulldozer_pile_fix`/`UnitInfo_GetDebrisOrigin`; if it needs the bulldozer's position, add a helper that takes the
   square the bulldozer will stand on). Eligible if `storage + m <= capacity` or `storage == 0`. Choose the smallest
   distance (squared grid distance from the bulldozer; for large debris use the nearest of its 4 squares that the
   bulldozer can stand on). Claim it and move there with a `TaskMove` (like TaskRemoveRubble, callback reminds the
   task); a move that fails marks that debris as unreachable for this bulldozer for the rest of the turn and the next
   candidate is tried.
3. **Deliver** when storage == capacity, or storage > 0 and no eligible debris: same as
   `TaskRemoveRubble::DumpMaterials` (nearest building of a complex that has a raw-material store with room; adjacent ->
   `transfer_cargo = min(storage, room)`, `ORDER_TRANSFER`; else `TaskRendezvous`). Partial transfers are fine; after
   the transfer it decides again. No room/unreachable -> do nothing this turn (keep Auto on).
4. Nothing to do -> do nothing; it re-decides when it becomes ready again and every turn (driver above).
Make sure the task is reminded after a clear finishes (clearing completes at turn start; `ORDER_CLEAR` -> `ORDER_AWAIT`)
and after a transfer, so the bulldozer continues in the same turn when it has moves left.

## Coordination (claims)
A small registry (static in taskautobulldozer.cpp): rubble unit id -> bulldozer unit id, per team. A bulldozer skips
debris claimed by a different bulldozer that still exists, is alive, has the flag and still targets it. Release on
clear done, target gone, Auto off, unit destroyed/changes team, task removed. Not saved: after a load bulldozers
re-claim in task order (deterministic).

## Debris flash interplay
src/drawmap.cpp `DrawMap_IsRubbleAwaitingBulldozer` (the "flash_rubble_bulldozer" feature): a bulldozer with
`auto_bulldozer` set does not count (it is busy on its own).

## Strings, help, README
Language keys from **dd75** upward (check each with `grep -c '"dd75"' assets/language.json` = 0): rule label (short,
like the other rows, e.g. "Auto bulldozers"), rule hover help (one or two sentences: Auto button on bulldozers that clear
debris and bring the material home on their own; not in network games), status "Auto clearing". Provide en-US and the
other languages the neighbouring entries have (copy en-US if unsure, like earlier items did; check how item 18 did it).
help.json only if the Rules dialog rows have entries there. README: a section next to the bulldozer/debris sections
describing the Auto button and the rule.

## Build / test
`cmake --build build/linux-x64-debug -j16 2>&1 | grep -E "error|warning"` (known warnings listed in DEV-NOTES; nothing
new), `build/linux-x64-debug/test/max_tests` all pass. Add a unit test if you extract a pure selection function
(optional). Do NOT run the game, do NOT commit or push, do NOT touch cmake/versions.cmake. CRLF files only via
`/home/claude/crlfedit.py`; JSON with `open(p, newline='')`, tab indented; README in binary mode; `git clang-format`
after `git add` and re-check CRLF files keep CRLF (`git ls-files --eol`).

Report concisely: what you did per section, the popup digit chosen, anything you could not do or decided differently,
then `git diff --cached --stat`; leave the changes staged.
