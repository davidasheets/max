# Batch: item 68, combat metrics in the AI test games

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Builds: debug
`build/linux-x64-debug` (tests) and `build/linux-x64-relwithdebinfo` (autoplay checks); build in the background (2
cores, a tool call times out after 10 min) and poll. You MAY run autoplay games (see `/home/claude/prof/bench.sh` for
how to start one, and `tools/aitest/README.md`); do not run the GUI game, commit, push, or touch cmake/versions.cmake.

## Goal
The aitest reports only measure the economy. Add combat measurements so that the military play of the computer
players can be tuned too. All counters are per team, cumulative from the start of the game, written in every metrics
line (src/autoplay.cpp, the function that builds `line[...]`, ~line 730) and summarised in the report
(tools/aitest/aggregate.py).

## New metrics (names are the JSON keys)
- `kills`, `kills_value`: enemy units and buildings this team destroyed (count, and the sum of their build cost in
  material, the same cost the asset value uses; find how `asset_value` is computed in autoplay.cpp and use the same
  per-type value). A unit destroyed inside a transport counts for the team that destroyed the transport.
- `losses_value`: the value of the team's own units and buildings destroyed by enemies (the existing `casualties` is
  the count; keep it). Units destroyed by their own team (self-destruct, a building removed by the player/AI, a
  bulldozed building) do NOT count as kills or losses_value; find where a destruction knows its attacker.
- `damage_dealt`: hit points this team's attacks removed from enemy units (cumulative).
- `first_attack_turn`: the turn in which this team first damaged an enemy unit or building (0 = not yet).
- `first_hit_turn`: the turn in which this team was first damaged by an enemy (0 = not yet).
- `territory`: the number of map squares within the scan range of the team's buildings (stationary units; mines,
  turrets, factories, everything that does not move, connectors and roads excluded), each square counted once. Compute
  it at metrics time; it must be cheap (a bit map of the map size per team, a disc per building).

Where the attacks are resolved: find the code that applies attack damage to a unit (the attack/explosion code in
unitinfo.cpp or units_manager.cpp, look for where `hits` is reduced and where `UnitsManager_DestroyUnit` is called for a
unit whose hits reached 0) and record there: attacker team, target team, damage, and on a kill the target type(s).
Keep the counters in autoplay.cpp (a small API, e.g. `Autoplay_RecordDamage(attacker_team, target_team, damage)` and
`Autoplay_RecordKill(attacker_team, target_team, unit_type)`), they do nothing unless autoplay is on, and they are reset
when a game starts or is loaded. They need not be saved in save files (a loaded game counts from the load; say so in
the README).

## Report (tools/aitest/aggregate.py)
- Add the new keys to `FIELDS`; old result files do not have them, read them with `r.get(k, 0)` everywhere so that old
  results still aggregate.
- A new section "### Combat (mean ± sd)" after the growth tables with one table per metric for kills, kills_value,
  losses_value, damage_dealt, territory at the checkpoints, and a table of the mean first_attack_turn and
  first_hit_turn per label (games where it stayed 0 left out, with the share of team-games in which it happened).
- A value exchange ratio per label at the final checkpoint: sum of kills_value / sum of losses_value (∞ printed as "-").

## Docs
tools/aitest/README.md "What is measured": the new metrics, one line each. docs/plans/ROADMAP.md: row 68 stays as it
is (the reviewer moves it).

## Check
- The tests pass (`build/linux-x64-debug/test/max_tests`).
- A 4-team game of 100 turns (the bench script, relwithdebinfo) where the teams fight (check that kills > 0 for at least
  one team; if 100 turns has no fighting on a small map try `GREEN_3` with 150 turns, or 8 teams on LARGE_GREEN): print
  the final lines' new values. Run the same game twice: the new metrics are identical.
- Sum check at the end: the sum of all teams' kills equals the sum of the casualties caused by enemies (explain any
  difference, e.g. units held in transports).
- `python3 tools/aitest/aggregate.py` on that result and on an old results folder (`tools/aitest/results/*`, any one
  that exists) works.

## Report
Concisely: where you hooked the damage and kills, how territory is computed and its cost per metrics line (ms), the
check results (two runs identical, the sum check), anything different and why, `git diff --cached --stat`. Leave
everything staged, not committed.
