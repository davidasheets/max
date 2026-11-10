# Fortress: an AI strategy that builds like David

Written 2026-11-10 by the coordinating session. Source: David's saves from `D:\Games\max-port-dev` (a 4-team game on
NORMAL_GREEN 112x112 at turns 21/31/42, a 7-team game on LARGE_GREEN 255x255 at turns 78/122/147/155/172), read with
`Autoplay_Census` (src/autoplay.cpp; gdb `call Autoplay_Census("/path.json")` in a loaded game). The numbers are the
human team against the computer teams of the same save.

## How David builds (measured)

| | turn 21 | turn 31 | turn 42 | AI best at turn 42 |
|---|---|---|---|---|
| Mining stations | 7 | 10 | 14 | 4 |
| Defensive turrets (gun / AA / missile) | 13 (6/3/4) | 19 (9/5/5) | 25 (11/7/7) | 12 |
| Factories | 0 | 0 | 2 | 4 |
| Mobile combat units | 1 | 1 | 1 | 9 |
| Constructors / engineers | 3 / 7 | 3 / 7 | 3 / 8 | 4 / 6 |
| Radar | 1 | 2 | 3 | 2 |
| Gold vaults | 3 | 5 | 7 | 2 |
| Gold spent on upgrades | 92 | 92 | 92 | 48 |

Large map: 28 mines at turn 78 (AI best 9), 84 at 122, 171 at 172 (AI best 28); 3 factories at 78, 8 at 122, 17 at 172;
mobile combat units 3 at 78, then 28, 49, 66. One complex holds everything. Buildings built outnumber units built about
3 to 1 (AI: 1 to 2).

The pattern:
1. **Mines first and continuously:** about one new mine every 3 turns from the start, never stopping.
2. **Defense grows with the base:** 1.8 turrets per mine on the small map, about 0.9 on the large map; gun, AA and
   missile turrets in about equal numbers (gun a little more), no artillery.
3. **Double coverage:** 90-100% of his buildings and mines are in range of at least 2 gun turrets, 2 AA and 2 missile
   turrets from turn 21 on (80-95% on the large map). The computer players reach 1 (0-30% have 2 gun turrets), because
   their defense assistant asks for coverage 1 and counts a missile turret as gun coverage.
4. **Engineers over constructors:** 7-8 engineers to 3 constructors early, so many small jobs (turrets, connectors,
   storage, radar) run at once.
5. **No army early:** no factory before about turn 35, then factories and a mobile army late, on top of the economy.
6. **Gold early:** vaults from the start and upgrades bought early.

## Why the existing settings cannot produce it

- Batch 8b: even Expansion and Large Map reach 3-6 mines by turn 100. The logs show mines "planned" for many turns
  that are never built (e.g. minimum 6: 3 built, 3 planned from turn 40 to 70), or "no known site" with no surveyor
  left. The limit is carrying out the plan, not the plan: `TaskManageBuildings::CreateBuilding` refuses jobs once
  `builder_count * 2 + 1` jobs wait per builder type, and the computer keeps few builders.
- Defense: `TaskDefenseAssistant` asks `FindDefenseSite(type, ..., value 1, ...)`: one turret of a type per building
  area, one order per type per turn; AA and missile turrets only from difficulty Average; a missile turret clears gun
  sites. There is no setting for any of it.
- Factories: `factory_divisor`/`factory_turns` only speed factories up; nothing delays them.

## Proposal

A new AI strategy **Fortress** (next to Defensive, Missiles, ...; chosen like the others in the choose-player screen and
the AI Strategy dialog) plus an AI economy preset **Fortress**, and three new AI economy values so the behaviour is
also available to other strategies. Every default is the original game.

### New AI economy values
| Value | Range (step) | Default | Fortress | Meaning |
|---|---|---|---|---|
| Defense depth | 1-4 (1) | 1 | 2 | turrets of each type the computer wants in range of every building; a missile turret no longer counts as gun coverage when above 1 |
| Defense orders | 1-4 (1) | 1 | 2 | turret orders per type per turn |
| Builders per mine | Off, 1-10 (1) | Off | 2 | keeps at least one engineer (or constructor, whichever is short of jobs) per this many mines, ordered from the light/heavy plant or bought; and raises the job limit per builder to match |
| First factory | Off, 2-30 mines (2) | Off | 10 | no new factory until the team has this many mines (factories it starts with or captures are kept) |

### Fortress economy preset
Economy first On, Minimum mines 6, Mine every 5 turns, Maximum mines no limit, Surveyors 2, Coordinated On, Stockpile
80%, Factory divisor 4, Factory every Off, plus the four values above (2 / 2 / 2 / 10; David keeps about 1 builder per 1.5 mines). Picking the Fortress strategy
also applies this preset to that team (the player can change it afterwards in AI Economy).

### Fortress strategy
- Purchases: 1 surveyor, 2 constructors, engineers with most of the rest, 1 scanner; no tanks.
- All three defense assistants (gun, AA, missile) at every difficulty from Apprentice; radar as now.
- Research weights preset leaning to Armor/Hits/Range (the turrets), gold upgrades bought early (as David does).
- Factory unit weights once factories exist: mobile AA, missile crawlers, tanks for a late army (the original Defensive
  weights are a good start).

## Batches
- **F-A (Opus):** find out why planned mines are not built (gdb/log in an autoplay game with Minimum mines 6), the
  builder value and job limit, First factory, autoplay metrics for turrets and the double-coverage share.
- **F-B (Opus):** Defense depth and orders in `TaskDefenseAssistant`/`FindDefenseSite`/`ClearDefenseSites`.
- **F-C (Sonnet):** strategy entry (enum at the end so old saves keep their values, names/help in language.json and
  help.json, chooser, AI Strategy dialog, scripter key), the Fortress economy and research presets, README.
- **Tests:** autoplay, 4 teams on two 112 maps and LARGE_GREEN, Fortress against 3 Balanced, 100 turns, 4 seeds. Target
  (David's profile): at least 7 mines at turn 21 and 14 at turn 42 on 112 maps, 1.5 to 2 turrets per mine, at least
  80% of buildings with 2 gun turrets in range, no factory before 10 mines, and survival at least as good as Balanced.

## Status 2026-11-10 (implemented)

What was found on the way (F-A):
- Planned mines were rarely possible: a mine site had to suit the material that was short, and the gold every computer
  player holds back for a communication tower made gold always short, so only gold sites counted ("no known site" for
  most of a game). Mines for the minimum now take any site with 10 or more resources in its area, from squares with 4
  or more (8 before). The minimum is 0 in Balanced, so the original game is unchanged; Expansion, Industry and Large
  Map get more mines.
- Turrets of different types planned in the same turn took the same square (a task without a builder does not count
  as committed to its site); one was built and the others waited there for good. `FindDefenseSite` now keeps the
  squares of every planned turret free. This applies to all computer players.
- The autoplay config applied a preset after the values given with it (JSON keys in alphabetical order), which voided
  the whole B4 sweep of batch 8b (note added to 8b-results.md).

Implemented: the four AI economy values and the Fortress economy preset; Fortress strategy (strategy 10, never random,
choosing it sets the Fortress economy and Armoured research presets for that team); Fortress starts with 2
surveyors, 3 constructors, a scanner and engineers, builds all three turret types at every difficulty and grows heavy
vehicle plants later; the AI Economy dialog got a taller layout for its 18 rows. Autoplay metrics: turrets per type,
builders, `gun_cover2_pct`. `Autoplay_Census` also writes the game options.

David's games were played with Rich resources (raw/fuel/gold 2), 250 start gold, Expert; the tests use those.

### Test results (autoplay, 100 turns, Rich resources, 250 gold, Expert, Fortress against 3 Balanced, 4 seeds per map)

Results in `tools/aitest/results/f100b` (First factory 10) and `results/f4` (First factory 4, now the preset):

| map | turn | Fortress mines / turrets / 2-gun cover | Balanced mines / turrets / 2-gun cover | Fortress assets vs Balanced |
|---|---|---|---|---|
| DESERT_6 | 21 | 1.5 / 5.0 / 72% | 1.2 / 1.4 / 0% | 110% |
| DESERT_6 | 100 | 5.5 / 17.5 / 63% | 3.8 / 13.1 / 32% | 74% |
| GREEN_3 | 21 | 1.5 / 4.2 / 50% | 1.2 / 1.2 / 0% | 95% |
| GREEN_3 | 100 | 4.0 / 21.0 / 84% | 4.1 / 17.2 / 55% | 60% |
| NORMAL_GREEN | 100 | 4.0 / 5.3 / 25% | 4.0 / 21.0 / 64% | 43% |

- The shape is there: more turrets early, double gun cover on most buildings, mines ahead of Balanced on DESERT_6, no
  team eliminated. With First factory 10 the computer never reached 10 mines, so it had no factory all game and fell
  far behind; 4 is better (one win in 9 finished games, ranks 2, 4, 1, 3, 4, 4, 3, 3, 4).
- It is still not David: about 1.5 mines at turn 21 (David 7) and fewer assets than Balanced at turn 100. The limits are
  the known mine sites (the survey near the base finds few squares rich enough) and material: the early turrets and
  engineers use what the first mine produces. Next steps if wanted: surveyors that search the ring the base can grow
  into, mines on squares of 2-3 when the area is rich, and a cap on early turret orders while there is one mine.
- Games are not deterministic and 4 seeds per map is few: differences under about 20% of assets are noise (8b B1).
- One 100-turn game stalled at turn 48 and timed out (not reproduced with the same seed); the same kind of stall was
  seen in batch 8b (C4 watchdog, still open).
