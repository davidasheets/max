# Why the computer players do not attack a defended human base (2026-12-21)

David's game b1-b8 (Random Green 7458, turns 1-167, three Expert computer players with the Builder strategy, attack
margin 125) was replayed from the saves with a separate build that logs every attack decision. Nothing in `src/` was
changed. David's team stood still in the replays (its towers fired, its bombers did not fly).

## What happens

Replays of b4-b8, 10 turns each, attacks on David only:

| Step | What the log shows |
|---|---|
| The group is large enough by its own test | 86% of 131 group-turns; projected damage is 4.1x the required damage (median), 24 units |
| It does not arrive | the nearest unit of the group is 28 squares from the target (median) |
| The units refuse | 384 unit-turns; the feared damage is 18x the unit's hits (median), 76% of the refusing units were in a group of 4 or more |
| Healthy units with ammunition step back (from any enemy) | 973 unit-turns, half of the feared damage is from aircraft |

1. **The group and the unit use different rules.** `TaskAttack::EvaluateAttackReadiness` compares the group's damage
   with the hits of the target and its near defenders. It ignores the fire that comes back. `AiAttack_EvaluateAssault`,
   `TaskAttack::MoveCombatUnit` and `Task_RetreatIfNecessary` then ask each unit whether it would survive all the fire
   that can reach the square, as if every tower shot at that one unit.
2. **A leader that is stuck counts as arrived.** When the leader finds no safe square nearer to the target,
   `TaskAttack::MoveUnit` sets `attack_zone_reached`, and `ChooseFirstTarget` moves the target to the back of the list.
   The group walks to another tower. In b6 Gray's group of 33-41 units changed its target every turn for 10 turns; Green's
   group of 41-52 units stood 28-38 squares from one unseen AA tower for nine turns with up to 34x the "required"
   damage.
3. **Creeping towers push the units back.** A new tower makes more squares deadly, so the nearest safe square moves away
   (`CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE`). Nothing makes them hold ground or strike the tower while it is alone.
4. **The armies are mostly not assault units.** See the table below: scouts, mobile AA, fighters and infantry are about two thirds.
5. **By turn 155 the caution is right.** Almost no building of David can be hit from a square outside his ground towers (3 of
   461 with range 17).

| Save | Turn | Ground towers, longest range | Buildings a range 14 unit can hit from an uncovered square | Assault units of the three AIs (of all armed) | Their longest range |
|---|---:|---:|---:|---:|---:|
| b2 | 70 | 16, 13 | 70 of 71 | 6 of 20 | 10 |
| b3 | 102 | 34, 19 | 53 of 145 | 20 of 70 | 12 |
| b4 | 123 | 44, 20 | 86 of 244 | 42 of 133 | 13 |
| b5 | 129 | 51, 21 | 55 of 279 | 53 of 157 | 14 |
| b6 | 143 | 61, 22 | 46 of 360 | 75 of 209 | 16 |
| b7 | 155 | 74, 26 | 0 of 461 | 80 of 242 | 17 |
| b8 | 167 | 80, 27 | 0 of 562 | 79 of 273 | 17 |

(Assault units: everything armed and mobile except scouts, mobile AA, fighters, infantry and infiltrators.)

## Two quick prototypes: braver alone is worse

Same five saves, 10 turns, one game per save and arm, so only large differences mean something:

| Arm | David's kills (value) | David's losses (value) | Towers / other buildings destroyed by the AIs (of any team) |
|---|---:|---:|---:|
| as now | 2912 | 805 | 0 / 9 |
| shared risk: feared damage divided by the units nearby, at most 4 | 3569 | 840 | 1 / 15 |
| shared risk, at most 8 | 3883 | 830 | 0 / 11 |
| commit: at 2x the required damage the group keeps its target 6 turns and ignores the danger | 6698 | 765 | 1 / 18 |

With commit the groups do go in, and are shot down for
nothing. The real bombers of a human would make it worse. So removing the fear is not the fix; the group needs a true
estimate, a weak target and the right units first.

## Why the earlier attempts did not help

| Attempt | Result | Why it could not fix this |
|---|---|---|
| Attack margin, Attack gathering (item 92) | no measurable effect | more of the same wrong measure (hits, not return fire); only delays the start |
| `local_force` 1 and 2 (223, 270, 303) | +0.041 ± 0.035 against Turtle, -0.115 ± 0.038 against Rush | the right measure, but used mostly to hold attacks; the leader still turned away and the target still changed |
| `siege_turrets` 1 and 2 (222, 276, 304) | flat | picks the nearest outer tower, but needs units that outrange it; against David there are none |
| combat_value, kite_range, focus_fire (167) | negative | changes single shots, not whether a group arrives |

All were judged by assets in games between computer players. The scripted Turtle opponent does not out-research its
enemies or creep towers forward, so none of the tests could show this problem.

## Proposed approaches, in this order

- **A. Raid what is exposed (new).** Choose targets by "can be hit from a square no known tower covers" (or by the
  least covered square), not by the nearest tower: outer mines, power, connectors, builders. Small groups of 3-6 that
  strike and leave. b2-b6 had 46-86 such buildings.
- **B. Strike creeping towers (new).** A tower, or a constructor building one, near the own base and outside the cover
  of most of the enemy's other towers becomes the first target of every unit in reach, for a few turns, before the next
  one covers it. Units near own buildings hold their ground when the exchange is about even.
- **C. One decision for the group.** Use the exchange value of 303 (it counts return fire) once for the group. If it
  is good: keep the target, units share the risk, go in together. If it is bad: choose another target or wait. A stuck
  leader is then "blocked", not "arrived", and does not change the target every turn. The unit check stays for units
  without a group.
- **D. Build for the job.** When most known targets are covered by towers, cap scouts and mobile AA, and put the material
  into missile launchers, artillery and bombers, and the research into range. Why the Builder makes so many scouts and
  mobile AA is not traced yet.
- **E. Risk budget.** With a large idle army and no gain for some 15 turns, accept a worse exchange (for example 0.7
  instead of 1.2) for a share of the army. Only after A-C: alone it is the commit prototype above.

A and B help before about turn 145. After that only D, or an earlier start, can matter.

## Test (as proposed; what was built is below)

- Each approach behind its own switch, off by default.
- A new opponent style "Creeper": Turtle that researches range and attack and builds towers toward the nearest enemy.
- Replays of b2-b6 with several seeds, once with David's team still and once played by the computer.
- New measures: enemy buildings destroyed, exposed buildings hit, turns a ready group stands still, target changes per
  attack, share of the army idle; K/L must not fall by more than 5%.
- The usual Auto, Rush, Air and Turtle games to show nothing else gets worse.

The logging build and the prototypes are in `~/agg` in WSL (`src`, `build`, `runs`).

## What was built (2026-12-22)

All five are test switches, off by default (`src/aifortress.{hpp,cpp}`: the rules, unit tested; `src/taskraid.{hpp,cpp}`:
raids, strikes and the state of a team; the group decision in `src/taskattack.cpp`). With all of them off the games are
the same turn by turn as before, so they did not raise the AI version (45 then). They exist only in autoplay games, not in the game's menus.

| Switch | What it does |
|---|---|
| A `raid_exposed=1` | 3 to 6 units (and a scout when the target is out of sight) attack a mine, power station, plant or builder that at most one known tower covers from where they fire. They gather 14 squares outside their range, go in together, and leave when hurt. At most three raids at once, 20 turns each |
| B `strike_creep=1` | A tower or builder near the own buildings that at most two other towers cover is attacked by up to 14 units at half the usual exchange. Units within 6 squares of an own building hold their ground when the exchange there is at least 0.9 |
| C `group_decision=1` | The group decides once a turn by the exchange value: go in together (units share the feared fire, up to 8), or wait. It keeps its target while the exchange is good and changes it at most once a turn. A leader that is stuck has not arrived |
| D `siege_army=1` | Against an enemy with 8 or more towers that cover 60% of its buildings: scouts and mobile AA are capped and weigh a quarter, missile launchers and artillery weigh four times, bombers up to three times, range research three times |
| E `risk_budget=N` | After N turns in which the team destroyed less than 5% of its army's value, up to 40% of the army accepts an exchange of 0.7 for 1.2 |

Seen in short trial games (8 to 18 turns, one or two per setup: too few to judge the value):

- **A seldom hits.** In the last trial (b3-b6, two seeds, 18 turns) 18 raids fired one shot, on a mine of another computer
  player. Before the units gathered first, they arrived one by one and were shot down one by one.
- **B seldom starts:** one strike in the last two trials of B alone (b4 and b6, 12 turns), and it fired no shot. Most creeping
  towers are covered from afar, and the feared damage is then many times what the group can take.
- **C does what it should:** 5 target changes in place of 65 in 12 turns of b4, 4 in place of 149 in b6. It did not do more
  damage there.
- **D and E** need longer games than the trials: E changed nothing in 12 turns.
- The raids go to whoever is weakest, often another computer player; the report therefore also shows the damage to all
  enemies.

The trials also found a crash that was there before: a game saved just after a constructor was told to build a large
building, loaded for a computer player, took the constructor's own square as the site. At the edge of the map (b5) that
wrote outside the map's memory. Fixed (`TaskCreateBuilding_GetSite`).

## Test Plan 24

`tools\aitest\run_plan.bat tools/aitest/specs/plan24` (480 games, AI version 46, after Plans 22 and 23; separate from both). It reads
the saves from `D:\Games\max-port-dev` (`saves_dir` in the specs, or `AITEST_SAVES`) and never writes to them.

| Part | Saves (turns played) | Games |
|---|---|---:|
| `p24_a_middle` | b2 (50), b3 (40), b4 (40): the base grows, many buildings are exposed | 192 |
| `p24_b_late` | b5, b6, b7, b8 (30 each): almost everything is under towers, some creep forward | 256 |
| `p24_c_start` | b1 (120): from the first turn, does an option hurt a normal game | 32 |

- **Arms:** `Off` (reference), `A_raid`, `B_strike`, `C_group`, `D_army`, `E_risk` (10 turns), `ABC`, `All`. All three
  computer teams play the arm, with the full Builder settings as in David's game (`counter_build=1`, as the game does for
  Builder outside autoplay).
- **David's team:** `still` (nobody plays it, its towers fire) and `played` (the scripted Turtle); b1 only `played`.
- **Seeds:** four per save. All seeds of a save start from the same position, so the plan says what helps against this
  base, not against every human.

Rules set before the run, read from the tables by mode and by save (`z` against `Off`):

1. An option **helps** when the damage to David's team or the towers and buildings it loses are up with `z` of 2 or more, K/L is not
   more than 5% lower, and the computer teams' assets are not more than 3% lower.
2. It is **dropped** when K/L falls by more than 5% without a gain in damage of `z` 2 or more.
3. An option that did nothing (its counters under "What the options did" are near 0) is neither: it needs work first.
4. `ABC` and `All` only count when they beat their best single option.
5. An option that helps still has to pass the usual games against Auto, Turtle, Air and Rush before it becomes a default:
   that is a plan of its own.

### Results (played and read 2026-12-22: 480 games, none failed)

**No option helps, and none becomes a default. All stay off.** All saves and both modes together, each option against `Off` in 60
pairs of games (this pooling was not in the rules, it is used to weigh the single passes below):

| Option | Damage to David's team | Towers and buildings lost by that team | K/L (`Off` 0.33) | Assets of the computer teams |
|---|---|---|---|---|
| A `raid_exposed` | +14 (z +0.8) | +0.2 (z +0.5) | 0.33 | -0.5% |
| B `strike_creep` | +13 (z +0.6) | -0.4 (z -0.4) | 0.32 | -0.6% |
| C `group_decision` | +3 (z +0.1) | 0.0 (z 0.0) | 0.33 | -0.2% |
| D `siege_army` | +11 (z +0.6) | -0.4 (z -0.6) | 0.34 | **-3.3%** (z -6.0) |
| E `risk_budget` | +4 (z +0.5) | -0.1 (z -0.3) | 0.33 | +0.2% |
| ABC | -10 (z -0.4) | -0.7 (z -0.8) | 0.31 | -0.4% |
| All | -30 (z -1.5) | -0.6 (z -0.9) | 0.31 | **-4.3%** (z -7.4) |

By the letter of rule 1 a few single cells pass: 2 of the 25 by mode (B in `p24_b_late` played, damage +129, z +2.2; C in
`p24_b_late` still, towers +0.6, z +2.2) and 5 of the 40 by save (A on b3 and b8, C on b3 and b8, E on b3). They are not
taken as a gain: each cell has three chances to pass, no option passes in the same way in the other mode or on most
saves, B fired almost no shot in its games, and the same options fail rule 2 in other cells (C has K/L 16% lower in both
modes of `p24_a_middle`).

| Option | By the rules | Why |
|---|---|---|
| A | needs work (rule 3) | 2.0 to 4.2 raids a game, but 0.2 shots or fewer |
| B | needs work (rule 3) | 0.2 to 0.8 strikes a game, no shots; units did hold their ground, without a gain |
| C | dropped (rule 2) | it works as built (0.1 target changes per attack for about 2) but does no more damage |
| D | no gain, fails on assets | see below |
| E | no gain | 7 to 8 risk turns a game on b2-b8, none on b1; 29 of 60 games ended with the same measures as `Off` |
| ABC, All | no gain (rule 4) | not better than their best option |

**Why the raids do not land.** Replays with a trace (b2-b6 and b8 still, two seeds, 30 turns, 12 games with A): 43 raids,
one of them hit.

| End of the raid | Raids |
|---|---:|
| Target out of sight again, mostly constructors, engineers and surveyors on the move | 17 |
| No unit with ammunition left in the group (shot down, or sent home hurt) | 13 |
| Stuck or out of time, mostly because the last step was too dangerous | 9 |
| Hit | 1 |
| Still running at the end | 3 |

- **39 of the 40 raids that ended went to another computer player**, one to David. The weakest target on the map is a neighbour.
- Most targets that were looked at (367 of 508) had no unit at all with a safe place to fire from.
- Strikes: of 260 looks at a creeping tower, 168 had too bad an exchange and 73 fewer than two free units near.

**Why the army of D is no better.** The cap works (scouts and fast boats built per team 45 -> 5 in `p24_b_late`), but nothing
takes their place: tanks, artillery, rocket and missile launchers together stay at 13, and the factories stand idle twice as long (108 -> 237 factory turns,
b2-b4 41 -> 101) while more raw material lies unused (301 -> 593). So the plan did not test a siege army, only a smaller
one. (The metrics count these four types as one, so a shift from tanks to launchers within the 13 would not show.)

**Next, in this order:**

1. **D first:** find out why the freed factories do not build missile launchers and artillery, and fix that. Without units
   that outrange the towers there is nothing for A, B or C to lead.
2. **A:** only targets that stand still, and check the danger of the way before the start, not at the last step.
3. B, C and E rest until 1 shows an army that can win an exchange.
4. Then a new plan from b2-b4 with more turns (30 to 50 are short for a new army), with the damage to David's team over
   all saves as the one main measure.

## 1 against 1 games ("duels", 2026-12-22)

David's idea: two players only, each with a base like his, in opposite corners. No other computer player is there to
draw the attacks, which took nearly all raids of Plan 24.

`tools/aitest/make_duel.py` makes the saves from his (list in `duels.json`; the game key `duel`, `src/autoplayduel.cpp`).
His base stays, all other teams go, and the opposite corner gets his base turned by 180 degrees: buildings, units, cargo,
upgrades, research, credits and the resources in the ground. Both sides also get the army of the computer player who
stood in that corner, and both know the buildings of the other base. Where his paving meets water on the other side a
water platform carries it. The saves are private and stay in `localtest/duels`.

| Save | Map | Turn | From | Placed on the other side | Left out | Army of both sides together |
|---|---|---:|---|---:|---:|---:|
| g70 | RANDOM_GREEN_7458 | 70 | save12 | 481 | 9 | 14 |
| g102 | RANDOM_GREEN_7458 | 102 | save13 | 1013 | 16 | 64 |
| g123 | RANDOM_GREEN_7458 | 123 | save14 | 1425 | 26 | 112 |
| d80 | RANDOM_DESERT_87095 | 80 | save4 | 361 | 6 | 40 |
| d111 | RANDOM_DESERT_87095 | 111 | save5 | 686 | 10 | 54 |

### D fixed

Missile launchers, artillery and tanks come from heavy vehicle plants only. The Builder strategy expands with light
vehicle plants (g123 after 40 turns: 36 light, 2 heavy), and those had nothing to build once the scouts were capped. With
`siege_army` it now expands with heavy plants while it faces a fortress (`AiFortress_IsSiegeArmy`). In the same game: 24
heavy plants, 77 instead of 15 tanks, artillery, rocket and missile launchers, factories idle 17% instead of 26% of
their turns. Without the switch nothing changes.

### Trial (70 turns, the other side stands still, saves g70, g102, d80, d111)

Too few games to decide anything, they only chose the arms of Plan 25. z against `Off` with the same save and seed.

| Arm | Pairs | Damage | K/L | Towers destroyed | Buildings lost by the target |
|---|---:|---:|---:|---:|---:|
| Off (Builder) | 12 | 708 | 0.93 | 4.2 | 45 |
| A `raid_exposed` | 12 | 869 (z +1.3) | 0.96 | 6.2 | 54 |
| D `siege_army`, fixed | 12 | 630 (z -1.4) | 1.32 | 2.8 | 41 |
| Air style | 12 | 946 (z +1.6) | 1.22 | 10.0 | 62 |
| Vanguard | 12 | 737 (z +0.4) | 1.14 | 3.3 | 43 |
| `attack_margin` 0 / 200, `attack_gather` 0 | 6 each | 854 / 759 / 709 (z up to +1.0) | 0.93 to 0.99 | 4.3 to 5.7 | 49 to 55 |
| E `risk_budget=3` | 4 | 770 (z +0.9) | 1.05 | 4.5 | 51 |
| Apex | 4 | 686 (z -0.9) | 0.98 | 4.0 | 38 |
| Rush style | 4 | 466 (z -5.5) | 1.30 | 0.5 | 29 |

- **Knowing where the base is matters most.** In the first duels neither side had seen the other: the computer player did
  almost nothing in 12 turns. With the buildings known it has an attack under way in every turn, without any option.
- B does nothing here: it only strikes towers that creep forward. E with 10 turns of patience changed nothing in 40 turns.

## Test Plan 25

`tools\aitest\run_plan.bat tools/aitest/specs/plan25`: 280 games of 70 turns, the five duels, 4 seeds, `still` and
`played` (the other side is a plain Builder). Arms: `Off`, `A_raid`, `D_army` (fixed), `E_risk3`, `AD`, and the `Air` and
`Vanguard` players for comparison.

Rules, set before the run. The table "all saves and modes" decides (40 pairs per arm):

1. An option **helps** when its damage is at least 15% above `Off` with z of +2.4 or more (six arms are compared), its K/L
   is at most 10% below `Off` and its assets are at least 95% of `Off`. It then goes to a confirming plan from the normal
   saves with four teams; it does not become a default from duels alone.
2. Damage below `Off` with z of -2 or less: the option is dropped.
3. `AD` counts only when it does more damage than both A and D.
4. If `Air` passes rule 1 and no option does, the next step is more bombers for the Builder against a fortress, not more
   courage.
5. Single saves and modes are read for the reasons, they decide nothing.

### Results (played and read 2026-12-22: 280 games, none failed)

**No option passes. The air style does, so rule 4 applies: more bombers, not more courage.** All five saves and both modes
together, 40 pairs per arm against `Off` (damage 867, K/L 0.85):

| Arm | Damage | K/L | Towers destroyed (`Off` 3.0) | Assets | By the rules |
|---|---|---:|---:|---:|---|
| A `raid_exposed` | +9.6% (z +1.96) | 0.88 | 3.9 | 99% | no gain: below 15% and z 2.4 |
| D `siege_army` | -9.6% (z -1.95) | 1.01 | 2.0 | 107% | no gain; misses the limit for dropping it (z -2) by a hair |
| E `risk_budget=3` | +7.7% (z +1.6) | 0.88 | 3.4 | 99% | no gain |
| AD | -8.8% (z -2.4) | 1.02 | 1.9 | 107% | dropped (rule 2) |
| **Air style** | **+40.7% (z +2.9)** | 0.95 | **9.2** | 97% | **passes** |
| Vanguard | +1.4% (z +0.2) | 0.87 | 2.5 | 97% | no gain |

The games of d111 ended after 57 to 66 turns, in every arm: a side reached the points limit of the save. Compared at the last turn
both games of a pair played, the outcome is the same (Air +39%, z +2.9; D -10%, z -1.9).

**Why Air wins, and where it does not:**

- Bombers take the towers. In the still games Air built 59 bombers instead of 17, and 15.9 of its 16.4 destroyed towers
  fell to aircraft. For `Off` it is 3.2 of 5.5 too: the few bombers do most of that work already.
- **Only against a base that does not react.** Still +88% damage (1415 against 754); played +4% (1025 against 981), with
  37% more losses. The plain Builder on the other side raised its anti-air turrets from 16 to 41 in the 70 turns.
- **Only in the two big green saves** (g102 +550, g123 +1166; the other three between -22 and +54). With the saves
  instead of save and seed as the unit, z is +1.5. The gain needs a large economy: 76 and 142 bombers there, 17 to 31 in the others.
- The air style also differs from the Builder in its economy settings and lacks `counter_build`, so not all of the
  difference has to come from the bombers.

**The options:** the raids of A still do not fire (2.1 a game, 0.0 shots), so its small gain does not come from raids; 15
of its 40 games ended with the same damage and losses as `Off`. D now builds its siege army (120 instead of 15 tanks and launchers in the still games) and loses a quarter fewer
units, but does less damage: it plays safer, not bolder.

**Next:** an option for the Builder that builds air plants and bombers against a fortress while the known anti-air is
thin for its size, and goes back to the normal mix when the anti-air grows. Test it on the duels first (still and played), then
from the normal saves with four teams. A, D and E stay off as they are.

**Dropped 2026-12-23 (David):** the bomber option is not built, it helps only in this narrow case. The next ideas are about
what every computer player wastes in every game: `docs/plans/ai-waste.md`.
