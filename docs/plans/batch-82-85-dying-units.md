# Batch: items 82-85, units that are gone, blowing up or unfinished but still used

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`. Build in
the background (2 cores, a tool call times out after 10 min) and poll. Do NOT run the GUI game, commit, push, or touch
cmake/versions.cmake. Another process may be running test games on the second core; that is fine.

The rows 82-85 of the remaining items in docs/plans/ROADMAP.md describe the issues (found by the reviewer in a survey
after several crashes in AI test games). Keep each fix minimal and in the style of the surrounding code.

## 82: dead kill tasks in attacks (src/taskattack.cpp, CRLF)
A TaskKillUnit whose target is gone calls `RemoveSelf()` (src/taskkillunit.cpp ~573): `spotted_unit = nullptr`, only
its own `m_parent` gets `ChildComplete`. A TaskAttack that took it over (`CopyTargets`, the merge in
`AssessEnemyUnits`) or still lists it in `primary_targets` (ChildComplete removes it from `secondary_targets` only)
keeps a task whose `GetUnitSpotted()` / `GetSpottedUnit()` is null.
- Add a private `TaskAttack::PruneDeadTargets()` that removes from `primary_targets` and `secondary_targets` every kill
  task with `GetSpottedUnit() == nullptr`, and clears `kill_unit_task` when it is one of them (then `ChooseFirstTarget()`
  if targets remain, as ChildComplete does; if `secondary_targets` becomes empty, follow what ChildComplete does). Call
  it at the start of `BeginTurn`, `EndTurn`, `Execute` and `AddUnit` (check that calling `Finish()` from those places is
  safe; if not, only prune there and let the existing paths finish the task).
- Also in `ChildComplete` remove the task from `primary_targets`.
- Guard the remaining unguarded uses so a dead task cannot crash even if pruning missed it: `IsTargetGroupInSight`
  (`secondary_targets[0].GetUnitSpotted()->team`), the site search (~1306 `secondary_targets[0].GetUnitSpotted()->team`),
  `MoveReconUnit` (~1387 `kill_unit_task->GetUnitSpotted()`), `FindClosestDirectRoute` (`kill_unit_task->...`),
  `AssessEnemyUnits` (~1970 `GetSpottedUnit()->SetTask`), `CopyTargets` (`GetSpottedUnit()->SetTask`), and grep for any
  other `GetUnitSpotted()->` / `GetSpottedUnit()->` / `kill_unit_task->` in taskattack.cpp, tasksupportattack.cpp,
  taskattackreserve.cpp without a check before. List each place and what you did.
- In `CopyTargets`, primary targets that are not also secondary keep the old parent: set their parent too if that is
  how the code means it (say what you found).

## 83: stale connector bits (src/units_manager.cpp `UnitsManager_UpdateConnectors`, CRLF)
A finished building waiting for its builder has `ORDER_IDLE` / `ORDER_STATE_BUILDING_READY`; `Access_GetTeamBuilding`
skips ORDER_IDLE units, so a neighbour destroyed meanwhile cannot clear the building's connector bits that it got from
`UnitsManager_NewOrderWhileScaling` -> `UnitsManager_UpdateConnectors`. Make `UnitsManager_UpdateConnectors` recompute
the unit's OWN `connectors` from zero (set `unit->connectors = 0` before it adds the bits; check it sets every
direction it can and that nothing else stores bits in that field that must survive, e.g. grep `connectors |=` and
`connectors &=` and the save/load of the field). Neighbour bits stay as they are (it only adds the facing bit).

## 84: the production planner counts dying buildings (src/production_manager.cpp, CRLF)
`ProductionManager_IsDying(unit)` exists (ORDER_EXPLODE or ORDER_STATE_DESTROY). Leave dying units out of:
- the census in the `ProductionManager` constructor (inventory, totals, net production, power generator/station counts
  and active counts, `combined_production_capacity`): skip a unit of the complex that is dying, as if it were not there;
- `UpdateUnitLifeConsumption`, `UpdateUnitPowerConsumption`, `OptimizeCargoProduction`'s selection, `ValidateIndustry`,
  `OptimizePowerProduction`, `SwitchOffUnfuelledPower`, and any other place that picks a unit to switch or count.
Move `ProductionManager_IsDying` up so all can use it. List the places.

## 85: null complex checks
Grep `GetComplex()->` in src (about 25 places). For each, say whether the unit can be a building without a complex at
that point (a building leaves its complex in `UnitsManager_RemoveConnections` -> `DetachComplex` just before it is
destroyed; mobile units never have one). Where it can, add a check that skips the work (no complex, nothing to take or
give) in the style of the code. Leave menus that only open on a selected, intact building alone, but say so.

## Docs
changes.md (Bug fixes, Crashes and hangs; the code of 82-85 is original v0.7.2 code): one entry per item, written for
a player, final state only (see DEV-NOTES). AI_VERSION in src/ai_version.hpp: 3 -> 4 (84 changes AI play). ROADMAP:
leave the rows; the reviewer moves them.

## Check
Tests pass, no warnings in debug and relwithdebinfo. Run these two test games with the relwithdebinfo build and say
whether they finish (they crashed before earlier fixes; they must still finish):
`cd /home/claude/src/max && AITEST_HOMES=/home/claude/prof/aith_b python3 tools/aitest/make_experiment.py
tools/aitest/specs/plan1/p1_e_strategies.json && AITEST_HOMES=/home/claude/prof/aith_b python3 tools/aitest/run.py
tools/aitest/experiments/p1_e_strategies.json --out /home/claude/prof/batch8285 --binary
build/linux-x64-relwithdebinfo/max-port --jobs 1 --only
p1_e_strategies_crater_3_s102_missiles_p1,p1_e_strategies_green_3_s103_fortress_strategy_p1`
then delete `tools/aitest/experiments/p1_e_strategies.json`.

## Report
Concisely, per item: what changed and where, the list of places checked, anything you left and why, test results,
`git diff --cached --stat`. Leave everything staged, not committed.
