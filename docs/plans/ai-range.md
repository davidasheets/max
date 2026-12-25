# Being outranged: tower refits, the range race and the Creeper (2026-12-24)

David: the main thing the computer players still cannot deal with is being outranged, on the ground and in the air. His idea:
gold mining, refining and range upgrades come first once a player finds that it is being outranged.

## What the games show

Builder against Builder (AI version 52), 8 games to turn 200 on four 144x144 maps, half standard resources with 150 start gold
and half rich with 250. Mean per team that was still alive:

| Turn | 100 | 150 | 200 |
|---|---:|---:|---:|
| Longest range, ground towers | 13.7 | 18.1 | 22.8 |
| Longest range, land units that can hit a tower | 7.5 | 11.9 | 16.4 |
| Longest range against aircraft: towers | 10.6 | 13.6 | 17.8 |
| ... land units and ships | 6.9 | 9.8 | 12.5 |
| ... fighters | 4.5 | 5.9 | 8.0 |
| Longest range, bombers | 2.6 | 4.0 | 6.0 |
| Towers behind the range their team has reached | 10 | 37 | 82 |

(Unit rows count 0 for a team without such a unit.)

- **Ground attack:** every team's longest land range is below the longest enemy tower, by 7 to 8 squares.
- **Air attack:** every team's bombers are below the longest enemy anti-air, by 12 squares at turn 200. A bomber starts with range
  4: reaching 19 costs about 160,000 gold without range research and about 44,000 at research level 6. Bombers can only pay
  where the anti-air is thin, not by outranging it.
- **Air defense:** no team was outranged by an enemy bomber, the longest anti-air is about 11 squares ahead. In David's saves
  g102, g123 and d111 his bombers have range 4 too.
- **Towers stay out of date.** Upgrades change only new units. A computer player upgrades a standing tower only while the
  stores of its base are at least 3/4 full, one tower per store and turn. Of the 82 towers behind at turn 200, 51 waited
  for fuller stores and 22 stand alone, without a store, and cannot be upgraded at all.

## The measures

Every metrics line has them: `range_siege` (land units that can hit a tower), `range_ship`, `range_tower` (towers against ground
units), `range_bomber`, `range_aa_tower`, `range_aa_mobile`, `range_fighter`, `towers_behind`, `towers_behind_squares`,
`towers_behind_alone` (no store in reach) and `towers_behind_low` (stores less than 3/4 full). Two gaps, never mixed:

- ground: own `range_siege` against the enemies' `range_tower`;
- air: the longest of own `range_aa_tower`, `range_aa_mobile` and `range_fighter` against the enemies' `range_bomber`, and the
  same the other way round for own bombers.

## 1. Tower refits (built, test switch, off)

`refit_towers=N`: a tower N or more squares behind is upgraded as soon as its base has the material, those furthest behind
first. The base keeps 50 material. It costs a quarter of the tower's price (about 6 for a missile turret). The old rule goes on
for the other values and for radars.

The same 8 games with all four teams on the switch, turn 200, and three of the duels (g102, g123, d111; 2 seeds, still and
played, 12 games per arm, about 70 turns):

| | Off | `refit_towers=1` | `refit_towers=2` |
|---|---:|---:|---:|
| Towers behind | 82 | 25 | 51 |
| Squares behind, all towers together | 347 | 76 | 105 |
| Stored material | 620 | 637 | 580 |
| Mines | 57.5 | 57.1 | 55.4 |
| Duels: towers behind at the end | 135 | 23 | 86 |
| Duels: damage done by the computer player | 1,966 | 2,161 | 2,372 |
| Duels: its own losses | 1,283 | 1,323 | 1,243 |

The switch does its work and costs nothing visible. With 1, almost only towers without a store stay behind. The damage in the
duels differs far more from game to game (500 to 8,700) than between the arms: it proves nothing.

### Test Plan 29

`tools/aitest/run_plan.sh tools/aitest/specs/plan29`

512 games, AI version 52, 250 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150
and 250 start gold, new seeds. One Builder with the switch against three plain ones, 256 games per arm: `Refit1`, `Refit2`.

Rules set before the run, read from "Paired with Builder":

1. An arm passes with a `z` of 2.2 or more in rel (two arms are compared) and a `z` above -2 in alive.
2. When both pass, the one with the higher rel goes on. It then plays against Auto, Vanguard and Apex before it becomes a default.
3. When none passes but one has a `z` above -1 in rel, it stays available as a part of the range race and the Creeper, which
   are tested with and without it.
4. A `z` of -2 or less closes the arm.

### Results of Test Plan 29 (played and read 2026-12-24)

512 of 512 games finished in 2 h 12 min. Compared with the plain Builders of the same game, `z` in brackets:

| | `Refit1` | `Refit2` |
|---|---:|---:|
| rel | +0.069 +- 0.014 (+5.1) | +0.075 +- 0.017 (+4.5) |
| alive % | +1.6 (+1.2) | +3.9 (+3.5) |
| richest team, % | +0.5 (+0.3) | +0.5 (+0.3) |
| Outcome | passes | **passes, goes on** (rule 2) |

Means at the end of the game, all teams, eliminated ones as 0:

| | Builder | `Refit1` | `Refit2` |
|---|---:|---:|---:|
| Towers behind | 89 | 22 | 57 |
| Squares behind, all towers together | 428 | 75 | 106 |
| Turrets lost | 14.3 | 9.5 | 10.4 |
| Turrets destroyed | 12.1 | 16.9 | 15.9 |
| Buildings lost | 66 | 45 | 49 |
| Mines lost | 7.0 | 4.7 | 5.2 |
| Mines | 50.8 | 55.5 | 55.1 |
| Value of kills / of losses | 4,870 / 5,042 | 5,217 / 4,614 | 5,178 / 4,751 |

- **Why it helps:** towers that keep up lose less, so the base behind them keeps its mines and grows. At turn 100 the teams are still
  equal in value; losses are smaller from turn 150 on.
- The asset value is counted in build turns, so an upgraded tower is not worth more in it. The gain is real buildings and units.
- It helps alike with standard and rich resources, with 150 and 250 gold, and on all eight maps.
- **1 or 2 squares makes no difference** (rel +0.004 +- 0.011 in the same games). 2 goes on because the rule said so before the run.
- **It does not turn a game around.** The changed team is the richest in a quarter of the games, no more than any
  other seat: the start position probably decides that.
- It is not an answer to being outranged in attack: the longest land range only goes from 14.3 to 15.3,
  still behind the enemy towers.

### Test Plan 30: the confirmation

`tools/aitest/run_plan.sh tools/aitest/specs/plan30`

768 games, AI version 52, 250 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150
and 250 start gold, new seeds (1009 to 1020). Builder, plain and with `refit_towers=2`, against three teams of Auto (part a),
Vanguard (b) and Apex (c), 128 games per arm and part.

Rules set before the run, read from "Paired with Builder", as for Plan 28:

1. `refit_towers=2` becomes Builder's default (with a new AI version) when `z` is above -2 in rel and in alive over the three parts
   together, and above -3 in rel against each of the three.
2. Otherwise it stays a test switch, and the Creeper is tested with and without it.
3. Whether other strategies get it too is a question for a later plan: these games only test Builder.

### Results of Test Plan 30 (played and read 2026-12-24)

768 of 768 games finished. Builder with `refit_towers=2` compared with the plain Builder in the same seat, `z` in brackets:

| | rel | alive % |
|---|---:|---:|
| Three parts together | +0.023 +- 0.014 (+1.7) | +1.0 (+1.4) |
| against Auto | +0.096 (+3.9) | 0.0 |
| against Vanguard | -0.009 (-0.4) | +2.3 (+1.8) |
| against Apex | -0.019 (-0.9) | +0.8 (+0.6) |

**It passes rule 1** (nothing near -2) **and is Builder's default since AI version 53.**

- The gain is clear only against Auto. Against Vanguard and Apex it is neither better nor worse: Builder already has 1.7 times the
  mean value there, and 65 of the 384 pairs played exactly the same.
- With 250 start gold it helps (z +2.1), with 150 nothing shows (z +0.2). Standard and rich resources are alike (z +1.2 each).
- Towers behind 100 -> 59, squares behind 500 -> 110, turrets lost 9.4 -> 6.9 (z -4.8). Missile turrets 33.0 -> 30.6, gun turrets
  46.4 -> 48.9.
- The longest tower range hardly moves (19.5 -> 20.1): the switch brings old towers up to the range the team has, it wins no
  range. That is the job of the range race.

## 2. The range race (planned)

Starts on the longest range *seen*, one tower or aircraft is enough. Ground and air have their own trigger and their own answer:

| | Starts when | Gold goes to | Ends when |
|---|---|---|---|
| Ground | a known enemy tower reaches as far as the own longest land range | missile launcher range, then missile turret range | 2 squares ahead |
| Air | a known enemy bomber comes within 2 squares of the own longest anti-air tower | anti-air turret range, then mobile anti-air, then fighters | 4 squares ahead |

- During a ground race new mines go to gold first, refineries follow, and all research centers work on range; more research
  centers are a separate arm.
- When both run at once, the one with the larger gap gets the gold.
- No range for own bombers. They choose targets outside the known anti-air, or wait.
- The trigger has to compare with what the team *has standing*, not with what new units would have: that needs the refits.

## 3. The Creeper (planned): a full computer player

A strategy of its own beside Vanguard, Apex, Sovereign and Builder, for players to choose, not only a test opponent. It starts as
Builder: the same start units, clan choice, economy and `surplus_turns`, `gold_refineries` and `hold_rich_ground`. What differs:

| | Builder | Creeper |
|---|---|---|
| Material | factories and army without end | fewer factories; about half of the surplus goes into towers |
| Towers | around its own base | also a chain toward the nearest enemy: each new missile turret stands inside the cover of two older ones, with a radar, gun and anti-air turrets, and a store connected to the base so that it can be refitted |
| Refits | old rule | `refit_towers` |
| Gold | towers first, many values | missile turret range, then attack, then anti-air range; the range race when outranged |
| Research | range 250, shots 125 | range as the main topic, then attack; more research centers |
| Army | general | small: escorts for the constructors, scanners, launchers; attacks only under the cover of its towers |
| Air | general | fighters and anti-air at the head of the chain, few bombers |

### Vision before towers (David, 2026-12-24)

The computer player must not start a tower in danger that it cannot see. Today nothing prevents that:

- The danger map that keeps building sites out of enemy fire (`GetDamagePotentialMap`) holds only the enemies the team knows. A
  square nobody has looked at counts as safe.
- A radar is asked for only once a tower stands or is being built (`EvaluateNeedForRadar`), so vision follows the towers.

Rules for the Creeper, for every tower of the chain:

1. **See first.** The site, the builder's way to it and the ground around it, as far as the longest enemy tower range known, have to
   be in view now or seen within the last few turns. Otherwise no tower and no builder goes there; a scout, scanner or
   AWAC gets the order to look, or the next radar is built.
2. **Radar leads.** The radar of a new group is built before its first tower, from ground that is already in view. Only when an
   older radar or a scanner already sees all the ground of rule 1 may it start together with the towers. When the scan
   of a radar is shorter than the enemy's tower range, a mobile scanner or an AWAC fills the gap.
3. **Check again** when the builder arrives and every turn while it builds: with a new danger in reach, or the view lost, it
   leaves and the site is given up for some turns.
4. **Scan keeps up with range.** Radar scan is upgraded together with missile turret range, so towers see what they can hit.
5. **No view, no advance.** When nobody can look (scouts lost, no material), the chain stops; the towers around the base go on
   by the usual rules.

### Tower blocks (David, 2026-12-24)

The usual building block of the chain is a group of four in 2 x 2 squares, where each covers what the others cannot:

| Tower | Turns to build | Its part |
|---|---:|---|
| Radar | 9 | sees for the other three, which only scan 4 squares themselves; has no weapon |
| Missile turret | 12 | the long reach against ground units, ships and towers |
| Anti-air turret | 6 | keeps bombers off |
| Gun turret | 4 | cheap and the best armored (12 against 6 to 8), for what comes close |

A block costs 31 turns of building, about 62 material at the normal speed. It is a preference, not a condition:

- **Where:** the groups of the chain; as a second choice exposed mines and the edge of the base. Inside the base the usual
  single towers stay.
- **Order with one engineer** (a crew starts them together, see below): radar first (the vision rule), then the gun turret when enemy ground units are near or the anti-air turret when enemy
  aircraft were seen, then the missile turret, then the one that is left. The four squares are reserved together, so that no other
  building takes one.
- **When not all four:** no free 2 x 2 site, too little material, or a radar already covers the place: then the parts that are
  missing there are built singly. Without any known enemy aircraft the anti-air turret may wait, its square stays reserved.
- **A standing tower counts:** a lone tower is completed to a block before a new block starts, where the squares next to it are
  free.
- **Losses:** a destroyed part is replaced first, as long as the rest of the block stands and the site passes the vision rule.
- **Refits:** a connector on one side leads to a store or the base, otherwise the block can never be upgraded (22 towers a team
  stand alone like that today). One free side stays open for builders and repair units.

Today the code cannot build such a block on purpose: every tower looks for its own site, and `FindSiteForRadar` rules out all
squares next to a standing or started building, so a radar never joins the other three. The block needs its own site search.

Risk: a rocket launcher (range 7, blast radius 2, the only unit with a blast radius) hits the whole block at once. Missile and gun
turret have to keep it out of range; against an enemy with many rocket launchers the towers are spread instead. The test compares blocks with the same towers spread
2 to 3 squares apart: towers lost and enemy value destroyed per material spent, and how many blocks were completed.

### Building a block fast: a crew of engineers (David, 2026-12-24)

David: a faster build speed for the blocks, and 2 to 4 engineers that build one together, so that its towers defend each other as
soon as possible. Nothing of this is built yet.

**What the rules allow.** One building has one builder, so the missile turret sets the time. x2 costs twice the material of x1, x4
three times. An engineer carries 40 and pays from its own load, which limits the speed; constructors cannot build towers.
Turns (material) with a full load:

| Tower | x1 | x2 | x4 |
|---|---:|---:|---:|
| Radar | 9 (18) | 5 (34) | no faster, the load is too small |
| Missile turret | 12 (24) | 8 (40) | no faster |
| Anti-air turret | 6 (12) | 3 (24) | 2 (32) |
| Gun turret | 4 (8) | 2 (16) | 1 (24) |

These are the prices without cost research or a clan bonus. With a load of 40 an engineer can use x4 for anything of 8 turns or
less (8 turns: x2 in 4 turns, x4 in 3); above that the build menu does not offer it. The radar comes
down to 8 turns with the first level of cost research, the missile turret with the fifth: x4 then builds it in 3 turns instead of 4. The crew has to work with the current prices, not with
this table.

The whole block, without the ways and trips for material:

| Engineers | All at x1 (62 material) | All at x2 (114 material) | New load on the way at x2 |
|---:|---:|---:|---|
| 1 | 31 turns | 18 turns | yes, two |
| 2 | 16 | 10 | yes, one |
| 3 | 12 | **8** | **no: missile 40, radar 34, gun and anti-air 40** |
| 4 | 12 | 8 | no |

So three engineers at x2 are the target. A fourth does not finish the block earlier, it only brings the anti-air turret from turn
5 to turn 3; it comes along when it has nothing else to do. Two are the least. With three: gun after 2 turns, radar and anti-air
after 5, missile after 8.

**Speed.** x2 everywhere is not the answer: x4 everywhere (`fast_build`) lost in Test Plan 10. A block pays the extra 52 material
only where time counts:

- at the front, within reach of known enemies: x2, the gun turret at x4 when an enemy is near;
- anywhere else, or when the material is reserved for mines: x1;
- a block starts only when the stores hold its price and the usual reserve. Builder teams of Plan 29 had about 200 material stored at turn 100
  and 270 at turn 150: one block at a time.

**Is there a crew?** In a sample of 16 games of Plan 29 a team had about 12 engineers at turn 100, 4 of them idle, and 27 with 10 idle at
turn 200. A crew of three is there from about turn 100 on, before that it competes with the economy.

**What is in the way today**

1. Every tower asks for its own engineer (`TaskCreateBuilding::RequestBuilder`), which starts as soon as it arrives.
2. `CheckMaterials` only makes sure of the price at x1. An engineer that comes with just that much builds at x1, whatever speed
   is chosen. It only gets a full load from stores that hold 80 or are full.
3. A tower whose engineer is still loading looks for a new site (`FindBuildSite`), which would pull the block apart.
4. In danger every engineer leaves on its own (`AbandonSite`), and the work done so far is lost.

**How to build it:** one task for the block (`TaskBuildBlock`), the parent of the four building tasks:

1. **Reserve** the four squares, with a free square next to each for the engineer to leave by, and fix the sites.
2. **Gather:** ask for three engineers near each other, at least two; load each with the price of its part at the chosen speed.
3. **Go together,** along ground in view, with an escort at the front. Nobody enters before all are near. After about 5 turns of
   waiting the block starts with two, or is given up.
4. **Check** the vision and danger rules once for the whole block, then start the missile turret, the radar and the gun turret
   in the same turn. The engineer of the gun turret goes on with the anti-air turret (that one first when only aircraft
   threaten).
5. **Decide together** in danger: towers with one turn left are finished, the other engineers leave, and the block waits.
6. **Go on together** to the next block, by way of the nearest store. A small store in the chain shortens the trip and is needed
   for upgrades anyway.

The risk is the crew: engineers have few hit points and no weapon, and a rocket launcher can hit all of them at once. A lost crew costs three
engineers, their loads and the block. So the crew only goes where the vision rule is met, and never into the known range of an
enemy.

**Test**, one change at a time: blocks with one engineer at x1, a crew at x1, a crew at x2. Measured are the turns from the first
start to the last tower, towers and engineers lost while building, material per finished block, and blocks given up.
First the crew at x1: it shortens 31 turns to 12 for no extra material. x2 saves 4 more for 52 material.

### Measures

Measured in every test, and part of the rules of its plan: tower sites started out of view (has to be 0), builders and unfinished
towers lost to an enemy that was not known when the work began, and the turns the chain waited for vision (so that the
rule does not simply stop it). Unit tests cover the rule itself, a traced game shows the order radar, then tower.

Steps, each played before the next:

1. The strategy itself (last in `AiStrategyType`, so that saves keep their numbers; menu, scripts, test profile `creeper`) with
   the economy, research and gold of the table. It must hold its own against Builder.
2. Vision first (the rules above) with its measures, then the tower chain out of blocks, built by a crew: where the next block stands, who builds it, when it stops (losses, no material, enemy destroyed).
3. The range race, ground and air.
4. A plan against Builder, Auto, Vanguard and Apex. The Creeper is also the opponent that shows whether the others learned to
   answer being outranged, which no test opponent did so far.

It is not picked by Auto or Evolved Auto until it has passed.
