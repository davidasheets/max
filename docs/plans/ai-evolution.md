# Better computer players from test games: learned AI (item 128) and genetic search (item 129)

David 2026-11-30. Review of two ways to improve the AI with large numbers of autoplay games.

## Option 1: a model trained on games that plays the game (item 128)

Not recommended now.

- An LLM is the wrong tool: a computer turn is thousands of decisions (every unit's task, path, target, every
  factory and research centre), and a language model takes seconds per answer. It would also need the game state as
  text and an interface to give every order. A turn would take hours.
- A trained policy (reinforcement learning, as in StarCraft II research) needs: a state encoder (map, units, fog),
  an action interface in the C++ AI, millions of games, GPU training and a model run from inside the game. Months of
  work with an uncertain result; the existing AI's tasks would be replaced rather than improved.
- What is feasible: small learned parts on top of the existing AI. The best one is choosing AI economy values from
  the map size, resources and teams (item 71, the "Auto" preset), learned from the results of option 2.

## Option 2: genetic search of AI weights (item 129)

Recommended. It uses what exists (autoplay, run.py, random_ai.py, the AI economy and research values) and every
round gives a usable result.

### The loop

1. Round 0: the starting weight sets (any number, e.g. Balanced, mpf2, the plan 5 winners), plus every team of the
   earlier random AI runs (plan 7, run_random_ai) with its result, read from their results folders.
2. Each round: N candidates. Each candidate plays G games (several seeds, maps, team counts and game settings
   drawn from the ranges), always with at least one Balanced team in the game as a fixed yardstick.
3. Fitness per candidate: a weighted sum of win rate, victory points and final assets, each measured against the
   other teams of the same game (relative values, so maps and game lengths compare).
4. Selection: the best share (user setting) become parents. The next round: the parents themselves (elitism, played
   again) plus children: each value changed with the chance set (between the minimum and maximum number of changed
   values) by the percentage set, and crossover between two parents.
5. Stops after R rounds or when the best stops improving; writes the best weights as a preset file.

### Advice

Convergence:
- **Noise is the main problem.** One game says little: the same weights win or lose by map, start site, clan and
  strategy. Plan 3-5 needed about 50 games per arm to see a 5% difference. Each candidate needs at least 8-16 games
  per round, and the parents are played again every round (a lucky candidate otherwise stays on top: the winner's
  curse). Keep a candidate's results over the rounds and use the mean of all its games.
- **A fixed yardstick.** Candidates only playing each other can drift into rock-paper-scissors (weights that beat
  this round's field, not the game's AI). One Balanced team in every game, and fitness = result against Balanced,
  keeps the goal fixed. A small "hall of fame" of earlier best candidates as opponents helps too.
- **Mutation by percentage does not fit every value.** Many values are 0 = off or switches (0/1), and build speed is a
  list of modes: a percentage of 0 is 0. Use: percent change for counts and amounts, flip for switches, another level
  for lists, a step from 0 for values that are off. Keep values inside their ranges (and the allowed levels of Attack
  margin, Attack gathering, Factory spare).
- **Fewer values at a time converges faster.** 41 values with noisy fitness is a lot. Use the random AI runs to find
  which values matter (the per-value report) and search those first, the rest kept at Balanced.
- **Strategy and clan** add a lot of noise. Either make the strategy part of the weights (a gene) or keep it random
  and play more games; the clan stays random.
- **Overfitting:** weights tuned on 4-team 150-turn games on four maps may lose elsewhere. Draw the game settings from
  ranges as planned, and check the final result in a separate versus_first experiment against Balanced on other maps,
  team counts and lengths before it becomes a preset.
- **Winning:** "win percentage" needs a clear winner in a 150-turn duration game; use the most assets or points at
  the end (as the plan report does), or score victory with a limit that some games reach.

Performance:
- The games are the cost: about 1,000 four-team 150-turn games in 30-45 minutes on the 12-core PC. A round of 40
  candidates x 12 games, 3 candidates and 1 Balanced team per game, is 160 games (about 6-8 minutes); 20 rounds
  about 2-3 hours.
- Early rounds can play shorter games (100 turns) and later rounds full length; check that turn-100 results predict
  turn-150 results (they did in plans 3-5 for assets).
- Rounds resume after a stop (the runner already skips finished games).

Failures:
- run.py already writes failures.jsonl and the partial results (crashes/). The search copies every failed game's
  exact entry into its own failures folder, replayable with `aitest game`, and leaves it out of the fitness (a crash
  is not the weights' fault, but it is reported, and item 161 finds its cause).

### Tunable values to add or change

- **AI targeting values per team** (lead, proximity, retaliation, crowding ...): today they are game settings, the
  same for all teams; the search needs them per team in autoplay (and in the AI screen per computer, if wanted).
- **Strategy as a value** a team entry can set (exists: "strategy") so it can be a gene.
- **Hard-coded AI numbers** worth exposing as AI economy values: the attack decision thresholds, the share of
  production for defence, the number of transports, the reserve kept by factories, upgrade priorities.
- **Ranges at the edge:** if the best value sits at the end of its range (e.g. stockpile 200), widen the range.
- **A loadable preset:** the result should be a preset file ("Evolved") the AI screen can load for any computer
  player, rather than replacing Balanced (which stays the original game).

### Using the existing random games

The random AI runs keep every team's actual values (config record) and results, so all of them (plan 7 and every
`random_s*` folder on David's PC) can be read as round 0: each team is a candidate with its relative assets and
points. They were played against random fields rather than Balanced, so they choose the starting parents, not the
final answer.

## How to run (item 129)

The script is `tools/aitest/evolve.py`; every option, the fitness and the outputs are described in its docstring and in the
"Genetic search of AI weights" section of `tools/aitest/README.md`.

1. From Windows: `tools\aitest\run_evolve.bat [SPEC] [GENERATIONS] [JOBS]` (from WSL: `tools/aitest/run_evolve.sh`). With
   no SPEC it plays `tools/aitest/specs/evolve/default.json`: four normal maps, expert opponent, 4 players with one
   Balanced yardstick, 150 turns, 24 candidates x 16 games per round, 10 rounds. It builds the release game first.
   The second real search is `tools\aitest\run_evolve.bat tools/aitest/specs/evolve/start2.json` (GENERATIONS 0 = the
   spec's): it starts from the 8 best candidates of the finished search start1 (`{"from_search": {"name": "start1",
   "top": 8}}`, weights only), ranks by the shrunk fitness (`rank_by` shrunk: the mean pulled towards the average the
   more the fewer games a candidate has), counts points and assets the same (`win_by` combined, David 2026-12-01) and
   runs until the best key has not improved by more than 0.02 for 5 rounds (`until_stable`; `generations` 60 is the
   cap).
2. Copy the default spec to start from other weights or settings: `start` takes preset names, weight objects, the
   `best.json` of an earlier search and `{"from_random_runs": {"top": 20, "dirs": "all"}}` (the best teams of plan 7 and
   every `run_random_ai` folder). Search the values that the random runs found important first with
   `"mutation": {"values": [...]}`; the rest stay at the start set's values.
   New in round 2 (`docs/plans/batch-evolve-2.md`): `rank_by` (now shrunk by default; lower and mean) and `lower_k`; `win_by`; `until_stable` and
   `min_improvement`; `mutation.jump` (0.3: a mutated value jumps to a random level of its grid, so values at 0 are not
   only reached one step at a time); "vs Balanced" as mean differences of relative assets and points instead of an
   assets ratio; `from_search` start entries; 16 games per candidate; a time estimate at the start of every round;
   `ablation.json` and `--confirm`.
3. Watch `tools/aitest/results/evolve/NAME/gen_NNN/report.md` after every round. The search can be stopped (Ctrl+C) and
   started again with the same command and name; `--generations N` raises the number of rounds of a finished search.
4. When the best candidate has held on for some rounds (with `until_stable` the search stops by itself and says why),
   play `results/evolve/NAME/confirm.json` with
   `tools\aitest\aitest.bat run tools/aitest/results/evolve/NAME/confirm.json` (the best 3 against Balanced on maps the
   search did not use; or start the search again with `--confirm` to have it played and reported as `confirm_report.md`)
   before turning `best.json` into a preset. Then play `results/evolve/NAME/ablation.json` the same way
   (`evolve.py --ablation NAME` writes it for a search that is still going): the best candidate against itself with one
   changed value put back to Balanced per arm, so that "vs base" shows which values carry the result and which only
   came along (hitchhikers). Failed games are in `results/evolve/NAME/failures/`
   with their exact entries (item 161 finds their cause).

## Starting values from plans 5-7 (2026-11-30)

Read from David's results (AI version 21; version 22 only changed rare edge cases). Spec:
`tools/aitest/specs/evolve/start1.json`.

What the head-to-head plans showed:
- **Mines per factory 2 (mpf2)** is the strongest single change: +0.15 to +0.17 relative assets against Balanced in 150
  turns (plan 5 A, F), 1.78 against 1.06 at 300 turns (5 B), best on the 128x128 map (5 C) and with 8 teams (6 D). Its
  weakness is victory points: about half of Balanced's, and it leads on points in only 10-11% of games.
- **mpf2 + Points chase + Eco-sphere cover** keeps most of the assets (+0.13) with Balanced's points (99 against 103):
  the best fit for a fitness that counts wins (by points), points and assets.
- Eco-spheres early and an eco-sphere share cost assets (-0.15 to -0.42); Give up repairs, Stealth watch, Attack margin
  and Attack gathering do nothing measurable (plan 5 D, E).
- Strategies (6 B): combined arms is best (+0.11), scout horde (-0.19) and fortress (-0.14) worst.

What the random runs showed (52,983 games, 211,932 teams, each value's levels against its default, all others random):
- Better assets: mines per factory 3-4 (+0.035/+0.052, but -14 points), defense depth 2-4 (+0.03-0.04, -5 to -8
  points), surplus raw 12-50 (+0.03-0.05, slightly more points too), minimum mines 10 (+0.035, but -27 points),
  stockpile 0-50 (+0.01-0.015), artillery on (+0.015), build speed By spare mining / Military x4 / By surplus (about
  +0.01).
- Clearly worse away from the default: first factory > 0 (-0.18 to -0.20, the largest effect of all), early defense
  (-0.02 to -0.04), extra builders (-0.02), surveyors other than 1, minimum mines 20+ (-40 points), build speed x1 only,
  By need, Early rush (-0.09 to -0.12).
- More points: eco-spheres early (+19 points, -0.04 assets), eco-sphere share 11-15, points chase (+8 points, about
  even on assets).
- The research weights did nothing above noise (every |t| under 3.2): left out of the search for now.

So the first search starts from Balanced, mpf2, mpf2 + chase + cover, "rand_best" (mines per factory 3, defense depth
3, surplus raw 25, stockpile 0, artillery, build speed By spare mining) and rand_best + chase + cover, and searches
only the 25 economy values that moved results (the harmful ones and the research weights stay at Balanced). The random
runs are not imported as start sets: each of their teams played one game, so the top ones are mostly lucky. Six
planets instead of four, to keep the result from fitting four maps. Strategy stays random (strategy_gene false); the
strategy results are a separate question (the AI picks its strategy from the map).

Note on the fitness: "win" is the most victory points at the end, so it rewards points twice (win and points) and
assets once; that suits David's goal (beat the default in a game decided by points). For an economy-only search set
`"fitness": {"win": 0, "points": 0, "assets": 1}`.

## start2 results and the stopping rule (2026-12-01)

start2 (AI version 23, points and assets weighed the same, shrunk ranking) stopped after 11 rounds because the best
shrunk fitness had not improved for 5 rounds. That rule was wrong for this fitness: the fitness is relative to the
other teams of each game, and those get stronger every round, so the best fitness stays flat even while the candidates
improve. `until_stable` now watches the margin over the Balanced teams of the same games (`stable_by` yardstick,
relative assets + relative points, less one SE), a fixed opponent.

What the leaders share after 11 rounds (they beat the Balanced team in 54-69% of their games, by +0.1 to +0.3
relative assets and +0.2 to +0.5 relative points): Points chase and Eco-sphere cover, stockpile 50-70, minimum mines
1, defense orders 2-3, attack margin 125, attack gathering 50, radar cover, factory spare 6, surplus raw (up to 17) and
fuel (3-12) once the jumps let them grow, factory divisor 2, artillery in about half. best.json: g11_c17 (16 games:
+0.31 assets, +0.50 points against Balanced); the steadiest long-played one: g06_c03 (96 games: +0.12 assets, +0.22
points).

Next: confirm.json (the best 3 against Balanced on 4 maps the search did not use), ablation.json (which of the values
carry the result), and continuing start2 with the yardstick stopping rule.

## start2 confirm test (2026-12-01)

The best 3 candidates of start2 against Balanced, versus_first (one candidate and three Balanced teams per game), on 4
maps the search did not use (SNOW_3, GREEN_6, DESERT_5, CRATER_5), 12 seeds, 150 turns, 576 games, no failures.
Differences to the Balanced teams of the same games (relative assets, relative points; a team wins when it has the
highest relative assets + relative points; 25% would be even):

| candidate | search games | assets | points | assets + points | wins | point lead |
|---|---|---|---|---|---|---|
| g06_c03 | 96 | +0.10 ± 0.05 | +0.33 ± 0.09 | +0.43 ± 0.12 | 37% | 39% |
| g09_c03 | 48 | +0.05 ± 0.05 | +0.24 ± 0.09 | +0.29 ± 0.12 | 42% | 43% |
| g11_c17 (best.json) | 16 | +0.07 ± 0.04 | -0.04 ± 0.09 | +0.03 ± 0.12 | 29% | 28% |

- g06_c03 holds up on new maps (ahead on all four) and is the candidate for an "Evolved" preset: Balanced plus
  surplus raw/fuel/gold 1, stockpile 50, Economy first, defense orders 2, artillery, eco-sphere share 3, attack
  gathering 75, Points chase, Eco-sphere cover, factory spare 6.
- g11_c17, the search's best.json after only 16 games, was luck: no gain on points, a small one on assets. It also
  lacks Points chase, the value both good candidates share. The long-played candidate is the trustworthy one.
- Next: the ablation test of g06_c03 (`evolve.py --ablation start2 --candidate g06_c03`, 12 arms, 1,152 games) to see
  which of its 12 values carry the result; then the preset.

## start2 ablation of g06_c03 (2026-12-01)

12 arms, each g06_c03 with one value put back to Balanced, against three g06_c03 teams (versus_first), on GREEN_3,
DESERT_6, SNOW_2 and CRATER_3, 6 seeds, all 4 positions, 150 turns: 1,152 games, none missing. Arm minus the g06_c03
teams of the same game (negative = the value helps; 25% wins would be even; ± one standard error):

| value put back | assets | points | assets + points | wins |
|---|---|---|---|---|
| Points chase | +0.04 ± 0.06 | **-0.42 ± 0.08** | **-0.38 ± 0.13** | 11% |
| artillery | -0.04 ± 0.06 | -0.10 ± 0.08 | -0.14 ± 0.13 | 23% |
| factory spare 6 | -0.02 ± 0.06 | -0.10 ± 0.07 | -0.12 ± 0.12 | 21% |
| stockpile 50 | -0.01 ± 0.06 | -0.05 ± 0.08 | -0.06 ± 0.13 | 19% |
| surplus fuel 1 | +0.01 ± 0.05 | -0.04 ± 0.08 | -0.03 ± 0.13 | 22% |
| defense orders 2 | +0.00 ± 0.05 | -0.04 ± 0.08 | -0.03 ± 0.12 | 26% |
| surplus gold 1 | -0.00 ± 0.06 | -0.01 ± 0.09 | -0.01 ± 0.14 | 23% |
| eco-sphere share 3 | -0.06 ± 0.05 | +0.08 ± 0.08 | +0.02 ± 0.13 | 27% |
| Economy first | +0.03 ± 0.06 | +0.01 ± 0.08 | +0.04 ± 0.13 | 24% |
| surplus raw 1 | +0.01 ± 0.05 | +0.03 ± 0.08 | +0.05 ± 0.13 | 22% |
| attack gathering 75 | +0.01 ± 0.06 | +0.04 ± 0.09 | +0.06 ± 0.14 | 28% |
| Eco-sphere cover | +0.02 ± 0.06 | +0.09 ± 0.08 | +0.10 ± 0.13 | 30% |

- **Points chase carries the result**: without it the team loses 0.42 relative points (t = -5 on points) and wins 11%
  of its games instead of 25%, on all four maps. It costs a little in assets (+0.04 without it, not significant).
- Nothing else is clearly significant (|t| <= 1.1, 12 tests). Weak hints in favour of keeping: artillery and factory
  spare 6 (about -0.1 points each when removed, -0.12 to -0.14 combined), eco-sphere share 3 (assets -0.06 when removed,
  but points +0.08). Hitchhikers (around 0 or slightly better when removed): surplus raw/fuel/gold 1, Economy first,
  defense orders 2, attack gathering 75, stockpile 50. Eco-sphere cover looks slightly harmful (+0.10 when removed, t
  0.8): not proven either way.
- The confirm test's +0.10 assets of g06_c03 against Balanced is not traced to any single value: it is either spread
  over artillery / factory spare / eco-sphere share, or noise of the size of one standard error.
- Proposal for the "Evolved" preset: Balanced + Points chase + artillery + factory spare 6 (+ eco-sphere share 3).
  Before making it the preset: one confirm run (versus_first against Balanced, new maps) of three arms: Points chase
  only, the trimmed set, and full g06_c03.
