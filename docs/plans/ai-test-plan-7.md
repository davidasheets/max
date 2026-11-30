# AI test plan 7: random AI values search

1,000 computer-only games, one experiment. Spec: `tools/aitest/specs/plan7/p7_a_random_ai.json`. AI version 21.

## Why

Plans 1-5 tested AI economy values a few at a time, chosen by hand. This plan tries all of them at once: each of the
four computer players in every game gets random values, and over 4,000 teams the effect of each value shows by itself.
That can find good values nobody thought to test, and values that combine well with others.

## The games

- 4 computer players, opponent **expert**, the highest level without a bonus (master and god mine 25% and 50% more).
  Expert still uses the computer's information cheats (it knows where enemy mines and eco-spheres are), as in all
  earlier plans; every team has them, so the comparison is fair.
- Normal maps: GREEN_3, DESERT_6, SNOW_2 and CRATER_3 (112x112) in turn, a random map seed (resources, start sites)
  for every game.
- Start gold 150, medium resources, no alien derelicts, simultaneous turns, 150 turns, victory limit 300, timeout
  900 s (some random values make slow games: two games of the first runs timed out at 450 s while still playing).
- Strategy and clan random (fixed by the game's seed).
- Every team starts from Balanced, then each of the 33 AI economy values and 8 AI research weights is changed with a
  30% chance (about 12 changes per team) to a level other than its default: every level when the value has nine or
  fewer, otherwise five levels spread over its range; Attack margin, Attack gathering and Factory spare only take the
  levels the game offers. About 300 teams have each non-default level of a value with five levels.

## Running it

```
tools\aitest\run_plan.bat tools/aitest/specs/plan7
```

plays the spec as it is (seed 71, share 30%). For more runs, each with new random values and new map seeds, in its own
results folder so that earlier runs are kept:

```
tools\aitest\run_random_ai.bat [SHARE] [SEED] [JOBS] [GAMES]
tools\aitest\run_random_ai.bat              share 30%, a new seed, 1,000 games
tools\aitest\run_random_ai.bat 20           share 20%, a new seed
tools\aitest\run_random_ai.bat 30 482113    repeats (or, when stopped, continues) the run with that seed
```

SHARE is the chance in percent that a team changes each value. The run's name is `random_s<SHARE>_<SEED>` and its
results go to `tools/aitest/results/random_s<SHARE>_<SEED>/`, with its report `random-ai-report.md`. At the end of each
run `tools/aitest/results/random-ai-all.md` sums up all runs together, plan 7 included (more teams, smaller standard errors);
`python3 tools/aitest/random_ai.py --all` writes it at any time.

Each report starts with a table of its runs: the seed, the share asked for, the games, and the share of values the
teams really had changed, which should be close to the share asked for (the check that the draws do what was set).

Expect about 30-45 minutes per 1,000 games on the 12-core PC (plan 5 speed; some random values may slow the computer players).

## The report

`results/plan7-report.md` lists the candidates: value levels whose teams end with higher relative assets (asset value /
mean of their game) or more victory points than the teams with the default level, with t (difference / standard error)
of 2.5 or more and at least 30 teams. `results/p7_a_random_ai/random-ai-report.md` has every value and level, and the
results by strategy. `python3 tools/aitest/random_ai.py tools/aitest/results/p7_a_random_ai` writes it again at any
time.

With about 70 levels tested, one or two may reach t 2.5 by chance; a level that is a candidate in several runs (or in
the runs together) is more likely real. The candidates then go into a versus_first
experiment against Balanced (plan 8) before any becomes a default or a preset (item 8b).
