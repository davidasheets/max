# AI early economy: more mines sooner, defense kept

Written 2026-11-10 by the coordinating session, from the code (taskmanagebuildings.cpp, task_manager.cpp,
taskobtainunits.cpp, tasksurvey.cpp, taskdefenseassistant.cpp) and the logs of the autoplay games of the Fortress work
(Rich resources, 250 gold, Expert, 4 teams, `tools/aitest/results/ff`, `f100b`, `f4`).

## Where the computer stands

Balanced (the original game) has 1.0-1.5 mines at turn 21 and 2-2.5 at turn 42 with Rich resources; David had 7 and 14.
Why the Balanced players did not plan a mine in the first 30 turns (3 teams x 30 turns, 2 games):

| reason (`AI economy:` log) | NORMAL_GREEN | GREEN_3 |
|---|---|---|
| no known site | 44 | 15 |
| every constructor has enough jobs | 25 | 25 |
| production covers the needs | 10 | 40 |
| other building jobs first | 6 | 3 |
| mine planned | 5 | 7 |

Planned mines also wait for many turns ("3 planned" from turn 20 to 30 in one game) before a constructor gets to them.

## Findings

**E1 The computer mines only for a shortage.** `PlanMiningJob` plans a mine when production is below the needs of the
buildings it has (or below Minimum mines, 0 in Balanced). Early on the needs are small, so "production covers the needs"
stops expansion although the stock and the next factories will need much more. Material spent on factories and units is
not a "need".

**E2 Mine sites are rare by construction.** A site must be surveyed by the team, have a square of 8 or more within
reach (4 for the minimum since the Fortress batch), lie within 10 squares of the team's buildings, and, unless it is
for the minimum, suit the material that is short (gold almost always, because of the communication tower reserve). The
single surveyor surveys about 10-20 squares a turn and stops when nothing is close; a lost surveyor is replaced only
through a light vehicle plant at low priority (0 surveyors for 10+ turns in the logs).

**E3 One constructor's worth of jobs.** `CreateBuilding` refuses a job when the jobs already waiting reach
`2 x constructors + 1`; factories, power, storage and habitats come first by priority. Constructors are produced one at a
time (`IsUnitNeeded` refuses while one is in production) and only when every constructor is busy.

**E4 Factories first.** `PlanNextBuildJob` begins with a light vehicle plant and a heavy vehicle plant (priorities above
the mine), so the start material goes into factories and their units while the first mine waits.

**E5 Defense is cheap but rigid.** The defense assistants want one turret of each type near every building (AA and
missile turrets only from Average), one order per type and turn, at defense priority. They do not know where the enemy
comes from and give new mines no special cover. Turrets of different types used to pick the same square (fixed in the
Fortress batch).

## Proposal

New AI economy values only where the original has no equivalent; everything else as presets. Defaults stay the
original game; a new preset **Early Economy** collects the values, and the Expansion and Large Map presets get them too.

- **P1 Growth target instead of shortage (E1).** New value *Mines per factory* (Off, 1-4): the computer wants at least
  this many mines per factory it has or is building (counted as a minimum, so the minimum-mine site rules apply).
  Early Economy: 2. Together with Mine every (e.g. 8 turns) it keeps expanding while it builds factories.
- **P2 Survey where mines can go (E2).** The surveyor searches the ring the base can grow into first (squares 4-14 from
  the team's buildings, not surveyed yet), farther only when the ring is done; Surveyors 2 in the preset; a lost
  surveyor is bought again at once when the team has no light vehicle plant (one purchase, like the start units) or
  ordered with the weight of exploration. Radius for mine sites 10 -> 14 for minimum mines.
- **P3 Builders for mines (E3).** *Mines per builder* (from Fortress) also lets a second constructor be ordered while
  mines wait; mines for the minimum skip the job limit (already done when the value is set). Early Economy: 3.
- **P4 Mine before the second factory (E4).** *First factory* (from Fortress) counts factories after the first: the
  light vehicle plant stays first (surveyors, scouts), the heavy plant waits for N mines. Early Economy: 3.
- **P5 A turret per new mine (E5).** New value *Mine cover* (Off/On): every new mine gets one gun turret on the side
  toward the nearest known enemy (from the AI's threat map, else toward the map center), ordered with the mine and
  built right after it. The rest of the defense stays with the assistants (depth 1, original). Early Economy: On.
- **P6 Material reserve for mines.** While mines for the minimum are planned, factories and units do not take the
  material a mine needs (the stock keeps 24 for the next mine), so the first mines are not starved by production.

## Added 2026-11-10: material priority and survey before building

**E6 What the computer mines.** A new mine gets fuel for one generator, then all the material it can, then fuel, then
gold (`UnitsManager_SetInitialMining`); afterwards the allocation only changes when the production check finds a
shortage. Mine sites are ranked by the sum of material, fuel and gold, with a penalty only for the material that is
short, so a fuel and gold site counts as much as a material site.

**E7 Buildings over resources: partly protected already.** Before placing any other building, `IsSafeSite` checks
`IsViableMiningSite` in a one-square ring around the site and refuses it when a 2x2 mine could still go on a square
with 8 or more of anything there; connectors and roads avoid surveyed squares of 8 or more
(`TaskManageBuildings_IsSiteValuable`). Two gaps: squares of 1-7 are not protected at all (and four of them make a good
mine), and the check reads the real resource map, surveyed or not (the computer knows rich squares it never surveyed,
but nothing waits for a survey of the ground it builds on).

- **P7 Material first (preference *Material priority*, Off / On).** On: the computer ranks mine sites by material first
  (material counts double, fuel and gold as now), and its complexes use the Max Material allocation of the player
  (needed fuel, then material, then gold, then spare fuel: `MaxMaterial_Allocate`) whenever their fuel need or mines
  change, instead of the fixed start allocation. Early Economy preset: On.
- **P8 Survey before building (preference *Survey first*, Off / On).** On: the computer builds anything but a mine
  only on squares its team has surveyed, with the squares around the site surveyed too, and keeps free every square
  that holds 4 or more (surveyed values; the 8 of the original rule otherwise). Its surveyors survey the ground next to
  the base first (P2), and a building whose site is not surveyed yet waits for the survey (its builder takes another
  job) instead of going elsewhere. Early Economy preset: On.
- Both are AI economy values (per computer player, kept in the save), shown in the AI Economy dialog; Off is the
  original game.

## Tests (autoplay, as for Fortress)

Rich and Medium resources, 4 teams, NORMAL_GREEN, GREEN_3, DESERT_6, 4 seeds each, 100 turns: one Early Economy team
against 3 Balanced, then 4 Early Economy teams (to see that defense still holds when everyone expands). Targets: 3+
mines at turn 21 and 6+ at turn 42 with Rich resources, turrets per building not below Balanced, assets at turn 100
above Balanced, no more eliminations than Balanced. Each P is switched on alone first (the B4 mistake: check the label
of each team in the results).

## Batches
- **EE-A (Opus):** P1, P3, P4, P6 in `taskmanagebuildings.cpp` / `task_manager.cpp`, values and preset, autoplay runs.
- **EE-B (Opus):** P2 survey ring and surveyor replacement, P5 mine cover, P8 survey first, runs.
- **EE-A** also takes P7 (material priority: site ranking and Max Material for the computer's complexes).
- **EE-C (Sonnet):** language/help/README for the values and the preset, the AI Economy dialog (20 rows: check the tall
  layout or add a second page; with P7 and P8 there are 22 rows, a second page is likely needed).

## Status 2026-11-11 (implemented, commit 9b1f391)

All of P1-P8 are in as AI economy values (Mines per factory, Mine cover, Material priority, Survey first; P3/P4 in
Mines per builder and First factory) with the Early Economy preset; the AI Economy dialog has two pages. Changes made
during the tests:
- The decisive limits were constructors and sites, not the plan: the computer starts with one constructor, a mine
  takes 6-12 turns, and planned mines filled the constructors' job queue so that the heavy plant (the only source of
  constructors) was never planned. Waiting mines now stay out of that queue, a constructor is ordered for every waiting
  mine (up to 6), and the heavy plant may come before First factory when mines wait.
- Holding the heavy plant back (First factory 3) and Survey first both stalled the computer in the tests (no
  constructors; no surveyed ground for factories), so Early Economy uses neither; Survey first stays an option.
- David's own mines at turn 21 (save 1) sit on squares of 2-4 as often as on rich ones, so mines for the minimum now
  take sites of 3+ (squares of 2+).
- Survey first keeps squares of 4+ free only from ordinary buildings; turrets, radar and connectors keep the rule of 8,
  otherwise the base could not be defended.

Results (autoplay, 100 turns, 1 Early Economy against 3 Balanced, 3 maps x 2 seeds; `tools/aitest/results/ee`):

| | turn 21 mines | turn 42 mines | turn 100 mines | turn 100 capacity | turn 100 turrets | turn 100 assets |
|---|---|---|---|---|---|---|
| Rich: Early Economy | 1.5 | 2.8 | 10.0 | 132 | 22 | 1274 |
| Rich: Balanced | 1.2 | 2.2 | 4.5 | 97 | 17 | 1566 |
| Medium: Early Economy | 1.8 | 3.2 | 9.0 | 105 | 15 | 1147 |
| Medium: Balanced | 1.1 | 1.6 | 3.9 | 71 | 17 | 1460 |

Four Early Economy players against each other: 7.5 mines and 104 capacity at turn 100 against 3.8 and 80 for four
Balanced players, same assets (1250 / 1288), no eliminations. Early Economy doubles the mines and keeps more turrets,
but it has fewer factories and units (2.7 against 6.3 factories), so its assets end at 75-80% of Balanced. Next
tuning step if wanted: let the factories grow with the mines (Factory every, or Mines per factory working both ways)
once the minimum is met.
