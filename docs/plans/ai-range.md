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

## 2. The range race (built 2026-12-26, default of Builder since AI version 61, of the Creeper since 62)

A team that knows an enemy weapon which reaches as far as its own puts gold and research into range until it is ahead. The rules are in
`src/airangerace.cpp`, what a team knows comes from the units it has seen, with the values they had then. One tower or aircraft is enough.

| | Runs while | Buys |
|---|---|---|
| Ground, launchers | missile launcher range is less than the longest known enemy tower + 2 | missile launcher range |
| Ground, turrets | missile turret range is less than the longest known enemy tower or siege unit + 2 | missile turret range |
| Air | anti-air turret range is less than the longest known enemy bomber + 4 | anti-air turret range |

- The largest gap gets the gold; launchers come before turrets before anti-air when they are equal.
- The race may take half of all upgrade gold (or all of it), and saves up for the next step while it may.
- While a race runs all research centers work on range, one more gold per mine is asked for, and refineries come from 4 mines instead of 8.
- Once missile launchers outrange every known tower, they weigh four times as much where the AI picks its next unit.
- Nothing has to be saved with the game: the trigger and the gold spent so far follow from the values of the team.

Differences from the first design, and why:

- The trigger compares the values that *new* units would have, not what is standing. Bringing old units up to them is the job of the
  refits (Builder and Creeper have them on).
- Mobile anti-air and fighters get nothing: known bombers reach 4 to 6 squares, the anti-air of Builder 10 to 17, so the air race
  hardly ever starts.
- No rule was needed to keep gold out of bomber range, Builder hardly buys it.

What was measured before (193 games of Test Plan 34):

- Gold for the missile launcher range from 10 to: 12 = 70, 14 = 275, 16 = 790, 18 = 1,947, 20 = 4,320, 22 = 8,855. Each level of range
  research moves all of it by about one square, for free.
- Builder spends about 230 to 440 gold on upgrades until turn 100, 1,500 to 2,380 until turn 150 and 3,770 to 5,640 until turn 200.
- It is outranged on the ground in nearly every game until turn 125, and in 55 to 90 % of the turns after that. Most teams have no
  missile launcher at turn 100.

### The trials (2026-12-26)

192 games of 200 turns, one changed Builder against three plain ones, eight maps. Values at the end; `rel` against the plain Builder of
the same maps and seeds, `z` in brackets. Arms with 16 games played half of the maps, the plain column is the mean of all eight. The
numbers are too small to prove a gain in strength.

| | plain | gold | + research | + economy | + launchers | all gold, no launchers | all gold, launchers | half, no economy, launchers |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `range_race` | 0 | 3 | 7 | 15 | 31 | 47 | 63 | 23 |
| Games | 32 | 16 | 16 | 32 | 32 | 16 | 32 | 16 |
| rel | | -0.03 (-0.7) | -0.02 (-0.6) | 0.00 (0.0) | +0.03 (+0.6) | -0.06 (-0.8) | +0.03 (+0.8) | -0.08 (-1.7) |
| Missile launcher range | 15.7 | 20.3 | 20.6 | 21.3 | 21.3 | 21.8 | 21.8 | 19.2 |
| Missile launchers | 4.8 | 5.1 | 5.3 | 5.3 | 7.5 | 6.6 | 8.8 | 4.9 |
| Turrets lost | 10.8 | 10.6 | 11.5 | 8.1 | 6.2 | 8.5 | 6.4 | 13.6 |
| Value lost | 2,470 | 2,377 | 2,330 | 2,209 | 1,977 | 2,023 | 1,986 | 2,201 |

- The race wins the range: the launchers are 5 to 6 squares ahead of a plain Builder's, and about even with the best known tower.
- Range alone does not make the team stronger. With more launchers it loses about 40 % fewer turrets and 20 % less value.
- Research on range alone costs 2 to 4 levels in the other topics.
- With the switch off all games are identical to the build before (4 games compared turn by turn), so `AI_VERSION` stays 60.

### Test Plan 37: the range race

`tools/aitest/run_plan.sh tools/aitest/specs/plan37`

768 games, AI version 60, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and
250 gold, new seeds (1096 to 1103). Builder, `RaceHalf` (`range_race=31`) and `RaceAll` (`63`), each in the same seat against three
Builders (part a) and against three Auto teams (part b), 128 games per arm and part. Rules, set beforehand and read from "Paired with
Builder":

1. The race **becomes the default of Builder** (with a new AI version) when rel has a `z` of 2 or more over both parts together, `alive`
   is not clearly lower (`z` above -2), and rel is not clearly lower in one part (`z` above -2).
2. When both arms pass, `RaceAll` is taken only if it beats `RaceHalf` with a `z` of 2 or more, otherwise `RaceHalf`.
3. An arm **works as designed** when its missile launcher range is at least 3 squares longer than Builder's at the end, and it loses
   fewer turrets (`z` of -2 or less).
4. When an arm works as designed but does not pass rule 1, the switch stays off and the range race is closed: then being outranged is not
   what costs Builder its games, and the next step is to look at what the launchers do with their range.
5. The Creeper gets the race only after Builder has it, with a trial of its own.

### Results of Test Plan 37 (played and read 2026-12-26)

768 of 768 games finished. Paired with Builder in the same seat of the same game, `z` in brackets:

| | `RaceHalf` | `RaceAll` |
|---|---:|---:|
| rel, both parts | **+0.036 (+2.8)** | +0.025 (+1.5) |
| rel, part a (three Builders) | +0.036 (+2.5) | +0.008 (+0.5) |
| rel, part b (three Auto teams) | +0.036 (+1.7) | +0.041 (+1.5) |
| alive % | +0.8 (+0.7) | +0.8 (+0.7) |
| richest team, % | +2.0 (+1.4) | +1.2 (+0.8) |

At the end of the game (the first three lines only from teams that lived in both games of a pair):

| | Builder | `RaceHalf` | `RaceAll` |
|---|---:|---:|---:|
| Missile launcher range | 16.4 | 20.5 (+18.3) | 20.9 (+18.7) |
| Launchers reach as far as the best known tower, % of teams | 24 | 72 (+13.2) | 76 (+14.5) |
| Missile launchers | 4.9 | 7.9 (+12.6) | 8.4 (+9.4) |
| Turrets lost | 10.7 | 9.3 (-2.3) | 9.6 (-1.9) |
| Value lost | 2,431 | 2,159 (-6.2) | 2,097 (-7.2) |
| Value destroyed | 2,486 | 2,483 (-0.1) | 2,392 (-1.7) |

1. **`RaceHalf` passes** rule 1 and is the default of Builder since AI version 61. `RaceAll` does not pass, so rule 2 was not needed.
2. `RaceHalf` also **works as designed** (rule 3). `RaceAll` just misses it (turrets lost).
3. The gain is small, 3 to 4 % in strength, and clearest with standard resources (+0.054, z 3.0) and 150 start gold (+0.055, z 2.9); with
   rich resources or 250 gold it is +0.017 (z 1.0). More won games are not proven.
4. The team loses less, but it does not destroy more: the launchers have the range and do not use it to attack. That is the next
   question of this chapter.

The build with the new default played 8 of the `RaceHalf` games again, turn by turn the same.

### Test Plan 38: the range race for the Creeper

`tools/aitest/run_plan.sh tools/aitest/specs/plan38`

512 games, AI version 61, otherwise like Test Plan 37, new seeds (1104 to 1111). The Creeper without and with the race
(`CreeperRace`, `range_race=31`), each in the same seat against three Builders with their race (part a) and against three Auto teams
(part b), 128 games per arm and part. Rules, set before the run and read from "Paired with Creeper":

1. The race **becomes the default of the Creeper** too (with a new AI version) when rel has a `z` of 2 or more over both parts together,
   `alive` is not clearly lower (`z` above -2), and rel is not clearly lower in one part (`z` above -2).
2. It **works as designed** when the missile launcher range is at least 3 squares longer than without it at the end, and the chain does
   not get clearly shorter (`chain_turrets`, `z` above -2): the race and the chain live on the same material and gold.
3. When it does not pass rule 1, the Creeper stays as it is and there is no second trial with other parts of the race.

### Results of Test Plan 38 (played and read 2026-12-26)

512 of 512 games finished. `CreeperRace` paired with the Creeper in the same seat of the same game, `z` in brackets:

| | Both parts | a: three Builders | b: three Auto teams |
|---|---:|---:|---:|
| rel | **+0.054 (+2.4)** | +0.088 (+2.5) | +0.021 (+0.8) |
| alive % | +2.7 (+1.7) | +0.8 (+0.4) | +4.7 (+2.0) |
| richest team, % | +0.8 (+0.5) | +3.9 (+1.7) | -2.3 (-1.4) |

| At the end of the game | Creeper | With the race |
|---|---:|---:|
| Missile launcher range (teams that lived in both games) | 16.2 | 20.9 (+22.5) |
| Missile launchers (the same teams) | 4.8 | 7.5 (+7.2) |
| Missile turrets of the chain | 3.3 | 3.6 (+2.5) |
| Turrets lost | 12.9 | 10.7 (-3.0) |
| Turrets destroyed | 17.0 | 19.5 (+3.1) |
| Value lost | 2,535 | 2,242 (-5.6) |
| Value destroyed | 2,756 | 2,863 (+1.8) |

1. **The race passes** rule 1 and is the default of the Creeper since AI version 62. By rule 2 it works as designed: the chain does not suffer, it gets a little longer.
2. The gain comes from rich resources (+0.106, z 2.9); with standard ones there is none (+0.003, z 0.1). For Builder it was the other
   way round, so the split may be chance. Against Auto the gain in rel is not proven, there the Creeper lives longer instead.
3. The Creeper uses the range better than Builder: it destroys 15 % more turrets.

The build with the new default played 8 of the `CreeperRace` games again, turn by turn the same (games against Builders: Auto teams that
pick the Creeper race now too, so the games of part b change).

## 2b. Launcher batteries (built 2026-12-26, test switches, off)

Builder wins the range and does not use it (Test Plan 37). Read from the records of 16 Builder games, from turn 120 on:

- Launchers spend 70 % of their turns in attack groups, and most of those turns waiting for the group. They have the target of the group
  in range in 1 to 4 % of their turns, a launcher shoots once in 8 turns, and a third of them never.
- A launcher sees 4 squares and fires 16 to 19, so it needs a scout or AWAC that shows it the target.
- In more than 80 % of the turns a tower stands within reach that could be hit from a square no known tower covers.
- A team has 2 to 3 launchers at turn 140 and about 7 among 245 mobile units at turn 180. Only heavy vehicle plants build them, and a team
  has 3 of those and 15 light ones.

Two switches came out of it (`src/taskraid.cpp`, the pure rules in `src/aifortress.cpp`):

| Switch | What it does |
|---|---|
| `battery` (the most batteries at once) | 2 to 4 launchers and a scout or AWAC leave the waiting attacks and take one tower after another |
| `launchers` (how many the team wants) | once a tower is known, half of the units the plants choose are launchers until there are enough; meant to go with `army_plants=2`, which makes more plants heavy ones |

How a battery works:

- Target: the best known tower (missile and artillery turrets before gun turrets before anti-air and radars, near ones first) that at least
  two launchers can hit from a square outside the range of every known tower, over a way of at most 64 squares that stays outside too.
- Each launcher goes its own way, one turn at a time, and takes the nearest such square. It stays there and fires until the tower is gone.
- The spotter waits outside the fire and goes in when a launcher can fire at once.
- Enemy units count too: a launcher does not go to, and leaves, a square where they could destroy it. Where the enemy does not see the
  square, only a quarter of the fire that could reach it counts.
- After 16 turns without a hit it gives up. Launchers without ammunition or badly hurt go back to the team.
- There is no escort yet (it was in the first design): the launchers stay where the enemy does not see them instead.

### The trials (2026-12-26)

Eight 144x144 maps, rich resources, 250 gold, two teams with the switches against two plain Builders. The change against the same seats of
the same games without switches, at turn 180, a mean of 15 or 16 teams, standard error in brackets. Too few games to prove anything.

| | `battery=3` | `launchers=12`, `army_plants=2` | all three |
|---|---:|---:|---:|
| Missile launchers (6.7 without) | 5.9 | 22.7 | 21.3 |
| Towers destroyed (5.1 without) | -0.1 (1.0) | +2.1 (1.5) | +3.1 (1.4) |
| Other buildings destroyed (13.4 without) | +2.8 (2.1) | +6.9 (5.9) | +5.3 (5.4) |
| Value lost (1,674 without) | -1 (29) | -187 (124) | -155 (157) |
| Value destroyed (1,589 without) | +61 (63) | -76 (135) | +19 (142) |
| Share of all assets, points | +0.1 (0.5) | +0.2 (1.2) | +0.2 (1.4) |
| Batteries / hits / towers / launchers lost | 3.2 / 11.9 / 1.4 / 1.1 | | 7.5 / 23.5 / 4.1 / 3.3 |

- Batteries alone do nothing for the team: there are too few launchers. The launchers do most of it, the batteries may add a tower.
- What made the batteries fire at all: a way of their own (the usual choice of a firing square sent launchers around the enemy base), moves
  that do not keep a shot back (a launcher has one and stood still wherever the enemy saw it), and counting only a
  quarter of the fire where the enemy does not see the launcher.
- With the switches off 16 games of 200 turns are the same turn by turn as before, so `AI_VERSION` stays 62.

### Test Plan 39: more launchers, and batteries

`tools/aitest/run_plan.sh tools/aitest/specs/plan39`

768 games, AI version 62, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and
250 gold, new seeds (1112 to 1119). Builder, `Launchers` (`launchers=12`, `army_plants=2`) and `Battery` (the same with `battery=3`), each
in the same seat against three Builders (part a) and against three Auto teams (part b), 128 games per arm and part. Rules, set beforehand:

1. An arm **passes** when rel against Builder has a `z` of 2 or more over both parts together, `alive` is not clearly lower (`z` above -2),
   and rel is not clearly lower in one part (`z` above -2).
2. When only one arm passes, it becomes the default of Builder (with a new AI version). When both pass, `Battery` is taken only if it beats
   `Launchers` in the same games with a `z` of 2 or more, otherwise `Launchers`.
3. The batteries **work as designed** when `Battery` destroys more turrets than `Launchers` (`z` of 2 or more) and does not lose clearly
   more value (`z` below 2).
4. When neither passes, the switches stay off. When the batteries work as designed all the same, the next step is an escort; when they do
   not, this part of item 310 is closed.
5. The Creeper gets what passes only after a trial of its own.

## 3. The Creeper: a full computer player

A strategy of its own beside Vanguard, Apex, Sovereign and Builder, for players to choose, not only a test opponent. Not picked by
Auto or Evolved Auto until it has passed.

### The first version (built 2026-12-24, AI version 56)

Around its base it plays exactly like Builder: start units, clan, mines, refineries, refits, gold and research. New is the
push: a chain of towers toward the nearest enemy mine it knows (else the nearest building). Units that move are no targets: in
the first trial games every scout that passed by turned the chain around. The target stays until it is destroyed, or until the
chain has found no site toward it for 10 turns.

Two decisions of David's made it what it is. A first draft put more towers inside cover that was already there and left the push
for later: that only costs material, so the push came first. And every tower of the chain has to be connected to the base, or it
never gets the upgrades that are researched and bought.

| Rule | How it works |
|---|---|
| Where | the free 2 x 2 ground whose missile turret is closest to the enemy (over land), one square inside the edge of the cover of a connected missile turret, at least 3 squares closer than all others, out of reach of every known enemy |
| Connection | the line of connectors is searched together with the site; a site no line can reach is not taken. The line starts at the connected end, with at most three connectors on order. No new step while a missile turret of the chain is cut off, unless no line can reach it |
| View | at least 80% of the ground within the longest known enemy tower range (at least the own missile turret's) was in view in the last 10 turns. Checked when the site is chosen, every turn until the work begins, and when the builder arrives (then of the last 8 turns). An engineer waits while an enemy passes; after 5 turns in danger or out of view the order is taken back. Without view a scout, scanner or AWAC is sent |
| Block | missile turret and radar are ordered together, then the gun turret, then the anti-air turret once enemy aircraft were seen. Missing parts are ordered again |
| Material | a step begins when the material stored and the spare mining of the next 10 turns pay for it with 50 left. Its price is taken out of the surplus that Builder turns into extra factories |
| Engineers | the nearest free one, before the other buildings, but only a third of the team's engineers (at least two) at a time. Before that turrets waited up to 20 turns: the request waited for a closer engineer that was still building, which then went to a connector or store of the base |
| Upgrades | the rule of Builder (`refit_towers=2`), for radars too, by their scan |

Left for later: a crew of engineers per block and faster building, the range race, chains across water (without a way over land
it plays like Builder), a second line of connectors.

The calculations are in `src/towerchain.cpp` (unit tests in `test/towerchain.cpp`), the orders in `src/tasktowerchain.cpp`. Test
switch `tower_chain`: 2 whole blocks (default), 1 missile turret and radar only, 0 no chain. The sections below are the
thoughts that led to it; where they differ, this table counts.

### Test Plan 31: the first Creeper

`tools/aitest/run_plan.sh tools/aitest/specs/plan31`

512 games, AI version 56, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150
and 250 start gold, new seeds (1021 to 1028). One Creeper against three Builders, on every seat. Two arms on the same maps and
seeds (David): `CreeperBlock` builds whole blocks, `CreeperPair` only missile turret and radar. The Builder teams that
the reference needs come from the same games.

Rules set before the run:

1. An arm **holds its own** when `z` against Builder is above -2 in rel and in alive ("Paired with Builder"). If neither does, the
   chain costs more than it brings and is changed before anything is added to it.
2. An arm **works as designed** when no tower was started out of view (`chain_blind` is 0). Steps begun while a turret is cut off
   (`chain_steps_cut_off`) are only allowed where no line can reach that turret; more than 5% of the steps mean that the
   connection rule needs work.
3. Of two arms that pass, the one that is better in rel goes on when `z` between them is above 2 or below -2. Otherwise the one
   whose chain destroys more per material (`chain_kills_value` against the price of its towers and connectors) goes on.
4. Also read: how far the chain gets (`chain_turrets`, `chain_distance`), what holds it up (`chain_status`), turrets cut off at the
   end, builders lost.

Read the games with and without a chain apart: a team whose base has no way over land to an enemy plays exactly like
Builder, and counts for neither arm.

Trial games before the plan (seeds 9001 to 9003, not part of it): up to 9 connected missile turrets by turn 200, a step takes 13 to 18
turns, 12 of them for the missile turret. With `tower_chain=0` 12 of 12 games were identical to Builder's, and
24 reference games of the other strategies are identical to version 55.

### Results of Test Plan 31 (played and read 2026-12-25)

512 of 512 games finished. Compared with the Builders of the same game, `z` in brackets:

| | `CreeperBlock` | `CreeperPair` |
|---|---:|---:|
| rel | -0.000 +- 0.026 (0.0) | -0.034 +- 0.020 (-1.7) |
| alive % | +1.7 (+1.0) | -0.7 (-0.5) |
| richest team, % | -4.2 (-2.0) | -2.1 (-1.1) |
| Value of kills | +10 % (+5.4) | +4 % (+1.6) |
| Territory | +14 % (+5.7) | +11 % (+4.7) |
| Damage from unseen enemies | -25 % (-9.4) | -27 % (-10.4) |
| Combat units at the end | -9 % (-3.3) | -12 % (-5.2) |

1. **Both arms hold their own** (rule 1), but neither is stronger than Builder.
2. **Both work as designed** (rule 2): no tower was started out of view, and 1.6 % and 3.6 % of the steps began while a turret was
   cut off (limit 5 %).
3. **Whole blocks go on** (rule 3): `z` between the arms is only +1.4, so the value destroyed per material decides. A chain of blocks
   destroyed 487 for about 330 material, one of pairs 342 for about 270 (estimated from the counts and the prices at x1).

What holds the chain back is its pace: 1.4 missile turrets stand at turn 100, 2.5 at turn 150 and 3.2 at the end. In half
of all turns it waits for the missile turret that is on its way, and by the counts only about every second step ends with one. 17
teams with blocks and 19 with pairs built no tower of a chain at all, too few to read them apart.

### The crew (built 2026-12-25, AI version 57, item 317)

Smaller than the plan below: no task for the block, the chain orders all its towers at once and each engineer goes for its own.

| | One by one (`tower_crew=0`) | Crew (default) |
|---|---|---|
| Orders | missile turret, radar, connectors, gun turret while engineers are free; the anti-air turret at the end | missile turret, radar, gun turret and (once enemy aircraft are known) anti-air turret at once, then the connectors |
| Engineers at a time | a third of the team's, at least 2 | the same, and a whole crew as soon as that is no more than half of them |
| Speed | the usual rules, nearly always x1 | `tower_speed`, as far as the load of the engineer pays for it |
| Load | the price at x1 | the price at the speed of the crew, if the stores have it, material is not reserved, and an engineer that could begin has to go no more than 20 squares out of its way (every connected tower of the chain is a store) |

`tower_crew` is the size (3 or 4, 0 = one by one), `tower_speed` the fastest speed (1, 2 or 4). The default is 4 engineers at up to x4. The
missile turret takes 8 turns at x2 and at x4, as its load does not pay for more; x4 only helps the gun turret (1 turn), the anti-air
turret (2 turns) and, after the first cost research, the radar (3 turns).

Trials before the plan, against three Builders, 200 turns, the same games for every line of a table. `z` compares with "one by one":

| 64 games each, with Builder's opening | rel (z) | Blocks | Turns per block | Value the chain destroyed | Engineers lost |
|---|---:|---:|---:|---:|---:|
| One by one | | 2.8 | 15.0 | 694 | 1.0 |
| 3 at x2 | +0.036 (0.8) | 4.3 | 10.2 | 945 | 0.9 |
| 4 at x2 | +0.022 (0.6) | 4.5 | 10.2 | 927 | 0.9 |
| 4 at up to x4 | +0.038 (1.0) | 4.4 | 10.3 | 1000 | 0.8 |

The second table counted blocks more loosely (also a turret with no free squares beside it), so compare its lines only with each other:

| 32 games each, without the opening | rel (z) | Blocks | Turns per block | Value the chain destroyed | Engineers lost |
|---|---:|---:|---:|---:|---:|
| One by one | | 2.6 | 18.3 | 427 | 0.8 |
| 3 at x1 | -0.004 (-0.1) | 2.8 | 16.5 | 437 | 0.6 |
| 3 at x2 | +0.012 (0.3) | 3.3 | 12.3 | 525 | 0.6 |
| 4 at x2 | -0.001 (0.0) | 3.2 | 11.3 | 577 | 1.1 |
| 4 at up to x4 | 0.000 (0.0) | 3.6 | 10.8 | 567 | 0.7 |
| 3 at x2, waiting for each other | -0.033 (-0.9) | 3.0 | 11.1 | 469 | 1.1 |
| 4 at up to x4, waiting | -0.061 (-1.4) | 2.8 | 10.1 | 550 | 0.8 |

- With the opening every crew finishes 55 to 60 % more blocks than one engineer after the other (`z` 5.7 to 6.7).
- A crew needs speed: at x1 it builds hardly more blocks than one engineer after the other.
- Waiting until all are at the site does not pay, so it was left out.
- x2 and x4 are close. Whether the additional blocks make the team stronger is open, the trials are too small for that.
- About 3 of 8 steps still end because the site gets into the reach of a known enemy, with and without a crew. That is the next thing
  to look at.

### Test Plan 33: the crew

`tools/aitest/run_plan.sh tools/aitest/specs/plan33`

768 games, AI version 57, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and
250 gold. One Creeper against three Builders, the same maps and seeds for the three arms: `OneByOne` (`tower_crew=0`), `Crew3x2` and
`Crew4x4`. All teams play Builder's opening. Rules, set beforehand:

1. A crew **is kept** when it is not weaker than `OneByOne` (rel `z` above -1) and finishes clearly more blocks (`chain_blocks`, `z` 2 or
   more). When neither crew does, the Creeper goes back to `tower_crew=0`.
2. When both are kept, the one with the better rel becomes the default if `z` between them is 2 or more, otherwise the one whose chain
   destroys more value per material.
3. An arm **works as designed** when `chain_blind` is 0 and no more than 5 % of its steps began while a turret was cut off.
4. The Creeper **is stronger than Builder** when rel has a `z` of 2 or more and `alive` is not clearly lower (`z` above -2). Only then it
   plays against Auto, Vanguard and Apex, and joins Auto and Evolved Auto after that.

### Results of Test Plan 33 (played and read 2026-12-25)

768 of 768 games finished. Compared with the Builders of the same game, `z` in brackets:

| | `OneByOne` | `Crew3x2` | `Crew4x4` |
|---|---:|---:|---:|
| rel | +0.054 (+2.8) | +0.040 (+1.6) | **+0.086 (+3.1)** |
| alive % | +0.8 (+0.6) | +2.3 (+1.5) | +1.7 (+1.0) |
| richest team, % | 0.0 (0.0) | -4.2 (-1.7) | -0.5 (-0.2) |

The arms among themselves, the same games (256 each):

| | `OneByOne` | `Crew3x2` | `Crew4x4` | 3 at x2 against one by one, z | 4 at x4 against one by one, z | 4 at x4 against 3 at x2, z |
|---|---:|---:|---:|---:|---:|---:|
| rel | 1.041 | 1.030 | 1.064 | -0.7 | +1.6 | +2.2 |
| Blocks | 3.1 | 4.7 | 4.7 | +13.1 | +14.5 | +0.7 |
| Missile turrets of the chain at the end | 3.4 | 4.1 | 4.4 | +5.5 | +8.4 | +2.0 |
| Value the chain destroyed | 647 | 891 | 936 | +6.5 | +7.1 | +1.1 |
| Value of all kills | 3138 | 3442 | 3403 | +5.3 | +4.8 | -0.6 |
| Value of all losses | 2902 | 2909 | 2797 | +0.2 | -2.0 | -2.2 |
| Engineers of the chain lost | 0.8 | 0.8 | 0.8 | 0.0 | +0.1 | +0.1 |

1. **Both crews are kept** (rule 1): neither is weaker, and both finish half as many blocks again.
2. **4 engineers at up to x4 stay the default** (rule 2): `z` between the crews is +2.2. No code changes, the AI version stays 57.
3. **All arms work as designed** (rule 3): no tower was started out of view, and about 2 % of the steps began while a turret was cut off
   (limit 5 %).
4. **The Creeper is stronger than Builder** (rule 4): rel +0.086, `z` 3.1, and it survives no less often. So it plays Test Plan 34.

How sure that is: the crew alone is not proven to make the team stronger (`z` +1.6 against one by one), it is the Creeper as a whole that
beats Builder. It gains with standard and rich resources and with 150 and 250 gold alike (`z` 2.1 to 2.4), but does not end as the
richest team more often.

### Test Plan 34: the Creeper against the other strategies

`tools/aitest/run_plan.sh tools/aitest/specs/plan34`

768 games, AI version 57, 200 turns, elimination, the eight 144x144 maps, a quarter each of standard and rich resources with 150 and
250 gold, new seeds (1057 to 1068). The Creeper with its defaults and Builder, each in the same seat against three teams of Auto (part a),
Vanguard (b) and Apex (c), 128 games per arm and part. Rules, set beforehand and read from "Paired with Builder":

1. The Creeper **joins Auto and Evolved Auto** (with a new AI version) when `z` is above -2 in rel and in alive over the three parts
   together, and above -3 in rel against each of the three.
2. It is **stronger than Builder in general** when rel has a `z` of 2 or more over the three parts together. Otherwise it is one more
   strategy of about the same strength, and Auto picks it no more often than Builder.
3. It **works as designed** when `chain_blind` is 0 and no more than 5 % of its steps began while a turret was cut off.
4. When it fails rule 1 against one strategy only, it stays out of Auto, and the games against that strategy are looked at first.

### Results of Test Plan 34 (played and read 2026-12-25)

768 of 768 games finished; one crashed at first and was played after the fix (item 319, see below). The Creeper compared with Builder in
the same seat, `z` in brackets:

| | rel | alive % | richest team, % | Value of kills |
|---|---:|---:|---:|---:|
| Three parts together | **+0.096 +- 0.029 (+3.3)** | +0.8 (+0.6) | +1.6 (+0.7) | +19 % (+6.6) |
| against Auto | -0.008 (-0.1) | 0.0 (0.0) | -2.3 (-0.6) | +7 % (+1.2) |
| against Vanguard | +0.166 (+4.2) | +2.3 (+1.4) | +2.3 (+0.6) | +23 % (+6.1) |
| against Apex | +0.130 (+3.4) | 0.0 (0.0) | +4.7 (+1.5) | +23 % (+5.1) |

1. **The Creeper passes and may join Auto and Evolved Auto** (rule 1): nothing is near the limits.
2. **It is stronger than Builder in general** (rule 2): `z` +3.3 over the three parts together.
3. **It works as designed** (rule 3): no tower was started out of view, 2.2 % of the steps began while a turret was cut off.

Where the gain comes from:

- **The enemies are smaller, not the Creeper bigger.** Its own assets are those of Builder (-16, `z` -0.1), each of its enemies has 9 %
  less (`z` -7.9), and more of them are out at the end (0.35 instead of 0.26 per game, `z` +3.2).
- Its towers destroy 58 % more (`z` +12.0), it holds 21 % more territory (`z` +9.5) and takes 23 % less damage from enemies it does
  not see (`z` -7.6). It pays with 5 % fewer combat units (`z` -2.3) and a little less research (`z` -2.4).
- **Against Auto it gains nothing.** The chain has no target in half of the turns there (96 of 200, against 50 and 59) and finishes 4.0
  blocks instead of 6. The Creeper also has 12 % fewer factories (`z` -2.4) and 11 % fewer combat units (`z` -2.1) than Builder in these games.
- Standard and rich resources (`z` +2.0, +2.7) and 150 and 250 gold (`z` +2.7, +2.0) are alike. By map it gains on desert and snow (`z` +2.8,
  +3.1), not clearly on crater (+1.3) and not on green (-0.1); too few games to build on.
- 36 of the 384 Creepers never built a tower of the chain, 48 never finished a block.

**The crash (item 319):** a scout that the chain sent out once more still had the job of its last trip for the same chain. Ending that job
reported back and released the scout just picked (`TaskTowerChain::SendScout()`). Its jobs now end before the chain keeps it. 24 other
Creeper games of the plan and 20 reference games stay identical, so the AI version stays 57.

### The Creeper in Auto and Evolved Auto (2026-12-25, AI version 58, item 320)

All plans so far played elimination games on large continents (144x144). Before Auto got the Creeper, 288 trial games of 150 turns
tried the rest: one Creeper against three Autos, on the original 112x112 maps, half standard with 150 gold, half rich with 250.
1.00 is an average team, `z` against 1.00:

| Games | Number | rel | Creeper alive | Autos alive |
|---|---:|---:|---:|---:|
| Elimination, continents 144x144 (Test Plan 34, 200 turns) | 128 | 1.39 | 81 % | |
| Elimination, continents 112x112 | 96 | 0.91 (-1.2) | 77 % | 89 % |
| Elimination, islands | 80 | 1.28 (+5.5) | 96 % | 96 % |
| Elimination, mixed maps (only two) | 16 | 1.20 (+3.3) | 88 % | 88 % |
| For points, continents 112x112 | 96 | 0.99 (-0.1) | 75 % | 91 % |

In the games for points it had only 0.42 of an even share of the points and won 11 % of them (even: 25 %).

So **Auto picks it only in elimination games, and on continents only when the map has at least 128x128 squares**
(`AiAutoStrategy_GetCreeperWeight()`): weight 15 on large continents, 12 on mixed maps, 10 on islands. That is about two teams in seven
while no other team plays it, a third of that once one does. **Evolved Auto** picks one of five now, in every kind of game, as it
always did with Builder. The test switch `smart_strategy=4` is Auto without the Creeper: with it 17 of 20 reference games play as in version
57, the other three have teams that fell back to Auto without the switch.

In 128 trial games Auto took the Creeper in 6 of 32 seats on large continents, in 11 of 16 on islands (four maps, one seed), and never on
small continents or in games for points.

### Test Plan 35: Auto with the Creeper

`tools/aitest/run_plan.sh tools/aitest/specs/plan35`

896 games, AI version 58, elimination, new seeds (1069 to 1086):

| Part | Games | Turns | Question |
|---|---:|---:|---|
| a | 512 | 200 | Auto with the Creeper and without, same seat against three Autos without, large continents |
| b | 192 | 200 | the same on the original island and mixed maps |
| c | 192 | 120 | Builder with and without its opening against three real scout hordes (see the correction in `docs/plans/ai-opening.md`) |

Rules, set beforehand, read from the paired tables of each part:

1. Auto **keeps the Creeper** on a kind of map (a: large continents, b: islands and mixed) when `z` is above -2 in rel and in alive there.
   Otherwise its weight there goes to 0. The gain itself will be hard to see: only about one Auto in five plays the Creeper.
2. The opening **stays Builder's default** when `z` in alive is above -2 in part c. Otherwise the cover rule is worked on first.

### Results of Test Plan 35 (played and read 2026-12-25)

896 of 896 games finished, none failed. Same seat with and without, `z` in brackets, the four seats of a map and seed count as one:

| Part | Pairs | rel | alive | Has the most assets |
|---|---:|---:|---:|---:|
| a, large continents | 256 | +0.050 +- 0.053 (+0.9) | -2.3 % (-0.9) | 25 % to 32 % (+2.6) |
| b, islands and mixed | 96 | +0.165 +- 0.061 (+2.7) | -2.1 % (-0.6) | 25 % to 39 % (+2.8) |
| b, islands only | 80 | +0.228 +- 0.048 (+4.7) | +1.3 % (+0.4) | +16 % (+3.1) |
| b, mixed only (two maps) | 16 | -0.147 +- 0.238 (-0.6) | -18.8 % (-1.6) | 0 |
| c, opening against scout hordes | 96 | +0.178 +- 0.094 (+1.9) | +4.2 % (+0.8) | +8 % (+1.4) |

1. **Rule 1 is met on both kinds of map: Auto keeps the Creeper.** On islands Auto is clearly stronger with it, on large continents no weaker.
2. **Rule 2 is met: the opening stays Builder's default.** All 288 opponents were scout hordes this time.

- Auto took the Creeper in 90 of 256 seats on large continents (35 %) and in 35 of 96 in part b (36 %). That is more than the two in seven that were
  planned, because the other teams play none and share their own strategies out, which makes those less likely.
- By strategy on large continents (rel, both arms): Missiles 1.27, Creeper 1.25, Combined arms 1.03, Fast attack 0.96, Vanguard 0.86, **Apex 0.65**
  (alive 69 %). Apex is a candidate for a lower weight there.
- To watch: the mixed maps (16 pairs only), and rich resources with 150 gold in part c (alive -21 %, `z` -2.7, while the other three settings gain).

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
soon as possible. This was the plan; what was built of it is in "The crew" above.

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
