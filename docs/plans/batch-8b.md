# Batch 8b: automated AI-only test games to tune and add AI economy presets

Written 2026-11-09 by the coordinating session for Sonnet. Roadmap item 8b. Goal: data from many computer-only games
that tells which AI economy values actually make a computer player stronger in which situation, and from it a small set
of tuned presets (the 4 provisional ones plus up to 3 new ones). Sonnet builds the test tooling (Part A), runs the
experiments (Part B) and writes a results report with a proposed preset table (Part C). Sonnet does NOT change the
preset values in `src/aieconomy.cpp`; the coordinating session reviews the report and applies the table.

## Ground rules (from DEV-NOTES.md)
- Repo `/home/claude/src/max`, branch `feature/eight-teams`. Do NOT commit or push. Never stage or touch
  `cmake/versions.cmake`. Leave the code changes staged at the end.
- Line endings: `git ls-files --eol <file>` first. CRLF files: edit ONLY with `python3 -c "import sys;
  sys.path.insert(0,'/home/claude'); from crlfedit import edit; edit(path, [(old, new)])"` (patterns with `\n`, each
  `old` must match once). LF files: normal Edit tool. New files LF, added to `src/CMakeLists.txt`.
- Long commands in the background (`nohup ... &`, then poll with `sleep`); a foreground command over ~9 minutes is
  killed. 2 CPU cores: at most 2 games at a time.
- Allowed build warnings: 2x `-Wformat-overflow` game_manager.cpp, `-Wformat-truncation` reportstats.cpp,
  `-Wsign-compare` taskabstractsearch.cpp:105 and resource_allocator.cpp:207. Unit tests
  `build/linux-x64-debug/test/max_tests` (66, 1 skipped) must still pass on the final code.
- Game data for running the game: `/home/claude/run/data` (original files), `/home/claude/run/max-port` (assets:
  copy `assets/*.json` there after changing them). Look at `/home/claude/run/startn.sh` for the environment a game
  needs (`XDG_DATA_DIRS`, `XDG_DATA_HOME` = a home folder per instance, `SDL_AUDIODRIVER=dummy`, `DISPLAY` of an
  Xvfb). Give every test game its own home folder (never `/home/claude/run/home`).
- Background on the economy values: README.md "AI economy" and "AI economy presets", `src/aieconomy.cpp` (value table
  `AiEconomy_ValueInfos`, presets `AiEconomy_Presets`), per-team settings in `src/aiteams.hpp` (sections `AI_TEAM_<n>`,
  keys `team<n>_ai_economy_*`, `team<n>_ai_economy_custom`), `AiEconomy_SetSettingsTeamConfigs`.

## Part A: tooling

### A1 Autoplay mode (new `src/autoplay.cpp/.hpp`, LF)
A development switch, off unless the environment variable `MAX_AUTOPLAY` names a JSON file. Normal games must not
change at all (check every new branch is behind `Autoplay_IsOn()`). The file:

```json
{
  "world": "GREEN_3",            // an original world key, or a custom map file name such as "LARGE_GREEN.WRL"
  "seed": 12345,                 // the game's random seed (Remote_RngSeed / Randomizer)
  "turns": 100,                  // stop after this many turns
  "play_mode": "simultaneous",   // or "turn_based"
  "opponent": "expert",          // AI difficulty for all computer players
  "start_gold": 150, "raw_resource": 1, "fuel_resource": 1, "gold_resource": 1, "alien_derelicts": 0,
  "teams": [                     // 2 to 8 entries, team 1 first; every team is a computer player
    {"economy": "Balanced"},     // a preset name (AiEconomy_GetPresetName, English), or
    {"economy": {"ai_economy_min_mines": 4, "ai_economy_surveyors": 2}}  // values over Balanced
  ],
  "output": "/path/run.jsonl"    // metrics, one JSON object per line
}
```

- At start (after the resources are loaded, before the main menu) apply the settings (world, game options, team
  types: every listed team TEAM_TYPE_COMPUTER, the rest NONE; per-team economy configs through the AI_TEAM settings
  so that the normal game start reads them), set the seed, and start a new custom game the way the custom game menu
  does after Done, without any menu, purchase screen or landing site selection (computer players buy and land on their
  own). Find the menu code path (menu.cpp custom game, `GameManager_GameLoop`) and reuse it.
- A game with no human player: check every use of `GameManager_DemoMode` and `GameManager_HumanPlayerCount` in
  game_manager.cpp / menu.cpp; demo games are the existing all-computer case (they stop after `demo_turns`, at most 5).
  Autoplay needs their "no human" behaviour without the turn limit, no dialogs that wait for input (end-of-game
  screen, mission messages, "turn ends" messages, the Files/desync dialogs), and the map can stay where it is.
- No autosaves, no settings written to disk at exit (the user's settings must never be touched; each run has its own
  home anyway).
- Stop: after `turns` turns, or when one team is left, write the final records and exit the process with code 0.
  Any crash or hang must end the process (the runner has a timeout).
- Speed: rendering is not needed. Try, in this order, and keep what works and is fastest: effects/animations off
  through the settings (`effects` 0, fast movement on, no scrolling/zoom animations), skipping `GameManager_RenderMap`
  in autoplay, `SDL_VIDEODRIVER=offscreen` (or dummy) instead of Xvfb. Report the seconds per turn for 4 teams on a
  112x112 map at turn 10 and turn 80.

### A2 Metrics (written by autoplay only)
At the start of every turn (the place where `GameManager_SaveAtTurnStart` runs is fine) one line per team that is
still in the game, and a last line per team at the end:
`{"turn", "team", "label", "eliminated", "mines", "capacity_raw", "capacity_fuel", "capacity_gold" (sum of the
raw/fuel/gold mining of its mining stations), "stored_raw", "stored_fuel", "stored_gold" (complexes), "factories"
(per factory type), "buildings", "units_mobile", "units_combat" (units with an attack), "surveyors", "asset_value"
(sum of the build cost in material of every live unit and building of the team, from its current unit values),
"units_built", "buildings_built", "casualties" (sum), "team_points", "research_levels" (sum of the research levels),
"gold_upgrades" (stats_gold_spent_on_upgrades)}` — `label` is the team's entry of the config ("Balanced", or a short
text of the custom values). Ints only, so that the aggregation is simple.

### A3 Release build
Configure and build `linux-x64-release` (or `relwithdebinfo` if release has problems) in its own build dir for the
test runs; the debug build stays as it is for the unit tests.

### A4 Runner and aggregation (`tools/aitest/`, Python 3, LF, no third-party packages)
- `run.py`: takes an experiment file (JSON list of game configs), runs them two at a time with a fresh home folder
  each (copy only what the game needs: an empty home works with XDG_DATA_DIRS pointing at `/home/claude/run`), a
  timeout per game (e.g. 3x the measured time for its turns), skips configs whose output file already has a final
  record (so it can be restarted), logs failures (exit code, last log lines from the home's stdout.txt) and goes on.
- `aggregate.py`: reads the JSONL files of an experiment and writes a CSV (one row per game, team and checkpoint turn
  25/50/75/100/final) and a markdown summary per label: mean and spread of asset_value, capacity (raw+fuel+gold), mines,
  factories, units_built at the checkpoints, survival rate, rank by asset_value at the end, and a head-to-head table.

### A5 Checks before the experiments
- 2 teams, 10 turns: runs, writes metrics, exits.
- The same config twice: are the metrics identical? (Report it; not required to be. If not, note what differs; the
  experiments then need more seeds.)
- An 8-team game on LARGE_GREEN.WRL for 20 turns runs within the timeout.
- A normal game (no `MAX_AUTOPLAY`) still starts from the menu as before (harness screenshot), and the unit tests pass.

## Part B: experiments (budget: at most about 10 hours of game time; measure first, then scale the seeds)

Maps: two original 112x112 worlds with a lot of land (pick from GREEN_*/DESERT_* by looking at them; avoid islands),
and `LARGE_GREEN.WRL` (custom, larger) for the large-map runs. Default resources (raw/fuel/gold Medium unless the
experiment says otherwise), start gold 150, expert, simultaneous moves, alien derelicts off, 100 turns.

- **B1 Baseline noise:** 4 teams all Balanced, 2 maps x 3 seeds. Tells how much two equal players differ by position
  and seed; later differences smaller than this are not results.
- **B2 Presets head-to-head (4 teams):** every game has Balanced and three of the other four presets; rotate which
  presets play and which team slot (landing order) each has, so that every preset meets every other one and plays
  from every slot. 2 maps x enough games for that x 2 seeds.
- **B3 Big games:** 8 teams on one 112 map and on LARGE_GREEN: the five presets plus Balanced on the remaining slots,
  2 seeds each. Large Map is expected to do well only on the large map.
- **B4 One value at a time (2 teams: the variant against Balanced, slots swapped in the second game of each pair):**
  for the value that defines each preset, on the 112 maps (Large Map on LARGE_GREEN):
  Expansion `min_mines` {2,4,6} and `surveyors` {2,3}; Industry `factory_divisor` {2,3} with `factory_turns` {30,40,60};
  Turtle `stockpile` {120,150,180} and `max_mines` {10,12,16}; Large Map `min_mines` {4,6,8} and `surveyors` {2,3,4};
  surplus raw/fuel {0/0, 2/1, 4/2} with Balanced otherwise. Skip a sweep when B2 already shows the preset has no effect.
- **B5 Resources:** Balanced, Expansion and Industry, 4 teams, on Poor and on Rich resources, 1 seed each.

## Part C: report `docs/plans/8b-results.md`
- The tooling (how to run it, seconds per turn, what is and is not deterministic).
- Per experiment: the configs, the aggregated tables, failures/timeouts.
- Findings per value: which values change what (capacity, assets, survival) and by how much compared with the B1 noise.
- **Proposed preset table** in the format of the README table, for the existing presets (keep the names, Balanced stays
  the original game) and up to 3 new presets with names, one-line descriptions and the reason from the data (for
  example a preset for small crowded maps, one for many opponents, one for rich resources), plus, if the data support
  it, a rule for an "Auto" choice by map size and number of teams. Values must stay inside the ranges of
  `AiEconomy_ValueInfos` and on their steps.
- Keep the raw JSONL and the CSVs under `tools/aitest/results/` (not staged; the report names the files).

## Report back
Concise: the autoplay changes (files, how a normal game is guaranteed unchanged), speed per turn, the check results of
A5, how many games ran and failed, the proposed preset table with a short justification per preset, unit tests on the
final code, build warnings, `git diff --cached --stat`. Leave everything staged, nothing committed.
