# AI builder start: results

Test only, no change to the AI code (plan: `ai-builder-start.md`). Run 2026-11-12/13 in the cloud container (2 cores,
so about 3-4 times slower than the plan's estimate; see "Run notes"). Release binary of commit ab0e505.

## bs3: Axis economy and turrets against two other clans (David's matchup)

### Run notes and checks

- 4 games planned (NORMAL_GREEN and GREEN_3, seeds 2301 and 2302, 250 turns). **3 games finished, 1 did not**:
  `bs3_green3_s2301` was run three times: timeout (2250 s, the runner's default is too short on this machine; the
  retries used `--sec-per-turn 10`), `std::bad_alloc` at turn 185, and `exit code -11` at turn 235 (log
  ends with `Assertion failure at SpawnNewUnit (unitinfo.cpp:3621), triggered 1 time: 'utility_unit != nullptr'`).
  That is more than the two retries the plan allows, so it is reported as failed. Its metrics up to turn 235 are in
  `results/bs3/bs3_green3_s2301.jsonl` and are used below where the text says so (n = 8 team-games up to turn 235,
  n = 6 at turn 250). `aggregate.py` and the head-to-head table only use finished games (n = 6 per label).
  The crash is a game bug, not a test problem; worth a look by the coordinating session (the `SpawnNewUnit`
  assertion, and the `bad_alloc` of the first retry in the same game at turn 185; the game has a very large team 3 with
  38-50 mines and 24-28 factories at that stage; the memory use of that process was 1.3-1.4 GB, so the container's
  7 GB were not the limit).
- `check_config.py`: `4 games checked, 0 teams with problems`.
- `AI loadout` lines: all Axis teams `3 units, 8 upgrade steps, 248 of 250 credits` and all other teams
  `7 units, 0 upgrade steps, 210 of 250 credits` (as many lines as teams), so the free units matched the loadouts.
- Turn 1 of every team in every game: **3 constructors, 6 engineers, 1 surveyor, stored_raw 14** (the complexes' stock
  is small because the builders carry the material). Axis and the other clans start identically.
- Strategies were random per team; they are in the tables. `aggregate.py` paired differences are empty for bs3 (the
  two labels do not share a (map, seed, slot) cell, the Axis teams are in other slots), so the comparison is by label
  and by game.
- Wins: nobody was eliminated in any game and no game ended with a single team, so the "winner" is the team with the
  highest asset value at the end (turn 250; turn 235 for GREEN_3 / 2301, the last turn of that crashed game).

### 1. Outcome of every game

Columns: first casualty turn is the first turn in which the team had lost any unit (a proxy for the first enemy attack;
the log has no attack line). Turrets are gun / missile / AA / artillery.

**bs3_normalgreen_s2301** (finished) - winner by asset value: slot 1, Axis (Defensive)

| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | turrets | casualties (first) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 8 | Early Economy + Axis | Defensive | no | 11092 | 1 | 1086 | 55 | 306 | 41/23/35/0 | 554 (t31) |
| 2 | 1 | Balanced + 3C 6E | Tank horde | no | 4441 | 4 | 642 | 15 | 103 | 21/22/26/1 | 695 (t29) |
| 3 | 8 | Early Economy + Axis | Missiles | no | 7109 | 2 | 176 | 35 | 204 | 32/18/33/1 | 454 (t23) |
| 4 | 5 | Balanced + 3C 6E | Combined arms | no | 6863 | 3 | 675 | 15 | 226 | 21/24/32/5 | 204 (t43) |

**bs3_normalgreen_s2302** (finished) - winner by asset value: slot 2, Axis (Missiles)

| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | turrets | casualties (first) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2 | Balanced + 3C 6E | Espionage | no | 2541 | 3 | 635 | 7 | 61 | 7/4/9/1 | 344 (t28) |
| 2 | 8 | Early Economy + Axis | Missiles | no | 9672 | 1 | 818 | 44 | 319 | 63/45/59/6 | 309 (t50) |
| 3 | 6 | Balanced + 3C 6E | Fast attack | no | 7053 | 2 | 912 | 23 | 190 | 35/44/34/1 | 350 (t19) |
| 4 | 8 | Early Economy + Axis | Combined arms | no | 642 | 4 | 0 | 6 | 11 | 3/3/5/0 | 6 (t24) |

**bs3_green3_s2302** (finished) - winner by asset value: slot 4, Axis (Defensive)

| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | turrets | casualties (first) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | Balanced + 3C 6E | Espionage | no | 6264 | 2 | 901 | 14 | 184 | 20/22/27/8 | 154 (t34) |
| 2 | 8 | Early Economy + Axis | Missiles | no | 1487 | 4 | 0 | 5 | 13 | 3/2/4/0 | 594 (t33) |
| 3 | 1 | Balanced + 3C 6E | Tank horde | no | 2631 | 3 | 668 | 7 | 82 | 16/15/15/0 | 234 (t25) |
| 4 | 8 | Early Economy + Axis | Defensive | no | 7111 | 1 | 1172 | 30 | 171 | 31/30/32/1 | 266 (t25) |

**bs3_green3_s2301** (FAILED at turn 235, values at turn 235) - highest asset value: slot 3, Axis (Combined arms)

| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | turrets | casualties (first) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 8 | Early Economy + Axis | Defensive | no | 7634 | 2 | 953 | 29 | 184 | 36/30/38/0 | 378 (t44) |
| 2 | 4 | Balanced + 3C 6E | Missiles | no | 4435 | 3 | 241 | 5 | 156 | 21/12/12/4 | 203 (t17) |
| 3 | 8 | Early Economy + Axis | Combined arms | no | 14321 | 1 | 624 | 50 | 444 | 51/53/60/4 | 263 (t27) |
| 4 | 7 | Balanced + 3C 6E | Defensive | no | 1383 | 4 | 14 | 1 | 21 | 5/7/9/0 | 228 (t20) |

**Count over the 4 games (8 Axis team-games, 8 others):** Axis teams ended rank 1 four times (every game), rank 2
twice, rank 4 twice (never rank 3); the other clans ended rank 1 never, rank 2 twice, rank 3 four times, rank 4 twice.
Eliminations: none on either side. Head-to-head by asset value (each Axis team against each other-clan team in the
same game): **12 of 16 pairs won by Axis at turn 235** (GREEN_3 / 2301 4/4, NORMAL_GREEN / 2301 4/4, GREEN_3 / 2302
2/4, NORMAL_GREEN / 2302 2/4); at turn 250 over the 3 finished games 8 of 12.

### 2. Economy over time (per label, mean ± sd over team-games)

n = 8 up to turn 235 (the crashed game included), n = 6 at turn 250. The "Balanced" rows are the clans 1-7 with
Builders 3C 6E, the "Early Economy" rows are Axis Inc. with the Axis loadout.

| mines | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 1.1 ± 0.3 | 1.2 ± 0.4 | 3.4 ± 0.7 | 4.1 ± 1.2 | 5.6 ± 2.4 | 8.9 ± 4.1 | 10.1 ± 5.9 | 13.5 ± 5.5 |
| Early Economy + Axis | 2.6 ± 0.5 | 3.5 ± 1.0 | 6.8 ± 0.8 | 10.9 ± 2.0 | 12.8 ± 2.8 | 19.9 ± 6.2 | 24.8 ± 10.0 | 29.2 ± 18.5 |
| David (112 map) | - | 7 | 14 | - | - | - | - | - |

| mined_raw per turn | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 12.5 ± 0.9 | 14.8 ± 6.0 | 33.8 ± 5.7 | 38.6 ± 8.8 | 47.0 ± 17.6 | 67.1 ± 40.2 | 73.1 ± 44.9 | 96.8 ± 42.3 |
| Early Economy + Axis | 14.5 ± 6.7 | 19.5 ± 8.6 | 36.0 ± 15.0 | 67.5 ± 32.1 | 78.6 ± 38.7 | 129.8 ± 61.7 | 166.4 ± 92.1 | 174.2 ± 132.3 |

| mines_waiting | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 1.5 | 1.2 | 0.4 | 1.2 | 0.8 | 0.9 | 1.1 | 1.8 |
| Early Economy + Axis | 1.5 | 2.4 | 1.1 | 2.0 | 4.5 | 4.4 | 7.5 | 9.3 |

| builders_idle | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 0.5 | 1.5 | 1.0 | 3.5 | 3.4 | 2.5 | 5.8 | 4.5 |
| Early Economy + Axis | 0.5 | 2.2 | 2.0 | 4.2 | 5.8 | 8.5 | 11.8 | 7.8 |

| factories | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 1.1 | 2.5 | 2.9 | 5.5 | 6.6 | 10.1 | 13.2 | 15.2 |
| Early Economy + Axis | 1.0 | 1.2 | 1.9 | 5.0 | 7.4 | 10.5 | 15.1 | 16.2 |

| relative asset value (1.00 = game mean) | t10 | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 0.96 ± 0.08 | 0.98 ± 0.04 | 1.01 ± 0.07 | 0.99 ± 0.16 | 0.91 ± 0.23 | 0.83 ± 0.32 | 0.80 ± 0.43 | 0.91 ± 0.38 |
| Early Economy + Axis | 1.04 ± 0.05 | 1.02 ± 0.04 | 0.99 ± 0.08 | 1.01 ± 0.23 | 1.09 ± 0.31 | 1.17 ± 0.47 | 1.20 ± 0.57 | 1.09 ± 0.67 |

Per-game mines of the Axis teams at turn 21 / 42 / 100 / 200 (all eight): 3,4 / 8,7 / 13,16 / 27,37 (GREEN_3 2301);
2,4 / 7,6 / 12,14 / 13,28 (GREEN_3 2302); 4,4 / 7,7 / 14,14 / 36,22 (NORMAL_GREEN 2301); 5,2 / 7,5 / 13,6 / 29,6
(NORMAL_GREEN 2302). The Balanced teams: 1-2 at turn 21, 2-4 at turn 42, 2-10 at turn 100.

So the Axis setup is about **3.5 mines at turn 21 (half of David's 7) and 6.8 at turn 42 (half of David's 14)**, about
2.5-3 times what the other clans reach with the same builders, and the lead widens to about 2 times at turns 100-200.
Factories lag early (1.2 against 2.5 at turn 21): the Early Economy preset builds mines first.

### 3. Defense

| | t21 | t42 | t78 | t100 | t150 | t200 | t250 (n=6) |
|---|---|---|---|---|---|---|---|
| gun turrets, Balanced | 2.1 | 4.9 | 8.9 | 10.1 | 14.0 | 15.6 | 19.8 |
| gun turrets, Axis | 3.8 | 6.5 | 11.2 | 14.6 | 22.5 | 30.2 | 28.7 |
| missile turrets, Balanced | 1.8 | 4.8 | 8.9 | 10.9 | 14.5 | 17.5 | 21.8 |
| missile turrets, Axis | 1.6 | 4.2 | 7.4 | 9.1 | 15.6 | 24.2 | 20.0 |
| casualties, Balanced | 0.5 | 2.2 | 17 | 35 | 103 | 199 | 329 |
| casualties, Axis | 0.0 | 2.1 | 8.5 | 20 | 92 | 200 | 360 |
| combat units, Balanced | 8.5 | 20.6 | 41 | 53 | 76 | 110 | 139 |
| combat units, Axis | 9.9 | 19.6 | 38 | 62 | 106 | 166 | 169 |

The Axis teams had slightly more gun turrets from the start (the upgraded gun turret attack 20 / armor 16) and half the
casualties until turn 100 (8.5 against 17 at turn 78, 20 against 35 at turn 100), then the same. The first casualty
comes at turn 23-50 for the Axis teams (median 29) and 17-43 for the others (median 26.5), so the Axis teams were not
attacked earlier. **Nobody was eliminated**, but the turrets did not make the Axis teams safe: two of the eight
Axis team-games finished rank 4 with almost nothing (see below). With turrets the Axis teams lost fewer units in
the first 100 turns, but with n = 8 and sd about as large as the means I would not call that proven.

### 4. Stalls and mining reasons

From `results/bs3/stalls.md` (the crashed game is listed there as killed at turn 235 and included for its turns).

| label (n = 8) | plateau | starved queue | no surveyor | idle builders | power | full storage |
|---|---|---|---|---|---|---|
| Balanced + 3C 6E | 100% (t26, 94 turns) | 50% (t93, 68 turns) | 62% (t65) | 100% (t50, 154 turns) | 75% (t145, 26 turns) | 25% (t184) |
| Early Economy + Axis | 50% (t91, 80 turns) | 100% (t105, 115 turns) | 25% (t56) | 100% (t45, 190 turns) | 100% (t37, 109 turns) | 25% (t181) |

Mines gained per 10 turns, turns 1-42 / 43-100 / 101-175 / 176-250: Balanced 0.80 / 0.39 / 0.58 / 0.16, Axis 1.61 /
1.03 / 1.50 / 0.89.

Mining reasons in turns 1-42 (share of logged turns): Balanced "production covers the needs" 59%, "no known site" 28%,
"mine planned" 7%, "other building jobs first" 6%; Axis "production covers the needs" 76%, "no known site" 22%, "mine
planned" 2%. In turns 43-100 the Axis teams are at 98% "production covers the needs" and no "no known site" at all.

Two things stand out:

1. **The starved queue the plan was looking for shows up late, not early**: in turns 1-42 the Axis teams have only
   1-3 mines waiting (mean 2.4 at turn 21, 1.1 at turn 42) and the limit in the first 42 turns is mostly "production
   covers the needs" (76%) and "no known site" (22%), not constructors. From turn 100 the queue is starved (4.5 mines
   waiting at turn 100, 9.3 at turn 250) while 6-12 builders stand idle: material and builders are there but the
   mines are not built. That is the stall seen in `sg-results.md` E1, here at 10-20 mines and from turn 100 instead of at 3 mines.
2. **A power death spiral**, the "power" detector fires in 100% of the Axis team-games (from turn 37, 109 turns on
   average). The clearest case is `bs3_normalgreen_s2302` slot 4 (Axis, Combined arms): from turn 30 `power_short` is 1,
   `stored_fuel` is negative and falls by 2 per turn (-25 at turn 30, -365 at turn 200), `mined_raw` is 0 from
   turn 30 to the end, `stored_raw` 0, 15 mines planned but never built, 2 constructors and 6 engineers all idle (8
   idle builders from turn 42), combat units fixed at 11; asset value is flat at 644 from turn 42 to turn 250. The
   team is not eliminated, but it is dead economically for 220 turns. The AI does not recover in 220 turns. The other weak Axis team (`bs3_green3_s2302` slot 2, Missiles) was a different case: 12 mines and 8-12
   factories at turn 60-100, then it lost 594 units and collapsed to 5 mines at turn 250 (an attack, not a stall).

### 5. Does the Axis economy setup beat the other clans?

Yes, in direction: the Axis teams (Early Economy preset, 3 constructors + 6 engineers all full, gun and missile turret
upgrades) had about 2.5-3 times the mines of the other clans from turn 10 on, the lead in asset value shows from about
turn 100 (relative 1.09 at turn 100, 1.17 at turn 150, 1.20 at turn 200, 1.23 at turn 235), they won all four games
on asset value and 12 of 16 pairwise comparisons, and nobody was eliminated. It does not reach David's pace (half his
mines at turn 21 and 42), it stalls from turn 100 with a starved queue and idle builders, and two of eight Axis
team-games ended in the bottom rank (one frozen by a power/fuel deficit from turn 30, one overrun). With n = 4 games
and sd close to the means after turn 150 this is a direction, not a proof, and the strategy (random per team) and the
clan are mixed into the label comparison (Axis is one clan, the other label is clans 1-7).

## bs1: Balanced and Early Economy, with and without Builders 3C 6E

16 games of 80 turns (NORMAL_GREEN and GREEN_3, seeds 2101 and 2102, every arm in every slot once), 0 failures, n = 16
team-games per label. Checks: `0 teams with problems`; every loadout team has `7 units, 0 upgrade steps, 210 of 250
credits` (32 lines, no `left out from` / `cannot use` / `cannot build`).

**Turn-1 builders (check 3):** loadout teams 3 constructors, 6 engineers, 1 surveyor in all 32 team-games. AI-choice
teams 3.9 constructors (range 2-6), 2.9 engineers (2-3), 2.0 surveyors; `stored_raw` is 14 for all of them. So, as the
plan predicted, the loadout gives full material and +3 engineers but not more constructors (3 against 3.9) and one
surveyor less.

### Mines (mean ± sd, n = 16; paired difference to the base arm in the same map, seed and slot)

| label | t10 | t21 | t42 | t60 | t78 |
|---|---|---|---|---|---|
| Balanced | 1.0 ± 0.0 | 1.3 ± 0.5 | 3.8 ± 1.3 | 4.5 ± 1.0 | 4.9 ± 1.1 |
| Balanced + 3C 6E | 1.2 ± 0.4 | 1.2 ± 0.4 | 3.0 ± 1.0 | 4.0 ± 1.2 | 4.8 ± 1.3 |
| Early Economy | 1.0 ± 0.0 | 3.1 ± 0.7 | 6.4 ± 1.7 | 7.5 ± 1.5 | 10.2 ± 2.0 |
| Early Economy + 3C 6E | 2.6 ± 0.6 | 3.5 ± 1.0 | 5.8 ± 1.3 | 7.9 ± 1.7 | 10.6 ± 1.9 |
| David (112 map) | - | 7 | 14 | - | - |
| paired: Balanced + 3C 6E minus Balanced | +0.19 ± 0.40 | -0.06 ± 0.44 | -0.81 ± 1.72 | -0.50 ± 1.21 | -0.12 ± 1.63 |
| paired: EE + 3C 6E minus Balanced | +1.56 ± 0.63 | +2.19 ± 0.83 | +1.94 ± 1.81 | +3.38 ± 2.03 | +5.75 ± 2.21 |
| paired: Early Economy minus Balanced | +0.00 | +1.75 ± 0.86 | +2.56 ± 1.46 | +3.00 ± 1.63 | +5.31 ± 2.18 |

On NORMAL_GREEN alone (David's map, `report-normal.md`): Early Economy 3.2 / 6.9 / 11.5 mines at turn 21 / 42 / 78,
Early Economy + 3C 6E 3.9 / 5.6 / 9.9, Balanced 1.4 / 3.8 / 4.9, Balanced + 3C 6E 1.1 / 3.4 / 5.0.

Other metrics at turn 10 / 21 / 42 / 78 (means; sd in `results/bs1/report.md`):

| label | mined_raw | capacity | mines_waiting | constructors | engineers | builders_idle | turrets | combat units | casualties |
|---|---|---|---|---|---|---|---|---|---|
| Balanced | 14 / 14 / 32 / 41 | 24 / 30 / 82 / 105 | 2 / 2 / 0 / 1 | 4 / 4 / 4 / 6 | 2.9 / 3.2 / 4.1 / 6.0 | 0 / 1 / 1 / 3 | 0 / 2 / 5 / 14 | 4 / 5 / 11 / 31 | 0 / 0.9 / 3.8 / 16 |
| Balanced + 3C 6E | 13 / 14 / 28 / 41 | 28 / 29 / 65 / 101 | 1 / 1 / 0 / 1 | 3 / 3 / 4 / 6 | 5.8 / 6.0 / 6.1 / 6.9 | 1 / 2 / 2 / 3 | 2 / 6 / 13 / 26 | 2 / 6 / 16 / 39 | 0.4 / 1.6 / 4.8 / 15 |
| Early Economy | 14 / 20 / 40 / 69 | 24 / 40 / 87 / 151 | 4 / 2 / 2 / 3 | 4 / 4 / 4 / 6 | 2.9 / 3.1 / 5.1 / 8.7 | 0 / 1 / 2 / 3 | 0 / 2 / 6 / 17 | 4 / 5 / 10 / 28 | 0.1 / 0.7 / 3.8 / 18 |
| Early Economy + 3C 6E | 15 / 20 / 31 / 66 | 31 / 43 / 72 / 149 | 2 / 2 / 2 / 2 | 3 / 3 / 3 / 6 | 5.9 / 5.8 / 6.2 / 8.4 | 1 / 2 / 1 / 3 | 3 / 8 / 17 / 29 | 3 / 8 / 18 / 36 | 0.1 / 1.1 / 4.3 / 18 |

Relative asset value: Early Economy + 3C 6E 1.09 / 1.12 / 1.09 / 1.02 at turn 10 / 21 / 42 / 78 (the starting units and
turrets count as assets), the others 0.88-1.04; all 64 team-games survived, mean rank by asset value 2.38-2.62 (no
difference).

Stalls (`results/bs1/stalls.md`), mining reasons in turns 1-42 (share of logged turns):

| label | production covers the needs | no known site | other building jobs first | mine planned |
|---|---|---|---|---|
| Balanced | 65% | 20% | 6% | 9% |
| Balanced + 3C 6E | 37% | 49% | 6% | 8% |
| Early Economy | 82% | 14% | 0% | 4% |
| Early Economy + 3C 6E | 74% | 23% | 0% | 3% |

Detectors (share of team-games, first turn): starved queue Balanced 12% (t12), Balanced + 3C 6E 12% (t11), Early
Economy 62% (t9), Early Economy + 3C 6E 38% (t21); no surveyor 6% / 25% / 19% / 31%; idle builders 38% / 50% / 50% /
62%; power 44% / 31% / 88% / 69%; plateau 100% (t31) / 100% (t26) / 25% / 25%.

### Answers

1. **Does the loadout raise the mines at turn 21 and 42?** For Balanced: no (paired -0.06 at turn 21 and -0.81 ± 1.72 at
   turn 42, noise or slightly worse). For Early Economy: it raises the mines at **turn 10** (2.6 against 1.0) because
   the full builders start building at once, but at turn 21 the difference is +0.4 (3.5 against 3.1, inside noise), at
   turn 42 it is -0.6 (5.8 against 6.4, inside noise) and at turn 78 +0.4. Against David's 7 and 14 the best arm has
   about 3.5 and 6-7 (half). The extra mines at turn 10 are used up by turn 21.
2. **What limits it?** Not the number of builders or their material. `mines_waiting` is 1-2 at turn 21 (no starved
   queue; the Early Economy preset without the loadout has it more often, 62% against 38%). In turns 1-42 the AI does not
   plan more mines because "production covers the needs" (65-82% of the turns; its target is the preset's minimum, 3
   mines for Early Economy) and "no known site" (14-23%, 49% for Balanced + loadout, which has one surveyor less: the
   loadout buys 1 surveyor, the AI's own choice 2). So the limits are (a) the mine target of the preset and (b) sites
   (survey). "Every constructor has enough jobs" never appears. The start material in the builders' cargo cannot be
   read from the logs; the complexes' stock `stored_raw` is 14 at turn 1.
3. **Do the extra engineers do anything useful early?** They build turrets: 6 and 8 turrets at turn 21 against 2 and 2,
   17 against 5-6 at turn 42, 26-29 against 14-17 at turn 78, i.e. about 2.3 turrets per mine at turn 21 against 0.6,
   and 18 combat units at turn 42 against 10-11. They are not idle (builders_idle 2 at turn 21 against 1, 1-2 at turn
   42; 62% of the Early Economy + loadout team-games fire the idle-builders detector but only for 20 turns on average).
   They do not cost mines after turn 21 and no builders were lost (casualties equal, 15-18 at turn 78).
4. bs2 (5C 4E and Axis Inc.'s free builders to turn 150): see the bs2 section.
5. **Recommendation for the coordinating session (no code in this batch):** a builder start with full material alone
   does not give David's pace: the mine count at turn 21 and 42 is set by the preset's mine target and by the sites
   found, not by constructors. Two changes are worth a test: (a) raise `min_mines` / the early target of the Early
   Economy preset so that it keeps planning mines while it has builders with material in the first 40 turns
   (the mines were wanted at 7 and 14, the AI wants 3 and 6); (b) buy 2 surveyors instead of 1 (or add a second one in
   the loadout) because "no known site" is the second reason, and 49% of the turns for the one-surveyor Balanced arm.
   A loadout of 3C 6E is useful for defense, not for the economy: it triples the turrets at turn 21 at no measurable
   cost. In bs3 the same Early Economy preset with the Axis loadout reaches the same 3.5 and 6.8 mines at turn 21 and 42
   (see above).

## bs2: constructors against engineers against Axis Inc.'s free builders (150 turns)

8 games (NORMAL_GREEN and GREEN_3, seed 2201, every arm in every slot once), 0 failures, n = 8 team-games per label,
all preset Early Economy. `check_config.py`: `0 teams with problems`; loadout lines `210 of 250` (3C 6E) and `230 of
250` (5C 4E), 8 of each, no warnings. Label "axis" = Axis Inc. (clan 8) with its own free builders and no loadout.

Turn-1 builders (C / E / S): Early Economy (AI choice) 3.2 / 2.9 / 2; 3C 6E 3 / 6 / 1; 5C 4E 5 / 4 / 1; Axis Inc.
4.4 / 5.9 / 2 (4-5 constructors, 4-7 engineers).

| mines (mean ± sd) | t10 | t21 | t42 | t78 | t100 | t150 |
|---|---|---|---|---|---|---|
| Early Economy | 1.2 ± 0.5 | 2.6 ± 0.9 | 5.8 ± 1.0 | 10.5 ± 1.7 | 12.9 ± 1.0 | 19.4 ± 7.2 |
| Early Economy + 3C 6E | 2.8 ± 0.5 | 2.9 ± 0.6 | 5.0 ± 1.3 | 10.5 ± 2.2 | 13.4 ± 1.2 | 19.8 ± 3.8 |
| Early Economy + 5C 4E | 2.9 ± 0.8 | 3.8 ± 1.3 | 7.5 ± 1.2 | 13.4 ± 3.7 | 17.2 ± 3.3 | 24.4 ± 5.9 |
| Early Economy as Axis Inc. | 1.0 ± 0.0 | 3.5 ± 0.5 | 8.0 ± 0.5 | 10.8 ± 1.0 | 15.0 ± 4.0 | 21.8 ± 6.7 |
| David (112 map) | - | 7 | 14 | - | - | - |
| paired vs Early Economy: 3C 6E | +1.50 | +0.25 ± 0.71 | -0.75 ± 1.75 | +0.00 ± 3.12 | +0.50 ± 1.85 | +0.38 ± 8.28 |
| paired: 5C 4E | +1.62 | +1.12 ± 1.13 | +1.75 ± 1.39 | +2.88 ± 5.11 | +4.38 ± 3.07 | +5.00 ± 8.23 |
| paired: Axis Inc. | -0.25 | +0.88 ± 0.99 | +2.25 ± 1.28 | +0.25 ± 2.25 | +2.12 ± 4.55 | +2.38 ± 11.33 |

| other (turn 21 / 42 / 100 / 150) | constructors | mines_waiting | builders_idle | turrets | combat units | relative asset (final) |
|---|---|---|---|---|---|---|
| Early Economy | 3 / 3 / 7 / 10 | 3 / 2 / 4 / 5 | 0 / 1 / 4 / 6 | 2 / 8 / 23 / 36 | 5 / 12 / 38 / 71 | 0.72 ± 0.34 |
| + 3C 6E | 3 / 3 / 8 / 11 | 2 / 3 / 2 / 2 | 2 / 2 / 3 / 4 | 7 / 16 / 39 / 67 | 9 / 18 / 57 / 113 | 0.96 ± 0.13 |
| + 5C 4E | 5 / 6 / 11 / 12 | 3 / 1 / 3 / 5 | 2 / 2 / 6 / 8 | 2 / 9 / 28 / 48 | 3 / 12 / 62 / 114 | 1.13 ± 0.24 |
| Axis Inc. | 4 / 4 / 11 / 13 | 2 / 0 / 2 / 6 | 2 / 2 / 4 / 7 | 4 / 13 / 32 / 57 | 8 / 18 / 57 / 119 | 1.19 ± 0.32 |

All 32 team-games survived; mean rank by asset value (of 4): Axis Inc. 1.62, 5C 4E 2.25, 3C 6E 2.62, Early Economy 3.50.

Stalls: mining reasons in turns 1-42 "no known site" 24% (Early Economy), 42% (3C 6E, one surveyor), 24% (5C 4E),
10% (Axis Inc., two surveyors), the rest almost all "production covers the needs". Starved queue fires in 100% / 50% /
88% / 100% of the team-games; idle builders in 100% of all arms (from turn 30 for Axis Inc., 60-71 for the others);
power shortage in 88-100%.

### Answers

4. **Constructors against engineers against Axis Inc.; does the lead hold to turn 150?** Constructors beat engineers:
   5C 4E has +1.1 / +1.8 mines over plain Early Economy at turn 21 / 42 (3C 6E +0.3 / -0.8, noise), and the lead grows
   to +4.4 at turn 100 and +5.0 at turn 150 (sd 8, so only the turn 21-100 numbers are clear). Axis Inc.'s free
   builders (4.4 C, 5.9 E, 2 surveyors) give +0.9 / +2.3 at turn 21 / 42 (8.0 mines at turn 42, the best of all arms,
   and the most surveyors: 10% "no known site") and 21.8 at turn 150. The 5C 4E arm leads from turn 78 (13.4 mines against
   10.5-10.8). Nothing gets near David's 7 and 14: the best are 3.8 at turn 21 (5C 4E) and 8.0 at turn 42 (Axis Inc.),
   about half. The lead holds to turn 150 for 5C 4E and Axis Inc. in direction (24.4 and 21.8 against 19.4), but the
   standard deviations of 6-7 make the gap at turn 150 uncertain with n = 8. Relative asset value is highest for
   Axis Inc. (1.19) and 5C 4E (1.13), lowest for plain Early Economy (0.72): the free or loaded builders pay for
   themselves in assets and rank.
   The 3C 6E arm trades economy for defense (67 turrets at turn 150 against 36-57), 5C 4E the other way (48).

### Recommendation (bs1 + bs2 + bs3)

The best starting purchase for Early Economy is **more constructors with material (5C 4E), plus a second surveyor**:
it gives the most mines from turn 42 to turn 150 among the loadouts we can buy, and Axis Inc.'s free builders show the
same direction with two surveyors. The 3C 6E loadout is a defense start, not an economy start. None of the starts
reaches David's pace because the AI's mine target in the first 40 turns is its own bottleneck (see bs1); the next test
should change that target (code change, outside this batch). The late stall (starved queue from turn 100 with 6-12 idle
builders, and the power shortage in almost every Early Economy game, in one case a total freeze, see bs3) is the
same in all arms and is not solved by any starting purchase.

## Files

`tools/aitest/results/bs1/`, `bs2/` and `bs3/` hold `report*.md`, `report.csv`, `stalls.md`, `stalls.csv` and `failures.jsonl`
(committed) and the games' JSONL and logs (not committed). 
