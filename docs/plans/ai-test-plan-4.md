# AI test plan 4: around Mines per factory 2

2,160 computer-only games in three experiments. Specs: `tools/aitest/specs/plan4/`. AI version 8.

## Why

Plan 3 (docs/plans/ai-test-plan-3.md, 1,348 games of A): Mines per factory 2 alone (mpf2) was the best setting again
(relative assets 1.10 at turn 150, 42% wins against three Balanced teams). The heavy defensive settings (Defense depth
2, Defense orders 2, Early defense 30, artillery) built 20-25 gun turrets and up to 14 artillery turrets, fell behind
until turn 100 and ended a little ahead only because turrets count as assets; they had 14-30 victory points against
108 for Balanced and almost no research. Plan 4 tries lighter additions to mpf2.

The Surveyors value did not work in plan 3: teams asked for 3 surveyors ended with 1.3-1.5. Fixed in AI version 8 (a
request for more than one surveyor took surveyors back from the team's own survey and from its mine search in turns,
so no new one was ever built); a team asking for 3 now keeps 3 from about turn 30.

## The experiments

Common: opponent expert, start gold 150, medium resources, no alien derelicts, simultaneous turns, clans and strategies
random (fixed by the seed), victory limit above the turns played. M4 = GREEN_3, DESERT_6, SNOW_2, CRATER_3.

Variants (all Balanced plus Mines per factory 2):

| Arm | Added to mpf2 |
|---|---|
| mpf2 | nothing |
| mpf2_ed20 | Early defense 20 (turrets first until turn 20, depth and orders 1) |
| mpf2_radar | Radar cover |
| mpf2_surv2 | Surveyors 2, coordinated |
| mpf2_surv3 | Surveyors 3, coordinated |
| mpf2_mine20 | Minimum mines 3, Mine every 20 turns |
| mpf2_combo | Surveyors 2 coordinated, Radar cover, Early defense 20 |

| Spec | Question | Layout | Maps x seeds | Turns | Games |
|---|---|---|---|---|---|
| `p4_a_vs_balanced` | each variant against three Balanced teams | versus_first, base Balanced | M4 x 12 | 150 | 1,344 |
| `p4_b_vs_mpf2` | each addition against three mpf2 teams (does it beat mpf2 head to head) | versus_first, base mpf2 | M4 x 8 | 150 | 768 |
| `p4_c_long` | Balanced, mpf2, mpf2_surv2, mpf2_combo in long games | rotate | M4 x 3 | 300 | 48 |

## Running it

```
tools\aitest\run_plan.bat tools/aitest/specs/plan4
```

Expect about an hour for A, 35 minutes for B and 40-50 minutes for C (timeouts 450 s, 450 s, 1,600 s).

## What Claude will look at

Relative assets at turns 50, 100, 150 and wins, and next to them victory points, research levels, kills and losses,
mines, factories, turrets and surveyors per arm, so that a setting that only piles up turrets does not look good. The
best variant becomes a candidate for new Balanced values (8b).
