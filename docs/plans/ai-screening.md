# Screening of Builder's settings (Test Plan 27)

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
