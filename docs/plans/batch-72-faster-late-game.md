# Batch: item 72, faster late game (computer turns)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md` first (CRLF files ONLY via
`/home/claude/crlfedit.py`: `import sys; sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path,
[(old, new), ...])`; check every touched file with `git ls-files --eol`; `git add`, `git clang-format`, `git add`, then
`git checkout -- assets/*.json`; undo any reflow clang-format makes in code you did not otherwise touch). Builds: debug
`build/linux-x64-debug` (tests) and `build/linux-x64-relwithdebinfo` (timing); build in the background (2 cores, a tool
call times out after 10 min) and poll. Do NOT run the GUI game, commit, push, or touch cmake/versions.cmake.

## The rule of this batch: same game, less time
Every change must leave the games exactly as they are: the autoplay metrics of a game must stay identical (all keys but
`wall_ms` and `turn_ms`). Check after EVERY part (see "Checks"); a part that changes the metrics is wrong, find out why
or drop it and say so.

## Profile (taken by the reviewer, relwithdebinfo, 8 turns from the 8-team save at turn 76, perf --call-graph dwarf)
Inclusive shares of the game's time:
- 22.9% `AiPlayer::GetThreatMap` (src/aiplayer.cpp ~809), of which 16% is `HeatMap::GetComplete` called from the loop
  near the end that marks the squares the enemy teams can see (`damage_potential_map[x][y] |= 0x8000`): for every enemy
  team (up to 7) for every square of the map (255x255) one out-of-line call, the loops run x outer / y inner.
- 18.9% `Builder_GetBuilderType` -> `GameRulesHandler::GetBuilderType` (src/gameruleshandler.cpp ~92) ->
  `Scripter::RunScript(m_interpreter, "return max_get_builder_type(...)", ...)`: the Lua chunk is parsed again on every
  call (lua_load/luaY_parser 7%), called from TaskCreateBuilding::AddUnit/Finish/Execute.
- ~5-8% settings lookups by string in hot paths: `Settings::GetNumericValue(const std::string&, ...)` builds a
  std::string from the literal and hashes it, e.g. `UnitInfo::Animate()` asks for "effects" for every unit every tick,
  `GetThreatMap` asks for "opponent" every call.
- 5.8% `TerrainDistanceField::ComputeDistanceToNearestTraversable` from `TaskUpdateTerrain::BeginTurn` (look at it last,
  only if the rest is done).
Re-profile yourself before and after (`perf` is at `/usr/lib/linux-tools/*/perf`; `perf record -F 150 --call-graph
dwarf,16384 -o FILE BINARY` with the environment of the run below; `perf report -i FILE --children --sort symbol --stdio
-g none`).

## Parts, in this order
1. **Threat map visibility.** In GetThreatMap, the "visible to an enemy team" marking: read the heat map buffers
   directly (an inline accessor or a raw row pointer, look at src/heatmap.hpp/.cpp for the layout) and loop in memory
   order. Then cache the union of the enemy teams' visibility per (player_team, kind: complete / stealth sea / stealth
   land): give HeatMap a change counter that every write to it increments (find all writers), and rebuild the union only
   when the counters of the teams in it changed (or the team set changed). The result must be bit for bit the same map.
2. **Builder type.** Cache `GameRulesHandler::GetBuilderType` per (team, unit_type) in the handler; clear the cache
   whenever the interpreter is created, re-initialised or a script is (re)loaded (find those places; new game, load,
   mission start). If the Lua function can depend on game state that changes during a game (read the script: find where
   `max_get_builder_type` is defined, assets or src), say so and cache only what is constant. Also look at whether
   `Scripter::RunScript` could keep the compiled chunk instead of parsing the text each time (a small cache of loaded
   chunks keyed by the script text); do it if it is simple and safe, it helps every script call.
3. **Settings lookups.** Add `Settings::GetNumericValue(std::string_view key, ...)` (and the other getters if cheap)
   with heterogeneous lookup (transparent hash and equal on the unordered_map) so a literal costs no allocation. Check
   which call sites resolve to the new overload. Do not add caches of setting values that the player can change during
   a game.
4. Only if parts 1-3 are done and checked: profile again and take the next largest item (e.g. TerrainDistanceField,
   or the threat map rebuild count: how often GetThreatMap misses its cache per turn, and why).

## Checks (after each part)
- Tests pass (`build/linux-x64-debug/test/max_tests`).
- Identical metrics, relwithdebinfo:
  - the save run: `cd /home/claude/run && env MAX_AUTOPLAY=/home/claude/prof/l7/game.json XDG_DATA_DIRS=/home/claude/run
    XDG_DATA_HOME=/home/claude/prof/l7/home SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=offscreen
    /home/claude/src/max/build/linux-x64-relwithdebinfo/max-port` (delete `/home/claude/prof/l7/out.jsonl` first)
    compared with `/home/claude/prof/l7base/out.jsonl` (the baseline; compare the JSON lines without wall_ms/turn_ms);
  - `/home/claude/prof/bench.sh BINARY ID 100` (4 teams, 100 turns) compared with `/home/claude/prof/b_base72_4/out.jsonl`
    and `/home/claude/prof/bench8.sh BINARY ID 100` (8 teams, LARGE_GREEN) compared with
    `/home/claude/prof/b_base72_8/out.jsonl`. The baseline times: 4 teams 26.4 s, 8 teams 148.5 s; the save run 16 s.
    Do not delete or overwrite the base folders (use new IDs).
- Note the times after each part.

## Report
Concisely, per part: what you changed and where, the identical-metrics result of each check, the times (4 teams, 8
teams, save run) after each part, the new profile top 10, anything you dropped and why, `git diff --cached --stat`.
Leave everything staged, not committed.
