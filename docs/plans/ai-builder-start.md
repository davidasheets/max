# AI builder start: do more, fully loaded builders jump-start the computer's economy?

Written 2026-11-12 by the coordinating session for a Sonnet test session. **This batch is a test only: no change to
the AI code.** It runs computer-only games, compares the results with David's early economy and writes
`docs/plans/bs-results.md`.

## Question

David's idea: let the computer players start with about 3 constructors and 6 engineers, all full of material, so they
can build mines (and the defense around them) from turn 1. Can they then match his early economy?

David's reference on Rich resources, 250 credits, a 112x112 map: **7 mines at turn 21 and 14 at turn 42** (also used by
`aggregate.py --reference`). For comparison, the best preset reached 2.7 and 3.3 mines in `sg-results.md` E1, and the
main stall was mines planned but waiting for a constructor ("starved queue": 3 or more planned mines waiting for 15 or
more turns in every Early Economy game, from turn 4-17). More builders with material should hit exactly that stall.

## How the computer gets the builders

The test uses the **computer loadouts** that are already in the game (the Loadouts button of the Custom Game Menu,
`src/ailoadout.cpp`). A loadout replaces the computer's own shopping, so the builders are paid for out of its 250
credits, exactly as a human player would pay for them. Autoplay now takes a `loadout` object per team (same format as
the loadout files) and an optional `tag` that is added to the label (commit "Autoplay: per-team loadouts").

| loadout | file | free units | bought | credits |
|---|---|---|---|---|
| Builders 3C 6E | `tools/aitest/loadouts/builders_3c6e.json` | constructor 60, engineer 40, surveyor | 2 constructors with 60, 5 engineers with 40 | 210 of 250 |
| Builders 5C 4E | `tools/aitest/loadouts/builders_5c4e.json` | the same | 4 constructors with 60, 3 engineers with 40 | 230 of 250 |

The rest of the credits become the team's gold. All teams are clan 3 (Von Griffin: no economy advantage, no loadout
rules), so the free units are the ones the loadouts were made for and their extra cargo is bought. The game logs
`AI loadout: team N uses "...": 7 units, 0 upgrade steps, 210 of 250 credits.` for every loadout team.

**Already seen in the smoke tests (12 turns):** the computer's own choice already buys many builders with
`victory_limit` 1000 (David's setting): at turn 1 the Balanced and Early Economy teams had 3-5 constructors and 3
engineers, but with little material (the AI buys them with 0-24). So the loadout arms differ from AI choice mostly by
**full material and more engineers**, not by more constructors; this is why bs2 also has a constructor-heavy loadout
(5C 4E) and Axis Inc. (free extra builders). Record the turn-1 counts of every arm (check 3 below) so the difference
is known for every game; the strategy is random as in a normal game and changes the AI's own purchase.

## Setup

1. Environment as in `DEV-NOTES.md` (dev kit, bundle, original data). Also stage `D:\Games\GoG\MAX\maps\NORMAL_GREEN.WRL`
   and copy it to `/home/claude/run/data/maps/` (autoplay fails with "unknown world NORMAL_GREEN.WRL" without it).
2. Release build for the games (the runner's default binary):
   `cmake --preset linux-x64-release && cmake --build build/linux-x64-release -j16`. If the preset does not
   configure in the container, use the debug binary with `--binary $PWD/build/linux-x64-debug/max-port
   --sec-per-turn 6` (about 3 times slower).
3. `python3 tools/aitest/gen_builder_start.py` writes `tools/aitest/experiments/bs1.json` (16 games) and `bs2.json`
   (8 games). Do not edit the JSON by hand; change the generator.

## Runs

| run | games | turns | arms (4 teams, slots rotated) | maps x seeds | estimated time (release, 2 jobs) |
|---|---|---|---|---|---|
| bs1 | 16 | 80 | Balanced, Balanced + 3C 6E, Early Economy, Early Economy + 3C 6E | NORMAL_GREEN, GREEN_3 x 2101, 2102 | 30-60 min |
| bs2 | 8 | 150 | Early Economy, + 3C 6E, + 5C 4E, Early Economy as Axis Inc. (tag `axis`) | NORMAL_GREEN, GREEN_3 x 2201 | 1.5-3 h |

Every arm plays every slot once per (map, seed), so the position effect (`8b-results.md`: slot 2 1.09 vs slot 3 0.92)
cancels in the means. Settings are David's: Rich resources, 250 credits, Expert, simultaneous, `victory_limit` 1000,
no alien derelicts.

```
cd /home/claude/src/max
python3 tools/aitest/run.py tools/aitest/experiments/bs1.json --jobs 2      # results/bs1
python3 tools/aitest/run.py tools/aitest/experiments/bs2.json --jobs 2      # results/bs2, run after reading bs1
```

Never more than 2 jobs (memory, see `run.py`). A failed game is listed in `failures.jsonl`; run the command again to
retry only the missing games, at most twice, then report it.

## Checks before reading any number

1. `python3 tools/aitest/check_config.py tools/aitest/experiments/bs1.json tools/aitest/results/bs1` prints
   `0 teams with problems` (labels, presets, clan, loadout and tag of every team).
2. Every loadout team has its `AI loadout:` line with `210 of 250` (3C 6E) or `230 of 250` (5C 4E) and no
   `left out from`, `cannot use` or `cannot build` in it: `grep -h "AI loadout" tools/aitest/results/bs1/*.log | sort | uniq -c`.
3. Turn-1 builders per arm: the first metric line of each team (`constructors`, `engineers`, `surveyors`,
   `stored_raw`). Loadout teams must have 3/6 (or 5/4); give the mean and range of the AI-choice teams.

## Analysis

```
cd tools/aitest
python3 aggregate.py results/bs1 --checkpoints 10,21,42,60,78 --reference --base Balanced --md results/bs1/report.md --csv results/bs1/report.csv
python3 aggregate.py results/bs1 --checkpoints 10,21,42,60,78 --base "Early Economy" --md results/bs1/report-ee.md
python3 aggregate.py results/bs1 --checkpoints 21,42,78 --world NORMAL_GREEN --md results/bs1/report-normal.md
python3 stalls.py results/bs1
# bs2 the same with --checkpoints 10,21,42,78,100,150 and --base "Early Economy"
```

Report in `docs/plans/bs-results.md`, n and ± everywhere, tables per label:

- **mines** at 10 / 21 / 42 / 60 / 78 (and 100 / 150 in bs2), with David's 7 and 14 rows, and the paired difference to
  the base arm in the same (map, seed, slot) cell;
- **mined_raw** and **capacity** (income), **mines_waiting** and **mines_building** (is the queue still starved?);
- **constructors**, **engineers**, **builders_idle** (do the extra engineers find work, or do they stand around?);
- **turrets**, **units_combat**, **casualties**, survival and relative asset value (does the economy cost the defense,
  and does the AI lose the builders?);
- from `stalls.md`: the `mining:` reason shares in turns 1-42 and the detectors starved queue, idle builders, plateau
  and no builder, per label.

Answer, in this order:
1. Does the loadout raise the mines at turn 21 and 42 over the same preset without it (Balanced vs Balanced + loadout,
   Early Economy vs Early Economy + loadout)? By how much against David's 7 / 14? Games are not deterministic;
   differences under about 20% (or within one sd of the paired difference) count as noise.
2. What limits it now: no known site (survey), the job limit ("every constructor has enough jobs"), production
   covers the needs, or material? Use the reason shares and the waiting mines. Note how much of the start material is
   still in the builders' cargo at turn 10 if it can be read from the log (`stored_raw` is the complexes' stock).
3. Do the extra engineers do anything useful early (`builders_idle` 2+ for 10 turns, turrets per mine)?
4. bs2: constructors (5C 4E) vs engineers (3C 6E) vs Axis Inc.'s free builders; does the lead hold to turn 150?
5. Recommendation for the coordinating session (no code in this batch), e.g. a starting purchase for Early Economy
   (more constructors with material), a fix for the stall that remains, or "loadouts do not help because ...".

## Rules for the session

- No changes to the game code. Tooling fixes in `tools/aitest/` are fine; say what and why.
- Commit the results doc, the generated experiment files and the small result files (`*.md`, `*.csv`,
  `failures.jsonl`); not the logs, homes or JSONL files of the games (they are large; keep them in the container).
- Commit message trailers as in `DEV-NOTES.md`; never commit `cmake/versions.cmake`.

## For David

The two loadout files can also be used in a normal game: copy them into the `loadouts` folder next to `settings.json`
and pick them for a computer player on the Loadouts screen (clans other than Axis Inc.; for Axis Inc. save one from the
Purchase Menu with the Edit button there).
