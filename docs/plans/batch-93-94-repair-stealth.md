# Batch: roadmap items 93 (AI gives up hopeless repairs) and 94 (AI watches for stealth units)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Builds:
`build/linux-x64-debug` (tests `build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; start a
build with `setsid nohup cmake --build ... > log 2>&1 &` and poll (a tool call times out after 10 min). Do NOT run the GUI
game, commit, push, or touch cmake/versions.cmake. Already modified and not yours: src/tasktransport.cpp/.hpp,
src/task_manager.cpp, src/taskobtainunits.cpp (item 95, the reviewer's); leave those changes as they are. New language
keys: the next free ones after de52 (check each = 0 occurrences), en-US only.

Both are new AI economy values, Off by default (Off = exactly today's behaviour), so test plans can compare them.
Follow commit 834bd4c (`git show 834bd4c`, Eco-spheres early / Eco-sphere share) for all the plumbing: enum, keys,
ranges, defaults, presets (Off in every preset), save/load, settings.cpp AI_ECONOMY section, the rows in
src/aisettingsmenu.cpp (Building and defense page if it fits, else the Mines page; say where), README AI economy table,
language.json, changes.md (AI economy section, final state only), tools/aitest/README.md if it lists keys.

## 93: Give up hopeless repairs (`ai_economy_repair_giveup`, Off or 2..10 turns)
Test games show computer units parked in a hangar, depot or dock for many turns getting repair, reload or upgrade
orders the shop cannot carry out (no material or gold): TaskRepair (src/taskrepair.cpp; TaskReload and TaskUpgrade
derive from it) keeps the unit stored (`ORDER_STATE_STORE`) and `DoRepairs()` gives the shop an order each turn (at most
three a turn since cbe42cd). With the value N set:
- TaskRepair counts the turns its target has spent stored in the shop without progress (its hits, ammo and, for
  TaskUpgrade, `ShouldUpgradeUnit` unchanged since the turn before). After N such turns it gives up: the unit is let
  out as in the perfect-condition branch of `TaskRepair::Execute` (TaskActivate), the task ends, and the unit is
  recorded with the turn in a per-team list.
- For 10 turns after giving up, `TaskManager::FindTaskForUnit` (src/task_manager.cpp, the repair / upgrade / reload
  branches near the top) does not start a new TaskRepair, TaskUpgrade or TaskReload for that unit; it goes on to the
  other tasks. Keep the list small (drop entries older than 10 turns) and robust to destroyed units (SmartPointer).
- Log one line (SDL_Log) per give-up: unit, shop, turns waited.

## 94: Stealth watch (`ai_economy_stealth_watch`, Off/On)
The computer players rarely field units that see stealth units: corvettes (CORVETTE) reveal submarines (SUBMARNE),
infantry and infiltrators (INFANTRY, COMMANDO) reveal infiltrators (see the sea/land qualifiers in
src/resource_manager.cpp ~1368 and `Access_...TargetClass` in src/access.cpp ~495). With the value on:
- **Threat:** a team notes a stealth threat when an enemy SUBMARNE (sea) or COMMANDO (land) becomes visible to it
  within 20 squares of one of its buildings (hook into `Ai_UnitSpotted`, src/ai.cpp ~692, or wherever a unit becomes
  spotted/visible for a computer team; check the visible-to and spotted-by updates in unitinfo.cpp / access.cpp), and
  when one of its units or buildings is disabled or stolen by an infiltrator (find where ORDER_DISABLE / steal is
  applied). Keep per team the last turn and position of a sea threat and of a land threat.
- **Response:** while a threat is at most 20 turns old, the team keeps detector units near the base: for a land threat
  up to 2 INFANTRY (or COMMANDO when infantry cannot be built), for a sea threat up to 2 CORVETTE, built only when the
  team has the factory for them (`Builder_IsBuildable` and an existing training hall / shipyard; do not order new
  factories for this). Find the simplest fit in the existing AI: e.g. the defense reserve (src/taskdefensereserve.cpp)
  or the attack reserve with an added weight for detectors, or a small new task modelled on TaskDefenseReserve that
  requests the units (TaskObtainUnits / TaskManager.CreateUnit) and keeps them on sentry near the threatened building
  (or the team's base). Detectors left over after the threat expires return to the normal task pool.
- Log one line per threat noted and per detector ordered.
- Read the code first and describe in the report which existing mechanism you used and why.

## Check
Tests pass, no warnings in both builds. Run four 150-turn games with the relwithdebinfo build and these two arms in
rotation, and report per team: tag, mines, factories, team_points, kills_value, losses_value, the give-up and
stealth log lines (count from the game logs in the out folder, `*.log`), and that all games finished:
`/home/claude/prof/p93.json` with "turns": 150, maps ["CRATER_3", "DESERT_6"] (they have water), seeds [1, 2],
"teams": 4, "layout": "rotate", game {"opponent": "expert", "start_gold": 150, "victory_limit": 300}, arms
"Balanced" ({"economy": "Balanced"}) and "watch" ({"economy": {"preset": "Balanced",
"ai_economy_repair_giveup": 3, "ai_economy_stealth_watch": 1}}); run with `cd /home/claude/src/max &&
AITEST_HOMES=/home/claude/prof/aith_93 python3 tools/aitest/make_experiment.py /home/claude/prof/p93.json --out
/home/claude/prof/p93_exp.json && AITEST_HOMES=/home/claude/prof/aith_93 python3 tools/aitest/run.py
/home/claude/prof/p93_exp.json --out /home/claude/prof/p93_out --binary build/linux-x64-relwithdebinfo/max-port --jobs 2
< /dev/null` (8 games: 2 maps x 2 seeds x 2 rotations).

## Report
Concisely: the two values (keys, choices, language keys, where read), the mechanisms used, the check results,
`git diff --cached --stat` of your files. Stage only your files; leave everything uncommitted.
