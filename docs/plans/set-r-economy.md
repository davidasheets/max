# Set R (items 271, 225): why the computer players stop growing (2026-12-15, AI version 30 -> 31)

## David's game against three Builder computer players (saves 11-17, map RANDOM_GREEN_7458)

Read by loading each save in autoplay for 2 turns (team counts from the jsonl, unit counts from a state dump).

| turn | team | mines | constructors | engineers | surveyors | factories | research centers | power stations | habitats | map seen |
|---|---|---|---|---|---|---|---|---|---|---|
| 70 | David | 25 | 9 | 18 | 4 | 3 | 0 | 7 | 0 | 18% |
| 70 | AI (3 teams) | 8-11 | 5-8 | 8-11 | 1-2 | 3-6 | 0-1 | 2-3 | 1 | 13-17% |
| 123 | David | 83 | 17 | 27 | 2 | 10 | 14 | 41 | 10 | 46% |
| 123 | AI | 18-30 | 10-16 | 16-23 | 1-2 | 8-11 | 4-7 | 6-8 | 1-3 | 20% |
| 155 | David | 128 | 29 | 41 | 16 | 26 | 84 | 56 | 45 | 63% |
| 155 | AI | 18-42 | 12-22 | 13-21 | 1-2 | 9-17 | 5-16 | 4-13 | 2-6 | 17-22% |

How David plays: economy first. Few factories until turn 100 and many builders (27 at turn 70 against 16-17); about one
mine a turn from turn 70; surveyors kept going (16 at turn 155); the material goes into research centers, power and
habitats, and gold into upgrades (10 500 gold of upgrades by turn 155 against 1 900-2 800). The computer teams build
armies early (14-28 scouts, rocket and missile launchers) and lose many units (casualties 205-261 by turn 155 against
David's 24).

The AI economy log (`AI economy: team N turn T`) of the three teams at the saved turns: 33 of 50 lines "other building
jobs first", 10 "production covers the needs", 5 "mine planned for the minimum", 2 "no known site". From save 12
played on by the computer for all four teams (8 games to turn 155): "production covers the needs" 946, "mine planned
for the minimum" 471, "other building jobs first" 160, "no known site" 60.

## Why the AI stops

1. **A mine only for a need.** `TaskManageBuildings::PlanMiningJob` plans a mine when the buildings use more than the
   mines give (or the team is below its minimum). Nothing plans mines to grow. In new 4-team games (Auto teams, 150
   start gold) the teams have 5 mines at turn 200.
2. **Mines on water wait.** Of the planned mines that wait (9-11 at a time in a save 12 run), about half wait for water
   platforms ("waiting for platform"), for tens of turns; mine sites are ranked by resources only.
3. **Few constructors.** 5-7 constructors at turn 200 in new games; with "every constructor has enough jobs" a mine is
   not planned at all.
4. **Few surveyors, small known area** (1-2 surveyors, 20% of the map seen at turn 155).

## Tests (test switches, autoplay only, off by default)

New switches: `expand_mines` N (mines beyond the needs, up to N waiting), `survey_per_mines` N (one more surveyor per N
mines, one more while mine sites are short), `mines_first` (mines below the minimum before other building jobs),
`land_mines` (water sites rank after land sites), `expand_queue` (expansion mines wait for a builder instead of being
dropped), `expand_low` (expansion mines at the frontier tier, after the factories). New metric `constructors_idle`.

New games, one test team against three Auto (Balanced) teams, 8 maps (GREEN_3, DESERT_6, SNOW_2, CRATER_3, GREEN_1,
DESERT_4, SNOW_6, CRATER_4), 200 turns; relative assets (team / mean of its game) and points share (1.00 = even):

| arm | games | rel. assets | points share | wins (25% even) | mines | factories | stored raw |
|---|---|---|---|---|---|---|---|
| Auto (the base teams of these runs) | all | 0.98-1.03 | 0.98-1.16 | 23-30% | 5.1-5.4 | 9.2-9.8 | 46-65 |
| Land | 64 | 1.06 ± 0.08 | 1.05 | 27% | 5.9 | 10.2 | 71 |
| Land + factory spare 6 | 28 | 1.02 ± 0.13 | 0.96 | 25% | 5.2 | 10.1 | 62 |
| Land + builders 2 | 32 | 1.04 ± 0.12 | 1.07 | 31% | 5.3 | 9.7 | 63 |
| Expand 5, survey 5, mines first, land | 64 | 1.07 ± 0.10 | **0.62** | 9% | 16.3 | 8.7 | 195 |
| same + build speed By surplus | 64 | 1.03 ± 0.08 | 0.55 | 9% | 16.8 | 8.8 | 250 |
| same + factory spare 6 | 32 | 0.92 ± 0.14 | 0.57 | 12% | 13.6 | 7.4 | 102 |
| Expand 3, survey 6, land + factory spare 6 | 31 | 1.04 ± 0.15 | 0.69 | 16% | 13.0 | 9.3 | 99 |
| Expand 3, survey 6, land + builders 2 or 3 | 32 | 1.03 ± 0.15 | 0.63 | 12% | 13.0 | 9.2 | 87 |

From save 12 / 13 (all four teams played by the computer, to turn 155, 8 games): mines of the three Builder teams 27.6
(base) to 38.2 (expand 5 etc.), assets 6 400 against 6 150: no gain.

**Result: more mines alone cost points.** Expansion triples the mines, but with 5-7 constructors the time goes into mines
instead of eco-spheres (3.8 against 4.9 at turn 200) and factories, and the material piles up (stored raw 4x). The
points share falls to about 0.6, wins to about 10%. The `builders` economy value did not add constructors in these
games (same result with 2 and 3). Land sites first is neutral to slightly positive (not significant at 64 games).

## Item 225: builders first (2026-12-15, AI version 31)

The mine-growth rules failed for lack of constructors, and `ai_economy_builders` keeps builders per mine, so with 5
mines it asks for none. New rules (test switches, now on by default):
- `builder_turns` 10: a team of level Average and up keeps 3 constructors and one more every 10 turns; jobs that wait
  for a constructor order several at once (`TaskManager_IsBuilderShort`).
- `stock_factories` 50: stored material beyond 100 asks for one more factory of the main type per 50.
- `land_mines` 1: land mine sites before water sites.

| arm (one team against three Auto teams, 200 turns) | maps, seeds | games | rel. assets | points share | wins | constructors |
|---|---|---|---|---|---|---|
| builders every 12 turns | 8 maps, seed 5 | 32 | 0.97 ± 0.12 | 0.97 | 28% | 8.9 |
| builders 12 + land + factory spare 6 | 8 maps, seeds 5-6 | 61 | 1.04 ± 0.09 | 1.07 | 28% | 9.5 |
| builders 8 + land + factory spare 6 | 8 maps, seed 5 | 32 | 1.01 ± 0.13 | 1.13 | 34% | 10.2 |
| builders 12 + land + factory spare 6 + stock factories 50 | 8 maps, seed 5 | 32 | 1.02 ± 0.12 | 1.10 | 34% | 9.7 |
| builders 12 + expansion (frontier tier) + factory spare | 8 maps, seed 5 | 32 | 0.94 ± 0.13 | 0.87 | 28% | 8.4 |
| builders 12 + expansion (mine tier) | 8 maps, seed 5 | 32 | 1.04 ± 0.14 | 0.68 | 19% | 9.1 |
| **shipped: builders 10 + land + stock factories 50** | 16 other maps, seed 7 | 62 | 1.03 ± 0.11 | 1.04 | 27% | 9.3 |
| same + factory spare 6 | 16 other maps, seed 7 | 64 | 0.98 ± 0.11 | 1.04 | 28% | 9.3 |

Builder growth is a small, steady gain (the builder arms with land sites and without expansion: 27-34% wins, points
1.04-1.13, about 220
games); mine expansion still costs points even with more builders, so it stays off. The factory spare economy value
was left as it is (Balanced 0).

## Next (open)

- Mine expansion only once eco-spheres and factories are covered (a later item); the switches stay for that.
- Spend the surplus like David: research centers and habitats (not tried yet).
- Test plan 9 done (results below): mine growth stays off.

## Test plan 9 results (David's PC, 2026-12-16, AI version 31)

1 344 games: one team with a switch set against three Auto teams (the AI version 31 defaults: builder growth, land
sites first, stock factories), all 24 maps, seeds 21-22, 250 turns. Points share / asset share / wins (even 25%):

| arm | all (192 games) | continent | islands | mines | stored raw |
|---|---|---|---|---|---|
| Survey (`survey_per_mines` 5) | 1.02 ± 0.07 / 1.03 ± 0.06 / 24% | 1.02 / 1.03 / 21% | 1.01 / 1.01 / 28% | 6.9 | 45 |
| Land (`land_mines` 1, now the default) | 1.00 / 1.00 / 25% | identical to the base teams | | 6.8 | 47 |
| MinesFirst (`mines_first` 1) | 1.00 / 1.00 / 25% | identical: never triggered | | 6.8 | 47 |
| ExpandLow (expansion at the frontier tier) | 1.00 ± 0.07 / 1.01 ± 0.06 / 24% | 1.02 / 1.03 / 25% | 1.00 / 1.01 / 26% | 8.5 | 52 |
| Expand (3 waiting, survey 6, land) | 0.88 ± 0.07 / 1.04 ± 0.07 / 22% | 0.76 / 0.99 / 12% | 0.99 / 1.08 / 31% | 12.8 | 87 |
| ExpandQueue | 0.88 ± 0.07 / 1.05 ± 0.07 / 22% | 0.77 / 1.00 / 12% | 0.97 / 1.09 / 31% | 13.0 | 85 |
| ExpandAll (5 waiting, survey 5, mines first, land) | 0.73 ± 0.06 / 1.01 ± 0.06 / 16% | 0.65 / 0.93 / 15% | 0.86 / 1.12 / 19% | 16.4 | 125 |

(base teams: 6.7 mines, 13.2 factories, 7.4 eco-spheres, 11.5 constructors, 46 stored raw)

Result: mine expansion still costs points on continents (0.65-0.77) even with the builder growth of 225; on islands it
adds a few percent of assets but no points. More surveyors and mines-first do nothing measurable. The mine-growth line
is closed: the switches stay off (kept for later tests), nothing changes in the game.

## Item 298: use material instead of storing it, all together (2026-12-16, test plan 10)

David: the tests changed one thing at a time; try everything together. Material should never pile up: build at x4 unless
material is really short, and when material will pile up within a few turns, build more factories, engineers and
constructors.

What the AI did before (AI version 32): test games use build speed Original (x2 with over 100 stored at Average and up,
never x4); new custom games use By strategy, which is By need for most Auto picks (x1 for most items, x2 for mines and
power, x4 only for mines and power while mining is short), Military x4 for Missiles/Air/Sea/Tank horde. x2 costs twice
the material of x1, x4 three times. Power is already planned at the need (a power generator as soon as use exceeds
generation, counting buildings about to finish), so nothing new there.

New test switches (autoplay only, off by default, results identical with them off, checked on 2 games):
- `fast_build` 1: every builder and factory at x4 when the item can be paid keeping 50 raw in the complex, else x2,
  else x1; By need only while the team must reserve material.
- `surplus_turns` N: "coming raw" = stored raw + N x (full mining capacity - use). Coming raw beyond 100 asks for one
  factory per 50 (with `stock_factories`), and above 150 jobs that wait for a constructor or an engineer order several
  at once, up to 6 of each plus one per 2 mines (units and orders counted).

Test plan 10 (`tools/aitest/specs/plan10`, 1 344 games, all 24 maps, seeds 23-24, 250 turns, one arm against three
Auto teams). "Full" = `fast_build`, `surplus_turns` 5, `expand_mines` 3, `survey_per_mines` 6, `builder_turns` 6, and
the economy values material priority, radar cover, eco-spheres early. The other arms leave one part out:

| arm | what |
|---|---|
| Fast | `fast_build` alone |
| FastSink | `fast_build` + `surplus_turns` 5 |
| Full | everything |
| NoFast | Full without `fast_build` |
| NoSink | Full without `surplus_turns` |
| NoExpand | Full without mine expansion and extra surveyors |
| NoExtras | Full without material priority, radar cover, eco-spheres early and builder_turns 6 |

Smoke test (one map, 150 turns, one game per arm, so only a check that the rules act): alone, x4 hardly happens: the
base teams keep about 50 raw, so nothing is left for x4. With expansion the team has 23-37 mines; the first version kept
a quarter of a large complex as reserve and stored 400 raw, with the fixed 50 reserve it stores about 90 and builds x4
about 90 times by turn 150. A first version ordered builders against units only and reached 48-63 engineers; counting
orders keeps them at 21-25.

### Test plan 10 results (David's PC, 2026-12-16, AI version 32)

Points share / asset share / wins (even 1.00 / 1.00 / 25%), 192 games per arm (continent 96, mixed 16, islands 80);
the standard error of an arm's mean is about 0.07. Extract: `Claude outputs/p10a.jsonl`.

| arm | all | continent | islands | mines | stored raw | eco-spheres | constructors | engineers | x4 / x2 of builds |
|---|---|---|---|---|---|---|---|---|---|
| FastSink | 0.96 / 0.98 / 22% | 0.99 / 1.01 / 24% | 0.95 / 0.96 / 19% | 6.6 | 37 | 6.6 | 11.1 | 12.3 | 3% / 7% |
| NoFast | 0.93 / 1.03 / 24% | 0.90 / 0.99 / 28% | 0.94 / 1.07 / 18% | 12.7 | 86 | 7.7 | 14.1 | 15.4 | 0% / 17% |
| NoExpand | 0.93 / 0.88 / 23% | 0.93 / 0.86 / 24% | 0.91 / 0.86 / 22% | 5.9 | 34 | 6.9 | 10.8 | 11.1 | 4% / 7% |
| Fast | 0.88 / 0.92 / 22% | 0.85 / 0.92 / 23% | 0.93 / 0.94 / 21% | 6.4 | 41 | 6.9 | 10.0 | 11.4 | 4% / 7% |
| Full | 0.86 / 0.96 / 21% | 0.83 / 0.92 / 19% | 0.90 / 0.99 / 24% | 12.0 | 63 | 7.4 | 12.5 | 14.4 | 11% / 9% |
| NoSink | 0.81 / 0.95 / 21% | 0.75 / 0.86 / 21% | 0.85 / 1.00 / 21% | 12.2 | 65 | 6.9 | 11.7 | 14.5 | 11% / 9% |
| NoExtras | 0.77 / 0.97 / 16% | 0.69 / 0.90 / 15% | 0.85 / 1.03 / 15% | 12.3 | 70 | 6.4 | 11.0 | 14.7 | 11% / 10% |
| (base Auto teams) | | | | 6.8 | 44 | 7.2 | 11.1 | 12.3 | 0% / 8% |

What each part did (the arm with it against the arm without it):
- x4 (`fast_build`) costs: Fast 0.88 / 0.92 alone, Full 0.07 points and 0.07 assets below NoFast. x4 pays three times
  the material for the same unit; the AI is short of material, so it ends with fewer units and buildings.
- The surplus rule helps a little: FastSink +0.08 points / +0.06 assets over Fast, Full +0.05 / +0.01 over NoSink.
- The extras (eco-spheres early, material priority, radar cover, a constructor every 6 turns) help: Full +0.09 points
  over NoExtras.
- Mine expansion again trades points for assets: Full -0.07 points / +0.08 assets against NoExpand.
- No arm beats the Auto teams on points; with everything the team still stores 63 raw (base 44).

Result: all together does not beat the Auto AI either; x4 is the worst part for the AI. Everything stays off, AI version
unchanged. Not tested: the surplus rule and the extras without x4 and without expansion (the two parts with a plus).
David's edge in his saves is also in losses (24 units lost by turn 155 against 205-261 for the computer teams), which is
the attack and repair work of Sets P and Q rather than the economy.

## Item 299: towers and units in David's saves, fewer early units (2026-12-16, test plan 11)

David: he builds layered tower cover and few military units; maybe the AI should spend less on units and more on
towers. Saves 12-18 (turns 70-157, team 0 David, teams 1-3 Builder computer players; save 10 is the same turn as
save 18), read with autoplay `load` + `player_load` + `dump_turn`. Cover = towers whose range reaches a square of the
building (ground: gun, artillery, missile turrets; air: anti-air), buildings without roads, connectors, slabs and
platforms:

| turn | team | buildings | ground towers | AA | ground cover 3+ | air cover 3+ | range missile / AA / gun |
|---|---|---|---|---|---|---|---|
| 70 | David | 71 | 16 | 8 | 74% | 21% | 13 / 11 / 7 |
| 70 | AI | 41-49 | 12-20 | 7-15 | 95-100% | 73-88% | 13 / 8 / 7 |
| 123 | David | 233 | 44 | 26 | 84% | 66% | 20 / 15 / 9 |
| 123 | AI | 90-110 | 24-30 | 22 | 84-92% | 80-88% | 14-17 / 11-12 / 8-9 |
| 157 | David | 461 | 77 | 41 | 98% | 93% | 27 / 20 / 12 |
| 157 | AI | 85-171 | 24-40 | 16-32 | 82-98% | 75-94% | 17-20 / 13-14 / 9-10 |

| turn | team | units built (all) | lost (built - alive, start units not counted) | buildings built | military alive |
|---|---|---|---|---|---|
| 102 | David | 59 | 1 | 106 | 16 (11 infantry, 4 bombers) |
| 102 | AI | 80-103 | 26-31 | 38-44 | 14-34 (scouts, mobile AA) |
| 157 | David | 229 | 17 | 398 | 76 (30 bombers, 23 infantry, 11 boats) |
| 157 | AI | 214-265 | 81-113 | 79-114 | 77-120 (scouts, mobile AA) |

Upgrade gold by turn 157: David 10 500, AI 1 900-2 900 (gold mined about 200 a turn against 33-59; the AI holds no
gold). So the AI does not lack tower cover (4-7 towers per 10 buildings against David's 2.6); it lacks tower range
(gold), and it spends early material on units it loses.

New test switches (autoplay only, off by default, results identical with them off, checked on 2 games):
- `early_units` N: until turn N a team orders no combat unit (mobile, with attack, not a builder) while it has 4 plus
  one per 8 buildings (units and orders counted); orders whose root task is base defense (defense reserve or
  assistant) are never held back. `TaskManager_IsCombatUnitCapped`, in `TaskManager::CreateUnit` and
  `TaskObtainUnits::RequestUnits`. In a smoke game the team kept 12-14 combat units at turn 100 (cap 13).
- `tower_upgrades` 1: `AiPlayer::ChooseUpgrade` first considers range and attack of the towers the team has 2 or
  more of; the gold is kept for them until it is enough.
- Gold: the economy value surplus gold (15) asks for gold production beyond the needs.

Test plan 11 (`tools/aitest/specs/plan11`, 1 344 games, all 24 maps, seeds 25-26, 250 turns, one arm against three
Auto teams):

| arm | what |
|---|---|
| Units | `early_units` 100 |
| Towers | `tower_upgrades` |
| Gold | surplus gold 15 |
| TowersGold | towers + gold |
| Full | units + towers + gold |
| SinkExtras | `surplus_turns` 5, `builder_turns` 6, material priority, radar cover, eco-spheres early (the two parts of plan 10 with a plus, without x4 and expansion) |
| FullPlus | Full + SinkExtras |

### Test plan 11 results (David's PC, 2026-12-16, AI version 32)

Points share / asset share / wins (even 1.00 / 1.00 / 25%), 192 games per arm (continent 96, mixed 16, islands 80),
standard error about 0.07. Extract: `Claude outputs/p11b.jsonl`. Combat units counts towers too.

| arm | all | continent | islands | combat units t250 | upgrade gold | gold mined / turn | casualties | eco-spheres | kills value |
|---|---|---|---|---|---|---|---|---|---|
| SinkExtras | 1.05 / 0.98 / 29% | 1.05 / 0.94 / 31% | 1.05 / 1.02 / 26% | 118 | 1 040 | 11.5 | 178 | 8.9 | 2 366 |
| Gold | 0.98 / 1.00 / 23% | 0.98 / 1.01 / 22% | 1.00 / 1.01 / 25% | 113 | 1 290 | 13.7 | 180 | 8.7 | 2 564 |
| Units | 0.95 / 0.96 / 21% | 0.90 / 0.93 / 21% | 0.98 / 0.96 / 21% | 111 | 1 192 | 12.1 | 171 | 8.1 | 2 424 |
| Towers | 0.92 / 0.93 / 19% | 0.93 / 0.91 / 21% | 0.91 / 0.94 / 16% | 112 | 1 130 | 12.0 | 184 | 8.4 | 2 077 |
| FullPlus | 0.87 / 0.83 / 21% | 0.84 / 0.79 / 19% | 0.91 / 0.88 / 22% | 107 | 1 187 | 12.1 | 169 | 8.6 | 1 798 |
| TowersGold | 0.85 / 0.89 / 18% | 0.85 / 0.87 / 18% | 0.87 / 0.93 / 16% | 107 | 1 220 | 12.4 | 187 | 7.7 | 2 009 |
| Full | 0.85 / 0.89 / 18% | 0.77 / 0.87 / 15% | 0.92 / 0.90 / 21% | 108 | 1 253 | 12.8 | 170 | 7.9 | 1 918 |
| (base Auto teams) | | | | 118 | 1 261 | 13.4 | 177 | 9.0 | 2 688 |

- Tower upgrades first cost: kills value falls from 2 688 to about 2 000 (the gold no longer upgrades the units that
  fight), points 0.92 alone, 0.85 with gold.
- Surplus gold 15 does not raise gold mining (13.7 against 13.4 a turn): the teams have few gold sites; the AI's
  upgrade gold (about 1 250 by turn 250) is a tenth of David's (10 500 by turn 157).
- The unit cap lowers casualties only a little (171 against 177) and costs points (0.95), most on continents (0.90).
- SinkExtras (`surplus_turns` 5, `builder_turns` 6, material priority, radar cover, eco-spheres early) is the only arm
  ahead: 1.05 points share and 29% wins, the same sign as its parts in plan 10 (+0.05 to +0.09), but within one
  standard error on its own.

Result: the tower and unit-cap ideas do not help against the Auto AI; their switches stay off. SinkExtras is the
candidate default; it needs a confirmation run on new seeds (and its parts apart) before shipping. Plan 12 (vision) only
adds radar scan to the tower upgrades that lost here.

### Test plan 12: vision (2026-12-16)

David: range does not help if the towers can't see the target. In his saves the towers keep scan 4 on every team; the
radars see for them. Turn 157: David 27 radars, scan 35 (missile turrets range 26, AA 20); AI 10-12 radars, scan 22-24.

`tower_upgrades` 2 adds radar scan (team with a radar) to the first upgrades; 1 is unchanged. In a smoke game (150
turns) the Towers arm had missile range 19 with radar scan 18; Vision and VisionRadars reached scan 26-28.

Test plan 12 (`tools/aitest/specs/plan12`, 768 games, all 24 maps, seeds 27-28, 250 turns, one arm against three Auto
teams), kept apart from plan 11 (already running):

| arm | what |
|---|---|
| Towers | `tower_upgrades` 1 (as plan 11, on these seeds) |
| Vision | `tower_upgrades` 2 |
| VisionRadars | Vision + radar cover 1 (more radars) |
| FullVision | `early_units` 100 + Vision + radar cover + surplus gold 15 |

### Test plan 12 results (David's PC, 2026-12-16, AI version 32)

768 games, 192 per arm. Points share / asset share / wins; extract `Claude outputs/p12.jsonl`.

| arm | all | continent | islands |
|---|---|---|---|
| Towers | 0.92 / 0.90 / 22% | 0.90 / 0.88 / 20% | 0.95 / 0.94 / 25% |
| Vision | 0.89 / 0.90 / 22% | 0.84 / 0.87 / 21% | 0.94 / 0.93 / 24% |
| VisionRadars | 0.86 / 0.89 / 19% | 0.79 / 0.84 / 19% | 0.94 / 0.96 / 20% |
| FullVision | 0.85 / 0.82 / 19% | 0.76 / 0.74 / 15% | 0.94 / 0.90 / 22% |

Result: radar scan and more radars do not save the tower upgrades (Towers again 0.92, as in plan 11). The tower line is
closed; `tower_upgrades`, `early_units` stay off.

## Test plan 13: confirm SinkExtras and its parts (2026-12-16)

SinkExtras led plan 11 (1.05 points share, 29% wins) and its parts helped in plan 10, each within the noise. Plan 13
(`tools/aitest/specs/plan13`, 1 344 games, all 24 maps, new seeds 29-30, 250 turns, one arm against three Auto teams)
repeats it and takes it apart. No code change; AI version 32.

| arm | what |
|---|---|
| SinkExtras | `surplus_turns` 5, `builder_turns` 6, material priority, radar cover, eco-spheres early |
| Sink | `surplus_turns` 5 alone |
| Builders6 | `builder_turns` 6 alone (default 10) |
| EcoValues | material priority, radar cover, eco-spheres early |
| EcoEarly | eco-spheres early alone |
| NoSink | SinkExtras without `surplus_turns` |
| NoBuilders | SinkExtras without `builder_turns` 6 |

If SinkExtras holds (with plan 11, 384 games), the parts that carry it become the defaults (AI version raise).

### Test plan 13 results (David's PC, 2026-12-16, AI version 32)

192 games per arm, points share / asset share / wins (standard error about 0.07); extract `Claude outputs/p13.jsonl`.

| arm | all | continent | islands | upgrade gold | eco-spheres |
|---|---|---|---|---|---|
| EcoEarly | 1.01 / 0.97 / 26% | 1.05 / 1.01 / 28% | 0.93 / 0.91 / 22% | 956 | 7.6 |
| Builders6 | 0.98 / 1.01 / 25% | 0.95 / 0.97 / 24% | 1.00 / 1.05 / 25% | 1 029 | 7.9 |
| Sink | 0.95 / 1.00 / 24% | 0.93 / 0.97 / 23% | 0.98 / 1.02 / 26% | 992 | 7.7 |
| EcoValues | 0.86 / 0.84 / 20% | 0.82 / 0.80 / 20% | 0.91 / 0.89 / 22% | 879 | 7.2 |
| SinkExtras | 0.86 / 0.83 / 22% | 0.76 / 0.75 / 20% | 0.97 / 0.92 / 29% | 841 | 7.7 |
| NoSink | 0.85 / 0.83 / 22% | 0.77 / 0.75 / 19% | 0.90 / 0.90 / 26% | 868 | 7.3 |
| NoBuilders | 0.85 / 0.83 / 22% | 0.80 / 0.76 / 22% | 0.91 / 0.91 / 26% | 862 | 7.3 |
| (base Auto teams) | | | | 1 017 | 8.0 |

- SinkExtras does not hold: 0.86 here against 1.05 in plan 11; over both plans about 0.95.
- Every arm with material priority and radar cover loses about 0.14 points and 0.16 assets, and has less upgrade gold
  (840-880 against 1 017); probably material-first mine sites give up gold sites and radar cover spends on radars
  (not tested apart). Eco-spheres
  early alone is even (1.01).
- The surplus rule (0.95) and a constructor every 6 turns (0.98) alone do not beat the current defaults.

Result: no change to the defaults; the economy test line (plans 9-13) is closed. Against the Auto AI the current
economy rules are as good as any variant tried. The gap to David is gold (a tenth of his upgrades) and losses, which
belong to Sets P and Q.

## Bug found

Loading save 10 with David's team handed to the computer crashed (`TaskCreate` read the building of a builder that
reported its building ready but had none). `AiPlayer::BeginTurn` now leaves such a builder alone.
