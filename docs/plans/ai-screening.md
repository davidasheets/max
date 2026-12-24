# Screening of Builder's settings (Test Plans 27 and 28)

The settings added since the search that made the Builder preset (`elim144_rich`, AI version 25) were each tested alone,
mostly against Auto teams, and Builder's own values were tuned before they existed. This plan tests 26 settings of Builder at
once: which ones make it stronger, and whether some only help together. It is a first sieve, not a test of a new default.

## How it works

Every team of every game is a Builder (with `counter_build`, as in the game) that has a random mix of the settings: each
setting is changed with a chance of 40%. The start site decides most of a single game, so each setup (map, map seed, start
settings, four mixes) is played four times, each mix once from every seat. That matters more than the number of games: in
Plan 26 the relative assets of a team spread by 0.76 from game to game. With a start of its own for every game 1,024 games
would give an error of about 0.027 on an on/off setting; with the seats rotated about 0.011 is expected (estimated from the
errors of Plan 26, the first half will show the real one). The mixes, the games and the report are made by
`tools/aitest/screening.py`.

## Test Plan 27

`tools\aitest\run_plan.bat tools/aitest/specs/plan27`

About 8 hours. 1,024 games, AI version 51, 250 turns, elimination, 144x144 maps, a quarter each of standard and rich resources with 150 and 250
start gold:

| Half | Games | Setups | Maps |
|---|---|---|---|
| `p27_a_builder_mixes` | 512 | 128 | `ELIM144_GREEN_1`, `DESERT_1`, `CRATER_1`, `SNOW_1` |
| `p27_b_builder_mixes` | 512 | 128 | `ELIM144_GREEN_2`, `DESERT_2`, `CRATER_2`, `SNOW_2` |

| Setting | Builder now | Tried | What it is |
|---|---|---|---|
| `army_plants` | 0 | 1 | some heavy instead of light vehicle plants, a cap on scouts |
| `mine_platforms` | 0 | 1 | water platforms of planned mines before connectors |
| `gold_refineries` | 8 | 5 | mines from which gold refineries are urgent |
| `builder_turns` | 10 | 6, 15 | one more constructor every this many turns |
| `stock_factories` | 50 | 25, 100 | one more factory per this much stored material |
| `survey_per_mines` | 0 | 5 | one more surveyor per this many mines |
| `expand_mines` | 0 | 3 | mines planned beyond the needs |
| `surplus_turns` | 0 | 10 | factories and builders for material that is about to pile up |
| `early_repair` | 0 | 2 | repairs by the value of the trip |
| `siege_turrets` | 0 | 2 | fire from outside the range of turrets |
| `local_force` | 0 | 2 | attacks by the exchange value |
| `adaptive_counter` | 0 | 1 | units by damage efficiency, instead of `counter_build` |
| `adaptive_upgrades` | 0 | 1 | upgrades and research by breakpoints |
| `mines_per_factory` | 2 | 3 | mines kept per factory until turn 60 (3 after it) |
| `factory_spare` | 6 | 0, 10 | one more factory per this much spare material a turn, from turn 36 |
| `build_speed` | Original | By need, By spare mining | outside turns 36 to 60, which play By need |
| `min_mines` | 1 | 6 | mines kept at least |
| `material_priority` | 1 | 0 | mine sites by material first |
| `radar_cover` | 1 | 0 | every building in the scan of a radar |
| `mine_cover` | 0 | 1 | a gun turret for every mine first |
| `defense_orders` | 1 | 2 | turret orders per type and turn |
| `attack_margin` | 125 | 0, 150 | percent of the needed damage an attack wants |
| `attack_gather` | 0 | 75 | percent of an attack that gathers first |
| research `range` | 250 | 175 | research weight |
| research `attack` | 100 | 175 | research weight |
| `phases` | on | off | Builder's own values for the early, middle and late game |

Left out: the five switches against a player behind many towers (`human-fortress-attacks.md`), `hold_rich_ground` (settled in
Plans 21 to 23), `fast_build`, `early_units` and `tower_upgrades` (clearly worse in Plans 10 to 12) and switches that do nothing
for Builder or only together with another one.

Tried before the plan: 96 games of 20 turns and 16 of 250 turns with other seeds, none failed, every team had the settings it
was meant to have. On made-up results with known effects the report finds them, with errors of the right size.

Rules set before the run:

1. A level counts when its effect on rel has a `z` of 3 or more over all games and of 1.5 or more the same way in each half.
2. The levels that count go into a small search of their combinations. What wins there is played against today's Builder
   on new seeds and against Auto, Vanguard and Apex before it becomes a default.
3. A pair is only worth a test of its own with a `z` of 4 or more: 460 pairs are looked at, so 3 comes up by chance.
4. When nothing counts, Builder stays as it is and the settings are closed.

The other settings are changed in every game, so an effect is that of a level among mixes, not on today's Builder exactly; rule
2 covers that. All opponents are Builders too: a setting that only helps against other kinds of play does not show here.

## Results of Test Plan 27 (played and read 2026-12-24)

1,024 games, none failed, all 256 setups complete, every team had the settings it was meant to have. It took about 3.5
hours. The typical error on rel was 0.020, not the 0.011 expected, so an effect below about 0.06 could be missed.

The levels that count (rule 1), `z` in brackets:

| Setting | Builder now | Tried | rel | Half a, b: z | won % | Outcome |
|---|---|---|---|---|---|---|
| `surplus_turns` | 0 | 10 | +0.076 +- 0.020 (+3.8) | +2.4, +2.6 | +5.7 (+4.0) | **better** |
| research `attack` | 100 | 175 | -0.064 +- 0.021 (-3.1) | -1.8, -2.5 | +1.4 (+1.0) | worse |
| `material_priority` | 1 | 0 | -0.103 +- 0.019 (-5.3) | -3.5, -3.1 | -4.3 (-2.9) | worse |
| `build_speed` | Original | By spare mining (8) | -0.149 +- 0.024 (-6.1) | -4.9, -3.7 | -8.9 (-4.8) | worse |
| `min_mines` | 1 | 6 | -0.151 +- 0.020 (-7.4) | -5.5, -4.8 | -5.8 (-3.9) | worse |
| `expand_mines` | 0 | 3 | -0.169 +- 0.020 (-8.5) | -6.3, -6.0 | -4.8 (-3.2) | worse |
| `build_speed` | Original | By need (3) | -0.513 +- 0.024 (-21.8) | -14.0, -16.5 | -29.7 (-20.3) | worse |

- Builder already has the better value of every setting in the table but `surplus_turns`.
- `surplus_turns` = 10 is ahead on all eight maps (+0.06 to +0.11) and in three of the four start settings; with rich
  resources and 250 gold it does nothing (-0.005). In Plan 13 a value of 5 did nothing for Auto (assets 1.00, AI version 32).
- Close, but not counted: `builder_turns` = 6 (+0.053, z +2.3; 15 is behind, -0.051, z -2.3) and `phases` off (+0.039,
  z +2.0, nearly all of it from half b).
- One pair reaches rule 3, `expand_mines` = 3 with `min_mines` = 6 (-0.176, z -4.2). It is worse still than the two apart, so
  it needs no test.
- Only one level is better, so there are no combinations to search (rule 2) and the confirmation comes next.
- By need is by far the worst level, and the phases of Builder play it in turns 36 to 60. That may be why it does a little
  better without the phases. The plan switched the phases only as a whole, so this is a guess: Plan 28 tests it.

## Test Plan 28: the confirmation

`tools/aitest/run_plan.sh tools/aitest/specs/plan28`

1,664 games, AI version 51, 250 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with
150 and 250 start gold, new seeds (801 to 820). About 6 hours at the speed of Plan 27.

| Part | Games | Setup |
|---|---|---|
| `p28_a_vs_builder` | 512 | one team with a change against three of today's Builders, 256 games per arm |
| `p28_b_others_auto` | 384 | Builder, plain and with each change, against three Auto teams, 128 games per arm |
| `p28_c_others_vanguard` | 384 | the same against three Vanguard teams |
| `p28_d_others_apex` | 384 | the same against three Apex teams |

| Arm | Change to Builder |
|---|---|
| `BSurplus` | `surplus_turns` = 10 |
| `BSpeed` | Original build speed in turns 36 to 60 too, instead of By need; the other phase values stay |

Rules set before the run. All are read from the "Paired with Builder" tables, errors clustered by map and seed; "others" is
parts b to d together.

1. `BSurplus` becomes Builder's default when it is ahead in part a with a `z` of 2 or more in rel, and not behind elsewhere:
   `z` above -2 in rel and in alive in part a and over the others, and above -3 in rel against each of the three.
2. `BSpeed` needs a `z` of 3 or more in part a, as it did not come out of the rules of Plan 27, and the same as `BSurplus` for the
   rest.
3. When both pass, the two together are tested before both are switched on. Until then only the one with the higher `z` in
   part a is.
4. An arm that fails stays off, and its setting is closed.

The plan report has a table per part and one over all four parts. The one over the others alone:
`python3 tools/aitest/plan_report.py tools/aitest/specs/plan28 others --out tools/aitest/results/plan28-others.md`

Tried before the plan: ten games of 120 turns with other seeds, none failed. A Builder with its phase values written out, as
`BSpeed` has them but with By need, played exactly like the built-in Builder; `BSpeed` first differed at turn 49.

## Results of Test Plan 28 (played and read 2026-12-24)

1,662 of 1,664 games finished in 4 h 50 min. Two `BSpeed` games of part d crashed before their first turn (see below).
Compared with today's Builder, `z` in brackets:

| Read from | `BSurplus` rel | alive % | `BSpeed` rel | alive % |
|---|---|---|---|---|
| Part a, against Builder | +0.111 +- 0.026 (+4.3) | -0.7 (-0.4) | +0.039 +- 0.024 (+1.6) | +1.7 (+1.3) |
| Parts b to d together | +0.042 +- 0.026 (+1.6) | -0.3 (-0.2) | +0.012 +- 0.020 (+0.6) | +0.3 (+0.3) |
| Against Auto | +0.060 (+1.1) | | +0.022 (+0.8) | |
| Against Vanguard | +0.040 (+1.0) | | 0.000 (0.0) | |
| Against Apex | +0.026 (+0.6) | | +0.014 (+0.3) | |
| Outcome | **passes, the default since AI version 52** | | fails, closed | |

- `BSurplus` wins 4.7 points more of the games against other Builders (z +2.0). Against the other three it is only shown to
  be no worse.
- `BSpeed` failed on part a, which is complete, so the two missing games do not matter. By need stays in turns 36 to 60.
- The change is for the Builder strategy only. The test switch `surplus_turns` still goes over it, 0 is the earlier Builder.
- Checked with 14 games of this plan played again to the end: the new default plays exactly like the old Builder with
  `surplus_turns` = 10, and with 0 exactly like the old Builder.

The two crashes had nothing to do with the computer players. The sound server of WSL hung, the start of the sound failed after
minutes of waiting, and the game used its list of sound effects without having one. The game now plays on without sound, and
test games no longer open the sound device. Both games play to the end now. The wait for the sound server had also held up
the start of many games of Plans 27 and 28, by up to 136 s.
