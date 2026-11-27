# Batch: item 109, the player's auto helpers in test games

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol` before editing; JSON edited as text with
`open(p, newline='')`, tab indented; README in binary mode (CRLF); `git add`, `git clang-format`, `git add`; undo any
reflow clang-format makes in code you did not otherwise touch). Builds: `build/linux-x64-debug` (tests
`build/linux-x64-debug/test/max_tests`) and `build/linux-x64-relwithdebinfo`; start a build with `setsid nohup cmake
--build ... > log 2>&1 &` and poll (a tool call times out after 10 min). Do NOT run the GUI game, commit, push, or
touch cmake/versions.cmake.

## Why
Test games (autoplay, src/autoplay.cpp, tools/aitest) only have computer teams, so the helpers that only work for
human players are never played in them: auto survey, auto bulldozers (src/taskautobulldozer.cpp), auto repair and auto
upgrade (taskautorepair.cpp), auto supply (taskautosupply.cpp), auto scouting (taskautoscout.cpp), work areas
(autounits.cpp, item 54), Follow (src/follow.cpp, item 42), the start/end-of-turn moves of auto units (items 78/79) and
the danger checks (item 51/58). Their eligibility checks require `team_type == TEAM_TYPE_PLAYER`. We want test games in
which a "human" team uses them, to find crashes, asserts, hangs and stuck units (no balance questions).

## Design: a passive human team
- An arm (team entry of the game file) with `"human": {...}` makes that team a human player (TEAM_TYPE_PLAYER, and
  `GameManager_PlayerTeam`; at most one such team per game: fail clearly otherwise). It needs a `"loadout"` (start
  units). Nobody plays it: no building, no attacks; only its helpers act. Add `tools/aitest/loadouts/helpers.json`
  with e.g. 3 surveyors, 2 bulldozers, 2 repair units, 2 supply trucks, 2 scouts, 1 AWAC, 2 tanks, 1 constructor (fit
  the start gold of 250 or mark them free as the other loadouts do; check the format in loadout.hpp).
- `"human"` keys (all optional, default on): `auto` = list of `survey`, `bulldozer`, `repair`, `upgrade`, `supply`,
  `scout`; `areas` (give half of the auto units a work area around the start: use the same function the area picking
  ends with); `follow` (each tank follows another unit of the team, via the Follow code's own start function).
- At the start of every turn of that team, autoplay switches every unit of a matching kind that is not yet on Auto to
  Auto, through the same functions the popup buttons call (find them: the Auto button handlers in units_manager.cpp /
  autounits.cpp), so new or captured units are covered too.
- End of turn: autoplay ends the human team's turn the way the End Turn button does, once nothing of that team is
  still moving (the existing pending-events checks) or after a fixed number of ticks (a safety net, logged when it is
  used). Work in both play modes (simultaneous and turn based); find how a human turn ends in GameManager_TeamTurn*
  and where autoplay can press End Turn (no input events: call the function the button calls).
- The rules the helpers need are on by default in a new game's settings; check autoplay does not switch them off.
- Metrics: the per-team records already cover the team (assets, units ...). Add for every team `auto_units` (units on
  any Auto mode) and `auto_idle` (of those, units with no task and no order in progress at the turn start), and count
  `auto_safety_end_turns` (turns the safety net ended). Keep the existing fields unchanged.
- Nothing changes for games without a `"human"` arm: AI_VERSION stays 19, and existing specs give identical results
  (check one game of `tools/aitest/specs/plan5/p5_g_same.json` before and after with `same_result.py`-style
  comparison of the records).

## Tests to run (relwithdebinfo first, then the same with the debug build where asserts are on)
A spec `tools/aitest/specs/helpers.json`: the human arm against 3 computer arms (Balanced), maps GREEN_3, DESERT_6,
SNOW_2, CRATER_3, seeds 1-2, 100 turns, simultaneous; and a second spec (or variant) with play_mode turn_based. Look
for crashes, asserts (`Assertion failure` in the logs), hangs (a game that stops reaching new turns: attach `gdb -p PID
-batch -ex bt`), UnitAudit findings that involve the human team, and auto units that stay idle for many turns while
work exists (e.g. debris in reach, damaged units). Fix clear bugs in our helper code with a root cause (say what and
why); for anything unclear or in klei's code, report it with the game id and turn instead of guessing.

## Docs
tools/aitest/README.md (the `human` arm key, the loadout, the new metrics), changes.md (Testing tools section: one
line; plus any bug fixed, final state only).

## Report
Concisely: how the human team is set up and how its turn ends in both modes, which functions put units on Auto, the
test results (games, failures, asserts, idle helpers), bugs fixed with their cause, open findings, `git diff --cached
--stat`. Leave everything staged, not committed.
