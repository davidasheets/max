# AI test plan 5: Mines per factory 2 with more victory points

3,368 computer-only games in seven experiments. Specs: `tools/aitest/specs/plan5/`. AI version 17.

## Why

Plans 3 and 4 (docs/plans/plan3-4-results.md): Mines per factory 2 (mpf2) is the best economy setting (1.15 relative
assets at turn 150 against three Balanced teams, 1.24 at turn 300), but in 150-turn games it has half the victory points
of Balanced (47 against 107) and half the research, and on the 128x128 map Balanced has more points at turn 200. The
computer plans eco-spheres (the only source of points) last: after the air plant, at the lowest building priority, in
a number set by its strategy.

## New AI economy values (Off by default)

| Value | Key | Meaning |
|---|---|---|
| Eco-spheres early | `ai_economy_ecospheres_early` (Off/On) | the first eco-sphere and its research center come before the air plant, and eco-spheres are planned right after turrets instead of last |
| Eco-sphere share | `ai_economy_ecosphere_ratio` (0 = by strategy, 2-15) | eco-spheres = share x factories / 10 (the strategies roll 0-12), without waiting for the air plant |

## The experiments

Common: opponent expert, start gold 150, medium resources, no alien derelicts, simultaneous turns, clans and strategies
random (fixed by the seed), victory limit above the turns played. M4 = GREEN_3, DESERT_6, SNOW_2, CRATER_3.

| Spec | Arms | Layout | Maps x seeds | Turns | Games |
|---|---|---|---|---|---|
| `p5_a_vs_balanced` | vs Balanced: mpf2, mpf2_early, mpf2_r10, mpf2_early_r6, mpf2_early_r10, mpf2_early_r15, bal_early_r10 (Balanced + early + share 10) | versus_first | M4 x 12 | 150 | 1,344 |
| `p5_b_long` | Balanced, mpf2, mpf2_early_r10, bal_early_r10 | rotate | M4 x 3 | 300 | 48 |
| `p5_c_large` | the same four | rotate | RANDOM_DESERT_50881 (128x128) x 6 | 200 | 24 |
| `p5_d_repair_stealth` | vs Balanced: Give up repairs 3 turns (item 93), Stealth watch (item 94), both | versus_first | M4 x 12 | 150 | 576 |
| `p5_e_attacks` | vs Balanced: Attack margin 150%, Attack gathering 75%, both (item 92) | versus_first | M4 x 12 | 150 | 576 |
| `p5_f_points_spare` | vs Balanced: mpf2, mpf2 + Points chase + Eco-sphere cover (item 90), mpf2 + build speed By spare mining + Factory spare 10 (item 91), mpf2 + all four | versus_first | M4 x 12 | 150 | 768 |
| `p5_g_same` | Same game, same result (item 98): Balanced and all_on (mpf2 with every AI economy value of plans 3-5 on), each game played twice; the report says how many copies differ | rotate | M4 x 2, x 2 copies | 150 | 32 |

Timeouts: A, D, E, F and G 450 s, B and C 2,400 s.

## Running it

```
tools\aitest\run_plan.bat tools/aitest/specs/plan5
```

With the speed fixes of AI versions 12-14 the games run about twice as fast as in plan 4: expect about 30-40 minutes
for A, 20-30 for B and C, 15-20 each for D and E, 20-25 for F and 5 for G.

## What Claude will look at

Victory points and the share of games each arm leads on points, next to relative assets, research, mines, factories,
eco-spheres and kills: the goal is an arm that keeps mpf2's assets and reaches Balanced's points. The best becomes the
candidate for new Balanced values or an "Economy" preset (item 8b).
