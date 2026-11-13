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
3. ec2 below.
4. Recommendation: see the end of this document.

