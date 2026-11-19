# AI test plan 2: follow-up of plan 1

1,440 computer-only games in five experiments, run with the aitest tools on David's PC. Specs:
`tools/aitest/specs/plan2/`. Results of plan 1 and why these experiments: docs/plans/plan1-results.md. Estimated time
with 10 games at once: about 1.5 to 2 hours.

## What changed against plan 1

- **The games are played to the end for real.** Plan 1 had a turn limit of 100 (`victory_limit`), and the computer
  players stop building at the limit. Now the limit is above the turns played (300 for 150-turn games, 400 for the long
  ones), and `make_experiment.py` refuses a duration game whose limit is not above its turns (plan 1's specs carry
  `"allow_turn_limit": true` to stay reproducible).
- AI version 4: the fixes of items 82-85, the repair-unit and frontal-attack loops (no slow turns over 4 s in the 24
  worst plan-1 games replayed).
- New seeds (201 and up), so plan 2 is a fresh sample.

## The experiments

Common: opponent expert, start gold 150, medium resources, no alien derelicts, simultaneous turns, clans and strategies
random (fixed by the seed).

| Spec | Question | Arms | Maps x seeds | Turns | Layout | Games |
|---|---|---|---|---|---|---|
| `p2_a_candidates` | which plan-1 candidates improve Balanced | Balanced vs: `mines_per_factory` 2; `defense_depth` 3; both; Turtle's values in Balanced (stockpile 150, surplus raw/fuel 4, factory divisor 4); Turtle | M4 x 12 | 150 | versus_first | 960 |
| `p2_b1_mine_presets_fixed` | do the mine-heavy presets recover without forced mine growth | Balanced, Expansion, Early Economy, Large Map, each with `min_mines` 0 and `mine_turns` 0 | M4 x 12 | 150 | rotate | 192 |
| `p2_b2_fortress_fixed` | the same for Fortress (also `first_factory` 0), against the plan-1 leaders | Balanced, Fortress fixed, Turtle, Industry | M4 x 12 | 150 | rotate | 192 |
| `p2_c_long` | the late game, played for real | Balanced, Turtle, Balanced+mpf2+dd3, Expansion fixed | M4 x 3 | 300 | rotate | 48 |
| `p2_d_large_elimination` | large maps, 4 players, played until one team is left | as C | LARGE_GREEN (255x255), RANDOM_DESERT_50881 (128x128, 4 symmetric quadrants) x 6 | up to 400 | rotate | 48 |

M4 = GREEN_3, DESERT_6, SNOW_2, CRATER_3. Each arm of A gets 192 team-games against Balanced (a difference of about
0.03 in relative assets counts, plan 1 measured the noise at 0.22), B1/B2 192 team-games per arm.

### D: large maps until elimination

- `victory_type` elimination: the game ends when one team is left (or at turn 400).
- The rule Eliminate nearly dead teams is on with 10 units and 2 turns (`eliminate_units`, `eliminate_turns`): a team
  with **no buildings and no builders** and at most 10 units for 2 turns in a row is removed, so a beaten team does
  not keep the game going with a few stray units. A team that still has buildings is not removed by the rule.
- Timeout 3,600 s per game (C: 1,600 s, its late turns on GREEN_3 take about 3 s each; the others: 3 x turns x 1 s x
  teams / 4, i.e. 450 s for 150 turns).
- Plan 1 had almost no eliminations within 150 turns, so many D games may reach turn 400; the turn at which teams are
  eliminated (or the asset shares at turn 400) is the result.
- The custom maps must be in `localtest/run/data/maps/` (they are: LARGE_GREEN.WRL, RANDOM_DESERT_50881.WRL).

## Running it

From a Windows command prompt in `D:\Games\max-dev`, after pulling the bundle:

```
tools\aitest\run_plan.bat tools/aitest/specs/plan2
```

(or `tools/aitest/run_plan.sh tools/aitest/specs/plan2` in WSL in `/mnt/d/Games/max-dev`). The first run rebuilds the
game (a few minutes). Everything else as in plan 1: stop and start at any time, results in
`tools/aitest/results/p2_*/`, `tools/aitest/results/plan2-done.txt` lists what finished, a third argument runs only
matching experiments (e.g. `... plan2 10 p2_d` for the large-map games only). A fourth argument sets the timeout in
seconds for every game of that run, e.g. `tools\aitest\run_plan.bat tools/aitest/specs/plan2 0 p2_c 2000` (0 = the default
number of games at once, `all` instead of a filter = every experiment); `AITEST_TIMEOUT` in WSL does the same. Every minute the window shows each running game's turn and the seconds
spent in it; `STUCK?` marks a turn of 5 minutes or more.

### Time

Measured: a 4-team 150-turn game takes 7-17 s with AI version 4 in the container; plan 1's 8-team games on
LARGE_GREEN took about 75 s for 100 turns on David's PC. Expect about 40 minutes for A, 15 for B1 and B2, 10 for C and
20-40 for D.

## What Claude will look at

- A: each candidate against Balanced (paired, relative assets at turns 50, 100, 150, wins, mines, factories, research,
  combat, victory points); the best set becomes the new Balanced values (8b).
- B1/B2: whether the fixed mine-heavy presets now reach Balanced; which preset values to keep.
- C: the late game: research, upgrades, eco-spheres and points, whether any preset pulls away after turn 150, slow
  turns.
- D: who survives on large maps, when teams are eliminated, how long the games run and whether the rule ends them.
- All: slow turns, crashes and timeouts.
