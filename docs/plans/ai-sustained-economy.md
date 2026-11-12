# AI sustained economy: keep growing on rich planets

Written 2026-11-10. Follows `ai-early-economy.md` and `fortress-strategy.md`. Based on reading the code at commit
e7efd35 (`max-port-e7efd35.bundle`, branch feature/eight-teams) and on the numbers already in the plan documents. No new
test games were run for this plan, so the findings below are what the code allows, ranked by how likely each is the
limit; batch SG-0 measures which ones bind before anything is changed.

Updated the same day with David's own games: the `AI economy:` lines of `D:\Games\max-port-dev\stdout.txt` (1425 team
turns) and `settings.json`. The saves themselves were not opened; that needs `Autoplay_Census` in a running game.

## What David's games show

The last build run in max-port-dev is revision 27f1289, one step before the Early Economy commit, and none of the logged
games used the Early Economy or Fortress values. So the stall David saw is the behaviour before those changes.

| game in the log | AI economy values | computer teams' mines | David |
|---|---|---|---|
| 7 teams, turns 1-173 | Economy first, Minimum 1, Mine every 30, surplus 10 / 0 / 5, 2 surveyors | at turn 172: 28, 19, 16, 6, 4, 0 | 171 at turn 172 |
| 7 teams, turns 1-78 | as above, Mine every 25, surplus 5 / 0 / 1 | at turn 42: 4, 4, 2; at turn 78: 5, 5, 4 | 28 at turn 78 |
| 4 teams, turns 96-111, NORMAL_GREEN, Rich | Balanced (all defaults) | 10, 5, 5 with 8, 6, 9 factories | |

Why no mine was planned, as a share of the team turns after turn 100 in the long game (438 turns):

| reason | share |
|---|---|
| production covers the needs | 51% |
| no known site | 20% |
| every constructor has enough jobs | 14% |
| too close to the end of the game | 11% |
| mine planned | 3% |

Also in the log: planned mines pile up without being built (11 waiting for one team at turn 100, 9 for another at turn
150), teams go 20 and more turns with no surveyor, and the best team's material capacity stands still for 25 turns
(208 from turn 122 to 150) while its mines wait.

These games are settled by score (500 points), which is where "too close to the end of the game" comes from, see S0.

## Where the computer stands

| | turn 21 | turn 42 | turn 100 | later |
|---|---|---|---|---|
| David, 112 map | 7 mines | 14 | | |
| David, large map | | | 28 at turn 78 | 84 at 122, 171 at 172 |
| Early Economy (Rich, 112 map) | 1.5 | 2.8 | 10.0 | not tested |
| Balanced (Rich, 112 map) | 1.2 | 2.2 | 4.5 | not tested |

David's curve bends upward (each mine pays for the next ones); the computer's is a straight line at best, and nothing
has been tested past turn 100. Early Economy also ends with 2.7 factories against 6.3 and 75-80% of the assets of
Balanced, so today a bigger economy is not turned into strength.

## Findings

**S0 The computer stops building when someone gets eco-spheres (new, from the log).** In a score game
`Task_EstimateTurnsTillMissionEnd` is (limit - points) / working eco-spheres of the team that is nearest to winning,
David included. Mines, turrets, radar and units are refused when that estimate is below their build time, and
constructors are refused below 25 turns (`TaskManager::IsUnitNeeded`). With a limit of 500, 20 eco-spheres anywhere on
the map are enough to stop every computer player from ever ordering a constructor again. In the Balanced game one team
planned nothing from turn 102 on for this reason. The estimate also assumes the eco-spheres survive, so the computer
gives up building exactly when it should build and attack.

**S1 The target is a line, and it ends.** (51% of the late turns in the log.) `AiEconomy_GetMinimumMines` is Minimum mines + turn / Mine every, or Mines
per factory x factories. Mine every has a step of 5, so the fastest setting is one mine per 5 turns; Early Economy asks
for 3 + turn/8, which is 15 at turn 100 and 28 at turn 200. Once the minimum is met, `PlanMiningJob` falls back to the
original rule (mine only for a shortage), and material spent on units and buildings is not a need. Nothing ties the
number of mines to income or to the sites still free.

**S2 Builders are capped and ordered one by one.** `TaskManager_IsBuilderShort` orders a constructor per waiting mine
only up to 6, and builders in total up to mines / Mines per builder + 2. `IsUnitNeeded` returns "no" as soon as one
constructor has no task, even if it is only idle for a turn. Constructors come only from heavy vehicle plants, one at a
time per plant, and Early Economy has few plants. With a mine taking 6-12 turns per constructor, 6 constructors that
also build factories, power, storage and habitats give well under one mine per turn; David reaches 1.7 per turn.

**S3 Nothing divides material between growth and army.** `TaskManager_IsRawReservedForMines` holds back a fixed 24
material while mines wait. Above that, factories and mines draw from the same stock in task order. There is no share,
and no rule that shifts it when the base is threatened or safe.

**S4 The surplus is not spent.** `TaskManageBuildings::EndTurn` stops ordering storage once capacity reaches 500 per
material, and mining above a full stock is lost. Builders use double speed only for mines (and for other buildings when
nearly full and nothing is reserved); factories use double speed only when material is not reserved; 4x is never used.
Factories grow only with other factories (Factory divisor) or with time (Factory every), never with income. So a rich
economy fills its storage and idles. This is the "next tuning step" named at the end of `ai-early-economy.md`.

**S5 Known sites run out.** Mines go only on squares the team has surveyed, within 10 squares of its buildings (14 for
the minimum). The ring search around the base (`TaskSurvey::FindRingSite`) runs only with Survey first, which is off in
every preset because its other half (buildings only on surveyed ground) stalled the computer. "No known site" was the
most frequent reason in the early logs. Other buildings still cover squares below 8 unless Survey first is on.

**S6 Gold comes last.** A new mine takes fuel, material, fuel, then gold, and Max Material ranks gold third. The
computer builds a gold store only when gold is already three quarters full. David has 7 vaults at turn 42 and buys
upgrades early. Lower priority than S1-S5, but on rich planets it is free strength.

**S7 Not measured: power, fuel and losses.** Every mine needs power and the power needs fuel; `CheckPower` and the
habitat check are the original rules and were never looked at with 20+ mines. Builders and surveyors lost to enemy
fire are replaced slowly. Whether either binds is unknown.

**S8 Real stalls.** One 100-turn autoplay game stopped at turn 48 and batch 8b saw the same (C4 watchdog, still open).
If "stall" in your games means the computer's turn hangs or its units stop moving, this item comes first.

**S9 The tests cannot see it.** All runs are 100 turns. The metrics have mines, capacity, stock, builders, factories and
assets, but not material income, material lost to full storage, waiting mines and how long they wait, idle builders or
known free sites.

## Proposal

New behaviour as AI economy values (per computer player, kept in the save, Off = the original game), collected in a new
preset **Long Game**. The dialog gets a third page (Growth).

- **G0 Keep building in score games (S0).** New value *Build to the end* (Off/On): economy buildings, builders and
  defense are not refused for the estimated end of a score game (the fixed end of a duration game stays as it is). It
  belongs with roadmap item 32 (all-in on a near-winner): a team close to winning is a reason to attack its
  eco-spheres, not to stop building. Small change, and it comes first.
- **G1 Growth by reinvestment (S1).** New value *Mines in reserve* (Off, 1-6): whenever fewer than this many mines are
  planned and waiting and a site is known, the computer plans another one, whatever its needs or minimum say, up to
  Maximum mines. The limit is then sites and builders, as for a human. Mine every gets a step of 1 below 10.
- **G2 Builders that scale (S2).** The fixed 6 becomes a value *Constructors at most* (4-24); one idle constructor no
  longer stops an order while mines wait; when mines have waited longer than a set number of turns and every heavy
  plant is busy, another heavy plant is planned for constructors. Engineers keep following Mines per builder.
- **G3 Material share (S3).** New value *Growth share* (Off, 10-90%): while mines wait, factories may use only the rest
  of the material income; the reserve is the cost of the waiting mines instead of 24. The share is lifted while enemy
  units are within reach of the base (the threat map the defense already uses), so an economy player still defends.
- **G4 Spend the surplus (S4).** When the stock is above three quarters for some turns: builders and factories go to
  double and 4x speed; *Factory per mines* (Off, 2-10) adds one factory of the strategy's main type per this many mines
  once Mines in reserve is satisfied; the storage limit of 500 becomes about 10 turns of income.
- **G5 Sites (S5).** Split Survey first into its two halves: *Survey the base ring* (surveyors search the ground the
  base can grow into, replaced at once when lost) and *Keep resources free* (other buildings avoid surveyed squares of
  4+). Long Game uses both; the half that stalled the computer stays a separate option. Reach for minimum mines grows
  with the base (14 to 20 once it has 10 mines). New metric: known free sites.
- **G6 Gold (S6).** *Gold share* (Off/On): gold stores are planned with the mines, and Max Material gives gold its place
  once material income covers the Growth share, so upgrades start early.
- **G7 Long Game preset.** Economy first, Minimum mines 4, Mine every 5, Mines in reserve 3, Mines per builder 2,
  Constructors at most 12, Growth share 60%, Factory per mines 4, Surveyors 3, Coordinated, ring and resources kept
  free, Mine cover, Material priority, Gold share. Starting values only; SG-D tunes them.

## Tests

Autoplay as before, but 250 turns: Rich resources, 250 gold, Expert; 4 teams on NORMAL_GREEN, GREEN_3, DESERT_6 and
8 teams on LARGE_GREEN; 4 seeds. One Long Game against Balanced players, then all Long Game. Read at turns 42, 100, 150,
200, 250. Also your latest save through `Autoplay_Census`, for your curve past turn 42 on a 112 map.

Proposed targets on 112 maps, Rich: 6 mines at turn 42, 20 at turn 100, 40 at turn 200 or the map's sites used up;
less than 5% of mined material lost to full storage; assets at least equal to Balanced from turn 150; no more
eliminations than Balanced; computer turn time not above 1.5x Balanced. Each value is switched on alone first, and the
label of every team is checked in the results (the B4 mistake).

## Risks

- A growing economy with few units is a target. Early Economy survived in the tests, but only to turn 100 and against
  other computers. G3's threat rule and Mine cover are the guard; if it is not enough, Defense depth 2 goes in the preset.
- On 112 maps the sites run out. G4 is what must take over then, otherwise the stall only moves to a later turn.
- More tasks per turn make the computer's turn longer and may meet S8 more often. SG-0 fixes or at least detects S8.
- Games are not deterministic; differences under about 20% of assets are noise (8b B1). Mines and income are steadier
  than assets and are the main measure.

## Batches

- **SG-0 (Opus), first:** G0; the new metrics of S9; 250-turn runs of Balanced and Early Economy as they are, with a
  score limit as in David's games and without; census of save10 and SAVE8; the C4 watchdog. The log already gives the
  order for the old build (S1, then S5, S2, S0); this batch shows what is left of it with Early Economy.
- **SG-A (Opus):** G1 and G2 (`aieconomy`, `taskmanagebuildings.cpp`, `task_manager.cpp`), runs.
- **SG-B (Opus):** G3 and G4 (`task_manager.cpp`, `taskcreateunit.cpp`, `taskcreatebuilding.cpp`, `EndTurn`), runs.
- **SG-C (Opus):** G5 and G6 (`tasksurvey.cpp`, site rules, `maxmaterial.cpp`), runs.
- **SG-D (Sonnet):** Long Game preset, third dialog page, language/help/README; final runs and preset tuning with the
  coordinating session.

## Open questions for David

1. Have you played a game on a build with Early Economy (e7efd35) yet? The log has none, so how much of the stall it
   already removes is not known.
2. Should the long games keep the score victory at 500? It decides how much G0 matters, and whether the computer
   should also build eco-spheres faster with a bigger economy.
3. How many eco-spheres did you have around turn 100 in the 4-team game? It confirms the S0 arithmetic.
