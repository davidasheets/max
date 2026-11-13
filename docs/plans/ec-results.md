# AI economy drivers: results

Test only, no change to the game or AI code (plan: `ai-economy-drivers.md`). Run 2026-11-13 in the cloud container (2
cores), release binary of commit 9c2fcd37 (the bundle `max-port-9c2fcd37.bundle`). Every run has its own base arm A =
Early Economy; results are not comparable 1:1 with bs1-bs3.

## ec1: each change alone (16 games, 100 turns)

NORMAL_GREEN and GREEN_3, seeds 2401 and 2402, every arm in every slot once, n = 16 team-games per label.

Arms: **A** Early Economy; **B** + `surveyors` 4; **C** + `stockpile` 0 and `builder_stock` 0 (stock not counted
against the mine need); **D** + the 5C 4E start.

### Checks

- `check_config.py`: `16 games checked, 0 teams with problems`.
- Loadout lines: 16 x `Builders 5C 4E: 7 units, 0 upgrade steps, 230 of 250 credits`, nothing left out.
- Turn-1 builders (C / E / S): A 3.2 / 2.6 / 2; B 3.2 / 2.4 / 2; C 3.3 / 2.6 / 2; D 5 / 4 / **1** in all 16 teams. So B
  does not start with more surveyors; `surveyors` 4 is a target the AI buys towards later.
- Safety nets (`loops, no path`, `lost the site`): 0 lines in all ec1 logs.
- Negative `stored_raw`, `stored_fuel` or `stored_gold`: none in any metric row (the fuel freeze fix works).
- **One game hung**: `ec1_green3_s2402_r2` ran at 100% CPU from turn 51 with memory at 2.5 GB and no further turns
  for 50 minutes (runner timeout 3000 s). `gdb` on the running process showed the main thread in
  `TaskManager::RemoveTask(Task&)` called from `TaskActivate::Execute(UnitInfo&)` from
  `TaskManager::ExecuteReminders()` (release build, no line numbers). There was no crash report because the process
  did not crash. The rerun finished (196 s), so it is intermittent. That is not the `bad_alloc` path search loop, and
  the log has no safety-net line; worth a look by the coordinating session. The rerun's result is the one used below.

### Mines (mean ± sd, n = 16) and paired difference to A in the same map, seed and slot

| label | t10 | t21 | t42 | t60 | t78 | t100 |
|---|---|---|---|---|---|---|
| A Early Economy | 1.1 ± 0.3 | 2.6 ± 0.5 | 5.4 ± 1.5 | 7.2 ± 1.5 | 9.7 ± 2.0 | 12.4 ± 2.0 |
| B + surveyors 4 | 1.0 ± 0.0 | 2.7 ± 0.6 | 5.6 ± 1.6 | 7.1 ± 2.0 | 9.6 ± 2.9 | 12.0 ± 1.9 |
| C + stock not counted | 1.0 ± 0.0 | 3.1 ± 0.6 | 6.6 ± 1.3 | 8.1 ± 1.3 | 10.6 ± 1.5 | 13.1 ± 1.7 |
| D + 5C 4E | 2.9 ± 1.1 | 2.7 ± 1.4 | 3.8 ± 2.1 | 5.7 ± 3.7 | 7.5 ± 4.5 | 10.9 ± 5.4 |
| David (112 map) | - | 7 | 14 | - | - | - |
| paired B - A | -0.12 ± 0.34 | +0.12 ± 0.50 | +0.25 ± 2.18 | -0.12 ± 1.78 | -0.06 ± 3.51 | -0.47 ± 3.04 |
| paired C - A | -0.12 ± 0.34 | +0.50 ± 0.82 | +1.25 ± 2.35 | +0.88 ± 2.16 | +0.88 ± 2.58 | +0.75 ± 2.70 |
| paired D - A | +1.75 ± 1.13 | +0.12 ± 1.36 | -1.62 ± 3.05 | -1.56 ± 4.72 | -2.07 ± 5.31 | -1.71 ± 5.70 |

NORMAL_GREEN alone (David's map, `report-normal.md`, 8 team-games per label): A 2.4 / 5.2 / 12.8 mines at turn 21 / 42 /
100, B 2.6 / 5.4 / 12.0, C **3.1 / 6.6 / 13.8**, D 2.8 / 3.8 / 13.3.

### Other metrics (means; sd in `results/ec1/report.md`)

| label | mined_raw t42 / t100 | capacity t42 / t100 | mines_waiting t42 / t100 | constructors t42 / t100 | builders_idle t42 / t100 | turrets t42 / t100 | combat units t42 / t100 | casualties t21 / t42 / t100 |
|---|---|---|---|---|---|---|---|---|
| A | 37 / 92 | 75 / 203 | 3 / 4 | 3 / 8 | 1 / 6 | 5 / 18 | 9 / 36 | 0.7 / 4.8 / 33 |
| B | 38 / 89 | 77 / 203 | 3 / 4 | 3 / 9 | 1 / 5 | 5 / 20 | 10 / 41 | 1.4 / 4.4 / 29 |
| C | 44 / 106 | 89 / 218 | 2 / 4 | 3 / 8 | 2 / 4 | 6 / 21 | 11 / 46 | 0.6 / 4.3 / 30 |
| D | 15 / 55 | 49 / 127 | 4 / 4 | 4 / 6 | 2 / 4 | 2 / 11 | 3 / 23 | 9.1 / 12.6 / 29 |

| label | survival | mean rank (of 4) | relative asset value t42 / t100 / final |
|---|---|---|---|
| A | 100% | 2.69 | 1.08 / 1.03 / 1.10 |
| B | 94% (1 of 16 eliminated, turn 90) | 2.22 | 1.05 / 1.10 / 1.06 |
| C | 100% | **1.81** | 1.16 / 1.16 / 1.26 |
| D | **81%** (3 of 16 eliminated, turns 74, 79, 101) | 3.28 | 0.71 / 0.67 / 0.58 |

### Stalls (`results/ec1/stalls.md`)

Mining reasons, share of logged turns 1-42 / 43-100:

| label | production covers the needs | no known site |
|---|---|---|
| A | 76% / 95% | 21% / 2% |
| B | 80% / 98% | 17% / 0% |
| C | **67%** / 97% | **30%** / 1% |
| D | 49% / 80% | 46% / 19% |

Detectors (share of team-games): starved queue A 75%, B 56%, C 69%, D 88%; no surveyor A 19%, B 6%, C 38%, D 56%; idle
builders 88% / 100% / 94% / 94%; power A 94% (t60), B 100% (t47), C 94% (t55), D 100% (t12); plateau A 25%, B 38%,
C 25%, D 88%; no builder only in B (6%) and D (6%). Mines gained per 10 turns, turns 1-42: A 1.28, B 1.34, C 1.58,
D 0.89.

### Answers

1. **Which single change raises the mines at turn 21 and 42?** Only **C** (builders' stock not counted against the mine
   need): +0.50 ± 0.82 at turn 21 (+19%) and +1.25 ± 2.35 at turn 42 (+23%). By the plan's rule (under about 20% or
   inside one sd of the paired difference) that is noise, but it is the only arm with a consistent positive sign at
   every checkpoint from turn 21 to 100 (+0.5 to +1.25), on David's map it is +29% / +27% (3.1 / 6.6 against 2.4 /
   5.2), and the cost side is all positive: more mined_raw (+13 at turn 100), +25% combat units (46 against 36), the
   same casualties, survival 100%, mean rank 1.81 against 2.69. **B** (surveyors 4) changes nothing in mines
   (+0.12, +0.25) and one team more was eliminated (94%). **D** (5C 4E) is **worse** than A in this build, see 2.
   Nothing reaches David's 7 / 14: the best (C) is 3.1 and 6.6, about half.
2. **Reasons.** For C, "production covers the needs" falls from 76% to 67% of turns 1-42 and "no known site" rises from
   21% to 30%: the stock accounting did hold planning back, and the limit moves to the sites (survey). For B,
   "no known site" falls from 21% to 17% and the no-surveyor detector from 19% to 6%, i.e. the surveyors are bought
   but the mine count does not follow, so more surveyors alone are not the bottleneck. D's mines do not come from
   constructors or material in this run: it starts with 1 surveyor (A, B, C have 2), "no known site" is 46% of the
   turns and the no-surveyor detector fires in 56%, and it has only 1 combat unit at turn 21 and 9.1 casualties
   (0.6-1.4 for the others): the 5C 4E purchase spends the credits on builders and leaves the base open to early
   attacks (3 teams eliminated, relative asset value 0.58). The +1.1 / +1.8 mines at turn 21 / 42 seen in bs2 for the
   same loadout did not reproduce in ec1 (+0.12 / -1.62); bs2 compared arms that all had loadouts or Axis Inc.'s free
   units, ec1 compares to the AI's own purchase, which includes combat units and a second surveyor, so the bs2 gain
   may have been against weaker bases, and the build is new. I cannot separate constructors from material in D with
   these arms (that would need 5C 4E without the extra cargo, or 3C 6E with surveyors).
3-4. See ec2 below.

## ec2: do the changes add up? (8 games, 150 turns)

NORMAL_GREEN and GREEN_3, seed 2501, every arm in every slot once, n = 8 team-games per label. **A** Early Economy;
**E** combined (`surveyors` 4, `stockpile` 0, `builder_stock` 0, start 5C 4E 3S = 5C 4E plus 2 surveyors); **F** = E +
`constructor_cap` 12; **G** Balanced (the original game).

### Checks and run notes

- `check_config.py`: `8 games checked, 0 teams with problems`. Loadout lines: 8 x `Builders 5C 4E 3S: 9 units, 0
  upgrade steps, 248 of 250 credits`, nothing left out. Turn-1 builders (C / E / S): A 4.0 / 2.8 / 2; E and F 5 / 4 /
  **3** in all 16 teams; G 3.1 / 2.5 / 2. No negative stock in any metric row. Safety-net lines (`loops, no path`,
  `lost the site`) in ec1 and ec2: **none**.
- **Two games failed on the first run and passed on the rerun** (not counted as failures, but they are new hangs in
  the build):
  - `ec2_green3_s2501_r1` stopped at turn 20 with a 180 s turn (`turn_ms` 180004) at 100% CPU and 117 MB for 38
    minutes; I killed it (exit -9) and it finished in 330 s on the rerun. `gdb` on the running process: main thread in
    `UnitInfo::GetUnitType() const` called from `UnitsManager_ProcessUnitOrders(SmartList<UnitInfo>*)` from
    `UnitsManager_ProcessOrders()` (release build, no line numbers), i.e. a loop over the unit orders that does not end.
  - `ec2_green3_s2501_r2` ran into the runner timeout (4500 s) at turn 137 with 3.6 GB of memory and turns of about
    77 s; no backtrace taken. Rerun: 802 s, normal.
  - With the ec1 hang (`TaskManager::RemoveTask` from `TaskActivate::Execute`, 2.5 GB) that makes three intermittent
    hangs or runaway turns in 24 games of the new build; none left a crash report.

### Outcome of every game

Strategy is random per team. Slot = team number. Turrets are gun / missile / AA / artillery. The winner is the highest
asset value at turn 151 (nobody was alone, so no game ended earlier).


**ec2_green3_s2501_r0** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | A Early Economy | Combined arms | no | 4195 | 2 | 69 | 22 | 108 | 18/10/14/0 | 58 (t22) | 3/2/2 |
| 2 | 3 | E (combined) | Espionage | no | 6757 | 1 | 203 | 26 | 164 | 26/14/24/0 | 146 (t12) | 5/4/3 |
| 3 | 3 | F (E + constructor_cap 12) | Combined arms | t147 | 0 | 4 | 0 | 0 | 0 | 0/0/0/0 | 93 (t9) | 5/4/3 |
| 4 | 3 | G Balanced | Combined arms | no | 1240 | 3 | 0 | 4 | 29 | 4/4/6/0 | 138 (t37) | 3/3/2 |

alive at end: [1, 2, 4]; top asset value: slot 2

**ec2_green3_s2501_r1** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | E (combined) | Combined arms | no | 42 | 3 | 0 | 0 | 1 | 0/1/0/0 | 47 (t10) | 5/4/3 |
| 2 | 3 | F (E + constructor_cap 12) | Espionage | t119 | 0 | 4 | 0 | 0 | 0 | 0/0/0/0 | 176 (t11) | 5/4/3 |
| 3 | 3 | G Balanced | Combined arms | no | 4172 | 2 | 176 | 7 | 113 | 12/7/16/0 | 49 (t27) | 2/2/2 |
| 4 | 3 | A Early Economy | Combined arms | no | 4270 | 1 | 4 | 15 | 106 | 15/12/12/0 | 73 (t26) | 3/3/2 |

alive at end: [1, 3, 4]; top asset value: slot 4

**ec2_green3_s2501_r2** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | F (E + constructor_cap 12) | Combined arms | no | 5004 | 3 | 291 | 21 | 112 | 21/12/21/0 | 132 (t40) | 5/4/3 |
| 2 | 3 | G Balanced | Espionage | no | 1109 | 4 | 236 | 3 | 18 | 7/3/4/0 | 195 (t14) | 4/3/2 |
| 3 | 3 | A Early Economy | Espionage | no | 6093 | 1 | 156 | 25 | 152 | 27/16/20/0 | 130 (t28) | 6/3/2 |
| 4 | 3 | E (combined) | Combined arms | no | 5312 | 2 | 0 | 30 | 140 | 30/19/25/2 | 160 (t12) | 5/4/3 |

alive at end: [1, 2, 3, 4]; top asset value: slot 3

**ec2_green3_s2501_r3** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | G Balanced | Combined arms | no | 2112 | 4 | 171 | 5 | 39 | 9/6/9/2 | 90 (t28) | 3/2/2 |
| 2 | 3 | A Early Economy | Espionage | no | 3266 | 3 | 0 | 18 | 63 | 10/6/9/0 | 196 (t26) | 4/3/2 |
| 3 | 3 | E (combined) | Combined arms | no | 4586 | 2 | 298 | 22 | 107 | 24/12/18/0 | 192 (t11) | 5/4/3 |
| 4 | 3 | F (E + constructor_cap 12) | Combined arms | no | 6020 | 1 | 249 | 25 | 161 | 32/17/29/0 | 100 (t18) | 5/4/3 |

alive at end: [1, 2, 3, 4]; top asset value: slot 4

**ec2_normalgreen_s2501_r0** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | A Early Economy | Combined arms | no | 4476 | 2 | 128 | 19 | 89 | 18/10/19/0 | 116 (t15) | 3/2/2 |
| 2 | 3 | E (combined) | Espionage | no | 3108 | 3 | 0 | 13 | 80 | 17/16/26/0 | 248 (t13) | 5/4/3 |
| 3 | 3 | F (E + constructor_cap 12) | Combined arms | no | 7092 | 1 | 273 | 32 | 167 | 47/24/31/1 | 180 (t20) | 5/4/3 |
| 4 | 3 | G Balanced | Combined arms | no | 2333 | 4 | 196 | 7 | 52 | 6/6/7/0 | 138 (t14) | 3/3/2 |

alive at end: [1, 2, 3, 4]; top asset value: slot 3

**ec2_normalgreen_s2501_r1** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | E (combined) | Combined arms | no | 6610 | 1 | 211 | 26 | 188 | 38/15/34/2 | 92 (t11) | 5/4/3 |
| 2 | 3 | F (E + constructor_cap 12) | Espionage | no | 6068 | 2 | 309 | 28 | 198 | 34/24/34/1 | 123 (t21) | 5/4/3 |
| 3 | 3 | G Balanced | Combined arms | no | 2674 | 4 | 183 | 7 | 59 | 8/11/13/0 | 81 (t24) | 3/2/2 |
| 4 | 3 | A Early Economy | Combined arms | no | 4700 | 3 | 0 | 24 | 129 | 15/11/17/2 | 77 (t31) | 3/3/2 |

alive at end: [1, 2, 3, 4]; top asset value: slot 1

**ec2_normalgreen_s2501_r2** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | F (E + constructor_cap 12) | Combined arms | no | 7045 | 1 | 393 | 30 | 182 | 25/19/22/1 | 91 (t26) | 5/4/3 |
| 2 | 3 | G Balanced | Espionage | no | 4027 | 3 | 281 | 8 | 123 | 23/20/19/2 | 103 (t48) | 4/3/2 |
| 3 | 3 | A Early Economy | Espionage | no | 4978 | 2 | 0 | 20 | 128 | 34/17/27/0 | 193 (t36) | 6/3/2 |
| 4 | 3 | E (combined) | Combined arms | no | 3524 | 4 | 278 | 16 | 114 | 17/5/15/1 | 126 (t45) | 5/4/3 |

alive at end: [1, 2, 3, 4]; top asset value: slot 1

**ec2_normalgreen_s2501_r3** (turn 151)
| slot | clan | label | strategy | eliminated | asset value | rank | team_points | mines | combat | gun/missile/aa/art turrets | casualties (first) | turn-1 C/E/S |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 3 | G Balanced | Combined arms | no | 3232 | 3 | 213 | 15 | 54 | 8/11/13/0 | 88 (t25) | 3/2/2 |
| 2 | 3 | A Early Economy | Espionage | no | 2167 | 4 | 0 | 12 | 24 | 4/5/6/0 | 272 (t26) | 4/3/2 |
| 3 | 3 | E (combined) | Combined arms | no | 4985 | 2 | 383 | 23 | 121 | 29/14/28/0 | 221 (t32) | 5/4/3 |
| 4 | 3 | F (E + constructor_cap 12) | Combined arms | no | 8098 | 1 | 357 | 28 | 238 | 31/32/27/1 | 70 (t11) | 5/4/3 |

alive at end: [1, 2, 3, 4]; top asset value: slot 4


Eliminations: both F teams that were eliminated (`green3_s2501_r0` slot 3 at turn 147, `green3_s2501_r1` slot 2 at
turn 119) and an E team that is formally alive but dead (`green3_s2501_r1` slot 1: 0 mines, 1 combat unit, 42 assets,
ranked 3 only because the eliminated F team ranks 4) all sat in GREEN_3 and lost units from turn 9-12 (first
casualty column). Games won (highest assets): A 2 (`green3_r1`, `green3_r2`), E 2 (`green3_r0`, `normalgreen_r1`), F 4 (`green3_r3`,
`normalgreen_r0`, `normalgreen_r2`, `normalgreen_r3`), G 0.

### Mines and the rest (mean ± sd, n = 8; paired = difference to A in the same map, seed and slot)

| label | t10 | t21 | t42 | t78 | t100 | t150 |
|---|---|---|---|---|---|---|
| A Early Economy | 1.0 ± 0.0 | 3.2 ± 1.2 | 7.0 ± 2.1 | 11.0 ± 2.3 | 13.8 ± 3.5 | 19.1 ± 4.1 |
| E combined | 3.1 ± 0.4 | 3.9 ± 1.2 | 5.9 ± 2.1 | 10.1 ± 4.2 | 12.2 ± 5.2 | 19.4 ± 9.5 |
| F E + constructor_cap 12 | 2.9 ± 0.6 | 3.8 ± 1.3 | 6.9 ± 2.0 | 11.2 ± 3.5 | 15.4 ± 6.4 | 27.0 ± 3.7 (n = 6 alive) |
| G Balanced | 1.0 ± 0.0 | 1.6 ± 0.5 | 4.0 ± 1.2 | 5.5 ± 0.9 | 6.0 ± 1.1 | 6.9 ± 3.7 |
| David (112 map) | - | 7 | 14 | - | - | - |
| paired E - A | +2.12 ± 0.35 | +0.62 ± 1.41 | -1.12 ± 1.55 | -0.88 ± 4.32 | -1.50 ± 6.21 | +0.25 ± 11.06 |
| paired F - A | +1.88 ± 0.64 | +0.50 ± 1.85 | -0.12 ± 2.95 | +0.25 ± 4.68 | +1.62 ± 7.95 | +8.50 ± 6.06 (6 cells) |
| paired G - A | 0.00 | -1.62 ± 0.92 | -3.00 ± 2.00 | -5.50 ± 2.51 | -7.75 ± 3.88 | -12.25 ± 5.52 |

The F mean at turn 150 only counts the 6 teams that were still alive; the two eliminated F teams have no turn-150
row, so +8.5 is a survivor figure. At the end of the game (turn 151, all 8 teams, eliminated ones count as 0) F has
20.5 ± 13.1 mines, against 19.4 ± 4.4 for A, 19.5 ± 9.6 for E and 7.0 for G.

| label | mined_raw t42 / t100 / t150 | mines_waiting t100 / t150 | builders_idle t100 / t150 | constructors t42 / t150 | turrets t42 / t150 | combat units t21 / t42 / t150 | casualties t21 / t42 / t100 / t150 |
|---|---|---|---|---|---|---|---|
| A | 47 / 112 / 142 | 3 / 7 | 5 / 7 | 4 / 11 | 6 / 44 | 6 / 11 / 100 | 0.1 / 3.6 / 47 / 137 |
| E | 33 / 101 / 127 | 6 / 6 | 4 / 5 | 4 / 10 | 6 / 56 | 3 / 8 / 114 | 3.0 / 7.9 / 52 / 151 |
| F | 48 / 111 / 197 (alive) | 3 / 4 | 4 / 7 | 6 / 12 | 7 / 80 (alive) | 3 / 10 / 172 (alive) | 2.0 / 6.2 / 42 / 114 (alive) |
| G | 37 / 55 / 55 | 0 / 1 | 2 / 3 | 3 / 6 | 6 / 29 | 6 / 13 / 61 | 0.4 / 2.4 / 36 / 110 |

| label | survival | mean rank (of 4) | relative asset value t42 / t100 / t150 / final |
|---|---|---|---|
| A | 100% | 2.25 | 1.03 / 1.05 / 1.03 / 1.13 |
| E | 100% (one team has 0 mines, 42 assets at the end) | 2.25 | 0.94 / 1.01 / 0.99 / 1.06 |
| F | **75%** (2 eliminated, turns 119 and 147) | 2.12 | 1.09 / 1.05 / 1.44 (alive) / 1.09 |
| G | 100% | **3.38** | 0.93 / 0.89 / 0.65 / 0.72 |

Stalls (`results/ec2/stalls.md`), mining reasons: turns 1-42 "production covers the needs" A 91%, E 62%, F 79%, G 63%;
"no known site" A 6%, E **31%**, F 15%, G 19%. In turns 43-100 "no known site" A 0%, E 7%, F 12%. Starved queue: A
100% (t68, 58 turns), E 62% (t45, 94 turns), F 75% (t47, 72 turns), G 50%; no builder E 12% (109 turns) and F 12%; no
surveyor A 0%, E 38%, F 38%, G 38%; idle builders 100% / 88% / 100% / 88%; power 100% / 88% / 100% / 50%. Mines per 10
turns: turns 1-42 A 1.67, E 1.40, F 1.64, G 0.95; turns 43-100 A 1.16, E 1.10, F 1.47, G 0.34.

### Answers

3. **Do the changes add up (E against A)?** **No.** E has 2.1 more mines at turn 10 and +0.6 ± 1.4 at turn 21, then
   falls behind at turn 42 (-1.1 ± 1.6) and ends level with A (+0.25 ± 11.1 at turn 150; asset rank 2.25 for both). The
   start 5C 4E 3S leaves the base with 1 combat unit at turn 10 and 3 at turn 21 (A has 6), the casualties are 3.0 at
   turn 21 against 0.1 and 7.9 against 3.6 at turn 42, "no known site" is 31% of turns 1-42 against 6% for A (the
   team's three surveyors are lost to early attacks: the no-surveyor detector fires in 38% of E teams, 0% of A), and
   one E team ended with 0 mines. The sum of three changes that were neutral or negative in ec1 (B nothing, D negative)
   plus C (positive) does not beat C alone, and ec1's C result (+0.5 / +1.25 mines at turn 21 / 42) is not visible in
   ec2's E. **Does `constructor_cap` 12 help on top (F against E) by turn 150?** In direction yes for the teams that
   survive: 27.0 mines against 19.4, +8.5 ± 6.1 paired over 6 cells, 80 turrets against 56, relative asset value
   1.44, F won 4 of the 8 games, and its mines grow 1.47 per 10 turns in turns 43-100 against 1.10 for E. But it costs
   survivors: **2 of 8 F teams were eliminated** (turn 119 and 147, both in GREEN_3), and the number at the end
   (20.5 ± 13.1 mines) is not above A (19.4 ± 4.4). **Against Balanced (G):** A, E and F all beat G clearly in mines
   (-12 mines for G at turn 150) and assets (G mean rank 3.38 against 2.1-2.25); the elimination risk is the cost of
   E and F (F 75% survival, G 100%). **How close is the best arm to David's 7 / 14?** The best mine counts are 3.9
   at turn 21 (E) and 7.0 at turn 42 (A; F 6.9), i.e. half of David's 7 at turn 21 and half of his 14 at turn 42. The
   plain Early Economy base A in ec2 reached 3.2 / 7.0 here and 2.6 / 5.4 in ec1: that difference of 1.6 mines at
   turn 42 between two runs of the same arm is as large as any effect measured, so n = 8 or 16 cannot resolve changes
   of about 1 mine.
4. **Recommendation for the coordinating session.**
   - **C (builders' stock not counted against the mine need)** is the one change worth keeping: positive in ec1 at every
     checkpoint with all cost metrics positive (survival 100%, rank 1.81, +25% combat units, more mined_raw), it moves
     the limit from "production covers the needs" to sites ("no known site" 21 to 30%), i.e. the planning rule did hold
     mines back. It is small (about +0.5 at turn 21, +1.25 at turn 42, below the noise by the plan's rule) and was not
     visible once combined with the start in ec2, so I would make it an AI economy value (a "Builder stock weight",
     or builder cargo under the Stockpile weight, default unchanged) and test it alone on more seeds before putting
     it into the Early Economy preset. Using `stockpile` 0 as a stand-in also drops the storage stock, which is the
     part that could be responsible; the two should be separated.
   - **Do not use the 5C 4E (or 5C 4E 3S) start in the preset**: in this build it lost early units (casualties 9.1 at
     turn 21 in ec1 against 0.7; E 3.0 against 0.1 in ec2), fell to 81% survival in ec1 and gave no net mines in
     ec2; the bs2 gain did not reproduce. If more constructors are wanted, buy them from the AI's own shopping so
     that the army and the second surveyor stay.
   - **`surveyors` 4 (B)** alone does nothing for mines; drop it.
   - **`constructor_cap` 12 (F)** is the one that grows the economy after turn 60 (1.47 mines per 10 turns, 80
     turrets, winner of 4 of 8 games) but it also raised the elimination rate of the combined start; it needs a
     test on the plain Early Economy preset (without the 5C 4E 3S start) before a decision, which separates the cap
     from the start's early weakness.
   - **The next limit** is still the early game: only about half of David's mines at turns 21 and 42 for every arm, the
     AI's own mine target ("production covers the needs" 62-91% of turns 1-42) and sites/survey (6-31%), and from
     turn 100 a starved queue with 3-7 mines waiting and 4-7 idle builders in all Early Economy arms. Also the new
     intermittent hangs (3 in 24 games) block long test series and deserve a fix first.

