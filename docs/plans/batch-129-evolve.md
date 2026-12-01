# Batch: item 129, genetic search of AI weights (tools/aitest/evolve.py)

Repo `/home/claude/src/max`, branch `feature/custom-maps`. Read `docs/plans/DEV-NOTES.md`, `docs/plans/ai-evolution.md`
(the design review David asked for; follow its advice), `tools/aitest/README.md`, `tools/aitest/random_ai.py`,
`tools/aitest/run.py`, `tools/aitest/run_random_ai.sh` and `.bat`. Python tooling only, no game code (AI_VERSION
stays 22). Do NOT commit, push, or touch cmake/versions.cmake; leave everything staged. Never let clang-format touch
JSON files.

## Goal (David's request)

A script that runs rounds (generations) of computer-only games where the teams play with candidate sets of AI weights
(AI economy values, AI research weights, optionally the strategy), scores every candidate by win rate, final victory
points and final economy (assets), keeps the best share, makes the next round's candidates by changing the best ones
(mutation by a chosen percentage, plus crossover), and repeats: a genetic algorithm that looks for weights that win
more often than the defaults. Failed games (crash, hang/timeout, out of memory) are kept with their exact inputs for
debugging. Earlier random AI runs (plan 7 and `run_random_ai` folders) can seed the first round.

## Files

- `tools/aitest/evolve.py`: the search. `usage: evolve.py SPEC.json [--generations N] [--jobs J] [--binary BIN]
  [--name NAME] [--resume]` plus command line overrides for the main options below (at least: `--population`,
  `--games-per-candidate`, `--top`, `--mutation-chance`, `--min-changes`, `--max-changes`, `--step`, `--seed`).
- `tools/aitest/specs/evolve/default.json`: a documented default spec (normal maps GREEN_3, DESERT_6, SNOW_2,
  CRATER_3; opponent expert; 4 players; 150 turns; start gold 150; resources 1; timeout 900).
- `tools/aitest/run_evolve.sh` and `run_evolve.bat` (WSL wrapper like run_random_ai): builds the release binary
  first with `AITEST_BUILD_ONLY=1 tools/aitest/run_local.sh SPEC` (check how run_plan.sh does it), then runs
  evolve.py with `--binary build/linux-x64-release/max-port` and `AITEST_RUN_ROOT` defaulting to localtest/run.
  `run_evolve.bat [SPEC] [GENERATIONS] [JOBS]`; with no SPEC the default spec.
- README section, changes.md (testing tools, final state), docs/plans/ai-evolution.md: a "How to run" section.

## Spec options (JSON; every one documented in the script's docstring and the README)

1. **start**: the starting weight sets, any number: preset names ("Balanced", "Expansion" ... as autoplay accepts),
   objects `{"economy": {...}, "research": {...}, "strategy": N}` (keys with or without the ai_economy_/ai_research_
   prefix), paths of JSON files (e.g. a `best.json` of an earlier search), and `{"from_random_runs": {"top": 20,
   "dirs": "all"}}`: the best teams (by the same fitness) of earlier random AI runs (results/random_* and
   results/p7_a_random_ai, or a list of folders), read with the actual values of their config records. Imported runs
   of any AI version are allowed for seeding (say so in the report); a team needs at least the game's final record.
   The first round is the start sets plus mutants of them until the population is full.
2. **mutation**: `chance` (0-1) that a value is changed, `min_changes` and `max_changes` (per child: the number of
   changed values is drawn with the chance and then clamped to that range), `step` (percent, e.g. 25: a changed value
   moves up or down by that share of its current value, at least one step of its range; rounded to its step and kept
   in its range). Values that are switches (0/1) flip; list values (Build speed modes, Attack margin / Attack gathering /
   Factory spare choices, ecosphere ratio 0 = "by strategy") move one level up or down; a value at 0 that means off
   moves to its first non-zero level. Read the ranges/levels with random_ai.value_ranges / choices / levels (reuse,
   do not copy). `values`: optional list of keys to search (default all economy and research values); the others stay
   at the start set's values.
3. **crossover**: share of children made from two parents (each value from either parent, uniform), before mutation
   (default 0.5).
4. **players**: AI players per game, a number or a range [min, max] (drawn per game; default 4).
5. **population** (candidates per round, default 24), **games_per_candidate** (default 12), **generations** (default 10).
6. **game**: game settings, each a fixed value or a range [min, max] or a list to draw from per game: `turns`,
   `start_gold`, `raw_resource`, `fuel_resource`, `gold_resource`, `alien_derelicts`, `maps` (list), `opponent`
   (default expert), `play_mode` (default simultaneous), `timeout` (default 6 x turns, at least 900). Victory duration
   with the victory limit above the turns (as make_experiment requires).
7. **repeats**: how many times the same game setup (candidates, players, settings) is played with other seeds
   (default 1).
8. **yardstick**: number of Balanced teams in every game (default 1), the fixed reference (the review explains why).
   The report also shows each candidate's result against the Balanced teams of its games.
9. **top**: the share of the population kept as parents (default 0.25) and **elite**: how many of them go into the next
   round unchanged and are played again (default all parents).
10. **fitness**: weights of `win`, `points` and `assets` (default 1 each). Per game and team: win = 1 for the team with
    the most victory points at the end (ties broken by assets), else 0; points = team points / mean points of the game
    (1.0 when the game has no points); assets = asset value / mean asset value of the game. A candidate's fitness is the
    weighted sum of its means over ALL games it played (in any round: keep a history per candidate id), with the
    standard error; rank by fitness, and a candidate with fewer than half the planned games is ranked last.
11. **strategy_gene** (default false): if true the strategy (0-10) is part of the weights and mutates like a list
    value; else the strategy stays random (fixed by the game seed).
12. **seed**: the search's own random seed (default: drawn and printed, saved in the state so a resume continues).

## Running a round

- Build the round's games: every candidate gets `games_per_candidate` slots (times repeats), spread over games of
  `players` teams with `yardstick` Balanced teams each, candidates mixed at random so they meet different opponents;
  slot order shuffled; game settings drawn from the ranges per game; seeds drawn from the search seed. Team entries are
  autoplay team entries (`economy` with `preset` Balanced plus the candidate's values, `research`, `strategy`), with
  `tag` = the candidate id (e.g. g03_c07) so results can be matched (check what the config record keeps: the label/tag).
- Write `results/evolve/NAME/gen_NNN/experiment.json` and play it with run.py (subprocess, `--out` that folder,
  `--binary`, `--jobs`); run.py already skips finished games, so a stopped round goes on (`--resume`, or the default
  when the state file exists).
- Failures: after a round, for every line of the round's failures.jsonl copy the game's exact experiment entry and
  the failure reason, the tail of its log and its crashes/ files into `results/evolve/NAME/failures/<game id>/`
  (entry.json can be played again with run.py / `aitest game`). Failed games are left out of the fitness; the report
  lists them.
- State in `results/evolve/NAME/state.json` (candidates with values and parent ids, history of results per
  candidate, round number, seed, the options): the search can stop and resume at any round.

## Outputs per round

- `results/evolve/NAME/gen_NNN/report.md`: the ranking (id, parents, changed values against Balanced, games, win
  rate, mean points, mean assets, fitness ± SE, result against Balanced), the failures, and the timing.
- `results/evolve/NAME/best.json`: the best candidate so far (with enough games): `{"economy": {...},
  "research": {...}, "strategy": ...}` with full ai_economy_/ai_research_ keys, plus its stats; usable as a start set
  and as an arm in a spec.
- `results/evolve/NAME/confirm.json`: a ready versus_first spec (the best 3 candidates against Balanced on other maps
  than the search used, 12 seeds, 150 turns) to confirm the result before it becomes a preset.
- `results/evolve/NAME/history.csv`: one line per candidate and round (for charts).

## Check (cloud)

Python compiles; a small real run with the cloud binary: `AITEST_RUN_ROOT=/home/claude/run python3
tools/aitest/evolve.py tools/aitest/specs/evolve/default.json --name zz_evo --generations 2 --population 4
--games-per-candidate 2 --binary build/linux-x64-relwithdebinfo/max-port --jobs 2` with `game.turns` overridden to 30
(add a `--turns` override or a small test spec in your scratch folder). Check: round reports, best.json, confirm.json
(run make_experiment.py on it), history.csv, resume after killing it mid-round, a failure copied (simulate one, e.g. a
timeout of 5 s for one game), import from random runs (make a tiny fake random_* results folder or run 3 short random
AI games with random_ai.py's spec). Delete the zz_ results afterwards.

## Report

What was built (files), the option names, how fitness and selection work, what you checked (with outputs),
anything left open, `git diff --cached --stat`. Leave everything staged, not committed.
