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
- Test games never open the sound device (`Autoplay_IsOn()` in `src/sound_manager.cpp`), so they need no sound settings.
- Each game's metrics go to `tools/aitest/results/NAME/<game id>.jsonl`, and the summary to
  `tools/aitest/results/NAME/report.md` and `report.csv`.
- To have Claude analyse a run, say which `results/NAME` folder.

### Extracts of old runs

A finished run folder takes 1-1.2 MB a game. `extract_runs.py RUN_DIR [...] --verify 20` writes
`results/extracts/NAME.jsonl.gz` with what the reports and the searches read (the config lines, the metrics lines at turns
25, 50, 75, 100, 150, 200, 250 and 300, the final lines, the game settings and the small files of the folder, about 1% of
the size), checks 20 games of each run against the originals, and the folder can then be deleted. `evolve.py`
(`from_random_runs`) and `random_ai.py` read a deleted random run from its extract.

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
the state of the units and teams at the start of that turn, as JSON; `status` of a unit is on sentry, powered, build
stopped and build starved). It also writes `result.json` (the state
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

### Genetic search of AI weights

```
tools/aitest/run_evolve.sh [SPEC] [GENERATIONS] [JOBS]          (WSL, in the repository)
tools\aitest\run_evolve.bat [SPEC] [GENERATIONS] [JOBS]         (Windows)
python3 tools/aitest/evolve.py SPEC.json [--generations N] [--jobs J] [--binary BIN] [--name NAME] [--resume] [...]
```

Rounds (generations) of computer-only games in which the teams play with candidate sets of AI economy values, AI
research weights and optionally the strategy. Every candidate is scored by win rate, victory points and final assets;
the best share become the parents of the next round (some of them unchanged, the others as the base of children made by
crossover and mutation), and so on: weights that win more often than the defaults. `run_evolve` builds the release game
first (like the plans do), then runs `evolve.py` with it; with no SPEC it uses `specs/evolve/default.json` (maps
GREEN_3, DESERT_6, SNOW_2, CRATER_3, expert opponent, 4 players of which one is Balanced, 150 turns, 150 credits,
resources 1, 24 candidates x 16 games per round, 10 rounds). A round of 24 x 16 games with 3 candidates and 1 Balanced
team per game is about 128 games; the start of every round prints the estimated time (games x the mean game time of the
last round, 25 s when unknown, / jobs). `specs/evolve/start2.json` is the second real search: it starts from the best
candidates of the finished `start1`, ranks by the shrunk fitness, lets points and assets count the same (`win_by` combined) and runs until it is stable
(`tools\aitest\run_evolve.bat tools/aitest/specs/evolve/v2_gauntlet_max.json`, GENERATIONS 0 = the spec's).

The search is kept in `results/evolve/NAME/` (NAME: `--name`, else the spec's `name`, else the spec's file name):
`state.json` (candidates, their results, options and seed), `gen_NNN/` (`experiment.json`, the games' results and
`report.md` of every round), `failures/`, `best.json`, `confirm.json`, `ablation.json` and `history.csv`. A search that is stopped
(Ctrl+C, a closed window, a restart) goes on in the round where it stopped when started again with the same name
(finished games are not played again; `--resume` insists that the state exists); it uses the options it started with,
only `--generations` (and `--until-stable`) can be changed to go on after the last round. A search started before the
newer options existed keeps its old behaviour (ranking by the mean, no stopping rule, no jumps). Use another `--name` for a new search. Stop it with
Ctrl+C or a normal kill: its games are stopped with it.

**Options** (the spec; keys starting with `_` are notes; the command line wins over the spec):

| Option | Meaning |
|---|---|
| `start` | The starting weight sets, a list (default `["Balanced"]`): a preset name (`"Expansion"`; a research preset such as `"Firepower"` sets the research weights), an object `{"economy": {...}, "research": {...}, "strategy": N}` (keys with or without the `ai_economy_` / `ai_research_` prefix; `economy` may be a preset name or hold `"preset"`), the path of a JSON file of that kind (the `best.json` of an earlier search), `{"from_random_runs": {"top": 20, "dirs": "all"}}`: the best teams (by the fitness below) of earlier random AI runs, read with the actual values of their `config` records (`dirs` is `"all"` (`results/random_*` and `results/p7_a_random_ai`) or a folder or list of folders; runs of any AI version may be used for seeding, the values a version lacks stay at Balanced, the search says which versions it read, and a team needs at least its game's final record), or `{"from_search": {"name": "start1", "top": 8}}`: the top candidates of an earlier search (its folder in `results/evolve/`, or `{"path": ".../state.json"}`) by this search's ranking key, with at least the games a round of that search planned; their weights only, the results are not carried over (another AI version may play differently), so a search of any AI version can seed a new one; the round 1 report names the source. The first round plays the start sets and children of them until the population is full. |
| `mutation` | `chance` (0-1, default 0.05) that a value changes; `min_changes` / `max_changes` (1 / 5): the number of changed values per child is drawn with the chance and kept within them; `jump` (0-1, default 0.3): a changed range value jumps with this chance to a random other level of its level list (the grid the random AI runs used, so a value at 0 can reach 12 or 25, not only 1); `step` (percent, default 25): otherwise a changed number moves up or down by that share of its current value, at least one step of its range, rounded to its step and kept in its range. Switches (0/1) flip; list values (Build speed, Attack margin, Attack gathering, Factory spare, eco-sphere ratio, the strategy) move one level up or down; a value at 0 that means off moves to its first non-zero level. `values`: optional list of the keys to search (default all economy and research values); the others stay at the start set's values. |
| `crossover` | Share of children made from two parents (each searched value from either parent, uniform) before the mutation (default 0.5). |
| `players` | AI teams per game: a number or `[min, max]`, drawn per game (default 4). |
| `population`, `games_per_candidate`, `generations` | Candidates per round (24), games each candidate plays per round (16; 12 was noisy), rounds (10; with `until_stable` the cap, default 100). |
| `rank_by`, `lower_k` | `"shrunk"` (default for new searches), `"lower"` or `"mean"`: what ranks the candidates (parents, elites, `best.json`, `confirm.json`). `shrunk` is the empirical Bayes estimate: the fitness pulled towards the mean of all candidates, the more the fewer games a candidate has (grand + (fitness - grand) x tau² / (tau² + sigma² / games)), so a candidate with few games cannot lead by luck and a good new one is not held back. `lower` is the fitness - `lower_k` (1.0) x SE; a candidate with fewer than 2 games gets the typical SE. The reports show the mean, the lower edge and the shrunk fitness. |
| `win_by` | `"points"` (default): the team with the most victory points wins a game; `"combined"`: the highest relative points + relative assets wins, so points and assets count the same in the win too. |
| `until_stable`, `min_improvement` | `until_stable` N rounds (default 0 = off, then `generations` rounds): the search goes on until the best candidate's key (among candidates with at least the planned games) has not improved by more than `min_improvement` (0.02) for N rounds in a row, or `generations` is reached. It prints the reason and writes it to `state.json` and the last `report.md`. |
| `stable_by` | What `until_stable` watches: `yardstick` (default for new searches) the best margin over the Balanced teams of the same games (relative assets + relative points, less one SE, among candidates with at least the planned games), or `key` the best ranking key. The fitness is relative to the other teams of the game, which get stronger every round, so the best fitness stays flat even when the candidates improve (start2 stopped after 11 rounds that way); the margin over Balanced is a fixed yardstick. A search started before this keeps `key` unless `--stable-by yardstick` is given. |
| `game` | `turns`, `start_gold`, `raw_resource`, `fuel_resource`, `gold_resource`, `alien_derelicts`, `maps`, `opponent` (expert), `play_mode` (simultaneous), `timeout` (6 x turns, at least 900 s): each a fixed value, a range `[min, max]` of two numbers, a list to draw from, or `{"choice": [a, b]}`, drawn per game. The victory type is duration with a limit above the turns (300, or turns + 100 over 200 turns); `victory_type`, `victory_limit` and `rules` can be set. |
| `repeats` | How many times the same game setup (candidates, players, settings) is played with other seeds (default 1). |
| `yardstick` | Balanced teams in every game (default 1): the fixed reference. Without it candidates only beat each other and can drift away from what beats the game's AI. The report shows each candidate's result against the Balanced teams of its games. |
| `top`, `elite` | The share of the population kept as parents (0.25; a number above 1 is a count) and how many of them go into the next round unchanged and are played again (default all parents). |
| `fitness` | `{"win": 1, "points": 1, "assets": 1}`, the weights (see below). |
| `strategy_gene` | `true`: the strategy (0 random, 1-10) is one of the weights and mutates like a list value; `false` (default): it stays random, fixed by the game seed. |
| `seed` | The search's own random seed (default: drawn, printed and kept in the state). |

The command line has `--population`, `--games-per-candidate`, `--generations`, `--top`, `--elite`, `--mutation-chance`,
`--min-changes`, `--max-changes`, `--step`, `--jump`, `--crossover`, `--players N|MIN-MAX`, `--repeats`, `--yardstick`, `--turns`,
`--maps A,B`, `--strategy-gene`, `--seed`, `--rank-by lower|mean`, `--lower-k`, `--until-stable N`, `--min-improvement`,
`--confirm` (with `--confirm-seeds`, `--confirm-turns`) and `--ablation NAME` (no spec needed).

**Fitness and selection.** Per game and team: `win` is 1 for the team with the most victory points at the end (ties broken
by the asset value; a tie that remains shares the win), else 0; `points` is the team's points divided by the mean points
of the game's teams (1.0 when nobody has points); `assets` is its asset value divided by the mean asset value of the game.
A candidate's fitness is the weighted sum of its means over ALL games it played, in any round (the results are kept per
candidate id, so a parent that is played again adds games, and a candidate that was lucky once does not stay on top),
with the standard error of the per-game sum. Candidates are ranked by `rank_by` (the shrunk fitness by default, or the lower edge fitness - `lower_k` x SE, or
the mean); one with fewer than half of the games a round plans (`games_per_candidate` x `repeats`) is ranked last. The best `top` share are the parents; the first `elite`
of them are played again unchanged, the rest of the population are children, each made from a parent or (with the
`crossover` share) from two parents, then mutated.

**A round.** Every candidate gets `games_per_candidate` x `repeats` slots, spread over games of `players` teams with
`yardstick` Balanced teams each; the candidates are mixed at random so that they meet different opponents, the order of
the games is shuffled, the game settings are drawn from the ranges and the game seeds from the search seed. The team
entries carry the candidate id (`g03_c07`: round 3, candidate 7) as their `tag`. The round is played with `run.py`
(`gen_NNN/experiment.json`). **Failed games** (crash, timeout, out of memory) are left out of the fitness and kept:
`failures/GAME_ID/` has `entry.json` (the game's exact experiment entry as a list, `run.py entry.json --out DIR --binary BIN`
plays it again), `failure.json` (the reason, seconds, the tails of the console and the game log) and `crashes/` (the
partial metrics and logs). A stopped search does not play its failed games again.

**Outputs.** `gen_NNN/report.md`: the ranking (id, parents, the values that differ from Balanced, games, win rate, mean
points, mean assets, fitness +- SE, lower edge, result against Balanced), the failures, the timing and why the search
stopped. **vs Balanced** is the mean difference, over the candidate's games, between its relative assets (and relative
points) and the mean of the Balanced teams' in the same game (0 = as good as Balanced), and the share of games in which it
was ahead of every Balanced team (a ratio of assets exploded when a Balanced team was nearly wiped out). `best.json`: the best
candidate so far with enough games (a full round if any has, else half), as `{"economy": {...}, "research": {...},
"strategy": N, "stats": {...}}` with full `ai_economy_` / `ai_research_` keys: a start set of another search and an arm of
a spec. `confirm.json`: a ready `versus_first` spec (the best 3 against Balanced on 4 maps the search did not use, 12
seeds, 150 turns): play it with `aitest.sh run` to confirm the result before it becomes a preset, or start the search
again with `--confirm`: when the search ends it makes the experiment, plays it with `run.py` (same binary and jobs) and
writes its plan report to `confirm_report.md` (`--confirm-seeds` / `--confirm-turns` shorten it for a check).
`ablation.json` (written when the search ends, or `evolve.py --ablation NAME`): a `versus_first` spec whose base arm
`best` is the best candidate and whose other arms `back_VALUE` are the best candidate with ONE changed value put back to
Balanced (an arm per changed value), 4 teams, the first 4 of the search's maps, 6 seeds; `make_experiment.py` is run on it to check it
and the game count (arms x maps x seeds x 4 slots) is printed; play it with `aitest.sh run`. In its report an arm clearly
below the base in "vs base" is a value that carries the result, an arm around 0 a value that only came along.
`history.csv`: a line per candidate and round, for charts.

### A whole test plan

`run_plan.bat tools/aitest/specs/plan1` (Windows) or `tools/aitest/run_plan.sh tools/aitest/specs/plan1` (WSL) runs
every spec of a folder in turn and writes each report. The plans themselves are not in the repository. When a plan ends or is stopped it prints a table of finished, failed and not yet played games
per experiment; `python3 tools/aitest/plan_status.py tools/aitest/specs/plan2` prints it at any time.
At the end the plan summary `results/<plan>-report.md` is written (`python3 tools/aitest/plan_report.py
tools/aitest/specs/plan5` writes it at any time): per experiment and arm the relative assets at the checkpoints, wins,
victory points and point leads, research, mines, factories, eco-spheres, kills and losses, the difference to the base
arm with standard errors, and how often the safety nets of the computer players acted (`offer_limit_units`,
`round_limit_turns` in the results). The results also hold `attacks_held_margin` and `attacks_held_gather`, the
cumulative number of attacks held back by the AI economy values Attack margin and Attack gathering per team.
Strategy by map kind (item 193): `python3 tools/aitest/strategy_by_map.py RESULTS_FOLDER... [--maps DIR] [--out FILE]`
gives, per game variant, each strategy's points share, asset share and wins on continent, mixed and island maps (the
map kind of src/aiautostrategy.cpp, read from the map files), by the strategy each team actually played (from the game
logs). Test plan 8 (`specs/plan8`) is made for it: p8_a every strategy against three Auto teams, p8_b the Auto choice
against the original one (`smart_strategy` 2), each on all 24 maps with standard, rich and poor variants.
`run_plan.sh PLAN [JOBS] [FILTER] [TIMEOUT]`: TIMEOUT (seconds) is the time every game of that run may take, over what the
specs say; JOBS 0 is the default, FILTER `all` runs every spec. `AITEST_TIMEOUT` does the same.
The specs of a plan are played as one pool: the next spec starts while the last games of the one before still run, and each
report is written when the last game of its spec ends (`results/<plan>-done.txt`, `results/<plan>-status.log`). Round trip
specs are played after the pool, one by one.
From `/mnt/...` the runs first copy `localtest/run` to the Linux disk (`~/.cache/max-aitest-run`, changed files only) and the games read
it from there, which starts a game in about 1 instead of 5 seconds; `AITEST_RUN_ROOT` sets a folder of your own.
While games run, the console shows a line when a game ends (`done`) or fails (`FAILED`) and a status block: the games
expected, done, running, failed and waiting, then each running game with its turn, the seconds it has spent in that
turn and in all, slowest first; a turn running 300 s or more is marked `STUCK?` (`AITEST_STUCK`, `--stuck`). In a
terminal (also the WSL console and the Windows Terminal) the block stays at the bottom and is redrawn in place every 30
s (`AITEST_REFRESH`, `--refresh`); when the output goes to a pipe or a file the block is printed as plain lines every
300 s (`AITEST_PROGRESS`, `--progress`, 0 = off). `AITEST_TTY=1` forces the in-place block (evolve.py sets it when it
writes to a terminal), `AITEST_TTY=0` switches it off. Every line, and the block every 300 s, also goes with the time to
a plain log for `tail -f`: `status.log` of the training (the folder above `gen_NNN`, with `state.json`) for
`train_commander.py` and `evolve.py`, `DIR/status.log` for other runs, or the file `AITEST_STATUS_LOG` names
(`tools/aitest/status.py`). Each `done` line gives the turns the game played (`230 of 230 turns`) and, like the second
line of the block, the time left and the finish time of the run, estimated from the seconds per weighted game turn of
the games that finished (not added to `FAILED` lines). Under `run_plan.sh` that is the whole pool. Under `train_commander.py` and
`evolve.py` it also shows the whole training or search (the mean time of the last 5 generations or rounds times those
left; before the first one finished, that many runs as long as this one; a search with `until_stable` counts up to its
cap). They print the same estimate after each generation or round. A parent script passes it with
`AITEST_AFTER_SECONDS`, `AITEST_AFTER_RUNS`, or `AITEST_AFTER_TURNS`, and `AITEST_AFTER_LABEL`. The timeout of a
game is 3 x turns x `AITEST_SEC_PER_TURN` x teams / 4 seconds (default 1: 450 s for 4 teams and 900 s for 8 teams of
150 turns).

For `versus_first` plans the summary has a table "Paired with Auto": what each arm does better than Auto, against Auto
teams in the same game, or against a style in the game with the same map, seed and slot. "Where it helps" splits that by
opponent, map kind (as the game measured it, from the logs), resources and starting gold, and "All experiments together"
pools the plan. Standard errors are clustered by map and seed: the four slots and the variants of one map and seed are
not independent, so more seeds say more than more variants. About 1 in 20 values passes z = 2 by chance alone, so trust
a single split only when it is large or comes back on new seeds. "alive" is the share of games in which the team is not
eliminated at the end. `"reference": "ARM"` in a spec compares with that arm instead of Auto; only experiments with the
same reference are pooled. `--ai-version N` reads the results of an older version.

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

### How many turns

**New test plans play at most 200 turns** (David, 2026-12-24), unless there is a real need for 250; the write-up of the plan
then names it (for example a change that only pays off after turn 200). In Plans 28 to 30 the games read at turn 200 found
every clear result of turn 250 in about a third of the time; differences are smaller
there, so spend part of the saved time on more seeds. Specs that have been played keep their turns.

### Top-level keys

| Key | Meaning |
|---|---|
| `name` | The name of the experiment and of its results folder. |
| `turns` | Turns per game. With `load`, the turns played after the saved turn. New test plans use at most 200 (see "How many turns"). |
| `maps` | Planet names (`GREEN_3`, `DESERT_6`, `SNOW_2` ...) or custom map files (`LARGE_GREEN.WRL`, from `localtest/run/data/maps`). |
| `seeds` | One set of games per seed. A seed fixes the resources and the start sites, and a game with the same seed and arms plays exactly the same every time. |
| `teams` | Teams per game, 2 to 8. |
| `layout` | `rotate` (default): every game has all arms, rotated through the team slots so that each arm starts from every slot. Use it to compare arms against each other. `versus_first`: the first arm is the base; every other arm plays one game per slot with base teams in all other slots. Use it to test one change against the base. |
| `variants` | Game settings that hold for the whole game, e.g. the rules: `{"today": {}, "original": {"rules": {"original_game": 1}}}` plays every game once per variant, with the variant's settings over those of `game`. The variant's name goes into the game id and after the arm name in the tag (`Balanced_original`). The plan report compares each variant with the first, game by game (same map, seed and slot order). A variant may have its own `seeds` instead of those of the spec: more seeds for the same number of games, for comparing arms within each variant (the variants are then not compared game by game). |
| `repeat` | Plays every game this many times (ids ending in `_rep2`, `_rep3` ...). `same_result.py RESULTS_DIR` compares the copies turn by turn and names the first value that differs; the plan report counts only the first copy and says how many copies differ. |
| `sweep` | Instead of maps, seeds and arms: `{"games": N, "seed": S}` makes N games with random settings as `make_sweep.py` does (ids `NAME_0000` ...); `timeout` next to it caps the seconds of every game. |
| `random_ai` | Instead of arms: `{"games": 1000, "seed": 71, "share": 0.3, "research": true}` makes games whose teams start from Balanced and draw each AI economy value (and research weight) with the chance `share` at a level other than its default (`random_ai.py`). The maps and seeds cycle through `maps` and `seeds`. The map seed of every game is drawn too. The plan report lists the levels that did better than the default, and `results/NAME/random-ai-report.md` every value and level. `run_random_ai.sh [SHARE] [SEED] [JOBS] [GAMES]` (`run_random_ai.bat`) plays a new run with a new seed each time in its own folder `results/random_s<SHARE>_<SEED>/`, and `random_ai.py --all` sums up all runs (`results/random-ai-all.md`). |
| `random_ai` with `settings` | A screening (`screening.py`, example `specs/plan27`): `{"setups": 128, "seed": 2701, "share": 0.4, "base": {...}, "variants": {...}, "settings": {"switches.army_plants": [0, 1], "economy.factory_spare": [6, 0, 10], "phases": ["profile", false]}}`. Every team is the `base` team entry with a random mix: each setting has, with the chance `share`, one of its other levels instead of the first (which must be what the base plays with). Each setup is played once per seat with the mixes rotated, so `setups` x `teams` games. The plan report reads all screenings of a plan together: the effect of every level, per half and over all, and pairs. |
| `roundtrip` | `{"games": N, "save_turn": T}`: the plan plays N of the experiment's games as save and load round trips (`roundtrip_plan.py`) instead of playing them once. |
| `saves` | Several save files: `[{"name": "b2", "file": "save12.dta", "turns": 40}, ...]` plays every arm from every save, seed and mode; all computer teams of a save play the arm. With it: `saves_dir` (the folder of the files, or the environment variable `AITEST_SAVES`), `map_files` (the save's map when it is not one of the original planets; copied to every game), `target` (the team the arms play against, 0 = red) and `modes` (`{"still": {"human": {"auto": []}}, "played": {}}`: nobody or a computer player plays the target). `saves_report.py SPEC` compares the arms by the damage done to the target; `plan_report.py` includes it. Example: `specs/plan24`. |
| `load` | A save file (`.dta`) to start from instead of a new map. Its human teams become computer players, the arms apply to the teams of the save in order, and `maps` and the world settings are ignored. |
| `duel` | With `load`: `{"from": 0, "to": 1, "army": 2}` makes a game of 1 against 1 out of the save. Team `from` keeps its base, team `to` gets the same base turned by 180 degrees in the opposite corner, the other teams are removed, and both get the army of the team `army` (leave it out for none). With `save_turn` -1 the result is saved at once to `save_file`; `make_duel.py` does this for the list in `duels.json`. |

### Keys inside `game`

| Key | Values |
|---|---|
| `opponent` | `clueless`, `apprentice`, `average`, `expert`, `master`, `god`: the level of the game (what every team without an `opponent` of its own plays at) |
| `cheating` | read and ignored: computer cheating was removed in the klei1984/max merge (2026-12-02); old specs still load |
| `start_gold` | The start credits. |
| `raw_resource`, `fuel_resource`, `gold_resource` | 0 poor, 1 medium, 2 rich |
| `alien_derelicts` | 0 off |
| `play_mode` | `simultaneous` or `turn_based` |
| `victory_limit` | 100 keeps the computer players' end-of-game planning constant. Leave it at 100 unless that is what you test. |
| `rules` | Settings of the game rules, `{"setting": value}` (the keys of the Rules dialog in `src/settings.cpp`, e.g. `original_game`, `repair_upgrades`, `mining_spare_capacity`); an unknown key stops the game with an error. |
| `record` | `true`: the game is recorded turn by turn, the runner puts the record next to the result as `ID.maxrec` (about 1.3 MB per game); `tools/gamerecord/gamerecord.py` reads it, see `docs/game-record.md`. It does not change the game. |
| `ai_log` | `true`: the AI log of the whole game (what the computer players decide and why, the attack census of every turn) is put next to the result as `ID.ailog.txt`. Large, 200 to 400 MB for 200 turns with four teams, and the game takes longer; it does not change the game. |
| `record_saves` | `true` with `record`: the saves of the record (the first and every 10th turn) are kept too, as `ID.maxsaves` (about 1.4 MB per game) |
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
  8 combined arms, 9 espionage, 10 fortress, 11 evolved auto, 12 vanguard, 13 apex, 14 sovereign, 15 builder, 16 creeper. A
  strategy number alone plays without the settings of the shipped strategies; use `profile` for those.
  A strategy the map does not allow falls back to Auto (the log says "cannot play strategy"): scout horde goes only on
  GREEN_1, GREEN_2 and DESERT_1 of the ELIM144 maps.
- **`profile`:** `vanguard`, `apex`, `sovereign`, `builder` or `creeper`: the shipped strategy as the game plays it, with its
  strategy number, economy and research values, game phases and (Apex, Sovereign) its Commander policy. The other keys
  of the entry go over the profile: an `economy` object without `preset` and `research` change single values,
  `"phases": false` and `"commander": false` drop the profile's phases or Commander (for example Apex without its
  Commander: `{"profile": "apex", "commander": false}`). The label starts with `Profile Apex`; the `config` line has
  `profile` (the strategy number).
- **`rescout`:** turns (item 232): the team's explore task first explores as before and then keeps sending its scouts
  to the squares it has not seen for that many turns, asking for a scout again every turn it has none (0 = the
  original explore task, also the setting `ai_rescout_turns` for teams without the key). `specs/plan232/p232_rescout.json`
  plays 10 and 20 turns against Balanced; the Vision table of the report shows what the teams know of their enemies.
- **`watch`:** true, false or `{"per_base": N, "spacing": S, "risky_path": true, "keep": true, "single_requests": true}`
  (item 232 step 4): the team's explore
  task parks its scouts and AWACs at posts out of reach of the known enemy fire from which they keep the known enemy
  bases in sight, N watchers per base (default 1), each further one of a base placed for the buildings the others do
  not see and at least S squares from them; with `risky_path` a move whose safe path is blocked is tried again on a path
  that only avoids reaction fire. A post a unit type could not reach is passed over for 10 turns. The task asks for one
  explorer and N units per known base (at most 8); units with no base to watch explore as before. With `keep` a watcher
  with a post cannot be taken by other tasks (attacks take most scouts otherwise); with `single_requests` the task asks
  for one unit at a time (a scout, or an AWAC once it has a scout and no AWAC) instead of all its types in one request
  that is only complete when every type has come. Also the settings `ai_watch_bases` = N, `ai_watch_spacing`,
  `ai_watch_risky_path`, `ai_watch_keep`, `ai_watch_single_requests`; `specs/plan232/p232_keep.json` tests keep and
  single_requests.
  `specs/plan232/p232_watch2.json` plays 1, 2 and 3 watchers per base, spaced and with risky paths, against Balanced;
  the Vision table counts the watchers at their posts, and the table "Watching enemy bases" sums the team's
  `watch_counts`: post searches (no known base, every base covered, no post because the squares were in enemy reach or
  not accessible, a post found) and what the watchers did (moves to a post, moves blocked, retreats, orders at the post,
  posts left, risky retries, searches that passed over unreachable posts, moves cancelled). For every computer team the
  table "Scouts and AWACs" shows what the explore task asked for, got, lost to other tasks while alive and released
  (`explore_counts`), the scouts and AWACs lost (`scout_losses`) and which tasks hold them (`scout_tasks`: explore,
  attack, repair or home, escort, other, none); `specs/plan232/p232_scouts.json` measures them.
- **`style`:** a scripted opponent that plays like a typical human style, to measure the AI against something other
  than copies of itself: `turtle`, `rush`, `air` or `naval`, or `{"name": "turtle", "hold_until": 60, "raid": true}`.
  The style sets a strategy and economy values (the entry's own `strategy`, `economy` and other keys go over them) and
  a posture that only style teams have:

  | Style | Strategy | Settings | Posture |
  |---|---|---|---|
  | `turtle` | defensive | Balanced, defense depth 2, 2 turret orders, artillery turrets, mine cover; artillery and missile units weighted x3 | no attacks on targets out of reach of its buildings before `hold_until` (100) |
  | `rush` | tank horde (kept on any map) | Balanced, build speed Early rush; scouts and tanks x3, artillery and missiles x0.5 | with `"raid": true`, enemy constructors, engineers and surveyors are attack targets wherever they are seen (off by default: the attacks kept switching targets) |
  | `air` | air | Balanced; an air plant right after the heavy plant; bombers and fighters x5, land attackers x0.25 | plays air on every map (the map check would rule it out where no continents are close) |
  | `naval` | sea | Balanced; a shipyard right after the heavy plant; ships x5, land attackers x0.25 | needs a map with water: where the map rules sea out, the team plays another strategy (the log says so); sea is possible on CRATER_1, _3, _6, DESERT_1, _2, _4, _6, GREEN_5, SNOW_5 |

  The label is `Style turtle` and so on; the `config` line has `style` (`name`, `hold_until`, `raid`). Styles only
  change teams that have one; a team cannot have both a profile and a style. In 90-turn tests the Air and Naval styles
  still built more land than air or sea units (the AI asks for land units in many places), so they lean their way
  rather than play pure.
- **`opponent`:** the level of this team only: `clueless`, `apprentice`, `average`, `expert`, `master` or `god` (or 0 to
  5, or `game` for the level of the game, the default). A team with a level of its own gets what the level decides
  for its own units: the mining bonus of a Master (x1.25) and God (x1.5) computer player, build times and upgrade
  costs, and what its AI does. In a game that loads a save the entry is applied after the load.
- **`cheating`:** read and ignored (computer cheating was removed in the klei1984/max merge). The team's `config`
  line shows `level` and
  `mining_factor` (what its mines produce, in quarters: 4, Master 5, God 6). Arms that set them can be compared like any other arm, e.g. one God team against three Expert
  teams: `"arms": {"Expert": {}, "God": {"opponent": "god"}}`.
- **`clan`:** 0-7. Leave it out for a random clan; clans give units different values, so fix it when comparing
  economies.
- **`switches`:** experiment switches of `src/autoplay.hpp` (the comments there give each default): `no_end_estimate`,
  `reserve`, `constructor_cap`, `idle_ok`, `storage_cap`, `mine_reach`, `factory_per_mines`,
  `heavy_plant`, `builder_stock`, `smart_strategy` (0 map-kind weights, 1 fixed rule, 2 original scores, 3 item 295
  richness/start-gold/victory weights, 4 as 0 without the Creeper), `counter_build`, `expand_mines`, `survey_per_mines`, `mines_first`,
  `land_mines`, `expand_queue`, `expand_low`, `builder_turns`, `stock_factories`, `fast_build`,
  `surplus_turns` (default 10 for the Builder strategy, 0 for the others),
  `early_units`, `tower_upgrades`, `adaptive_counter` (1 Set P), `adaptive_upgrades` (1 Set P),
  `siege_turrets` (1 Set Q, 2 Set AL firing squares & ranked counter-turrets), `local_force` (1 Set Q material
  125%, 2 Set AL exchange value & recon hold), `early_repair` (1 Set Q 45%/55%, 2 Set AL trip value),
  `hold_rich_ground` (Set AK item 227: default `4` land-reachable rich claiming with the enemy check at the mine site +
  mine/chokepoint turrets, `1` the same with the check at the base, `0` off, `2` rich claiming only, `3` turrets only).
  Against a player behind many towers (all `0` = off): `raid_exposed` (1),
  `strike_creep` (1), `group_decision` (1), `siege_army` (1), `risk_budget` (turns without a gain, e.g. 10).
  Less waste (`0` = off): `army_plants` (1 = teams that expand with light vehicle plants
  make every other one from the fourth on a heavy one and cap their scouts, 2 = the plants only, the default for
  Builder since AI version 64), `mine_platforms`
  (1 = the water platforms of planned mines come before connectors), `gold_refineries` (the number of mines from which
  gold refineries for the mined and stored gold come at the priority of stores, default `8`).
  Range: `refit_towers` (standing towers this many squares or more behind the team's range are
  upgraded as soon as their base has the material, `0` = off; default `2` for Builder and Creeper, `0` for the
  others), `tower_chain` (Creeper only: `2` = whole tower blocks, the default, `1` = only missile turret and radar, `0` =
  no chain, which plays exactly like Builder), `tower_crew` (Creeper only: the engineers that build a block together, `3` or
  `4`, the default; `0` = every tower waits for the next free engineer) and `tower_speed` (the fastest speed of that crew, `1`,
  `2` or `4`, the default; `0` = the usual rules).
  `range_race` (item 310, `31` = the default for Builder since AI version 61 and Creeper since 62, `0` = off, the default for the others) adds up the parts of the range race, which runs while a team is behind the
  range it has seen of its enemies: `1` gold into the range of missile launchers and missile turrets, `2` gold into the range of
  anti-air turrets, `4` all research centers work on range, `8` more gold mining and refineries from 4 mines, `16` more missile
  launchers while they outrange the known towers, `32` the race may take all gold instead of half of it.
  `battery` (the most launcher batteries a team has at once, `0` = off): 2 to 4 missile launchers and a scout or AWAC take one
  tower after another from squares no known tower covers. `launchers` (the number of missile launchers a team wants once it
  knows an enemy tower, `12` = the default for Builder since AI version 64, `0` = the usual choice, the default for the
  others): half of what the plants choose until then; it needs heavy vehicle plants
  (`army_plants=2`).
  `favorite` (item 367) gives the team a favorite attack unit, whatever the rule `ai_favorite` says: `1` tank,
  `2` missile launcher, `3` assault gun, `4` ground attack plane, `5` scout, `6` one of them by the roll, `0` none. The metrics lines of
  such a team have `favorite`, `favorite_gold` and `favorite_units`.
  `ai_repair`, `ai_transfer` and `ai_supply` (item 366, `1` = yes, `0` = no) say whether the team uses the rules
  `repair_upgrades`, `auto_transfer` and `auto_supply`, whatever the page AI Rules says. The rule itself must be on in
  the game (`"rules": {"auto_transfer": 1}`).
  `builder_jobs` (item 369, `0` = off, the default) adds up rules that let constructors and engineers keep the job they
  are driving to: `1` a free builder takes it over only when that saves 6 squares or more (without it one square is enough),
  `2` a more urgent order for a building does not take a builder that drives to its site with the material on board.
  `full_stores` (item 372, `7` = all, the default since AI version 66, `0` = off) adds up rules against material and gold lost for want of room: 1 =
  builds go at x2 while the stores for material are more than half full and at x4 above three quarters, 2 = stores for
  the material of the next 3 turns, first in line when the next turn has no room, 4 = stores for the gold of the next 6
  turns and gold refineries at x2.
  `spend_x2` (default `50`) and `spend_x4` (default `75`, item 373) are the percent the stores for material must be filled
  before rule 1 of `full_stores` builds at x2 and at x4.
  Games for points: `points_race` `1` = a team that is heading for fewer points than a rival builds the
  eco-spheres it needs before the waiting mines (default for Builder and Creeper since AI version 59), `0` = no (default for the others).
  What Auto picks (item 363): `auto_picks` adds up `1` Apex only rarely in elimination games on large
  continents and `2` the Creeper in games with a turn limit of 200 or more; `3` = both, the default since AI version 60, `0` = none.
  The metric `points_race_turns` counts the turns behind.
  Opening: `opening` adds up rules, `255` = the default of Builder and Creeper since AI version 65 (`127` before), `0` = none
  (default for the others): 1 near jobs first, 2 mines
  first, 4 turrets first after an alarm, 8 good mines and a pace for them, 16 close mine sites, 32 more constructors, 64 full loads at
  the start (Builder and Creeper only), 128 the first two gun turrets at once and at x4, the first radar and missile turret
  at x2. Off by default: 512 the first three new mines at up to x4. 256 and 1024 were taken out in AI version 65, as they
  gained nothing. Teams with rule 4 have `cover_turns` in their metrics lines.
  Removed in AI version 45, as the test plans found no use for them: `adaptive_strategy`, `builder_safety` and the
  value 2 of `adaptive_counter` and `adaptive_upgrades`. The specs of plans 14, 16, 18 and 19 that name the first two
  stop with "unknown switch"; in plan 17 the value 2 now does nothing. Play them again with a build of their time.
  `survey_ring` went in AI version 63: klei1984's search for survey sites replaced the ring.
- **`loadout`:** start units, in the format of the loadout files.
- **`human`:** makes the team a human player that nobody plays (at most one per game; it needs a `loadout`, except in
  a game that loads a save, where the team has to be the human player of the save), to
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
  attacking it (`war`; the `peace` variant set `ai_targeting`, which was removed, and is the same now). The
  log (`stdout.txt` of the game) has a line per helper and turn (`Autoplay helper: turn, unit, position, Auto modes,
  hit points, order, task`) to find units that stand idle while there is work.

The arm's name becomes part of the team's label in the report.

## What is measured

The metrics are one JSON line per team at the start of every turn and a final line per team. They include:

- asset value, mines and mining capacity;
- material, fuel and gold mined and stored;
- factories by type, units built, combat units and turrets;
- research, score, casualties and builders (idle and busy);
- the longest ranges on the ground (`range_siege`, `range_ship`, `range_tower`) and in the air (`range_bomber`,
  `range_aa_tower`, `range_aa_mobile`, `range_fighter`), and the towers whose range is behind their team's
  (`towers_behind`, `towers_behind_squares`, `towers_behind_alone`, `towers_behind_low`);
- `range_race`: the range a new missile launcher, missile turret and anti-air turret of the team has, the longest range it has seen of
  enemy towers, siege units and bombers, and the number of its missile launchers (no matter whether the switch is on);
- `fortress`: what the switches against many towers did, in the order of `AutoplayFortressEvent` (`src/autoplay.hpp`); the last
  four are the launcher batteries started, their hits, the towers they destroyed and the launchers they lost;
- the tower chain of the Creeper: `chain_status` (the turns so far by what the chain did: no target, turret on its way,
  connecting, filling a block, short of material, no site, no view, no route, new step), `chain_turrets` and
  `chain_cut_off` (its missile turrets, and those without a connection), `chain_distance` (squares from the foremost one
  to the target, -1 = none), `chain_built`, `chain_connectors`, `chain_lost` (given up after the work began),
  `chain_taken_back` (orders ended because the view was lost or an enemy came near), `chain_scouts`, `chain_steps_done` and
  `chain_step_turns` (missile turrets finished, and the turns from their order on), `chain_blocks` and `chain_block_turns` (blocks
  finished, and the turns from the start of their first tower on) and `chain_crew_lost` (engineers destroyed on the way to a
  tower of the chain or at work on it);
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
  destroyed by enemies, to see how much raids cost; of the builders lost (item 121):
  `builders_lost_far` more than 10 squares from the nearest building of the team (connectors, ground cover, mines and
  the builder's own site not counted), `builders_lost_working` while building, `builders_lost_seen` by an attacker the
  team saw before the shot (fire it knew of), `builders_lost_to_turrets` by a stationary attacker,
  `builders_lost_to_air` by an aircraft, `builders_lost_constructors` constructors among them, and
  `builders_lost_distance_sum` the sum of their distances to the nearest building in squares (99 at most; divided by
  `builders_lost` it is the mean distance);
- effect metrics (cumulative): `units_built_class` units from factories by the commander's production classes [land
  heavy, land light, air, sea, counter units, other], `build_rates` the AI's build starts at [x1, x2, x4],
  `factory_turns` and `factory_idle_turns` (a factory not building in a turn), `research_topics` the research levels
  [attack, shots, range, armor, hits, speed, scan, cost]; with a version 2 commander `commander_use`, per output
  [times it changed the value read, times read];
- attacks and sieges (cumulative, item 217): `turrets_destroyed` enemy turrets destroyed and `turrets_destroyed_by`
  [artillery (artillery, rocket launcher, artillery turret), missile (missile crawler, missile boat, missile turret),
  air, direct fire]; `buildings_destroyed` other enemy buildings; `building_damage` hit points taken from enemy
  buildings; `attacks` the team's attack tasks [started, reached their attack zone, won (targets gone), merged into
  another attack, dropped (removed with targets left: replaced by a higher priority target or given up)];
  `attack_turns` the turns in which the team had an attack with units and `attack_idle_turns` those of them in which
  the team dealt no damage (a front that stands still). The report has a table "Attacks and sieges";
- a team with a commander writes a line `{"commander": 1, "cmd_turn", "team", "version", "inputs", "outputs"}` each time
  its policy runs (not a metrics line: it has no "turn");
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
