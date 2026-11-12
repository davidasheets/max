# SG-T results: early and sustained AI economy growth (Rich resources)

Spec: `batch-sg-tests.md`. Written by the Sonnet batch run; numbers below are measured unless marked otherwise.

## Status (update after every stage)

| stage | state |
|---|---|
| Part A tooling (autoplay config, metrics, run.py log copy, aggregate.py) | done, checked in E0 |
| Part B stalls.py | done, run on the E0 data (works) |
| Part C switches | done (8 switches), checked in E0, see below |
| gen_experiments sg0-sg5 | done (sg4/sg5 take a JSON team spec) |
| E0 | done |
| E1 | done (lean version, see E1: 1 seed, slot 1 only; 12 of the 14 games started finished) |
| E2 | done (3 maps x 1 seed) |
| E3 | done (22 of 23 games with a final record, see E3) |
| E4 | done: round 1 and 2 done (nothing accepted), round 3 done (nothing accepted); final candidate = incumbent. Resume of round 3 (finished): `python3 tools/aitest/run.py tools/aitest/experiments/sg4r3.json --jobs 2 --sec-per-turn 8 --only <minmines10 ids>` |
| E5 | set A partly done (seed 2001, 3 maps = 3 of 9 games); the rest not reached, see E5 |

Resume: `cd /home/claude/src/max && python3 tools/aitest/run.py tools/aitest/experiments/sgN.json --jobs 2`
(run.py skips finished games). Run in the background with `nohup`.

## E0 checks (measured)

Games: `results/sg0` (12), `sg0b` (1), `sg0c` (8, switch checks repeated on seed 4 after the `switch_uses` counter was
added). Failed: 1 (`sg0c/e0_sw_mine_reach`, killed by me, see "Crashes").

| check | result |
|---|---|
| 2 teams, 20 turns | runs, 12 s, exit 0, config lines + metrics present (new fields all filled) |
| 8 teams LARGE_GREEN, 60 turns | 110 s, 8 config lines with the right labels |
| score game limit 500, 150 turns, 4 x Early Economy | plays to the turn limit, clean final records, exit 0 (best team 302 points) |
| score game limit 100, 150 turns | stops at turn 117 when team 4 reaches 102 points: final records written, exit 0 (`e0_score_hit`, 302 s) |
| config lines | `"config":1` per team with label, strategy, all 20 AI economy values as the game uses them, switches; Early Economy values match the preset (mine_turns 8, min_mines 3, builders 3, mines_per_factory 2, stockpile 80, surveyors 2, ...) |
| 4 teams 250 turns NORMAL_GREEN (`e1_ee_normalgreen_s1001_slot1`) | **27.6 minutes** wall (2 games in parallel), see the `turn_ms` curve below |
| unit tests | 72 passed, 1 skipped (`max_tests` does not link the game sources, so the number is that of the debug build of the current tree) |

`turn_ms` curve of the 250-turn game: 0.1-0.3 s per turn up to turn 60, 20-45 s on single turns from turn 67 to 95,
0.3-1.1 s from 100 to 180, then single turns of 60-93 s around turns 185-216, 1.4-3 s at the end. The slow turns are in
`TaskAttack`/`TaskRepair` (`TaskRepair::CreateUnitIfNeeded`, `SelectRepairShop`, `TaskManager::RemoveTask`), not in the
economy code; a palette blit (`World::UpdateColorAnimations` -> `Svga_Blit`) costs about a seventh of the samples.
The game used 2.9 GB of memory at turn 190.

Switch checks (60-turn games, 4 x Early Economy, the switch on team 1 only; "uses" = how often the game asked for the
switch, counted per team, only in teams that set it; the other three teams never counted a use and have the plain
label in their config line):

| switch | uses by team 1 (seed 4) | visible effect in team 1's metrics |
|---|---|---|
| reserve 3 | 61 | none visible (team 1 has 6-8 waiting mines anyway) |
| constructor_cap 12 | 2 | none: team 1 has no heavy plant, so no constructor is built whatever the cap |
| idle_ok 1 | 0 | never reached: no idle constructor with a waiting mine in this game |
| storage_cap 2000 | 524 | none at 60 turns (capacity 100 of 500) |
| survey_ring 1 | 94 | none visible |
| mine_reach 20 | - | game hung (slow-turn bug), the seed 3 run finished |
| factory_per_mines 4 | 60 | none at 60 turns (2 mines) |
| no_end_estimate 1 (victory_limit 60) | 896 | `turns_left` of every team falls below 25 at turn 35; no difference between team 1 and the others can be told from one game |

Honest summary: the switches are wired (config line, label, use counters, only the switch team uses them), but their
effect cannot be shown in 60 turns because **team 1 on NORMAL_GREEN is stuck early in every game seen so far** (seeds 1001,
3 and 4): 1 constructor, 1 light plant, 2 mines and 6-8 planned mines waiting at turn 42-60 (reason in the log:
"every constructor has enough jobs"). Probable cause (not checked further): constructors need a heavy vehicle plant, and the metrics show only a light plant
until turn 60. The effect of each switch is therefore measured in E3 over 200 turns.

## E1: the presets over 250 turns (Rich, 3 maps, ONE seed)

Games (`results/sg1`): 4 teams, David's settings (`victory_limit` 1000), maps NORMAL_GREEN, GREEN_3, DESERT_6, seed
1001. One team of the preset in slot 1 against 3 Balanced (Early Economy, Expansion, Large Map, Fortress with strategy
Fortress), plus 4 x Balanced and 4 x Early Economy on NORMAL_GREEN only. **Cut from the plan** (time: a 250-turn game
needs 12-46 minutes, see the caveats): the second seed, slot 3, 4 x Balanced / 4 x Early Economy on GREEN_3 and
DESERT_6. Run: 14 games started (the 21-game lean list minus the cut ones), 12 finished. Failed: `e1_ee4_normalgreen_s1001` (blocked at turn 197 by an
assertion dialog, `unitinfo.cpp:3619 utility_unit != nullptr`; partial data kept in the folder, not in the tables) and
`e1_lm_green3_s1001_slot1` (killed by the memory limit at turn 226, 5.9 GB). Earlier restarts: three games were
killed by the machine's memory limit when a third game ran at the same time and were run again (`run.py` now never
starts more games than `--jobs` machine-wide). n is team-games: **3 per preset (2 for Large Map)**, 33 for Balanced
(the opponents). With n = 3 only large differences mean anything, and every number is from one seed.

All checks of the labels were made in the config lines before reading: every team of every game has the label of the
table below (script: the `label` of the `config` lines equals the label of the metric lines; `Fortress` games have
strategy 10 in slot 1).

### Relative asset value (1.00 = the mean of the game)

| label | n | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|---|
| Balanced | 33 | 0.99 ± 0.17 | 1.02 ± 0.22 | 1.02 ± 0.36 | 1.04 ± 0.36 | 1.04 ± 0.36 | 0.97 ± 0.36 | 0.91 ± 0.48 | 0.94 ± 0.64 |
| Early Economy | 3 | 1.20 ± 0.05 | 1.10 ± 0.05 | 1.09 ± 0.09 | 0.97 ± 0.08 | 1.04 ± 0.19 | 1.27 ± 0.07 | 1.59 ± 0.33 | 1.75 ± 0.34 |
| Expansion | 3 | 1.08 ± 0.10 | 1.03 ± 0.04 | 1.05 ± 0.22 | 1.03 ± 0.23 | 0.85 ± 0.11 | 0.97 ± 0.18 | 0.95 ± 0.06 | 1.30 ± 0.66 |
| Fortress | 3 | 0.79 ± 0.04 | 0.54 ± 0.02 | 0.50 ± 0.22 | 0.36 ± 0.36 | 0.44 ± 0.57 | 1.18 ± 0.00 | 1.51 ± 0.00 | 0.50 ± 0.87 |
| Large Map | 2 | 1.13 ± 0.07 | 1.20 ± 0.25 | 1.23 ± 0.02 | 1.24 ± 0.02 | 1.06 ± 0.14 | 1.00 ± 0.41 | 1.22 ± 0.25 | 1.22 ± 0.23 |

### mines (David's numbers in the last rows)


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1.5 ± 0.6 | 2.5 ± 1.0 | 3.4 ± 1.3 | 3.9 ± 1.3 | 5.9 ± 2.4 | 8.6 ± 4.1 | 10.0 ± 6.5 | 9.0 ± 6.9 |
| Early Economy | 2.7 ± 1.2 | 3.3 ± 2.3 | 4.0 ± 2.0 | 6.7 ± 0.6 | 17.3 ± 6.7 | 23.3 ± 7.2 | 28.7 ± 2.1 | 29.0 ± 2.0 |
| Expansion | 1.7 ± 0.6 | 3.7 ± 2.9 | 4.0 ± 2.6 | 8.0 ± 3.0 | 9.7 ± 4.5 | 16.7 ± 6.8 | 21.3 ± 13.1 | 21.7 ± 13.6 |
| Fortress | 1.7 ± 1.5 | 2.3 ± 2.1 | 3.3 ± 2.1 | 3.7 ± 3.1 | 13.0 ± 15.6 | 35.0 ± 0.0 | 42.0 ± 0.0 | 14.0 ± 24.2 |
| Large Map | 2.5 ± 0.7 | 4.0 ± 2.8 | 7.0 ± 5.7 | 9.5 ± 3.5 | 10.0 ± 1.4 | 13.5 ± 0.7 | 22.0 ± 0.0 | 22.0 ± 0.0 |
| David, 112 map (NORMAL_GREEN) | 7 | 14 | - | - | - | - | - | - |
| David, LARGE_GREEN | - | - | 28 | - | - | - | - | - |

### mined_raw: raw material mined per turn


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 16 ± 6 | 22 ± 9 | 29 ± 13 | 36 ± 13 | 50 ± 19 | 67 ± 28 | 74 ± 51 | 67 ± 54 |
| Early Economy | 22 ± 13 | 22 ± 14 | 22 ± 11 | 42 ± 7 | 104 ± 26 | 131 ± 34 | 162 ± 31 | 161 ± 31 |
| Expansion | 15 ± 3 | 29 ± 26 | 30 ± 25 | 55 ± 20 | 83 ± 46 | 112 ± 73 | 133 ± 121 | 134 ± 123 |
| Fortress | 9 ± 8 | 12 ± 11 | 14 ± 12 | 9 ± 16 | 60 ± 84 | 129 ± 0 | 207 ± 0 | 69 ± 120 |
| Large Map | 16 ± 3 | 26 ± 18 | 36 ± 9 | 46 ± 18 | 59 ± 16 | 44 ± 62 | 128 ± 23 | 128 ± 23 |

### factories


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1.2 ± 0.7 | 2.4 ± 1.5 | 4.6 ± 2.2 | 6.5 ± 2.2 | 9.4 ± 3.0 | 12.7 ± 3.6 | 14.1 ± 6.8 | 12.8 ± 7.7 |
| Early Economy | 1.3 ± 0.6 | 1.7 ± 1.2 | 5.0 ± 4.4 | 5.3 ± 4.9 | 7.0 ± 5.2 | 10.0 ± 4.0 | 17.0 ± 1.7 | 17.0 ± 1.7 |
| Expansion | 1.0 ± 0.0 | 1.3 ± 0.6 | 3.7 ± 2.9 | 4.0 ± 3.5 | 7.0 ± 1.0 | 10.3 ± 1.5 | 13.3 ± 4.9 | 13.7 ± 4.6 |
| Fortress | 0.3 ± 0.6 | 0.7 ± 0.6 | 1.0 ± 1.0 | 0.7 ± 1.2 | 1.0 ± 1.4 | 8.0 ± 0.0 | 12.0 ± 0.0 | 4.0 ± 6.9 |
| Large Map | 1.5 ± 0.7 | 1.5 ± 0.7 | 4.5 ± 3.5 | 5.5 ± 3.5 | 9.0 ± 4.2 | 10.0 ± 2.8 | 12.5 ± 2.1 | 13.0 ± 1.4 |

### units_combat


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 5 ± 4 | 8 ± 5 | 19 ± 10 | 30 ± 15 | 59 ± 25 | 87 ± 41 | 121 ± 77 | 110 ± 82 |
| Early Economy | 11 ± 6 | 17 ± 8 | 31 ± 6 | 35 ± 6 | 58 ± 32 | 135 ± 39 | 230 ± 44 | 231 ± 45 |
| Expansion | 10 ± 7 | 15 ± 10 | 29 ± 8 | 35 ± 10 | 51 ± 27 | 114 ± 66 | 163 ± 129 | 167 ± 131 |
| Fortress | 1 ± 0 | 2 ± 1 | 6 ± 6 | 7 ± 9 | 24 ± 32 | 127 ± 0 | 250 ± 0 | 84 ± 145 |
| Large Map | 8 ± 8 | 16 ± 9 | 27 ± 4 | 40 ± 3 | 57 ± 37 | 88 ± 103 | 155 ± 89 | 158 ± 84 |

### turrets


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1 ± 1 | 4 ± 3 | 9 ± 7 | 14 ± 9 | 26 ± 14 | 37 ± 17 | 46 ± 29 | 42 ± 31 |
| Early Economy | 1 ± 0 | 7 ± 5 | 14 ± 11 | 17 ± 13 | 23 ± 14 | 57 ± 9 | 97 ± 22 | 97 ± 20 |
| Expansion | 1 ± 1 | 6 ± 6 | 17 ± 15 | 21 ± 19 | 28 ± 24 | 51 ± 34 | 70 ± 37 | 72 ± 36 |
| Fortress | 1 ± 0 | 2 ± 1 | 5 ± 5 | 7 ± 8 | 22 ± 30 | 86 ± 0 | 130 ± 0 | 43 ± 75 |
| Large Map | 1 ± 0 | 7 ± 4 | 16 ± 11 | 20 ± 13 | 24 ± 2 | 22 ± 18 | 38 ± 4 | 40 ± 2 |

### asset value


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 362 ± 75 | 560 ± 154 | 1003 ± 385 | 1413 ± 557 | 2480 ± 957 | 3551 ± 1475 | 4409 ± 2496 | 4030 ± 2729 |
| Early Economy | 448 ± 61 | 622 ± 119 | 1159 ± 469 | 1501 ± 591 | 2832 ± 1087 | 5108 ± 1065 | 7709 ± 1356 | 7756 ± 1358 |
| Expansion | 386 ± 31 | 595 ± 87 | 1152 ± 434 | 1466 ± 368 | 2367 ± 805 | 4396 ± 2005 | 5514 ± 3535 | 5599 ± 3599 |
| Fortress | 287 ± 33 | 278 ± 49 | 436 ± 246 | 459 ± 504 | 1126 ± 1461 | 4321 ± 0 | 7736 ± 0 | 2590 ± 4486 |
| Large Map | 418 ± 38 | 612 ± 86 | 1205 ± 477 | 1672 ± 636 | 2384 ± 1182 | 3686 ± 2700 | 6016 ± 2474 | 6091 ± 2331 |

### Survival and rank


| label | team-games | survival | mean rank by asset_value | mean rank / teams |
|---|---|---|---|---|
| Balanced | 33 | 91% | 2.67 | 0.56 |
| Early Economy | 3 | 100% | 1.00 | 0.00 |
| Expansion | 3 | 100% | 2.33 | 0.44 |
| Fortress | 3 | 33% | 3.00 | 0.67 |
| Large Map | 2 | 100% | 1.50 | 0.17 |

### 4 x Balanced (4 games... 1 game, NORMAL_GREEN) and the 4 x Early Economy game

4 x Early Economy did not finish (assertion hang at turn 197), see above. 4 x Balanced, 1 game:


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1.5 ± 0.6 | 2.8 ± 1.5 | 3.5 ± 1.3 | 3.8 ± 1.0 | 5.8 ± 2.6 | 6.5 ± 3.5 | 7.0 ± 5.2 | 7.0 ± 5.2 |


| label | turn 21 | turn 42 | turn 78 | turn 100 | turn 150 | turn 200 | turn 250 | final |
|---|---|---|---|---|---|---|---|---|
| Balanced | 1.0 ± 0.0 | 2.0 ± 0.8 | 4.0 ± 1.8 | 5.8 ± 2.6 | 10.0 ± 2.6 | 10.8 ± 5.9 | 11.5 ± 10.5 | 11.2 ± 10.8 |

### Stall report of the presets (`results/sg1/presets-stalls.md`)


| label | n | turns 1-42 | turns 43-100 | turns 101-175 | turns 176-250 |
|---|---|---|---|---|---|
| Balanced | 36 | 0.59 (n=36) | 0.21 (n=36) | 0.44 (n=34) | 0.29 (n=33) |
| Early Economy | 3 | 0.79 (n=3) | 0.57 (n=3) | 2.00 (n=3) | 0.93 (n=3) |
| Expansion | 3 | 0.87 (n=3) | 0.75 (n=3) | 0.76 (n=3) | 1.02 (n=3) |
| Fortress | 3 | 0.56 (n=3) | 0.23 (n=3) | 0.89 (n=3) | 0.49 (n=3) |
| Large Map | 3 | 0.79 (n=3) | 0.86 (n=3) | 0.98 (n=3) | 1.13 (n=2) |

Reasons why no mine was planned (share of the logged team turns; the full tables are in the file):


#### Turns 1-42

| label | log turns | production covers the needs | no known site | every constructor has enough jobs | too close to the end of the game | too few mines for a factory | other building jobs first | maximum mines reached | mine planned | other |
|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 1512 | 48% | 33% | 6% | 0% | 0% | 5% | 0% | 8% | 0% |
| Early Economy | 126 | 16% | 40% | 41% | 0% | 0% | 0% | 0% | 2% | 0% |
| Expansion | 126 | 21% | 38% | 39% | 0% | 0% | 0% | 0% | 2% | 0% |
| Fortress | 126 | 59% | 33% | 0% | 0% | 0% | 0% | 0% | 8% | 0% |
| Large Map | 126 | 29% | 23% | 43% | 0% | 0% | 0% | 0% | 5% | 0% |

#### Turns 101-175

| label | log turns | production covers the needs | no known site | every constructor has enough jobs | too close to the end of the game | too few mines for a factory | other building jobs first | maximum mines reached | mine planned | other |
|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 2700 | 79% | 10% | 4% | 0% | 0% | 2% | 0% | 6% | 0% |
| Early Economy | 225 | 97% | 0% | 0% | 0% | 0% | 0% | 0% | 3% | 0% |
| Expansion | 225 | 97% | 0% | 0% | 0% | 0% | 0% | 0% | 3% | 0% |
| Fortress | 225 | 41% | 55% | 0% | 0% | 0% | 0% | 0% | 4% | 0% |
| Large Map | 225 | 91% | 6% | 0% | 0% | 0% | 0% | 0% | 3% | 0% |

#### Turns 176-250

| label | log turns | production covers the needs | no known site | every constructor has enough jobs | too close to the end of the game | too few mines for a factory | other building jobs first | maximum mines reached | mine planned | other |
|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 2616 | 64% | 19% | 6% | 0% | 0% | 3% | 0% | 8% | 0% |
| Early Economy | 225 | 46% | 52% | 0% | 0% | 0% | 0% | 0% | 2% | 0% |
| Expansion | 225 | 81% | 16% | 0% | 0% | 0% | 0% | 0% | 3% | 0% |
| Fortress | 224 | 33% | 65% | 0% | 0% | 0% | 0% | 0% | 1% | 0% |
| Large Map | 197 | 87% | 7% | 0% | 0% | 0% | 0% | 0% | 6% | 0% |

#### Detectors


Cell: share of team-games in which it fired; median first turn; mean turns when it fired. Full storage also gives the material mined in those turns (mean over the team-games where it fired).

| label | n | plateau | starved queue | no builder | no surveyor | full storage | idle builders | power | end estimate | slow turn |
|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 36 | 100%, t26, 91 turns | 47%, t72, 79 turns | 0% | 61%, t57, 66 turns | 11%, t111, 83 turns, lost at most 1270 | 100%, t74, 123 turns | 100%, t109, 49 turns | 0% | 97%, t132, 6 turns |
| Early Economy | 3 | 100%, t45, 57 turns | 100%, t17, 164 turns | 0% | 0% | 33%, t174, 42 turns, lost at most 6802 | 100%, t127, 135 turns | 100%, t110, 81 turns | 0% | 100%, t175, 6 turns |
| Expansion | 3 | 100%, t51, 76 turns | 100%, t8, 169 turns | 0% | 33%, t114, 45 turns | 0% | 100%, t111, 153 turns | 100%, t135, 50 turns | 0% | 100%, t129, 7 turns |
| Fortress | 3 | 100%, t46, 64 turns | 100%, t4, 181 turns | 67%, t123, 34 turns | 33%, t92, 34 turns | 67%, t95, 59 turns, lost at most 1549 | 100%, t1, 124 turns | 100%, t20, 80 turns | 0% | 67%, t125, 6 turns |
| Large Map | 3 | 100%, t46, 69 turns | 100%, t5, 159 turns | 0% | 67%, t46, 36 turns | 0% | 100%, t88, 108 turns | 100%, t105, 65 turns | 0% | 100%, t129, 6 turns |

### E1 reading (n = 3 per preset, one seed: direction only)

- **Early (turn 21 / 42), mines.** Balanced 1.5 / 2.5, Early Economy 2.7 / 3.3, Expansion 1.7 / 3.7, Large Map 2.5 /
  4.0, Fortress 1.7 / 2.3, against David 7 / 14 and the target 6 at turn 42. **No preset reaches the target; Early
  Economy has roughly twice the Balanced mines at turn 21 but the same few at 42** (growth 0.79 mines per 10 turns in
  turns 1-42, Balanced 0.59).
- **Sustained.** Balanced stays flat: 3.9 mines at turn 100, 5.9 at 150, 8.6 at 200, 10 at 250 (0.2-0.4 mines per 10
  turns after turn 42; David: 28 at turn 78 on the large map). Early Economy: 6.7 at 100, **17.3 at 150, 23.3 at 200,
  28.7 at 250** (growth 0.57 per 10 turns in 43-100, **2.0 in 101-175**, 0.93 in 176-250), mined raw per turn 42 / 104 /
  131 / 162 against Balanced 36 / 49 / 66 / 71. Expansion 8.0 / 9.7 / 16.7 / 21.3 and Large Map 9.5 / 10.0 / 13.5 / 22.0 are
  between the two. Targets 20 at turn 100 and 40 at turn 200: **none reached** (Early Economy 6.7 and 23.3).
  Fortress is the odd one out: 3.7 mines at turn 100, 2 of its 3 games eliminated it (survival 33%); the one survivor
  has 35 mines at turn 200 and 42 at 250, which is an effect of being alone against dead teams, not a result.
- **Strength.** Relative assets of Early Economy: 1.20 (21), 1.10 (42), 0.97 (100), 1.04 (150), 1.27 (200), 1.59 (250);
  it ended first in all 3 games (head to head against Balanced 100%, 9 comparisons), with 230 combat units at turn 250
  against 115 for Balanced. At turn 150, when its 17 mines are in place, it is level with Balanced (58 vs 58
  combat units, 2832 vs 2480 assets): the economy pays back after about turn 150. Expansion 0.85 at 150, ends 0.95-1.30;
  Large Map 1.0-1.24. Balanced loses 8% against the field at the end (0.91 at 250; mean over 33 team-games).
- **What stops the growth (stall report).** (1) **Starved queue**: in 100% of the team-games of the four non-Balanced
  presets at least 3 planned mines wait without a constructor for 15 or more turns, from turn 4-17 on, for 136-181
  turns in total; Early Economy has 5 waiting mines at turn 42, 11 at turns 78-100. Balanced fires it in 47% of its
  team-games, from turn 72. Mines are planned faster than they are built. (2) **"production covers the needs"** is the
  reason in 78-97% of the logged turns after turn 43 and 97% for Early Economy in 101-175: the minimum (3 + turn / 8)
  is met, planning stops (S1). (3) **"no known site"** rises to 52% (Early Economy) and 65% (Fortress) in turns
  176-250: with 23-29 mines the known sites are used up on a 112 map (S5). (4) "Every constructor has enough jobs"
  is 39-43% of the logged turns in turns 1-42 for the presets with Builders per mine (S2), 0% later. (5) **Plateau**
  (no new mine for 25 turns) fires in 100% of team-games from turn 26 (Balanced) / 45-51 (presets). (6) **Idle
  builders** (2 or more for 10 turns) fire in every team-game, from turn 74-127 (Early Economy 127); engineers wait
  with nothing to build. (7) **Full storage**: Early Economy fires it in 1 of 3 games (from turn 174, up to 6802
  material mined in those turns, the first sign of S4); Balanced 11%. (8) **No surveyor** for 10 turns: Balanced 61%,
  Early Economy 0%. (9) **No builder**: only Fortress (67%, after it has lost its constructors). (10) **end estimate**
  0% as expected with `victory_limit` 1000. (11) **Slow turn** (>60 s): 97-100% of the games have at least one
  such turn (median first turn 129-175, 6-7 turns each); these are the `TaskAttack`/`TaskRepair` stalls described in E0.
- **power**: fires in 100% of team-games, but these games were run with the first definition of `power_short`, which
  also counted eco-spheres the computer switches off on purpose; the value is not usable for E1 (changed for later
  games, the per-game `ecospheres_off` field now separates them). E3 games and later have the new definition.
- David's reference: Early Economy at turn 42 has 3.3 mines against his 14, and at turn 78 4.0 against his 28 (large
  map); even the best preset needs until turn 150 to reach what he has at turn 42 to 60.

## E2: the old test conditions (end-of-game rule), 3 maps x 1 seed

Games: `results/sg2` (3 games, 100 turns, `victory_limit` 100, Early Economy in slot 1 against 3 Balanced) against the
first 100 turns of the E1 games with `victory_limit` 1000 (the same maps, seed and slot; the turn limit of a game does not
change how the computer plays, so those games are the 1000 side). Cut: second seed. Team 1, mean of 3 maps (n = 3,
nondeterministic games: differences below about 20% are noise):

| turn | 42 | 60 | 75 | 90 | 100 |
|---|---|---|---|---|---|
| mines, limit 100 | 3.3 | 4.3 | 4.7 | 7.0 | 8.3 |
| mines, limit 1000 | 3.3 | 3.3 | 3.7 | 5.7 | 6.7 |
| mined_raw, limit 100 | 29 | 30 | 32 | 51 | 58 |
| mined_raw, limit 1000 | 22 | 21 | 22 | 33 | 42 |
| waiting mines, limit 100 | 4.7 | 6.0 | 7.3 | 6.0 | **0.7** |
| waiting mines, limit 1000 | 5.0 | 7.3 | 10.7 | 10.3 | 10.7 |
| factories, limit 100 / 1000 | 1.0 / 1.7 | 1.7 / 3.3 | 2.7 / 4.7 | 3.0 / 5.0 | 3.3 / 5.3 |
| combat units, limit 100 / 1000 | 13 / 17 | 17 / 24 | 24 / 30 | 30 / 34 | 37 / 35 |
| asset value, limit 100 / 1000 | 521 / 622 | 709 / 839 | 978 / 1115 | 1291 / 1345 | 1473 / 1501 |
| `turns_left` | 58 | 40 | 25 | 10 | 0 |

What the log shows for team 1: in turns 76-100 (fewer than 25 turns left) the reason "too close to the end of the game"
is **42% of the logged turns** with limit 100 (0% with 1000), and "production covers the needs" falls from 68% to 44%.
The queue of waiting mines is emptied (0.7 at turn 100 against 10.7). Built mines and mined material at turn 100 are
**not lower** with limit 100 (8.3 vs 6.7 mines): the difference is inside the noise of three games, and the early turns
differ already at turn 60 (before the rule can act). So: in the earlier 100-turn tests the end rule removed all planning
and constructor orders after turn 75 (the log proves it), but with the slow growth of the tested presets it cost
nothing measurable in the mines at turn 100; it hides the waiting-mine queue (S1/S2 stall) and any growth that would
have come from orders placed after turn 75. For the tests of this batch the rule is out of the way (`victory_limit` 1000).

## E3: one switch at a time (Early Economy + one switch, slot 1, against 3 Balanced; 200 turns)

Games: `results/sg3`, 3 maps x **1 seed (1001)** per switch (seed 2 cut for time), 21 switch games + 2 score games. The base is
the Early Economy team of the E1 game of the same (map, seed, slot) cell (`results/sg1`, first 200 of its 250 turns).
**n = 3 cells per switch and a base of 3 games, each cell one game**: games are not deterministic after about turn 40
(the first 40 turns are identical in all games of a cell: 2 mines and 14 mined_raw at turn 42 on NORMAL_GREEN and GREEN_3 in
every variant, 6 mines on DESERT_6), and the cells of one switch differ by 10-20 mines in the same turn, so **no
difference below about +-5 mines or +-40 mined_raw means anything on its own**. All config lines were checked before reading
(`tools/aitest/check_config.py experiments/sg3.json results/sg3`: 23 games, 0 teams with a wrong label, value or switch).
Failures: 5 games ended without a final record. Four were killed by the machine (exit -9, memory, when a third game ran at
the same time, and one segfault after the known `unitinfo.cpp:3619` assertion) and were **run again with the same config and finished**
(`reserve3` GREEN_3 and DESERT_6, `constructor_cap12` NORMAL_GREEN, `survey_ring1` NORMAL_GREEN; the last one ended at turn
142 because the other three teams were eliminated: a win, so it has no row at 150/200 and "better at 200" uses its last row).
`mine_reach20` NORMAL_GREEN hung in turn 199 (a 180 s turn, then the 4801 s timeout): its data to turn 198 is used.

### Ranked table (paired difference: switch team minus base team of the same cell, mean of 3 cells)

Rank = mean mines difference over turns 100, 150, 200 (the sustained growth); script `tools/aitest/cells.py paired`
(raw per-cell numbers in the output of that script).

| rank | switch | mines 42 | mines 100 | mines 200 | mined_raw 42 | mined_raw 100 | mined_raw 200 | mean mines 100/150/200 | cells better at 100 / 200 | factories 200 | combat units 200 | rel. assets 200 | cells with team destroyed by 200 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | constructor_cap=12 | -0.3 | +1.7 | +5.0 | -1 | +5 | +39 | +1.6 | 2 / 3 of 3 | +1.0 | +34 | +0.32 | 0 |
| 2 | storage_cap=2000 | +0.3 | +1.7 | +0.7 | +8 | +14 | +20 | +0.7 | 2 / 1 of 3 | +2.7 | +32 | +0.39 | 0 |
| 3 | reserve=3 | +1.3 | +2.7 | -1.7 | +7 | +14 | -24 | +0.3 | 2 / 2 of 3 | +1.3 | +27 | +0.05 | 0 |
| 4 | idle_ok=1 | +0.3 | +1.7 | -3.7 | +7 | +11 | -20 | -0.7 | 2 / 1 of 3 | +0.3 | -30 | -0.29 | 1 |
| 5 | survey_ring=1 | -0.3 | +1.0 | -2.0 | -4 | +6 | -28 | -0.8 | 2 / 1 of 3 | +0.3 | -5 | +0.91 | 0 |
| 6 | factory_per_mines=4 | -0.7 | +0.7 | -9.7 | 0 | +16 | -38 | -4.0 | 1 / 0 of 3 | -0.3 | -17 | -0.31 | 1 |
| 7 | mine_reach=20 | +0.3 | -3.0 | -8.3 | +2 | -16 | -68 | -5.9 | 0 / 1 of 3 | -3.3 | -99 | -0.66 | 1 |

"Team destroyed": relative asset value below 0.1 at turn 200 (idle_ok, factory_per_mines: NORMAL_GREEN, the cell where the
team has 2 mines at turn 42 and is the weakest start; mine_reach: DESERT_6, eliminated at turn ~98; the Early Economy base
was eliminated in none of the 3 cells). Per-cell mines at turn 200 (switch vs base, DESERT_6 / GREEN_3 / NORMAL_GREEN):
constructor_cap 24 vs 15, 30 vs 27, 31 vs 28; storage_cap 27 vs 15, 26 vs 27, 19 vs 28; reserve 20 vs 15, 37 vs 27, 8 vs 28;
idle_ok 32 vs 15, 27 vs 27, destroyed vs 28; survey_ring 21 vs 15, 21 vs 27, 22 vs 28. The base itself moves a lot inside a
game (GREEN_3: 25 mines at turn 150, 27 at 200; DESERT_6: 14 and 15), so mines at one turn are a noisy number.

### What each switch does to the stalls (detectors of `stalls.py`, n = 3 team-games each; base = 3 Early Economy games of E1)

| label | plateau (first turn, turns) | starved queue (first turn, turns) | no surveyor | full storage | idle builders (first turn, turns) |
|---|---|---|---|---|---|
| base (Early Economy) | 100%, t45, 57 | 100%, t17, 164 | 0% | 33% (lost up to 6802) | 100%, t127, 135 |
| constructor_cap=12 | 100%, t45, 33 | 100%, t18, 137 | 0% | 0% | 100%, t107, 92 |
| storage_cap=2000 | 100%, t45, 39 | 100%, t18, 134 | 67% | 0% | 100%, t97, 98 |
| reserve=3 | 100%, t46, 36 | 100%, t16, 153 | 67% | 0% | 100%, t116, 93 |
| idle_ok=1 | 100%, t45, 55 | 100%, t15, 137 | 67% | 0% | 100%, t119, 89 |
| survey_ring=1 | 67%, t44, 48 | 100%, t15, 123 | 0% | 0% | 67%, t80, 108 |
| factory_per_mines=4 | 100%, t46, 48 | 100%, t13, 172 | 33% | 0% | 100%, t103, 102 |
| mine_reach=20 | 100%, t45, 36 | 100%, t15, 114 | 33% | 33% (lost up to 341) | 100%, t78, 58 |

Reasons (share of the logged turns): in turns 43-100, "production covers the needs" is 94-96% for constructor_cap,
factory_per_mines, idle_ok, mine_reach, 84% for survey_ring, 74% for reserve (then "no known site" 11% and "every constructor
has enough jobs" 10%) and 63% for storage_cap ("no known site" 30%). So the switches that make the team plan more (reserve,
storage_cap) move the limit to "no known site" in turns 43-100; none of them touches turns 1-42.

### Reading of E3

1. **No switch removes the early stall.** In every game of every variant the "starved queue" detector fires at turn 13-18 and
   lasts 114-172 turns (base 164); mines at turn 42 are the same as the base in two of three cells (2 mines on NORMAL_GREEN and
   GREEN_3, in all 21 games) and the heavy vehicle plant still appears at about turn 55-60 (checked in the metrics of
   NORMAL_GREEN: 1 constructor, 4-8 waiting mines, no mine under construction between turns 20 and 60, light plant at turn 13,
   heavy plant at turn 60). Only DESERT_6, where the team starts with 6 constructors, moves (reserve 10 mines at turn 42
   against 6, storage_cap 7, idle_ok 7; one game each). The 8 switches of Part C act on the sustained phase.
2. **Best by gain: `constructor_cap` 12** (mines +5.0 and mined_raw +39 at turn 200, better than the base in 3 of 3 cells at
   200, no team lost, +34 combat units). It is also the only one that passes the E4 entry rule (more mines at turn 200 in
   every cell, no guard broken). It was not better at turn 150 (-2.0), so even this is not a clean result. Waiting mines at
   turn 200: -4.3 against the base.
3. `storage_cap` 2000 (+0.7 mines but +20 mined_raw, +2.7 factories, +0.39 relative assets, fewer "full storage" cases) and
   `reserve` 3 (the only one that raises mines at turn 42 and 100: +1.3 / +2.7, but -1.7 at 200 because the NORMAL_GREEN team was
   overrun, 8 mines) are the next two. `idle_ok`, `survey_ring`, `factory_per_mines` and `mine_reach` show no gain
   (and mine_reach / factory_per_mines / idle_ok lost one team each, a cost, though one game each).
4. **Costs:** none of the 8 switches reduced factories or combat units except `mine_reach` (the team that was destroyed) and
   `idle_ok`/`factory_per_mines` (also with a team destroyed); survival 3 of 3 cells for constructor_cap, storage_cap,
   reserve, survey_ring.

Worth turning into a real AI economy value (judgement from n = 3 per switch, one seed; none is proven):
- `constructor_cap` (value "Constructors at most", 4-24): **yes**, the only one with a consistent gain, and it is the
  cheapest (one number); candidate to test further in E4/E5.
- `reserve` ("Mines in reserve"): **yes, as the early/mid lever**: the only switch that moves mines at 42 and 100; needs E4 to
  show it does not cost survival.
- `storage_cap`: **maybe**, the signal is in mined_raw and factories, and it removes the full-storage case seen in 1 of 3 base
  games; cheap to try.
- `survey_ring`, `idle_ok`, `factory_per_mines`, `mine_reach`: **no** (no gain here; mine_reach is clearly worse: -8 mines, -68
  mined_raw, a team lost).
- `no_end_estimate`: **not measurable here** (below).

### no_end_estimate in a score game (limit 500, 250 turns, 4 x Early Economy, GREEN_3, seed 1001, **1 map, 1 game each**)

`e3_noend_on_green3_s1001` (switch on teams 1 and 2) and `e3_noend_off_green3_s1001` (no switch). The metric `turns_left`
is the plain estimate without the switch, so it is the same for all teams: it falls below 25 at turn 199 (off) / 204 (on),
when the best team has about 250-300 points. In the "on" game three teams were already dead or without mines at turn
100-150 (team 2, with the switch, had 5 mines at turn 100 and 0 constructors, team 1 won with 30 mines at turn 200), so
the switch cannot be told from the other effects. In the "off" game all four teams were alive at turn 220 and the
team 1 constructors stay at 14 from turn 150 to the end, mines 36 (turn 200) -> 38 (turn 220), the other teams 22 and
19 -> 22 and 21: no collapse of building in the last 25 turns before the end, only no new constructors. The game ended at
turn 222 (off) and 226 (on) with team 1 at 500 points. **Conclusion: with a score limit of 500 the rule starts to act only
in the last 25 turns before a win, so it was not a limit on growth in these games; the S0 effect (a rival's eco-spheres
stopping everyone's building long before the end) needs many eco-spheres and was not seen.** Cut: the second map and seed.

## E4: tuning loop

### Start: the incumbent and why the loop is smaller than the spec

- **Incumbent = Early Economy + `constructor_cap` 12** (label `Early Economy+constructor_cap=12`): the only E3 switch with more
  mines at turn 200 in every cell (3 of 3 cells, the equivalent of "5 of 6") and no guard broken (E3 table).
- **Cut against the spec (time: a 200-turn game takes 8-45 minutes, 2 at a time):** each round has **3 cells (3 maps x slot 1,
  one new seed per round) instead of 6** (slot 3 is not played unless said), and **2 candidates + the incumbent** (9 games),
  so "5 of 6 cells" becomes **3 of 3 cells** (the same share). With one game per cell and a spread of 5-10 mines between
  games of the same setup, a round can only find large effects; every accepted change is a hypothesis for E5.
- Score = mean of (mines at 42 / 14), (mines at 100 / 30), (mined_raw at 200 / best) each capped at 1.5, with
  best mined_raw at turn 200 in E1 and the E3 games = see `cells.py score` (printed with each round). Guards, accept rule
  as in the spec.

### Early screening (not a round; 100-turn games, 3 maps, slot 1, Early Economy + constructor_cap 12 and one change)

Because the first 40 turns of a cell are the same in every game (see E3), the early stall can be screened with cheap 100-turn
games (20-400 s each, `sg4s.json` seed 3000, `sg4s2.json` seed 3002; 57 finished games of the 99 planned; the rest was cut: idle_ok
(1 game), storage_cap, survey_ring, heavy_plant of seed 3000, the seed 3003 set and two replicas of the incumbent).
The incumbent alone has mines at turn 100 of 2, 11, 3, 6, 7, 4 in the six (map, seed) cells it was played in: the noise of one
game is about +-3 mines. **Means over the games (n = number of games):**

| candidate | n | mines 42 | mines 60 | mines 100 | mined_raw 100 | constructors 60 | games better than the incumbent of the same cell (mines 100) |
|---|---|---|---|---|---|---|---|
| incumbent | 6 | 2.2 | 2.7 | 5.5 | 38 | 1.5 | - |
| mine_turns=5 | 6 | 3.0 | 3.5 | 9.2 | 59 | 2.2 | 5 of 6 |
| builders=1 | 6 | 2.7 | 2.8 | 7.5 | 52 | 1.8 | 3 of 6 |
| first=0 | 6 | 2.7 | 3.5 | 7.5 | 43 | 1.8 | 3 of 6 |
| min_mines=10 | 3 | 3.3 | 4.3 | 10.7 | 55 | 2.0 | 2 of 3 |
| reserve=3 | 3 | 3.0 | 3.3 | 9.3 | 61 | 2.0 | 2 of 3 |
| reserve=5 | 3 | 2.3 | 4.0 | 9.0 | 55 | 2.3 | 2 of 3 |
| mines_per_factory=4 | 3 | 3.0 | 3.7 | 8.0 | 55 | 1.7 | 2 of 3 |
| reserve=2 | 3 | 2.0 | 2.7 | 7.3 | 54 | 1.7 | 2 of 3 |
| min_mines=6 | 3 | 2.3 | 3.0 | 7.3 | 40 | 2.0 | 2 of 3 |
| builders=2 | 3 | 2.7 | 3.3 | 6.7 | 31 | 2.0 | 2 of 3 |
| factory_divisor=2 | 3 | 2.7 | 3.0 | 6.7 | 41 | 1.3 | 2 of 3 |
| mines_per_factory=0 | 3 | 2.3 | 2.3 | 6.3 | 47 | 1.3 | 2 of 3 |
| surveyors=3 | 3 | 2.7 | 3.0 | 6.0 | 41 | 1.7 | 2 of 3 |
| stockpile=50 | 2 | 2.0 | 2.0 | 4.5 | 30 | 1.0 | 1 of 2 |

Reading: (1) **nothing reaches 6 mines at turn 42**: every setting has 2-3.3 on average (the 6 of DESERT_6 in E1 is a map
effect: the team starts with 6 constructors there). (2) Turn 100: every candidate is above the incumbent's 5.5, but the incumbent
has only 6 games, and 15 of 15 candidates above is partly a bad draw of the incumbent (regression to the mean); only
`mine_turns` 5 (5 of 6 games better, 9.2 mines, 59 mined_raw) has enough games to stand out from the noise, then
`min_mines` 10, `reserve` 3, `reserve` 5 with 3 games. (3) The heavy vehicle plant switch `heavy_plant` (new, `AUTOPLAY_SWITCH_HEAVY_PLANT`:
the plant for constructors skips the "jobs per builder" test) changed nothing (80-turn games, NORMAL_GREEN and GREEN_3: 2 mines, 1
constructor and the land plant at turn 60 as in the base), so that test is **not** what keeps the early team from getting
a second constructor. A debug-build run with the AI log was started to find the cause; its log has no team or turn
markers and was not analysed (time). What is measured: on NORMAL_GREEN and GREEN_3 the team has 1 constructor, 2 engineers,
a light plant at turn 13, 2 mines at turn 20, no mine under construction from turn 20 to turn 60 while 4-8 mines wait, and
a land plant at turn 60; the cause is **not found**.
(4) One game hung (30 s turns and 3.4 GB at turn 34, killed by me: `e4s_stock50_desert6_s3000_slot1`; the slow-turn bug again).

### Round table (score and guards by `cells.py score DIR --best-raw 174`; best mined_raw at turn 200 in the finished E1 games = 174)

Score = mean of min(mines42/14, 1.5), min(mines100/30, 1.5), min(mined_raw200/174, 1.5) of the slot 1 team, mean over the 3 cells.
Guard "assets": relative asset value at turn 200 at least 0.9 of the incumbent's; "units": combat units at turn 150 at least 0.6
of the Balanced teams' mean in the same game; "elim": not more eliminated cells than the incumbent. Timeouts: none new.

#### Round 1 (seed 3001, NORMAL_GREEN / GREEN_3 / DESERT_6, slot 1, 200 turns; both candidates target the early stall)

| name | cells | score | mines 42 / 100 / 200 | mined_raw 42 / 100 / 200 | rel. assets 200 | combat units 150 (Balanced) | eliminated | cells with a higher score than the incumbent | guards | decision |
|---|---|---|---|---|---|---|---|---|---|---|
| incumbent (EE + constructor_cap 12) | 3 | 0.445 | 2.7 / 6.7 / 21.3 | 21 / 61 / 161 | 1.28 | 69 (49) | 0 | - | - | stays |
| + reserve 3 | 3 | 0.392 | 2.7 / 6.0 / 16.3 | 15 / 37 / 137 | 1.10 | 60 (55) | 0 | 0 of 3 | assets FAIL (1.10 < 1.15) | rejected |
| + mine_turns 5 | 3 | 0.378 | 1.7 / 6.0 / 21.3 | 14 / 44 / 143 | 0.99 | 44 (50) | 0 | 0 of 3 | assets FAIL | rejected |

Per cell (score; mines 42/100/200; mined_raw 200), DESERT_6 / GREEN_3 / NORMAL_GREEN:
incumbent 0.77 (5/14/39, 261) / 0.06 (1/1/1, 14) / 0.50 (2/5/24, 207);
reserve 3: 0.72 (5/10/27, 254) / 0.03 (1/1/1, 0) / 0.42 (2/7/21, 156);
mine_turns 5: 0.73 (3/14/32, 266) / 0.00 (0/0/0, 0) / 0.41 (2/4/32, 164).
**GREEN_3 seed 3001 slot 1 is a dead cell**: the team loses its constructor and both engineers in the first 5-10 turns to a
neighbour (casualties 6 at turn 10 in the incumbent), has no factory and never recovers (1 mine, 14-18 waiting mines, no builder) in all
three games, so a round on this cell tells only about the other two. In the two live cells the candidates have mixed results at turn 200 (mine_turns 5: 32 vs 24 mines on NORMAL_GREEN but 32 vs 39 on DESERT_6; reserve 3: 21 vs 24 and 27 vs 39) and no more mines at turn 100 (3 of 4 comparisons) and less mined_raw at 200 (3 of 4), and the score counts the early parts the same. **Accept rule: nothing accepted.** The incumbent stays. The
early screening (100-turn games) showed mine_turns 5 and reserve 3 as the best early candidates; this round did not confirm
it with the 200-turn score, in line with the spread of single games (+-3 mines at turn 100 for identical setups).

#### Round 2 (seed 3004, same 3 maps, slot 1, 200 turns; candidates for the "production covers the needs" stall and full storage)

| name | cells | score | mines 42 / 100 / 200 | mined_raw 42 / 100 / 200 | rel. assets 200 | combat units 150 (Balanced) | eliminated | cells higher than the incumbent | guards | decision |
|---|---|---|---|---|---|---|---|---|---|---|
| incumbent | 3 | 0.480 | 5.0 / 8.7 / 22.3 | 23 / 62 / 147 | 1.15 | 79 (57) | 0 | - | - | stays |
| + min_mines 10 | 3 | 0.517 | 6.0 / 12.0 / 23.7 | 19 / 67 / 144 | 1.41 | 67 (50) | 0 | 2 of 3 | all ok | **not accepted (2 of 3 < 3 of 3)**, repeated in round 3 |
| + storage_cap 2000 | 3 | 0.359 | 6.0 / 8.3 / 14.7 | 17 / 30 / 64 | 0.74 | 42 (43) | 0 | 2 of 3 | assets FAIL | rejected |

Per cell (score; mines 42/100/200; mined_raw 200), DESERT_6 / GREEN_3 / NORMAL_GREEN: incumbent 0.80 (7/12/35, 288) / 0.07 (2/2/2, 0) / 0.57 (6/12/30, 154);
min_mines 10: 0.92 (8/21/41, 316) / 0.43 (4/10/27, 116) / 0.20 (6/5/3, 0); storage_cap 2000: 0.28 (8/8/7, 0) / 0.20 (4/4/3, 29) / 0.60 (6/13/34, 164).
Seed 3004 starts better than 3001 (5-7 mines at turn 42 for the incumbent on two maps), so the starting position decides the early
numbers more than any setting. GREEN_3 is again a team that loses its builders early (incumbent 2 mines at 200). min_mines 10
wins DESERT_6 (41 mines at turn 200, the highest value of the batch) and GREEN_3 but its NORMAL_GREEN team collapsed (3 mines at 200).
The `storage_cap` result of E3 (rank 2) is not confirmed: 7 mines at turn 200 on DESERT_6.
Rule used for the 3-cell rounds: higher score in 3 of 3 cells. Round 3 repeats min_mines 10 on three new cells and the two rounds are
read together as the spec's 6 cells (accept at 5 of 6).

### Early stall diagnosis (new tooling, runs `sgt1`, `sgt2`, `sgdbg`)

- `sgt1` (2 games, 80 turns, NORMAL_GREEN and GREEN_3 seed 1001): the new switch `heavy_plant` 1 (`AUTOPLAY_SWITCH_HEAVY_PLANT`, skips the
  jobs-per-builder test for the heavy plant while mines wait) changes nothing: 2 mines at turn 42/60, land plant at turn 60 as in the base.
- `sgt2` (1 game, 70 turns, NORMAL_GREEN seed 1001, Early Economy): the "AI economy:" line now also carries `heavy plant: <status>`
  (only when autoplay is on). Result: team 1's heavy plant **project exists from turn 1 to the end of the log** ("planned" at turn 1,
  "project exists" at every later logged turn), yet the plant is finished only at turn 55-60 (metrics `factories_land`). So the heavy
  plant is planned in time; the delay is in building it (a constructor, material or priority against the mine jobs), not in planning. Why
  the 1 constructor needs ~55 turns for it is **not found**: the debug-build AI log (`sgdbg`, 2 runs, 54 s each) has no team or turn
  markers and the log filter works the other way round (it excludes), so it could not be read in the time available.
  Next step for the coordinator: log the unit task of the constructor per turn.
- Hang: `e4s_stock50_desert6_s3000_slot1` (30 s turns, 3.4 GB at turn 34) killed by me.

#### Round 3 (seed 3005; repeat of min_mines 10 on three new cells; the second planned candidate mines_per_factory 4 was cut for time)

| name | cells | score | mines 42 / 100 / 200 | mined_raw 42 / 100 / 200 | rel. assets 200 | combat units 150 (Balanced) | eliminated | cells higher than the incumbent | guards | decision |
|---|---|---|---|---|---|---|---|---|---|---|
| incumbent | 3 | 0.335 | 1.7 / 5.3 / 16.0 | 12 / 46 / 123 | 0.98 | 36 (48) | 0 | - | - | stays |
| + min_mines 10 | 3 | 0.289 | 2.7 / 7.0 / 10.0 | 16 / 34 / 77 | 0.61 | 24 (47) | 0 | 1 of 3 | assets FAIL, units FAIL | rejected |

Per cell (score; mines 42/100/200; mined_raw 200), DESERT_6 / GREEN_3 / NORMAL_GREEN: incumbent 0.03 (1/1/0, 0) / 0.33 (2/6/21, 111) / 0.64 (2/9/27, 259);
min_mines 10: 0.69 (4/14/30, 231) / 0.08 (2/3/0, 0) / 0.09 (2/4/0, 0). In each map exactly one of the two teams was destroyed (the incumbent
on DESERT_6, min_mines 10 on GREEN_3 and NORMAL_GREEN), so this round measures survival of the start more than economy. Rounds 2 and 3 read
together (6 cells): min_mines 10 higher in 3 of 6, needs 5. **Not accepted.**

#### E4 outcome

| round | seed | tried | accepted |
|---|---|---|---|
| (screen) | 3000, 3002 | 15 single changes, 100 turns, 57 games | none counted as a round |
| 1 | 3001 | reserve 3, mine_turns 5 (early stall) | none |
| 2 | 3004 | min_mines 10, storage_cap 2000 | none |
| 3 | 3005 | min_mines 10 (repeat) | none |

**Final candidate ("Long Game candidate") = Early Economy + switch `constructor_cap` 12**, i.e. no AI economy value changed, one switch.
It is the only change that passed an entry rule (E3: more mines at turn 200 in 3 of 3 cells), and no E4 change beat it. It has not been shown to
beat plain Early Economy outside E3 (3 games, one seed). The incumbent itself was played 9 times in E4 (3 maps x seeds 3001, 3004, 3005),
mean score 0.45 / 0.48 / 0.34: the spread between seeds is as big as any difference between candidates.

## E5: confirmation (fresh seeds)

**Reached: set A, seed 2001 only: the candidate (Early Economy + constructor_cap 12, slot 1) against 3 Balanced on NORMAL_GREEN, GREEN_3,
DESERT_6, 250 turns, 3 games** (`results/sg5a`, config lines checked: 0 problems). Started and stopped at 22:15 for time: `e5_vsbal_normalgreen_s2002`
(turn 208, with 180 s turns). **Not reached: seeds 2002/2003, 4 x candidate, against 3 Early Economy, 8 teams on LARGE_GREEN, turn based, score game.**
Resume: `python3 tools/aitest/run.py tools/aitest/experiments/sg5a.json --jobs 2 --sec-per-turn 8` (sg5.json holds all the other sets, generated by
`gen_experiments.py --sg sg5 --spec cand.json --turns 250` with cand.json = `{"preset":"Early Economy","switches":{"constructor_cap":12}}`).

Candidate team (mines / mined_raw / combat units / relative assets), n = 1 game per map:

| map | turn 42 | turn 100 | turn 150 | turn 200 | turn 250 | Balanced teams of the same game at turn 200 (mines, assets) |
|---|---|---|---|---|---|---|
| DESERT_6 | 6 / 26 / 6 / 1.32 | 15 / 147 / 37 / 1.44 | 23 / 187 / 119 / 1.66 | 38 / 315 / 265 / 2.03 | 49 / 346 / 411 / 2.19 | 5 (0.79), 0 (eliminated), 18 (1.17) |
| GREEN_3 | 4 / 17 / 10 / 1.00 | 8 / 33 / 44 / 1.04 | 8 / 26 / 89 / 1.18 | 12 / 62 / 79 / 1.03 | 27 / 116 / 118 / 1.21 | 6 (0.92), 4 (0.63), 20 (1.42) |
| NORMAL_GREEN | 6 / 21 / 11 / 1.08 | 11 / 60 / 33 / 0.96 | 19 / 95 / 99 / 1.23 | 19 / 91 / 182 / 1.24 | 23 / 97 / 324 / 1.33 | 9 (0.90), 6 (0.72), 13 (1.13) |
| mean of 3 | 5.3 | 11.3 | 16.7 | 23.0 | 33.0 | |

Against the targets (112 maps): **6 mines at turn 42: reached on 2 of 3 maps (6, 6; 4 on GREEN_3; mean 5.3); 20 at turn 100: not reached
(mean 11.3, best 15); 40 at turn 200: not reached (mean 23.0, best 38 on DESERT_6)**, but it is at 33 at turn 250. Balanced teams in the same games
have 4-5, 4-8 and 10-18 mines at turn 100-200. Guards (this set only): survival 3 of 3 (no elimination of the candidate; one Balanced team was
eliminated); relative assets at turn 150 and later 1.18-2.19, i.e. not below Balanced in any game; combat units at turn 150 99-119 against a
Balanced mean of 73-95 on two maps and 89 against 61 on GREEN_3 (above the 0.6 guard everywhere); full storage fired in 1 of 3 games (110, 24 turns,
at most 5611 material lost, above the 5% target in that game); mean turn_ms not compared (slow turns of 20-180 s in all three games, the known bug).
Detectors of the candidate (n = 3): plateau 100% (t95), starved queue 100% (t89, 71 turns; E1 base: t17, 164 turns), idle builders 100% (t65, 178
turns), power 100% (t60), no surveyor 33%. The early starved queue starts later than in E1, but one seed and 3 games say little.

**Caveat:** this does not show that constructor_cap 12 matters: the plain Early Economy was not played on these seeds. The three games say the
candidate is not worse than Balanced and grows at about the E1 Early Economy rate (E1: 6.7 mines at turn 100, 23.3 at 200), far from 20 / 40.

## Tooling, crashes and slow turns, proposal, caveats

**Tooling added after E3** (all staged or untracked under `tools/aitest/`): `check_config.py` (labels, values, switches of the config lines against the
experiment file), `cells.py` (`paired` per-cell differences, `score` for the E4 score, guards and accept rule; `--partial` includes games without a
final record), new switch `heavy_plant` and the `heavy plant:` field of the autoplay "AI economy:" line (only when autoplay is on; normal games log
and play as before). Release build current, debug unit tests: see the end of this file.

**Crashes, timeouts, slow turns (not hidden):** E1 `e1_ee4_normalgreen_s1001` assertion `unitinfo.cpp:3619` (turn 197); `e1_lm_green3` memory kill (turn
226); E3 `survey_ring1` NORMAL_GREEN segfault after the same assertion (turn 184, rerun finished), three E3 games killed by the machine (exit -9) and
rerun, `mine_reach20` NORMAL_GREEN hung in turn 199 (180 s turn, timeout 4801 s); E4 screen `stock50` DESERT_6 killed by me (30 s turns, 3.4 GB at turn
34); E5 `e5_vsbal_normalgreen_s2002` stopped by me at turn 208. Slow turns above 20 s occurred in nearly every 200-250 turn game
(10-80 per game, 3 s to 180 s each); they are the main reason why a game takes 8 to 45 minutes. Crash reports: `results/crashes/`.

**Proposed preset row (values that exist today):** the candidate equals the Early Economy preset (`builders` 3, `first` 1, `min_mines` 3, `mine_turns` 8,
`mines_per_factory` 2, `stockpile` 80, `surveyors` 2, the rest as the preset): **no value changed**. Switch the candidate needs: `constructor_cap` 12
(today fixed 6 in `TaskManager_IsBuilderShort`). Evidence for it: E3 only (+5.0 mines and +39 mined_raw at turn 200, 3 of 3 cells, one seed). No
value of the dialog was found that improves on Early Economy; the early stall (about 2 mines at turn 42 on NORMAL_GREEN and GREEN_3 whatever the
setting; heavy plant planned at turn 1 but finished at turn 55-60) is not reachable with the existing values and switches, and its cause is open.

**Caveats (games behind each number):** E1 3 games per preset, 1 seed; E2 3 games per side; E3 3 games per switch plus 3 base games, 1 seed; screening 57
games, 1-6 per candidate; E4 rounds 3 cells each (9 games per round, round 3 6 games), slot 1 only, slot 3 never played; a dead cell (GREEN_3 seed 3001,
team loses its builders in 5-10 turns) and single destroyed teams decide several scores; the incumbent's score varies 0.34-0.48 between seeds; E5 3
games. Differences under about 20% (and under +-3 mines at turn 100, +-5 at turn 200) are noise. Cut: E1 second seed and slot 3, E2 second seed, E3
second seed, E4 slot 3 / 3 candidates per round / round 4, E5 beyond seed 2001.
