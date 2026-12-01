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
   Balanced yardstick, 150 turns, 24 candidates x 12 games per round, 10 rounds. It builds the release game first.
2. Copy the default spec to start from other weights or settings: `start` takes preset names, weight objects, the
   `best.json` of an earlier search and `{"from_random_runs": {"top": 20, "dirs": "all"}}` (the best teams of plan 7 and
   every `run_random_ai` folder). Search the values that the random runs found important first with
   `"mutation": {"values": [...]}`; the rest stay at the start set's values.
3. Watch `tools/aitest/results/evolve/NAME/gen_NNN/report.md` after every round. The search can be stopped (Ctrl+C) and
   started again with the same command and name; `--generations N` raises the number of rounds of a finished search.
4. When the best candidate has held on for some rounds, play `results/evolve/NAME/confirm.json` with
   `tools\aitest\aitest.bat run tools/aitest/results/evolve/NAME/confirm.json` (the best 3 against Balanced on maps the
   search did not use) before turning `best.json` into a preset. Failed games are in `results/evolve/NAME/failures/`
   with their exact entries (item 161 finds their cause).
