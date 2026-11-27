# AI test games

Computer-only games that play without a screen and write metrics, for comparing AI configurations. One command makes the
games from a short spec, plays several of them at once and writes a report. Claude can then read the results folder
and analyse them.

## One-time setup (Windows with WSL)

The games run in WSL, where `localtest/` already has the original game files (`localtest/run/data`) and the assets.
WSL needs the same build tools you already use for `build/linux-x64-debug`. The first run builds
`build/linux-x64-release` itself, which takes a few minutes. Every run builds it again first (a build with nothing to do
takes a moment), so after you pull a new bundle you do not delete anything.

## Running

From a Windows command prompt in `D:\Games\max-dev`:

```
tools\aitest\aitest.bat run tools/aitest/specs/example.json
tools\aitest\aitest.bat report example
```

From a WSL shell in `/mnt/d/Games/max-dev`:

```
tools/aitest/aitest.sh run tools/aitest/specs/example.json [JOBS]
tools/aitest/aitest.sh report example
```

- `run` writes the experiment (`tools/aitest/experiments/NAME.json`) from the spec, plays the games and writes the
  report.
- `JOBS` is the number of games at once. It defaults to the number of cores less two.
- An interrupted run can simply be started again: finished games are skipped.
- Every game record has the AI version of the game (`AI_VERSION` in `src/ai_version.hpp`, raised in every commit that
  changes what the computer players do). A run plays a game again by itself when its result has another AI version (or
  none), and says how many; the reports leave out games that are not of the newest AI version in the folder, so you
  never have to delete old results.
- While a game runs, its working folder (settings, log, metrics) is on the Linux disk, in `~/.cache/max-aitest/NAME`
  (`AITEST_HOMES` sets another folder); the result is copied to `results/NAME` when the game ends. A game that fails
  leaves its partial metrics and logs in `results/NAME/crashes`, not as a result.
- Each game's metrics go to `tools/aitest/results/NAME/<game id>.jsonl`, and the summary to
  `tools/aitest/results/NAME/report.md` and `report.csv`.
- To have Claude analyse a run, say which `results/NAME` folder.

### One game

To play a single game of an experiment again, for example one that timed out, give the spec and the game's id (the
name of its file in `results/NAME` without `.jsonl`):

```
tools\aitest\aitest.bat game tools/aitest/specs/plan1/p1_a_noise.json p1_a_noise_green_3_s108_r0
```

It plays that game even when it has finished before, writes its results to the experiment's folder as a full run
would, and then shows whether it finished, its AI version and its slowest turns.

### Save and load round trip

```
python3 tools/aitest/roundtrip.py tools/aitest/specs/plan5/p5_g_same.json GAME_ID [--save-turn N] [--binary BIN]
```

Plays a game twice: A saves at the start of turn N (half the turns by default), where the game makes its turn start
save (after the economy and build progress of the turn, before the computer players begin it) and plays on, B loads that save as a
player does and plays the rest. It prints whether the state of every unit and team right after the load is the same as
when it was saved, and the first turn where B's records differ from A's. The game keys behind it: `save_turn` and
`save_file` (A), `player_load` (B: keeps the save's random numbers and statistics), `dump_turn` and `dump_file` (both:
the state of the units and teams at the start of that turn, as JSON). It also writes `result.json` (the state
differences, the first difference in play from the turn after the save, and the final asset values of A and B).

Many round trips at once: a spec with `"roundtrip": {"games": 40, "save_turn": 50}` (an ordinary spec otherwise) in a
plan folder is played by `tools/aitest/roundtrip_plan.py SPEC [JOBS] [--binary BIN]`, which `run_plan.sh` calls for
it after building. It plays `games` of the experiment's games (spread evenly) as round trips, skips pairs that already
have a result, and writes `results/NAME/roundtrip-report.md`: how many loaded games have a different state, and how
far the final assets of B are from A's (the games go apart after a load because the computer players build their tasks
again; the gap shows how much that matters).

### Crash sweep

```
python3 tools/aitest/make_sweep.py --games 300 --out tools/aitest/experiments/sweep.json
python3 tools/aitest/run.py tools/aitest/experiments/sweep.json --binary build/linux-x64-debug/max-port --jobs 2
```

Short games (40-120 turns) with random settings: 2-8 teams, any planet, start gold, resources, alien derelicts, turn
based or simultaneous, every victory type, random rules (sometimes Original game) and per team a preset or random AI
economy values. Played with a debug build the asserts are on; the failures are in `results/sweep/failures.jsonl`, and
`grep -h "Assertion failure" results/sweep/*.log` finds asserts that did not stop a game. A game that keeps running
without reaching a new turn is a hang: `gdb -p PID -batch -ex bt` shows where.

A spec with `"sweep": {"games": 1000, "seed": 61}` (and optionally `"timeout"`, the most seconds a game may take) makes
the same games through `make_experiment.py`, so a sweep can be part of a plan folder and runs with the release build
like the other experiments; the plan report counts its finished games and safety nets, the plan status its failures.

### A whole test plan

`run_plan.bat tools/aitest/specs/plan1` (Windows) or `tools/aitest/run_plan.sh tools/aitest/specs/plan1` (WSL) runs
every spec of a folder in turn and writes each report; see `docs/plans/ai-test-plan-1.md` for plan 1 and `docs/plans/ai-test-plan-2.md` for plan 2. When a plan ends or is stopped it prints a table of finished, failed and not yet played games
per experiment; `python3 tools/aitest/plan_status.py tools/aitest/specs/plan2` prints it at any time.
At the end the plan summary `results/<plan>-report.md` is written (`python3 tools/aitest/plan_report.py
tools/aitest/specs/plan5` writes it at any time): per experiment and arm the relative assets at the checkpoints, wins,
victory points and point leads, research, mines, factories, eco-spheres, kills and losses, the difference to the base
arm with standard errors, and how often the safety nets of the computer players acted (`offer_limit_units`,
`round_limit_turns` in the results). The results also hold `attacks_held_margin` and `attacks_held_gather`, the
cumulative number of attacks held back by the AI economy values Attack margin and Attack gathering per team.
`run_plan.sh PLAN [JOBS] [FILTER] [TIMEOUT]`: TIMEOUT (seconds) is the time every game of that run may take, over what the
specs say; JOBS 0 is the default, FILTER `all` runs every spec. `AITEST_TIMEOUT` does the same.
While games run, every 60 s a progress report lists each running game with its turn, the seconds it has spent in that
turn and in all, slowest first; a turn running 300 s or more is marked `STUCK?`. `AITEST_PROGRESS` sets the interval
(0 = off), `AITEST_STUCK` the mark (run.py: `--progress`, `--stuck`). The timeout of a
game is 3 x turns x `AITEST_SEC_PER_TURN` x teams / 4 seconds (default 1: 450 s for 4 teams and 900 s for 8 teams of
150 turns).

### How long it takes

Measured in the 2-core cloud container (1 game at a time):

| Game | Time |
|---|---|
| 4 teams, 112x112 map, 100 turns | 15-30 s |
| 8 teams, LARGE_GREEN, 100 turns | about 4 minutes |

On a PC with 12 cores, 10 games run at once.

## Writing a spec

Copy `specs/example.json` and change it:

```json
{
  "name": "speed1",
  "turns": 100,
  "maps": ["GREEN_3", "DESERT_6"],
  "seeds": [1, 2, 3],
  "teams": 4,
  "layout": "rotate",
  "game": {"opponent": "expert", "start_gold": 150, "raw_resource": 1, "fuel_resource": 1, "gold_resource": 1,
           "alien_derelicts": 0, "play_mode": "simultaneous", "victory_limit": 100},
  "arms": {
    "Original":  {"economy": {"preset": "Balanced", "ai_economy_build_speed": 1}},
    "Prefer x4": {"economy": {"preset": "Balanced", "ai_economy_build_speed": 4}}
  }
}
```

### Top-level keys

| Key | Meaning |
|---|---|
| `name` | The name of the experiment and of its results folder. |
| `turns` | Turns per game. With `load`, the turns played after the saved turn. |
| `maps` | Planet names (`GREEN_3`, `DESERT_6`, `SNOW_2` ...) or custom map files (`LARGE_GREEN.WRL`, from `localtest/run/data/maps`). |
| `seeds` | One set of games per seed. A seed fixes the resources and the start sites, and a game with the same seed and arms plays exactly the same every time. |
| `teams` | Teams per game, 2 to 8. |
| `layout` | `rotate` (default): every game has all arms, rotated through the team slots so that each arm starts from every slot. Use it to compare arms against each other. `versus_first`: the first arm is the base; every other arm plays one game per slot with base teams in all other slots. Use it to test one change against the base. |
| `variants` | Game settings that hold for the whole game, e.g. the rules: `{"today": {}, "original": {"rules": {"original_game": 1}}}` plays every game once per variant, with the variant's settings over those of `game`. The variant's name goes into the game id and after the arm name in the tag (`Balanced_original`). The plan report compares each variant with the first, game by game (same map, seed and slot order). |
| `repeat` | Plays every game this many times (ids ending in `_rep2`, `_rep3` ...). `same_result.py RESULTS_DIR` compares the copies turn by turn and names the first value that differs; the plan report counts only the first copy and says how many copies differ. |
| `sweep` | Instead of maps, seeds and arms: `{"games": N, "seed": S}` makes N games with random settings as `make_sweep.py` does (ids `NAME_0000` ...); `timeout` next to it caps the seconds of every game. |
| `random_ai` | Instead of arms: `{"games": 1000, "seed": 71, "share": 0.3, "research": true}` makes games whose teams start from Balanced and draw each AI economy value (and research weight) with the chance `share` at a level other than its default (`random_ai.py`). The maps and seeds cycle through `maps` and `seeds`. The map seed of every game is drawn too. The plan report lists the levels that did better than the default, and `results/NAME/random-ai-report.md` every value and level. `run_random_ai.sh [SHARE] [SEED] [JOBS] [GAMES]` (`run_random_ai.bat`) plays a new run with a new seed each time in its own folder `results/random_s<SHARE>_<SEED>/`, and `random_ai.py --all` sums up all runs (`results/random-ai-all.md`). |
| `roundtrip` | `{"games": N, "save_turn": T}`: the plan plays N of the experiment's games as save and load round trips (`roundtrip_plan.py`) instead of playing them once. |
| `load` | A save file (`.dta`) to start from instead of a new map. Its human teams become computer players, the arms apply to the teams of the save in order, and `maps` and the world settings are ignored. |

### Keys inside `game`

| Key | Values |
|---|---|
| `opponent` | `clueless`, `apprentice`, `average`, `expert`, `master`, `god` |
| `start_gold` | The start credits. |
| `raw_resource`, `fuel_resource`, `gold_resource` | 0 poor, 1 medium, 2 rich |
| `alien_derelicts` | 0 off |
| `play_mode` | `simultaneous` or `turn_based` |
| `victory_limit` | 100 keeps the computer players' end-of-game planning constant. Leave it at 100 unless that is what you test. |
| `rules` | Settings of the game rules, `{"setting": value}` (the keys of the Rules dialog in `src/settings.cpp`, e.g. `original_game`, `repair_upgrades`, `mining_spare_capacity`); an unknown key stops the game with an error. |
| `early_stop_lead`, `early_stop_turns` | End a game early once the leading team has `early_stop_lead` times the asset value of the next team for `early_stop_turns` turns in a row; 0 (the default) never stops early. |

### Arms

Each arm is the entry of one team:

- **`economy`:** a preset name (`Balanced`, `Expansion`, `Industry`, `Turtle`, `Large Map`, `Fortress`,
  `Early Economy`), or an object with `"preset"` and any values to override:

  | Value | Range |
  |---|---|
  | `ai_economy_surplus_raw` / `_fuel` / `_gold` | 0-50 |
  | `ai_economy_stockpile` | 0-200 |
  | `ai_economy_factory_divisor` | 2-10 |
  | `ai_economy_factory_turns` | 0-200 |
  | `ai_economy_first` | 0/1 |
  | `ai_economy_min_mines` | 0-40 |
  | `ai_economy_mine_turns` | 0-200 |
  | `ai_economy_max_mines` | 0-60 |
  | `ai_economy_surveyors` | 0-6 |
  | `ai_economy_survey_coordination` | 0/1 |
  | `ai_economy_defense_depth` | 1-4 |
  | `ai_economy_defense_orders` | 1-4 |
  | `ai_economy_builders` | 0-10 |
  | `ai_economy_first_factory` | 0-30 |
  | `ai_economy_mines_per_factory` | 0-4 |
  | `ai_economy_mine_cover` | 0/1 |
  | `ai_economy_material_priority` | 0/1 |
  | `ai_economy_survey_first` | 0/1 |
  | `ai_economy_early_defense` | 0-60 turns, steps of 10 |
  | `ai_economy_artillery` | 0/1 |
  | `ai_economy_radar_cover` | 0/1 |
  | `ai_economy_ecospheres_early` | 0/1 |
  | `ai_economy_ecosphere_ratio` | 0 by strategy, 2-15 eco-spheres per 10 factories |
  | `ai_economy_repair_giveup` | 0 off, 2-10 turns without progress in a repair shop |
  | `ai_economy_stealth_watch` | 0/1 |
  | `ai_economy_attack_margin` | 0 off, 125, 150 or 200 (percent of the required damage an attack needs projected) |
  | `ai_economy_attack_gather` | 0 off, 50, 75 or 100 (percent of the units of an attack near its leader before it moves on) |
  | `ai_economy_points_chase` | 0/1 |
  | `ai_economy_ecosphere_cover` | 0/1 |
  | `ai_economy_factory_spare` | 0 off, 6, 8, 10 or 15 (raw of spare mining capacity per extra factory) |
  | `ai_economy_build_speed` | 0 by strategy, 1 original, 2 x1 only, 3 by need, 4 prefer x4, 5 by surplus, 6 early rush, 7 military x4, 8 by spare mining |

- **`research`:** an object of AI research weights for this team only (the other teams keep the original weights):
  `ai_research_attack`, `_shots`, `_range`, `_armor`, `_hits`, `_speed`, `_scan` and `_cost`, each 0-300 in steps of 25
  (the `ai_research_` prefix may be left out). 100 is the original preference (cost 0), more favors the topic and 0
  never picks it. The values are written into the team's `config` line as `research`.
- **`strategy`:** 0 random, 1 defensive, 2 missiles, 3 air, 4 sea, 5 scout horde, 6 tank horde, 7 fast attack,
  8 combined arms, 9 espionage, 10 fortress.
- **`clan`:** 0-7. Leave it out for a random clan; clans give units different values, so fix it when comparing
  economies.
- **`switches`:** experiment switches of `src/autoplay.hpp`: `no_end_estimate`, `reserve`, `constructor_cap`,
  `idle_ok`, `storage_cap`, `survey_ring`, `mine_reach`, `factory_per_mines`, `heavy_plant`, `builder_stock`.
- **`loadout`:** start units, in the format of the loadout files.
- **`human`:** makes the team a human player that nobody plays (at most one per game, and it needs a `loadout`), to
  play the helpers that only a human team uses in a test game: auto survey, auto bulldozers, auto repair and auto
  upgrade, auto supply, auto scouting, work areas, Follow, the moves of auto units at the start and end of the turn and
  the checks for enemy fire. The team lands and buys its loadout like a computer player and becomes the human player
  when the first turn starts; it builds nothing and attacks nothing. At the start of each of its turns every unit of a
  kind below that is not on Auto yet is put on Auto (new and captured units too), and it ends its turn as the End Turn
  button does, once none of its units is moving, or after 1200 ticks (50 seconds of the game; this safety net is
  logged and counted in `auto_safety_end_turns`). The object is empty (`{}`) for everything, or holds:
  - `auto`: the kinds to put on Auto, a list of `survey`, `bulldozer`, `repair`, `upgrade`, `supply`, `scout` (the
    default is all of them; `upgrade` switches the rule Repair units upgrade on, which is off in a new game);
  - `areas` (default true): every second unit that is put on Auto gets a work area, a square of 33 x 33 squares around
    the landing site;
  - `follow` (default true): every tank follows another unit of the team (one that is not a tank first);
  - `wear` (default true): there is work for the helpers. Every fourth turn the next unit of the team loses half of its
    hit points and its ammunition, every fifth turn a small pile of debris appears near the landing site (nothing
    random, the random numbers of the game are not used).

  `loadouts/helpers.json` is a loadout for it (3 surveyors, 2 bulldozers, 2 repair units, 2 supply trucks, 2 scouts, an
  AWAC, 2 tanks and the free constructor and engineer; 178 of the 250 credits), `specs/helpers.json` and
  `specs/helpers_turn_based.json` play it against 3 computer players on four planets, with the computer players
  attacking it (`war`) and, with `ai_targeting` Balanced and the human bias at -1000, leaving it alone (`peace`). The
  log (`stdout.txt` of the game) has a line per helper and turn (`Autoplay helper: turn, unit, position, Auto modes,
  hit points, order, task`) to find units that stand idle while there is work.

The arm's name becomes part of the team's label in the report.

## What is measured

The metrics are one JSON line per team at the start of every turn and a final line per team. They include:

- asset value, mines and mining capacity;
- material, fuel and gold mined and stored;
- factories by type, units built, combat units and turrets;
- research, score, casualties and builders (idle and busy);
- whether the team was eliminated;
- combat, cumulative per team from the start of the game: `kills` (enemy units and buildings destroyed; a unit inside a
  destroyed transport counts for the team that destroyed the transport), `kills_value` (their build cost, the same
  value as in the asset value), `losses_value` (the value of the team's own units and buildings destroyed by enemies;
  `casualties` counts all losses, also self-inflicted ones), `damage_dealt` (hit points taken from enemy units and
  buildings), `first_attack_turn` and `first_hit_turn` (turn of the first damage dealt and received, 0 = not yet);
  the counters are not in save files, a game started from a save counts from the load;
- `territory`: the map squares within the scan range of the team's stationary units (connectors, roads, bridges,
  platforms and mines excluded), each square once;
- `mines_lost`, `builders_lost`: the team's mining stations and builders (constructors, engineers, surveyors)
  destroyed by enemies, to see how much raids cost;
- `auto_units`, `auto_idle`: the units of the team on any Auto mode, and of those the units without a task that wait for
  orders at the start of the turn (a unit that gave up and is put on Auto again at the start of its turn counts as
  idle); `auto_safety_end_turns`: the turns of the human team that the time limit ended (all 0 without a `human` team);
- `turn_ms`.

The report shows, per arm:

- the relative asset value (1.00 is the mean of the game);
- assets, capacity, mines, factories and units built at turns 25, 50, 75, 100 and at the end;
- survival;
- a combat section: kills, kills_value, losses_value, damage_dealt and territory at the checkpoints, the mean first
  attack and first hit turn (with the share of team-games in which it happened) and the value exchange ratio
  (kills_value / losses_value, "-" when nothing was lost);
- a head-to-head table: how often each arm ended with more assets than each other arm.

`aggregate.py` has more options, such as checkpoints, a base arm for paired differences and a world filter. See the
top of that file.
