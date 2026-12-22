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

## Test

- Each approach behind its own switch, off by default.
- A new opponent style "Creeper": Turtle that researches range and attack and builds towers toward the nearest enemy.
- Replays of b2-b6 with several seeds, once with David's team still and once played by the computer.
- New measures: enemy buildings destroyed, exposed buildings hit, turns a ready group stands still, target changes per
  attack, share of the army idle; K/L must not fall by more than 5%.
- The usual Auto, Rush, Air and Turtle games to show nothing else gets worse.

The logging build and the prototypes are in `~/agg` in WSL (`src`, `build`, `runs`).
