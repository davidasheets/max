# State review 2: unit ids, stuck states, endless waits

Written 2026-11-09 by the coordinating session, after the unit state batch (a0e74fc). Covers what the first two
reviews (stability-review.md, unit-state-review.md) left: identity of units, states that wait for data a save does not
hold, and loops that wait for a unit without a limit.

## Findings

### C1 HIGH (confirmed): alien derelicts get the ids of team 1's units
`UnitsManager_DeployUnit` (units_manager.cpp ~2456) makes ids as `counter + (team << 13)` in a uint16. With 8 teams the
alien team is index 8, `8 << 13` = 0x10000, so alien ids drop to `counter` and are the same numbers as team 1's units.
(In the original game the alien team was index 4, 0x8000, which fit.) `Hash_UnitHash[id]` then returns whichever of
the two was added first.
- Confirmed in the harness: new 4-team game with alien derelicts "Common": the turn-1 UnitAudit reports 7 of team 1's
  units "missing from the unit hash" (Constructor id 5, Mining Station id 1, ...), i.e. shadowed by alien units.
- What uses ids: the save (selected unit per team, in-transit squares, survey claims) and network packets (remote.cpp
  looks units, parents and targets up by id in 9 places). A load can put the in-transit map entry or the
  selection on the wrong unit; a network game with derelicts can apply orders to the wrong unit (desync).
- Fix: an id allocator that never hands out an id in use: candidate from the team counter as now, but the alien team
  gets a range of its own inside the 16-bit space (e.g. the top 1024 ids of team 8's slot taken from the counter
  wrap, or a free-id search from 0xF000 down), and every candidate is checked against `Hash_UnitHash` (skip 0 and
  0xFFFF). Deterministic, so network peers stay in step. Load: if two listed units share an id (older saves), give the
  alien one a new id before the selection, in-transit and survey data are applied (all of them come after the unit
  lists in the file, so the order works); log it.
- Test: the same game before/after (audit clean), a save of the colliding game loads clean, and a network game with
  derelicts gives each derelict an id no team unit has.

### C2 MEDIUM: the per-team counter wraps onto live units
The counter wraps from 8190 to 1 (`>= 0x1FFF`) without checking whether the id is still in use. Every deployed object
counts: units, buildings, slabs, roads, connectors, mines, rubble. The turn-147 test save reached ~1300 per team, so a
long or very busy game can get there; the first buildings of the game (low ids, never destroyed) are then shadowed
exactly like C1.
- Test: gdb sets a team's `number_of_objects_created` to 8185, build a few connectors, the audit reports the
  collision.
- Fix: the C1 allocator (skip ids in use) covers it.

### C3 HIGH: a unit waiting to fire is stuck forever after a load
`UnitsManager_ProcessOrderFire`: ORDER_FIRE goes INIT → ATTACK_PENDING and waits until `UnitsManager_ProcessOrders`
takes it from the head of `UnitsManager_PendingAttacks`. That list is not saved. A save with a unit in ATTACK_PENDING
(safe save off, quick saves while units fight, network saves, the desync reload) loads a unit that never fires and
never leaves ORDER_FIRE; the end of the turn waits for ORDER_FIRE units (`Access_AreTaskEventsPending`), so the turn
never ends: the game hangs. Older saves can also hold ORDER_FIRE with EXECUTING_ORDER (the old load reset of
IN_PROGRESS), for which `ProcessOrderFire` has no case at all.
- Test: gdb, break in `ProcessOrderFire` on ATTACK_PENDING with two attackers queued, save, load, end the turn.
- Fix (load): rebuild `UnitsManager_PendingAttacks` from the ORDER_FIRE / ATTACK_PENDING units in list order; an
  ORDER_FIRE unit in a state with no case (EXECUTING_ORDER) gets `RestoreOrders()` (the attack is dropped, nothing was
  spent yet). Same check in the unit audit at turn start.

### C4 MEDIUM: loops that wait for a unit without a limit
A unit that never reaches the expected state freezes the game:
- the end of a turn: `while (Access_AreTaskEventsPending()) GameManager_ProgressTurn();` (game_manager.cpp ~511, ~587);
- `GameManager_SelectBuildSite`: `while (unit->GetOrderState() == ORDER_STATE_IN_TRANSITION) ProcessTick`;
- repair shop activation `while (unit->GetOrder() == ORDER_ACTIVATE)` and `RepairShopMenu_ProcessOrders`;
- (the clearing bulldozer loop got its limit in a0e74fc).
- Test: gdb, put one unit into ORDER_FIRE/ATTACK_PENDING without the list (C3) or into IN_TRANSITION with no path,
  end the turn: today the game hangs.
- Fix: a small watchdog helper used by these loops: after 10 s it logs the units that keep it waiting
  (`UnitState_Describe`, the same reasons as `Access_AreTaskEventsPending`), after 60 s in single player and hot seat
  it puts those units back to a resting state (`RestoreOrders`, or AWAIT/EXECUTING_ORDER, drop the path, clear the
  in-transit square) and logs that; network games only log (a repair there would desync).

### C5 LOW: other main-screen buttons used while a full screen menu has them taken down
The crash fixed in a0e74fc (End Turn button pressed by a computer player while the Files menu was open) came from code
that runs during game ticks behind a menu. There are 22 direct `GameManager_MenuItems[...].button->` uses; only the
End Turn one was found on a tick path. A null guard in a small accessor for all of them is cheap insurance.
- Test: the turn-based stress run with Files open while computer players play (already reproduces the fixed case).

### C6 NOTE: network
Not reviewed in depth. C1 affects network games with alien derelicts (orders by id), C3 affects the desync recovery
(it reloads the last autosave; autosaves are now written at stable moments, so C3 needs an unsafe save to happen).
A two-instance network test with derelicts on after C1 is the check.

## Suggested order
1. C1 + C2 (allocator, load-time renumbering of duplicates, audit already detects them).
2. C3 (pending attack list rebuild) — small, prevents a hang.
3. C4 watchdog, then C5 guard.
All in the coordinating session (each needs a gdb reproduction in the harness first).

## Status 2026-11-09
- C1/C2 done: `UnitsManager_AllocateUnitId` (team counter as before, alien team counts down from 0xFFFE, ids in use
  skipped, full search as a last resort); `UnitsManager_RenumberDuplicateIds` after the unit lists and hashes are
  loaded (lowest team keeps the id). Tests: the colliding turn-1 save of the alien game loads with 7 alien units
  renumbered (65417..65423) and a clean audit; a new game with derelicts "Common" has a clean audit on turns 1 and 2;
  gdb: team 1's counter set to 0x1FFB gives 8188, 8189, 8190, then 8 (1..7 in use skipped), the alien team 65458.
- C3 done: `UnitsManager_RestorePendingAttacks` after the unit states on load (ATTACK_PENDING units back into the
  queue in list order, fire orders in a state nothing continues are dropped with RestoreOrders); the queue head is also
  dropped when the unit no longer has a fire order (it blocked every later attack). Test: gdb save of a gun turret in
  ATTACK_PENDING (not in the queue); after the load it fires (ammo 14 to 13, shots 2 to 1), returns to sentry and the
  turn ends (it hung before: ORDER_FIRE keeps `Access_AreTaskEventsPending` true).
- Open: C4 watchdog, C5 button guard.
