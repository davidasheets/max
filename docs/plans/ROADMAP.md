# M.A.X. Port feature roadmap (branch max-updates)

Status 2026-12-20: every item up to 294 is done or closed except the AI items below. AI version 33 (2026-12-20: item 239 extends `target_clearing_bulldozers` to all 2x2 workers via `Access_GetUnitFootprint`; 32 was Auto after test plan 8). Set P Plan 14 finished (`docs/plans/set-p-results.md`, switches stay off, P v2 fixes added). Set Q Plan 15 finished (`docs/plans/set-q-results.md`: `siege_turrets` and `early_repair` positive, `local_force` bugs and a `TaskMove` null-passenger crash fixed). Test Plan 16 ready (`tools/aitest/specs/plan16`, 1 216 games: `SiegeRepair`, `SetQv2`, `SetPv2`, `SetPQ`). Next after Plan 16: promote winners, AK, 295 and 126 (test plan 6) last. Player-only bugs and UI requests get a new set as they come in.

Done items, finished sets, the in-game verification log, old per-item plans and the map editor notes are in
`docs/history/roadmap-history.md`; read it only to look up something specific (an item number, a commit, why a choice
was made). New items take the next free number (301).

Read `docs/plans/DEV-NOTES.md` first for the environment, editing rules, test harness and delivery steps, and
`handoff.md` for the current state.

Routing legend:
- **Sonnet**: hand to a Sonnet subagent with a short spec (pattern already exists in the code).
- **Plan -> Sonnet**: the coordinating Opus session writes a detailed plan into `docs/plans/batch-<x>.md`, then hands
  it to Sonnet; Opus reviews the diff and tests in-game.
- **Opus**: needs investigation or judgment all the way through (AI behaviour, network, save state, exploits, art).

Menu rule (David 2026-11-30): when a new item would give a menu or dialog page too many rows, consider moving it to
another page or splitting the page; when splitting, look across all menus for the most logical new layout.

## Open work sets

AI order (David 2026-12-15 asked for a sensible order): **P -> Q -> AK -> 295 -> 126.** Each changes what the computer
players do and raises `AI_VERSION` (David 2026-12-15: raise it as needed).

| Set | Items | Why together | Status |
|---|---|---|---|
| H. AI roadmap sequence (rest) | 126 | the full regression sweep (test plan 6, David runs it) after all AI sets; 170, 199, 195, 193, 121 done, 70 closed, 194 split into 221 and 222 | last |
| P. AI adapts to the opponent | 218 -> 219 -> 220, 221 (with 194a) | one enemy army model (218) feeds counter-building (219), mid-game strategy changes (220) and research/upgrade choices (221, merged with 194a) | Plan 14 done (`docs/plans/set-p-results.md`, none beat Auto, switches stay off); P v2 fixes folded into `AiEnemyModel`, `AiPlayer` and `TaskDefenseReserve` to re-test after Set Q |
| Q. AI breaks defenses | 276, 222 (with 194b) -> 223 (with 270) -> 224, 239 | answer enemy long-range turrets that bring the base into range (276, bug report 054), siege task for turret lines (222, absorbs 194b scanner/repair support), attacks judged on local force and scaled as a fraction of enemy military/defense size (223, 270), repair before units die (224), and hitting units on large sites for every 2x2 worker (239, from Set W): all in the AI attack and targeting code (aiattack, taskattack, access/units_manager target positions); one AI_VERSION raise; measured against the turtle opponent of 215 with the metrics of 217 (regrouped 2026-12-14) | item 239 active (`AI_VERSION = 33`); Plan 15 done (`docs/plans/set-q-results.md`: `siege_turrets` & `early_repair` positive, `local_force` bugs & `TaskMove` crash fixed); Test Plan 16 ready (`tools/aitest/specs/plan16`, 1 216 games) |
| AK. AI holds ground (2026-12-15, from Set R) | 226, 227 | builder safety from the builder-loss metrics (226, item 121 follow-up) and holding rich ground (227): both about where builders and mines are safe; 226 needs a few hundred games with the builder-loss metrics, which the P and Q test runs produce | planned, AI step 5 (after Q) |

## Open items

| # | Item | Size | Route | Batch |
|---|---|---|---|---|
| 126 (set up: docs/plans/ai-test-plan-6.md, specs/plan6; `sweep` and `roundtrip` spec keys, roundtrip_plan.py) | AI test plan 6: difficulty ladder, the strategies + Commander presets, turn based against simultaneous, 8 teams on large maps, a 1,000-game release crash sweep, 40 save and load round trips, the helpers team on more seeds | M | Opus; David runs it at end of Set H | Set H step 7 |
| 194 (2026-12-08: (a) goes with 221 in Set P, (b) is part of 222 in Set Q) | Breakpoint-aware Gold upgrades & combined-arms siege support: (a) replace marginal linear Gold-upgrade spending with discrete breakpoint awareness on primary combat units (`Shots 1 -> 2` for 2x DPS, `Range > enemy turret range` for unpunished siege, `Speed` thresholds, `Armor >= common enemy Attack`), while holding a small Gold reserve on poor/medium maps; (b) attach mobile `Scanner` + `Repair` support to major `TaskAttack` siege groups so assault stacks spot and out-range enemy static defenses instead of trading blind into turret lines | M | Opus | Set H step 6 (David 2026-12-05) |
| 218 | Enemy army model per AI team and enemy: units seen, by class (land heavy, light, air, sea, artillery, gun/AA/missile turrets, stealth), weighted by cost, remembered after they leave sight and fading with time; known turret positions and ranges kept as a defense map; only what the team has seen (no cheating). The shared input of 219-222 | M | Opus | Set P step 1 |
| 219 | Counter-building from a damage-efficiency table: for the enemy mix of 218, the unit classes that kill it most cheaply and survive its fire (attack against armor, range against range, air against AA, artillery against turrets); replaces the weight-table bump of `counter_build` (today Builder and the test switch only) and becomes the default for all strategies if it tests better | M | Opus | Set P step 2 (after 218) |
| 220 | Mid-game strategy re-evaluation: every 20-30 turns re-pick the military strategy from 218 and the map (air when the enemy has no AA, missiles/artillery against turret lines, sea on water maps); today the strategy is fixed when the AI starts (`AiPlayer` init, clan defaults). Extends 193 (start of game) to the whole game | M | Opus | Set P step 3 (after 219) |
| 221 | Research and upgrades that answer the enemy: use the seen-enemy comparison of the Commander v2 inputs (enemy units with better range, armor, attack, scan than the team's own) to steer research and Gold upgrades directly (outranged -> range research and range upgrades of the main units); merged with 194a (breakpoint-aware upgrades) | M | Opus | Set P (with 194a) |
| 222 | Siege task for turret lines (absorbs 194b): find a turret cluster and its combined reach (218), gather artillery / missile crawlers / bombers outside it with a scanner to spot and a repair unit, destroy turrets one by one from out of their reach (AA turrets first before aircraft go in), then send the main force through the gap; measured against the Turtle style of 215 with the metrics of 217 | L | Opus | Set Q step 1 (after 218, 217) |
| 223 | Attacks judged on local force: compare the attacking group's combined power with the defense around the target (units and turrets of 218 near it) instead of unit by unit (`AiAttack_IsAttackProfitable`); wait for a ratio above a threshold, then commit together, from two sides where the map allows; ends trickle attacks into turret lines | M | Opus | Set Q step 2 |
| 224 | Repair before units die: damaged units well short of destruction go to a depot, hangar, dock or repair unit and come back to their task (Task_RetreatIfNecessary today retreats only in danger); keeps upgraded and veteran units and their material | M | Opus | Set Q step 3 |
| 226 (Set AK) | Builder safety (item 121 follow-up): if the builder-loss metrics show most builders die near the base to enemies already seen, AI builders skip sites and paths in known enemy fire and leave a site when an enemy comes in range; if most die far out, escorts for far builders; gated on a few hundred games with the new metrics | M | Opus | Set AK (gated) |
| 227 | Hold rich ground: claim the best mining areas early and put turrets on the chokepoints in front of them, so a human cannot simply out-expand the computer player | M | Opus | Set AK |
| 239 | "Hit clearing bulldozers" for every unit on a 2x2 site (David 2026-12-09): the rule `target_clearing_bulldozers` (a bulldozer clearing large debris can be attacked on any square of the pile, range from the nearest square) should cover every unit that works on a 2x2 square grid: bulldozers clearing a 2x2 pile and constructors building a 2x2 building (check for others, e.g. units the footprint helper of item 148 `Access_IsNextToUnit` already treats as 2x2). New wording for the rule (e.g. "Hit units on large sites"), help text and README/changes.md; the targeting checks for the player and the AI (`aiattack.cpp` near line 503, `ClearingTarget_*`) use the same footprint; the settings key may keep its name for old saves or be renamed with a fallback. Changes what the computer players attack: needs an AI_VERSION raise (ask David) | S-M | Opus plan, Sonnet | Set Q |
| 270 | Scale AI attack group weight with enemy force size (David 2026-12-12): replace fixed attack-force weight targets (`AttackValue` / static thresholds that stall against large late-game defenses) with force targets scaled as a fraction of the target enemy's known military and static-defense size; design and test together with item 223 (`Attacks judged on local force`) in Set Q (`AI_VERSION` raise on David's go-ahead) | M | Opus | Set Q (with 223) |
| 271 (investigated 2026-12-15, docs/plans/set-r-economy.md: David's saves 11-17 against three Builder AIs: 128 mines, 70 builders, 84 research centers at turn 155 against 18-42 mines, 25-40 builders, 5-16 research centers; the AI plans a mine only for a need, waits on water sites and has 5-7 constructors in new games; test switches expand_mines, survey_per_mines, mines_first, land_mines, expand_queue, expand_low added (off); mine expansion alone triples mines but costs points (share 0.6, wins about 10%): constructors and eco-spheres first, see 225; test plan 9 for David's PC; also fixed a crash when a human team is taken over by the computer) | AI mine-expansion & mineral growth upgrade (David 2026-12-12; D:\Games\max-port-dev\bugreports\044, turn 159, plus `D:\Games\max-port-dev\save1.dta`–`save10.dta` and `bugreports/031`–`044`): in David's turn-159 game (`044`), he reached 130+ mines while Builder AI ended with 29 and Apex/Sovereign ended with 12 and 14. Analyze David's save progression alongside the AI economy logs to find the expansion patterns the AI misses (constructor count scaling, parallel mine queues, claiming lower-yield / distant deposits once local ones fill, surveyor lead, connector/power extension) and upgrade AI mine & mineral scaling so late-game computer economies keep growing (`AI_VERSION` raise on David's go-ahead, measured with `aitest`) | M-L | Opus investigates & tests | Set R |
| 276 | AI answers long-range turrets creeping on its base (David 2026-12-14, bug report 054, D:\Games\max-port-dev\bugreports\054, turn 136, Random Green 7458; not a bug): the computer player gathers many units but does not attack; the player slowly moves long-range turrets (missile launchers, artillery) closer until they reach its base, and it lets it happen. The AI should treat enemy turrets that bring its buildings into their range as a threat to answer: a strike on them with enough force (artillery, missiles, air) or at least counter-battery fire, before more turrets go up. Changes what the computer players do (AI_VERSION raise on David's go-ahead); measure with the turtle opponent of item 215 | M-L | Opus | Set Q |
| 299 (test plans 11-13 done 2026-12-16: towers, unit cap, vision and SinkExtras lose, switches off, no default change; docs/plans/set-r-economy.md) | Fewer early units, more tower range (David 2026-12-16, from his saves 12-18: the AI covers its buildings with as many towers as he does, but his towers reach 1.5x as far from 4x the upgrade gold, and the AI builds 1.5x his units up to turn 100 and loses 5-6x as many): cap combat units early (`early_units`), gold into tower range and attack first (`tower_upgrades`), more gold mining (economy value surplus gold); ship what wins (AI_VERSION raise) | M | Opus; David runs plan 11 | Set R follow-up |
| 298 (test plan 10 done 2026-12-16: no gain, x4 costs; switches stay off; docs/plans/set-r-economy.md) | Use material instead of storing it (David 2026-12-16): one test of everything together, not one tweak at a time: x4 builds unless material is short (`fast_build`), more factories and builders when material would pile up within a few turns (`surplus_turns`), mine expansion, more surveyors and constructors, material-first mine sites, radar cover; ship what wins as the default (AI_VERSION raise) | M | Opus; David runs plan 10 | Set R follow-up |
| 295 (test plan 8 done 2026-12-15, docs/plans/ai-auto-strategy-193.md; first part applied, AI version 32: Sovereign out of Auto, Combined arms out on islands; left: weights by resource richness (Missiles rich continents, Fast attack poor continents, Fortress poor islands) and a re-check after P, Q, AK) | Item 193 follow-up: re-tune the Auto map-kind weights after Sets R, P, Q and AK (they change how strong each strategy is) with test plan 8 on David's PC (p8_a every strategy against three Auto teams, standard/rich/poor, 8 064 games; p8_b Auto against the original choice, 1 152 games; read with tools/aitest/strategy_by_map.py); add resource richness, start gold, victory type and team count to the choice where the results show a different best strategy; landing-site scoring (`ChooseInitialLandingSite`) by map kind if the island results show teams stranded | M | Opus; David runs plan 8 | AI step 6 (before 126) |

### AI capability plan (items 215-228, David 2026-12-08)

Goal: computer players that answer the player's choices, break through player defenses and out-build the player.
Each set changes what the computer players do and raises `AI_VERSION`; each is tested with the aitest tools before
it becomes the default.

Order and dependencies (done: Set O test opponents and metrics, Set T klei merge, 193, Set R; see the history):
1. **Set P:** 218 (the enemy army model, on top of klei's threat model after 231) is the base of everything after it;
   219 counter-building next, then 220 strategy changes during the game, 221 with 194a. Test each against the four
   styles and Balanced.
2. **Set Q:** 276 (answer long-range turrets) and 222 siege task (with 194b) lead off; 223 local force checks paired
   with 270 (attack force as a fraction of enemy military/defense size), 224 repair before death and 239 (targets on
   2x2 sites) follow. The Turtle style is the main test; success = enemy turrets destroyed and fronts that do not stand
   still. (269 is done, Set AH.)
3. **Set AK (226, 227):** builder safety once the builder-loss metrics of the P and Q runs say where builders die, then
   holding rich ground.
4. **295:** test plan 8 on David's PC, re-tune the Auto weights on the final AI, add richness and start gold.
5. **126** (test plan 6) at the end, extended with the styles of 215.

What goes together in one change: 218+219 can share one AI version raise; 222+194b are one item; 221+194a are one
item; 223 and 224 are separate small changes. The Commander (170) is closed; if it is ever retrained, it should get the new
metrics and inputs from 218 (enemy model by class).

