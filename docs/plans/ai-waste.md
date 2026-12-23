# Less waste: scouts, waiting mines and stored gold (2026-12-23)

David dropped the bomber option of `human-fortress-attacks.md` (it only helps against a fortress with thin anti-air) and
asked for ideas that count in every game. These three came from the games of Test Plans 22 and 23. Every one is a test
switch, off by default, so the AI version stays 48.

## What the games show

Twelve traced games (eight with three Builder teams on four 144x144 maps, four of Auto teams on CRATER_1), beside the metrics of Plans 22 and 23:

| Suspicion | Finding |
|---|---|
| Builder makes too many scouts (94 scouts and fast boats per team by turn 200, against 39 tanks, artillery and launchers) | True, after turn 150. Builder grows with light vehicle plants only, twice as many as heavy ones. More than half of the scouts are ordered by the attack reserve, just to keep those plants busy. Hardly any scout explores, they fight |
| Constructors stand idle while mines wait | Wrong. Nearly all "idle" constructors are under way or fetch material: 24 of 269 had no task, and only 2 of these while a mine waited for a constructor. Of the waiting mines 116 waited for water platforms, 72 for a constructor; for 93 the constructor was on its way. Platforms wait for engineers, who spend about 45% of their time on connectors |
| Gold is saved up instead of spent | It is mined gold in the stores, which only a gold refinery turns into credits. At turn 100 the stores of Builder were at least 80% full in 60% of the cases. Refineries are ordered, but behind all factories: 121 of 185 orders waited for a constructor, while new gold stores came first |

## The switches

| Switch | What it does |
|---|---|
| `army_plants=1` | Teams that expand with light vehicle plants (Builder and the defensive ones): from the fourth on every other one is a heavy vehicle plant. The army gets no more scouts than 6 plus one per 10 other combat units; scouts an attack asks for as spotters are not held back. `2` = the plants without the cap |
| `mine_platforms=1` | Engineers build the water platforms of planned mines before connectors |
| `gold_refineries=N` | From N mines on, the refineries that the mined gold and a twentieth of the stored gold can feed are as urgent as stores, and come before another gold store |

## Tried and changed before the plan

- Heavy plants from the first expansion on cost mines and engineers (light plants make the engineers) and brought no more
  tanks by turn 150. They start with the fourth plant now.
- The first refinery rule ordered one refinery at a time and held back the usual orders: ahead in upgrades at turn 100,
  behind at turn 200. It only adds and raises orders now.

Small games before the plan (Builder, two teams with the switch against two without, both seat orders on GREEN_1,
DESERT_1, CRATER_2 and SNOW_2, 8 games per switch, turn 200, mean per team, with / without):

| | `army_plants=1` | `gold_refineries=8` | `mine_platforms=1` |
|---|---|---|---|
| Scouts | 11 / 69 | 63 / 34 | 55 / 69 |
| Heavy units built | 59 / 24 | 24 / 27 | 27 / 26 |
| Stored gold | 68 / 97 | 30 / 107 | 125 / 181 |
| Gold spent on upgrades | 3,915 / 3,827 | 4,283 / 3,581 | 3,554 / 3,900 |
| Mines | 33 / 40 | 38 / 35 | 37 / 42 |
| Assets | 7,086 / 7,238 | 7,143 / 6,123 | 6,604 / 7,634 |

The start position decides most of a single game (asset ratios from 0.04 to 7), so these games show that a switch does its
work, not that it makes a team stronger. `gold_refineries=1` spends still earlier (338 / 138 at turn 100 with the first
rule) at the cost of mines, so the plan plays 8. `mine_platforms` shows no more mines: after the platform the mine waits
for a constructor. It has its own arm and is not part of `Both`.

## Test Plan 26

`tools\aitest\run_plan.bat tools/aitest/specs/plan26`

1,024 games, AI version 48, half standard and half rich resources, start gold 150 and 250, 128 games per arm and part:

| Part | Games | Setup |
|---|---|---|
| `p26_a_builder_vs_builder` | 512 | One Builder team with a switch against three plain ones, 144x144 maps, elimination, 250 turns |
| `p26_b_auto_vs_auto` | 512 | One Auto team with a switch against three plain ones, eight normal maps, 200 turns |

Arms: `Plants` (`army_plants=1`), `Platforms` (`mine_platforms=1`), `Gold` (`gold_refineries=8`), `Both` (Plants and Gold);
in part a with a B in front.

Rules set before the run. "Ahead" and "behind" are `z` of 2 or more and -2 or less in rel or alive ("Paired with" tables,
errors clustered by map and seed).

1. An arm that is ahead in one part and not behind in the other becomes the default for everybody.
2. An arm that is ahead in one part and behind in the other becomes the default only for the preset where it was ahead.
3. When `Both` passes and is not better than its better half, only that half is switched on.
4. An arm ahead nowhere stays off. With eight comparisons one may pass by chance, so an arm that passes with a `z` below
   2.5 is played again on new seeds first.

## Results (played and read 2026-12-23)

1,024 games, none failed. Each arm against the plain teams of its own games, with standard errors, `z` in brackets:

| Arm | Builder: rel | Builder: alive % | Builder: assets | Auto: rel | Auto: alive % |
|---|---|---|---|---|---|
| Gold | +0.116 +- 0.027 (**4.3**) | +6.8 +- 2.0 (**3.4**) | +1,081 (4.6) | +0.008 (1.1) | -0.5 (-1.0) |
| Both | +0.126 +- 0.028 (**4.5**) | +0.3 +- 2.1 (0.1) | +1,571 (6.4) | -0.009 (-0.8) | 0.0 (0.0) |
| Plants | +0.031 +- 0.026 (1.2) | +1.3 +- 2.2 (0.6) | +640 (3.1) | -0.009 (-0.7) | +0.5 (0.6) |
| Platforms | -0.016 +- 0.020 (-0.8) | -1.6 +- 2.0 (-0.8) | -221 (-1.1) | -0.053 (-0.8) | -1.0 (-0.4) |

- **`gold_refineries=8` passes rule 1**, well above the 2.5 of rule 4. It helps with standard (+0.093) and rich resources
  (+0.140), with 150 and 250 start gold, and on all eight maps (mean rel 1.02 to 1.20). At turn 100 the team holds 169
  gold against 268 and has spent 220 on upgrades against 100; at the end 7,133 against 5,848, with 55 mines against 48.
- Auto hardly has eight mines by turn 200 (7 on average), so the switch does next to nothing there, good or bad.
- **`Both` is not better than Gold** (same maps, seeds and seats: rel +0.007 +- 0.024, assets +586 +- 202, alive -7.8 +- 3.4
  points), so rule 3 keeps `army_plants` off. It does what it should (20 scouts against 107 at the end, 8 heavy plants
  against 2), raises the assets of Builder and its share of games won (+9.4 +- 3.1 points), but neither rel nor alive.
  Auto teams on continents lose a little with it (rel -0.036, z -2.3).
- `mine_platforms` helps nowhere and stays off.
- Played against plain Builder and Auto teams only. The other presets were not tested with the switch.

David made `gold_refineries=8` the default for all computer players on 2026-12-23 (AI version 50). `0` switches it off in a
test game. Specs that measure it against plain teams must now give those teams `gold_refineries=0`.
