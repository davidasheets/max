# Unit state review: moving, loading, unloading, storing, repairing, saving

Written 2026-11-09 by the coordinating session. Scope: the transitional states units pass through (a step between two
squares, path requests, boarding and leaving transports and buildings, scaling, landing/take-off, clearing, repairs and
upgrades in repair shops) and what happens when a save, a load, a destruction or a new order lands in the middle of
one. Already fixed earlier: item 36 (in-transit map entry kept after pick-up, in-transit flag not saved, load-time
map hash repair), Safe AI turn save (saves wait for stable moments), the "container lost count" fallback in
`UnitsManager_ActivateUnit`.

How the game models it (for orientation): `orders`/`state` (+ `prior_orders`/`prior_state`) per unit; a unit between
two squares has `in_transit` and two map hash entries; a stored unit is `ORDER_IDLE` with `parent` = container and is
not in the map hash; a container counts its cargo in `storage`, separately from the units that point at it. Everything
that is "inside" is found by scanning the unit lists for `ORDER_IDLE && parent == container`.

## Findings

### U1 HIGH: load keeps most transitional states as they were
`UnitInfo::FileLoad` (unitinfo.cpp ~2555) resets only NEW_ORDER, MOVE_GETTING_PATH, ISSUING_PATH, IN_TRANSITION and
IN_PROGRESS to EXECUTING_ORDER (for every order, so a multi-turn ORDER_CLEAR also loses IN_PROGRESS). Saved and
restored as they are: LOADING/FINISH_LOADING, UNLOADING/FINISH_UNLOADING (air transport half way down, passenger not yet
counted or already counted), FINISH_LANDING/TAKE_OFF, PREPARE_STORE (passenger of a sea/clean transport, counted or not
depending on the path), EXPAND/SHRINK (AWAIT_SCALING into or out of a depot/hangar/transport), TAPE_POSITIONING_*,
ELEVATE/LOWER (bridges), ATTACK_PENDING/BEGINNING, FIRE_IN_PROGRESS, ACTIVATE in progress. Their animation counters,
altitude and the path manager's queue are not saved, so after a load such a unit can sit in a state nothing advances
(stuck unit, "busy" unit that cannot be ordered), or advance twice (cargo counted twice).
- Test: gdb harness, one save per state: break where the state is entered (e.g. `UnitsManager_ProgressLoading`,
  `UnitsManager_ScaleUnit`, `ProcessLanding`, bridge elevate), save via the safe-save-off path, load, then (a) the audit
  below, (b) give the unit a move order and check it obeys, (c) end two turns.
- Fix: per state, a load-time completion or rollback to the nearest stable state (e.g. scaling → finished scaling
  (stored or out), air transport loading → passenger stored + counted once, unloading → still inside, landing → landed,
  attack states → cancelled, bridge → finished position), then the cargo recount (U4). Done as a table in one function
  `UnitState_NormalizeAfterLoad()` run after the unit lists and hashes are read.

### U2 HIGH: "safe" saving checks only part of the transitional states and then saves anyway
`SaveQueue_IsUnitActive` (savequeue.cpp) waits for in-transit units, MOVE orders IN_PROGRESS/IN_TRANSITION, FIRE,
EXPLODE, DESTROY. It does not wait for the states in U1 (loading/unloading/landing/take-off/scaling/tape/bridge/activate,
pending path requests). After 5 s (`SaveQueue_UnitWaitLimit`) it saves anyway. The turn-start autosave
(game_manager.cpp ~2618) calls `SaveLoadMenu_Save` directly.
- Test: Safe save on, start an air transport landing or a unit entering a depot, press Save: today it saves at once;
  log the states of all units at the moment of every save (cheap: the audit in report mode).
- Fix: one shared `UnitState_IsTransitional(unit)` used by the save queue (all U1 states + path requests pending), log
  the blocking unit when the 5 s limit is hit and raise it (e.g. 20 s, game ticks rather than wall clock), and route the
  turn-start autosave through the same check (wait until units are idle, as the queue already does for manual saves).

### U3 HIGH: an audit of the unit invariants is missing
Most reported corruption (invisible or "ghost" units, units on the same square, transports that are full but empty,
units that cannot be selected or ordered) is a broken invariant that only shows much later. There is no single check.
- Proposal `src/unitaudit.cpp`: `UnitAudit_Run(mode)` with mode report (log only) or repair. Invariants:
  1. every unit in the lists is alive (hits > 0 or exploding), has a valid team, unit type and grid inside the map;
  2. on-map units (not stored, not being scaled into a container) have a map hash entry on their square (2x2 for
     buildings); stored units have none; no entry without a listed unit (today's MapHashRepair only removes, it never
     adds a missing entry nor removes a stored unit's entry);
  3. every listed unit with an id is in the unit hash, nothing dead is;
  4. for every container: `storage` == units inside (`ORDER_IDLE`, parent == container, counted states), <= capacity;
     a unit inside has a live parent of its own team and no path;
  5. at turn start: no `in_transit`, no MOVE IN_PROGRESS/IN_TRANSITION, no LOADING/UNLOADING/scaling/landing state,
     no PREPARE_STORE whose parent is gone, no path request for a unit that is not moving;
  6. references: parent/enemy pointers of live units point to live units (or are cleared), the selected unit and
     the locked units are alive.
- When: after every load (with repair, replaces/extends MapHashRepair), at the start of every turn (repair in single
  player and hot seat when Rules "Remove lost units" is on; report only in network games, a repair there would desync),
  and on a debug key. Each finding is one log line (unit, team, square, states, what was fixed).
- This is also the main test tool: run it in report mode during the stress games below and count findings.

### U4 MEDIUM: the cargo count is kept twice
Containers count cargo in `storage`; the cargo is also every `ORDER_IDLE` unit with that parent. `storage` is changed
in `UnitsManager_Store`, `UnitsManager_ProgressLoading` (air transport), `UnitsManager_ActivateUnit`,
`UnitsManager_ProgressUnloading`, factories storing new units, and checked only by `SDL_assert`. The existing fallback
log in `ActivateUnit` ("counts no units inside") shows it has drifted before. A drifted count blocks loading ("full")
or lets units vanish (count says empty, units inside never shown in the cargo menu).
- Test: audit invariant 4 in the stress games; targeted: destroy an air transport while it is lowering to pick a unit
  up, destroy a passenger on the way into a sea transport, save/load in each loading step (U1).
- Fix: recount from the unit lists at load and in the turn-start audit (repair mode); keep `storage` as the cached
  value the original code expects.

### U5 MEDIUM: a busy-wait that can hang the game
`UnitInfo::SpawnNewUnit` for a bulldozer finishing a clearing does `while (state == ORDER_STATE_IN_TRANSITION)
GameManager_ProcessTick(false);`. If that bulldozer never leaves IN_TRANSITION (blocked, or restored in that state by
an older save), the turn never ends.
- Test: gdb: set a clearing bulldozer's state to IN_TRANSITION with no path and end the turn.
- Fix: limit the loop (e.g. 10 s of ticks), then clear the transit state the way `MoveFinished` does and log it.

### U6 MEDIUM: destruction and removal in the middle of a transition
`UnitsManager_DestroyUnit` clears paths, tasks, the map hash and the in-transit entry, but the units that point at the
destroyed one keep their state: a passenger in MOVE_TO_UNIT/PREPARE_STORE whose transport died, an air transport in
LOADING whose passenger died (ProgressLoading checks the passenger's hits, the check is the model), a repair/
reload/upgrade order whose target died, a clearing bulldozer whose rubble was removed by someone else, a tape whose
parent died. Cargo inside a destroyed container is destroyed (BuildClearing). What happens to the cargo of a container that changes
team (capture/steal) was not traced in this review: `ChangeTeam` clears the captured unit's own parent, the cargo side
needs a test.
- Test: scripted scenarios in the harness (debug key placement as in earlier sessions): kill the target during each of
  these orders and check the other unit returns to a usable state; capture a loaded transport with an infiltrator and
  check the cargo.
- Fix: in `DestroyUnit`, release every unit whose parent is the destroyed unit and that is not inside it (reset to
  AWAIT/EXECUTING_ORDER, drop its path, re-add to the map hash if it is on the map); decide the cargo rule for a
  captured container (the original game: check, then follow it) and make `ChangeTeam` apply it.

### U7 LOW: a step counted for a unit that was given a new order mid-step
`SetNewOrderInt` clears the path request only when the unit was in NEW_ORDER. Orders given while a unit is
IN_TRANSITION rely on `MoveFinished` running later; the in-transit map entry is cleared there. With the item 36 fixes
this is consistent today, but it is the same pattern that produced item 36, so it gets an audit check (invariant 5)
rather than a code change.

## Tests to run first (before any fix)
1. Audit in report mode only (U3), no repairs, logged after load and at every turn start.
2. Stress: 4-8 computer players, large map, 60+ turns, Safe save off, an autosave every turn plus a save/load cycle
   every 3 turns at random moments (a test hook as in the item 2 tests); count audit findings per turn and kind.
3. The targeted gdb scenarios of U1, U5, U6.
The counts decide the order of the fixes; zero findings for a kind means its fix can wait.

## Suggested batches
- **Batch U-A (Opus):** U3 audit (report mode) + U2 shared transitional-state check + U5 loop limit, then run tests 1-2.
- **Batch U-B (Opus, after the numbers):** U1 load normalization, U4 recount, U3 repair mode, U6 releases, each with its
  targeted test. Sonnet is not a good fit here: every change needs gdb-driven reproduction in the harness.

## Status 2026-11-09 (approach changed with David: clean save points + keep states + report-only audit)
- Clean save points: the end of a turn also waits for air units landing/taking off/loading/unloading and units in
  transit (`Access_AreTaskEventsPending` via `UnitState_IsAirTransition`); the autosave and a waiting save are
  written in `GameManager_SaveAtTurnStart`, after the turn's production and, in single player and hot seat, before the
  computer players begin their turn (turn based: in the computer case of `GameManager_UpdateGui`; simultaneous:
  `Ai_BeginTurn` moved into `GameManager_UpdateGui` after the save). Network games keep the original order.
- Safe save: one shared check `UnitState_IsBusy` (src/unitstate.cpp), no 5 s give-up any more; after 5 s the blocking
  unit is logged once; the save is written at the next turn start at the latest.
- States kept: `UnitInfo::FileLoad` no longer resets states; `SaveLoad_LoadUnitStates` resets only NEW_ORDER and
  MOVE_GETTING_PATH (path request not saved) for saves with the extension `"unit_states": 1`, older saves get the
  original reset (ISSUING_PATH, IN_TRANSITION, IN_PROGRESS too).
- Audit (src/unitaudit.cpp), report only: after every load and at every turn start (`UnitAudit` log lines): units in
  range, alive, in the unit hash, on their squares in the map hash and nowhere else (in-transit square allowed),
  stored units off the map and in a live container of their team, container counts, partner/container parents alive,
  busy units / waiting path requests at a stable moment (not right after a load).
- U5 done: the clearing bulldozer's step wait gives up after 10 s, logs, and puts the bulldozer back on its square.
- Found and fixed on the way: a crash when a computer player ended its turn while the Files menu (or a dialog in it)
  was open in a turn based game (`GameManager_MenuClickEndTurnButton` on a taken-down button).
- Tests: a turn-147 8-team save: only finding kind was "parent no longer in the game" for built units (the builder
  long gone), which made the parent check apply only to containers/partners. 4-player turn-based game, 8 game turns
  with a mid-turn save+load every 3 team turns (safe save off): 0 findings except waiting path requests of computer
  units. Simultaneous moves, 11+ turns with a save+load every 2nd turn: 0 findings. gdb save in the middle of a step
  (IN_TRANSITION, in transit): loads with no findings, the turn ends normally (a stuck step would block it), next
  turn start clean. Unit tests 66 pass.
- Open (U-B, only if the audit finds something in real games): repair mode, U4 recount, U6 releases.
