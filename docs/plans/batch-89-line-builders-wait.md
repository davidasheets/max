# Batch: item 89, an engineer building a line waits for the line builder in front of it (rule)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; JSON (language.json, help.json) edited as text
with `open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Build
`build/linux-x64-debug` in the background (2 cores, a tool call times out after 10 min) and poll; tests
`build/linux-x64-debug/test/max_tests`. Do NOT run the GUI game (the reviewer tests it), commit, push, or touch
cmake/versions.cmake. New language keys: the next free ones after the highest de3x/de2x key in assets/language.json
(check each = 0 occurrences), en-US only. Follow the last rule added, `target_clearing_bulldozers` (commit 9364035,
`git show 9364035`), for all the plumbing: settings, repairupgrade.cpp/.hpp state/save/load/defaults (`X_IsOn()` is
false in network games like the others), aisettingsmenu.cpp row (Rules > Units and buildings, after "Hit clearing
bulldozers"), Defaults, apply, gameconfigmenu, debugcommands.cpp table, README, help.json, language.json.

## The problem (found by the reviewer in the code)
Engineers A and B build lines (Path build: ROAD, BRIDGE, WTRPLTFM, CNCT_4W) in the same direction, B one square in
front of A. When both finish their current piece at the start of a turn, `GameManager_SpawnNewUnits` calls
`UnitInfo::SpawnNewUnit` for each (unitinfo.cpp ~3682): a path builder with a path gets `ORDER_BUILD` /
`ORDER_STATE_UNIT_READY`; `UnitsManager_ProcessOrderBuild` then calls `UnitsManager_BuildNext` (state
`ORDER_STATE_IN_PROGRESS`) and `ExecuteMove` -> `GroundPath::Execute` (groundpath.cpp ~210). If A steps first, its next
square still holds B, `Access_IsAccessible` gives cost 0, and in the else branch (~398)
`Access_SetUnitDestination` (access.cpp ~64) returns false because it only lets a unit wait for a blocker with
ORDER_MOVE / MOVE_TO_UNIT / MOVE_TO_ATTACK that is about to leave; for `ORDER_BUILD` the code then calls
`BlockedOnPathRequest()` and A's line ends. A unit that may wait calls `RegisterMovementWait()` each tick and gives up
after `MOVEMENT_WAIT_LIMIT` ticks.

## The rule
New game rule `line_builders_wait`, default ON. Label e.g. "Line builders wait" (measure that it fits), description:
an engineer building a line waits for an engineer building a line in front of it to move on instead of stopping its
line; off = the original game, the line stops.
- When on, in `Access_SetUnitDestination`'s mobile-unit branch, also return true (wait) for a blocker that is a line
  builder about to leave: `GetOrder() == ORDER_BUILD`, state `ORDER_STATE_UNIT_READY`, `ORDER_STATE_IN_PROGRESS` or
  `ORDER_STATE_IN_TRANSITION`, `path != nullptr`, standing on the target square (`grid_x/grid_y == target`), and the
  same `!path->IsInPath(grid_x - target_grid_x, grid_y - target_grid_y)` check as the movers (it is not coming back
  towards the waiting unit). Keep the existing mover condition as it is; write it so the original behaviour is
  unchanged when the rule is off. Check that `path` of a building unit is a GroundPath/BuilderPath for which
  `IsInPath` works (say which class it is).
- No other change: if B cannot go on (no materials, end of its line, blocked itself), `UnitsManager_BuildNext` clears
  its path or B gets `BlockedOnPathRequest` (path nullptr, ORDER_AWAIT), so A's next check returns false and A's line
  ends as before. Confirm this by reading the code, and that A waiting on B waiting on A cannot happen beyond the
  wait limit.
- Find whether the computer players ever give path build orders (grep the task*.cpp for path builds, e.g.
  taskcreatebuilding.cpp). If they do, AI_VERSION in src/ai_version.hpp 7 -> 8; if not, leave it and say so.

## Docs
README (Rules table and a short section near "Hit clearing bulldozers"), help.json, language.json, changes.md (Rules
section: the new rule, final state only, see DEV-NOTES). ROADMAP row 89: add "(in progress)".

## Check
Tests pass, no warnings.

## Report
Concisely: the rule and where it is read, the change in Access_SetUnitDestination, the path class, the AI finding,
language keys, `git diff --cached --stat`. Leave everything staged, not committed.
