# Item 193: Auto picks its strategy by map kind (2026-12-15, AI version 30)

## What changed

A computer team on Auto (level Average and up) used to pick its strategy at random, weighted by map scores of the
original game (continent counts: Tank horde on one-continent maps, Defensive, Scout horde, Espionage and Missiles by the
number of continents, Air and Sea by close and isolated continents...). These weights favour the strategies that do
worst in the tests (Defensive, Tank horde, Scout horde, Espionage), and they never pick the evolved strategies.

Now (src/aiautostrategy.cpp, `AiPlayer::SelectStrategy`):
- The map is measured once: land and coast squares, 8-connected regions. The share of all land in the largest region
  gives the map kind: **continent** (65% or more), **islands** (45% or less), **mixed** (in between).
- The random choice uses weights per map kind, only for the strategies that did best on that kind (table below); a
  strategy the map rules out (no original map score) keeps weight 0; Fortress and the evolved strategies are allowed.
- A strategy another computer team already plays keeps a third of its weight (it was set to 0 before; with only five or
  six strong strategies, zeroing pushed later teams to the weak ones).
- When Auto picks Vanguard, Apex or Sovereign the team gets that strategy's economy, research, phases and commander, as
  if the player had chosen it.
- Clueless and Apprentice keep the original choice. The test switch `smart_strategy` picks the rule in autoplay: 0 map
  kind (the game), 1 the fixed rule of item 167 (combined arms, or air/sea when all land is islands), 2 the original
  map scores.

| map kind | weights |
|---|---|
| continent | Combined arms 10, Fast attack 9, Missiles 8, Vanguard 6, Apex 5 |
| mixed | Combined arms 8, Vanguard 7, Apex 6, Fast attack 5, Missiles 4 |
| islands | Vanguard 10, Air 5, Apex 5, Fortress 4 |

AI version 32 (after test plan 8): Sovereign (6 on continents, 4 on mixed maps) and Combined arms on islands (6) were
dropped.

The 24 original maps (all 112x112): continent CRATER_1, CRATER_4, CRATER_5, CRATER_6, DESERT_3, DESERT_6, GREEN_1,
GREEN_3, GREEN_6, SNOW_1, SNOW_4, SNOW_6; mixed DESERT_1, DESERT_4; islands CRATER_2, CRATER_3, DESERT_2, DESERT_5,
GREEN_2, GREEN_4, GREEN_5, SNOW_2, SNOW_3, SNOW_5.

## Test 1: every strategy on every map (AI version 29, 336 games)

4-team games, 150 turns, expert, 150 start gold, medium resources, all 24 maps, seeds 1 and 2; each game has four
different strategies (each strategy twice per map and seed). Only teams that played the strategy they were given
count (a strategy the map rules out was replaced). Points share / asset share (team / mean of its game, 1.00 even) /
wins (most points; even 25%):

| strategy | all | continent | mixed (2 maps) | islands |
|---|---|---|---|---|
| Vanguard | 1.39/1.03/43% n96 | 1.24/1.00/35% | 1.00/1.00/25% | 1.64/1.07/55% |
| Combined arms | 1.23/1.18/27% n96 | 1.29/1.20/33% | 1.20/1.31/25% | 1.18/1.13/20% |
| Fast attack | 1.05/1.15/29% n94 | 1.23/1.20/38% | 1.08/1.10/38% | 0.83/1.10/16% |
| Apex | 1.31/0.84/45% n96 | 1.29/0.84/38% | 1.39/0.76/38% | 1.31/0.84/55% |
| Sovereign | 1.04/1.05/30% n96 | 1.12/1.10/35% | 0.78/0.95/25% | 0.99/1.01/25% |
| Missiles | 1.03/1.05/21% n96 | 1.25/1.09/27% | 0.68/1.04/25% | 0.84/1.01/12% |
| Air | 1.06/0.93/33% n45 | 0.87/1.01/33% | 1.07/0.73/43% | 1.22/0.94/30% |
| Fortress | 1.11/0.84/38% n96 | 1.05/0.78/33% | 0.91/0.98/12% | 1.23/0.90/48% |
| Espionage | 0.88/1.03/18% n96 | 0.85/1.04/17% | 0.76/0.84/12% | 0.95/1.06/20% |
| Defensive | 0.94/0.94/25% n96 | 0.87/0.97/23% | 1.00/0.98/25% | 1.01/0.89/28% |
| Tank horde | 0.67/1.14/14% n28 | 0.67/1.14/14% | - | - |
| Sea | 0.94/0.82/15% n26 | 1.70/1.18/43% n7 | 0.58/0.73/0% | 0.69/0.66/8% |
| Builder | 0.60/1.00/12% n96 | 0.44/0.84/10% | 0.96/1.05/12% | 0.71/1.18/15% |
| Scout horde | 0.48/0.90/7% n68 | 0.59/1.00/5% | 1.20/1.02/38% | 0.29/0.83/2% |

Teams that fell back to the original Auto choice in the same games: points 0.83, assets 1.00 (continent 0.74/0.93,
islands 0.91/1.07). The weights follow points share + asset share per map kind. The mixed column has only 2 maps and 8
games per strategy: its weights are a blend of the other two.

## Test 2: new Auto against the original Auto (AI version 30, 192 games)

versus_first: one new-Auto team against three teams on the original choice (`smart_strategy` 2), all 24 maps, seeds 3
and 4 (not used for the weights), every slot. Points share / asset share / wins of the new-Auto team:

| version | all | continent | mixed | islands |
|---|---|---|---|---|
| v1 (other weights 1, taken strategies 0) | 1.21±0.08 / 1.02±0.04 / 35% | 1.12 / 1.03 / 31% | 1.34 / 1.12 / 44% | 1.29 / 0.99 / 38% |
| **v2 (shipped: weak strategies 0, taken a third)** | **1.23±0.08 / 1.00±0.05 / 37%** | 1.22 / 1.03 / 37% | 1.20 / 1.07 / 38% | 1.26 / 0.94 / 36% |

In v1 the three original-Auto teams often held Combined arms, Missiles and Fast attack, so the new team got Espionage or
Scout horde on continents (19 of 96). v2 picks only the listed strategies. What v2 played: continent Missiles 27, Fast
attack 24, Vanguard 21, Combined arms 12, Sovereign 6, Apex 5; islands Vanguard 29, Combined arms 26, Fortress 14, Air
6, Apex 5. Vanguard picked by Auto: points 1.69, assets 1.19, wins 54% (n54).

Points gain is clear (+23%, about 3 standard errors; wins 37% against 25%); assets are even. On island maps assets are
a little low (0.94): Fortress (14 picks) trades assets for points.

## Not done here (item 295)

The item asked for more inputs (resource richness, start gold, victory type, team count, clan), loadouts and landing
sites adapted to the map. The loadouts follow the picked strategy already (each strategy has its own Turn-0 shopping);
the rest needs many more games than the cloud runs: test plan 8 (tools/aitest/specs/plan8) on David's PC, read with
tools/aitest/strategy_by_map.py, then item 295 re-tunes the weights (after Sets P, Q, R, which change how strong each
strategy is) and adds richness and gold where they change the best choice.

## Test plan 8 results (David's PC, 2026-12-15)

p8_a (8 064 games, AI version 30: every strategy against three Auto teams, 24 maps, seeds 11-12, standard / rich /
poor resources) and p8_b (1 152 games, AI version 31: one Auto team against three on the original choice). Read with
`tools/aitest/strategy_by_map.py`, through a compact extract of the final rows (`Claude outputs/p8a.jsonl`,
`p8b.jsonl` on David's PC). Points share / asset share / wins (most points, then assets; even 25%).

**p8_b, Auto against the original choice:**

| resources | all | continent | mixed | islands |
|---|---|---|---|---|
| standard | 1.25 / 0.98 / 40% | 1.09 / 0.95 / 31% | 1.39 / 1.02 / 38% | 1.42 / 1.00 / 51% |
| rich | 1.15 / 0.96 / 36% | 1.06 / 0.92 / 32% | 1.29 / 1.09 / 34% | 1.24 / 0.99 / 41% |
| poor | 1.05 / 0.93 / 32% | 0.96 / 0.94 / 25% | 1.00 / 1.01 / 28% | 1.17 / 0.91 / 40% |

Auto wins more everywhere but on poor continents, at a few percent of assets.

**p8_a, each strategy against three Auto teams** (only teams that played the strategy they were given; 96 games per
strategy on continents, 80 on islands, 16 on the 2 mixed maps):

| strategy | continent std | rich | poor | islands std | rich | poor |
|---|---|---|---|---|---|---|
| Vanguard | 1.17/0.96/34% | 1.01/0.87/34% | 1.10/0.95/33% | 0.95/1.04/20% | 1.08/1.03/30% | 1.08/1.06/24% |
| Apex | 1.13/0.80/39% | 1.05/0.72/36% | 1.13/0.94/34% | 1.03/0.92/28% | 1.13/0.93/34% | 1.10/0.99/25% |
| Combined arms | 1.08/1.13/20% | 1.03/1.07/19% | 0.77/1.05/19% | 0.69/1.12/8% | 0.73/1.00/6% | 0.65/1.08/10% |
| Missiles | 0.96/1.13/18% | **1.27/1.32/26%** | 0.84/1.08/22% | 0.70/1.13/8% | 0.89/1.16/11% | 0.79/1.11/15% |
| Fast attack | 0.94/1.09/27% | 1.09/1.26/21% | **1.26/0.98/35%** | 0.64/1.01/5% | 0.66/0.97/9% | 0.97/1.08/21% |
| Fortress | 0.92/0.65/27% | 0.75/0.65/23% | 0.81/0.45/21% | 1.12/0.96/41% | 1.04/1.08/28% | **1.45/0.87/48%** |
| Sovereign | 0.90/0.91/25% | 0.88/0.93/27% | 0.52/0.93/8% | 0.75/0.99/11% | 0.92/1.02/21% | 0.60/1.04/10% |
| Air | 0.78/0.80/23% | 1.03/0.98/29% | 1.00/0.96/29% | 0.78/1.04/18% | 0.98/1.03/26% | 0.99/1.11/21% |
| Espionage | 0.70/0.90/16% | 0.74/0.75/17% | 0.84/0.96/23% | 0.71/1.11/5% | 0.76/1.01/15% | 1.14/1.17/29% |
| Defensive | 0.88/0.99/23% | 0.76/0.99/20% | 0.53/0.90/12% | 0.72/1.02/10% | 0.59/0.96/11% | 0.60/1.02/14% |
| Tank horde | 0.74/1.13/22% | 0.34/0.93/9% | 0.61/0.93/18% | - | - | - |
| Sea, Scout horde, Builder | below 0.75 points nearly everywhere | | | | | |

Findings for item 295 (AI version 30 strategies; Set R since made every team keep more builders):
- Sovereign is below an average Auto team everywhere: dropped from Auto (AI version 32).
- Combined arms is good on continents (standard, rich) but poor on islands (0.65-0.73 points): dropped there (AI
  version 32).
- Resources change the best choice: Missiles on rich continents, Fast attack on poor continents, Fortress on poor
  islands. A richness input to the weights (the `raw_resource` setting) is worth adding.
- Apex and Vanguard are steady everywhere; Fortress only on islands (its assets are low on continents).

## Item 295 (2026-12-21, AI version 44, `smart_strategy = 3`)

Implemented `AiAutoStrategy_GetWeightForGame(kind, strategy, map_allows, ctx)` in `src/aiautostrategy.{hpp,cpp}` behind
autoplay switch `smart_strategy = 3` (leaving `smart_strategy = 0` untouched until Test Plan 21 validates it across
Standard/Rich resources and Normal/`250` starting credits):

- **Continent weights by `raw_resource` (0 poor / 1 standard / 2 rich):**
  - Poor (`0`): Fast attack `13`, Vanguard `10`, Apex `10`, Air `7`, Missiles `5`, Combined arms `3`
  - Standard (`1`): Combined arms `10`, Vanguard `9`, Missiles `8`, Fast attack `7`, Apex `6`
  - Rich (`2`): Missiles `14`, Fast attack `11`, Combined arms `7`, Air `6`, Vanguard `5`, Apex `4`
- **Islands weights by `raw_resource`:**
  - Poor (`0`): Fortress `14`, Vanguard `9`, Apex `9`, Air `7`
  - Standard (`1`): Fortress `10`, Vanguard `9`, Apex `9`, Air `6`
  - Rich (`2`): Vanguard `11`, Apex `11`, Fortress `10`, Air `8`, Missiles `5`
- **Mixed:** average of continent and islands weights (`0` for ruled-out strategies).
- **Starting credits (`start_gold >= 225`, i.e. "Too Much!" `250`):** `+2` to Missiles, Air, and Combined arms (where already allowed).
- **Elimination victory (`VICTORY_TYPE_ELIMINATION`):** halves Fortress and Apex (min `1`), adds `+3` to Combined arms, Missiles, and Fast attack (where already allowed).

Test Plan 21 (`tools/aitest/specs/plan21`, `1,280` games) tests `Auto295` (`smart_strategy=3`) and confirms the
promoted `hold_rich_ground=1` default (`OldAuto` has `hold_rich_ground=0`) across 4 variants: `std_150`, `std_250`,
`rich_150`, `rich_250`.

### Test Plan 21 result (2026-12-21): item 295 closed, the switch stays off

`Auto295` (`smart_strategy=3`) minus Auto, errors clustered by map and seed:

| Against | Games | rel | SE | z |
|---|---:|---:|---:|---:|
| Auto | 256 | +0.032 | 0.033 | +1.0 |
| Turtle | 128 | -0.017 | 0.028 | -0.6 |
| Air | 128 | -0.021 | 0.025 | -0.8 |
| Rush | 128 | +0.014 | 0.088 | +0.2 |
| together | 640 | +0.008 | 0.022 | +0.4 |

Victory points are lower (`-19.5 ± 10.3`). 264 of the 384 games against the styles ended exactly as with Auto: the new
weights rarely change the strategy that is drawn. On rich resources it is `+0.045 ± 0.035`, on standard
`-0.029 ± 0.012`. The strategy scores of Plan 8 that the weights rest on also repeat only moderately (correlation 0.49
between its two seeds). `smart_strategy` stays 0; value 3 stays in the code as a test switch. Poor resources and the
elimination weights were not tested.

## Item 363 (2026-12-25): Apex rarely, the Creeper in long games for points

**Default since AI version 60** (David 2026-12-25), without the score limit, see the results below. David also decided: no more tests to tune what Auto
picks for now.

Two changes behind the test switch `auto_picks` (a sum, default 3 since AI version 60, 0 = Auto as in AI version 59):

| Value | Change | Why |
|---:|---|---|
| 1 | Apex has weight 1 instead of 5 in elimination games on continents of at least 128x128 | All seats of Test Plan 35, part a: Apex 0.64 +- 0.07 of an average team (standard 0.81, rich 0.47, most assets in 4% of its rich games), alive 71%. Missiles 1.14, Combined arms 1.04, Fast attack 1.03, Vanguard 0.90, Creeper 1.21 |
| 2 | The Creeper is one of the picks with a turn limit of 200 or more or a score limit of 400 or more, weight 10 on large continents, 7 on islands and mixed maps, not on small continents | It races for points since AI version 59 (`ai-points-race.md`) |

One Creeper (AI version 59) against three Autos in games for points, 48 games each, 1.00 = average team, even wins = 25%:

| Limit | Points | Wins | Assets | Alive |
|---|---:|---:|---:|---:|
| 150 turns | 0.98 +- 0.11 | 33% | 1.07 | 81% |
| 200 turns | 1.13 +- 0.13 | 41% | 1.20 | 83% |
| score 200 | 0.98 +- 0.14 | 33% | 1.03 | 87% |
| score 400 | 1.05 +- 0.17 | 31% | 1.09 | 85% |

By kind of map, all four together: large continents 1.25 points and 56% wins, islands 1.04 and 34%, mixed 1.00 and 21%, small continents 0.94 and 31%
with only 70% alive.

Checked with 312 short games: Apex is drawn in 1 of 64 seats instead of 7, the Creeper in 32 of 128 seats of long games for points and in none of the 56 in
short games or on a small continent. With the switch off 12 of 12 games are identical.

### Test Plan 36

`tools/aitest/run_plan.sh tools/aitest/specs/plan36`

768 games, AI version 59, 200 turns, new seeds (1087 to 1094):

| Part | Games | Question |
|---|---:|---|
| a | 384 | Elimination on large continents: Auto with `auto_picks` 1, Auto as it is, and a team that always plays Apex, same seat against three Autos |
| b | 192 | Turn limit 200, four large continents, six island and two mixed maps: a team that always plays the Creeper and Auto, same seat |
| c | 192 | Score limit 400: the same |

Auto draws the changed strategy only in one seat of four to nine, so the gain of Auto itself is hard to see (item 295 failed on that). The teams that
always play the strategy show it in every seat.

Rules, set beforehand. Same seat, the four seats of a map and seed count as one:

1. **Apex becomes rare** when the team that always plays Apex is behind Auto in rel with `z` below -2, and Auto with `auto_picks` 1 is not worse than
   Auto (`z` above -2 in rel and in alive).
2. **Auto may pick the Creeper in long games for points** when it is not behind Auto in its share of the points (`z` above -2), is not behind in alive
   (`z` above -2), and wins more games. Read for b and c apart: a limit that fails is left out. A kind of map with `z` below -2 in points is left out too.

### Results of Test Plan 36 (played and read 2026-12-25)

768 games, none failed. Differences to Auto in the same seat, errors by map and seed.

**Part a, elimination on large continents (128 games per arm):**

| Team | rel | alive | rel against Auto | alive against Auto |
|---|---:|---:|---:|---:|
| Auto | 1.00 | 83% | | |
| Always Apex | 0.63 | 80% | -0.370 +- 0.057 (z -6.5) | -2.3% (z -0.7) |
| Auto, `auto_picks` 1 | 1.08 | 84% | +0.081 +- 0.033 (z +2.5) | +0.8% (z +0.4) |

Apex is behind on all 8 maps, with standard (-0.32) and rich (-0.42) resources. **Rule 1 passed: Apex becomes rare.** The +0.081 of Auto is not all
Apex: 91 of the 128 games are the same, Auto had drawn Apex in only 8 of the other 37, and the new weight shifted the draw of the rest (Vanguard
31 to 7 seats, Combined arms 9 to 40).

**Parts b and c, always the Creeper against Auto (96 games per arm):**

| | Points | Wins | Assets | Alive |
|---|---:|---:|---:|---:|
| b, 200 turns, Auto | 1.00 | 25% | 1.00 | 91% |
| b, 200 turns, Creeper | 1.37 (z +3.7) | 53% (z +4.9) | 1.34 (z +3.5) | 85% (z -1.0) |
| c, score 400, Auto | 1.00 | 25% | 1.00 | 94% |
| c, score 400, Creeper | 1.10 (z +1.8) | 36% (z +3.4) | 1.07 (z +1.4) | 84% (**z -2.8**) |

By kind of map, points (z), wins, alive of the Creeper against Auto:

| | Large continents | Islands | Mixed |
|---|---|---|---|
| b, 200 turns | 1.44 (+2.2), 56%, 78% against 91% | 1.44 (+3.6), 58%, 94% against 94% | 0.98 (-0.1), 31%, 75% against 81% |
| c, score 400 | 0.99 (-0.1), 44%, 78% against 91% | 1.17 (+2.6), 35%, 94% against 98% | 1.08 (+0.7), 25%, 69% against 88% |

**Rule 2: passed for turn limits, failed for score limits** (alive z -2.8). So the Creeper may be picked with a turn limit of 200 or more, on large
continents, islands and mixed maps, and not in games with a score limit. To watch: it dies more often on large continents (both parts together -12.5%,
z -2.2), see item 364, and on mixed maps it gains nothing.

**Seen in passing, not a question of the plan, and not followed up (David):** all Auto games on large continents in elimination of Test Plans 35 and 36, each different game once
(339 games): Creeper 1.32 +- 0.08, Missiles 1.12, Fast attack 1.08, Combined arms 1.01, Vanguard 0.85 +- 0.05, Apex 0.64 +- 0.04.
