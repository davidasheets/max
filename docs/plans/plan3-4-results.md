# AI test plans 3 and 4: results

Plan 3 A: AI version 7 (1,536 games). Plan 3 B/C and plan 4: AI version 11 (2,160 + 72 games), after the fixes of
surveyors, the scavenging bulldozer, the reaction list, the reload meeting loop and the spec timeouts. One crash in
plan 4 (a constructor whose site was removed while it stepped in), fixed in b4d6520.

Measures: relative assets (team assets / mean of the game, 1.00 = average); "win" = highest assets of the game;
"pwin" = most victory points of the game; points = victory points (eco-spheres) at the end.

## The main finding: assets and points disagree at 150 turns

Mines per factory 2 (mpf2) builds twice the mines and ends richer, but in 150-turn games it has half the victory
points of Balanced (47 against 107) and half the research. By 300 turns it leads in both.

| Plan 4 A, vs 3 Balanced, 150 turns | assets t100 | assets t150 | win | pwin | points | research | mines |
|---|---|---|---|---|---|---|---|
| mpf2_ed20 | 1.02 | 1.15 | 51% | 10% | 50 | 2.2 | 11.2 |
| mpf2 | 1.02 | 1.15 | 52% | 8% | 47 | 2.3 | 11.1 |
| mpf2_combo | 0.99 | 1.12 | 45% | 7% | 51 | 2.2 | 9.8 |
| mpf2_surv2 | 1.01 | 1.12 | 46% | 11% | 61 | 2.5 | 10.1 |
| mpf2_surv3 | 0.98 | 1.11 | 41% | 7% | 49 | 2.1 | 9.6 |
| mpf2_radar | 0.99 | 1.08 | 38% | 9% | 46 | 1.9 | 10.1 |
| mpf2_mine20 | 0.94 | 1.07 | 31% | 1% | 25 | 1.3 | 11.0 |
| Balanced (opponents) | 1.00 | 0.96 | 19% | 31% | 107 | 4.0 | 4.7 |

SE about 0.03. Head to head against three mpf2 teams (plan 4 B, 128 team-games per arm, SE about 0.045): combo 1.00,
ed20 0.99, surv3 0.99, radar 0.98, surv2 0.96, mine20 0.95: **no addition beats plain mpf2**; Minimum mines 3 + Mine
every 20 turns is clearly worse (fewer factories, half the research and points).

## Long games (300 turns, rotate, 48 games each)

| Arm | assets t150 | t200 | t300 | win | pwin | points | research |
|---|---|---|---|---|---|---|---|
| Plan 4 C: mpf2_surv2 | 1.02 | 1.10 | 1.25 | 29% | 27% | 474 | 11.8 |
| Plan 4 C: mpf2 | 1.07 | 1.11 | 1.24 | 38% | 38% | 553 | 13.0 |
| Plan 4 C: mpf2_combo | 0.97 | 0.98 | 0.93 | 27% | 21% | 425 | 11.9 |
| Plan 4 C: Balanced | 0.94 | 0.81 | 0.59 | 6% | 15% | 532 | 14.6 |
| Plan 3 B: mpf2 | 1.07 | 1.09 | 1.15 | 33% | 33% | 672 | 13.7 |
| Plan 3 B: bastion_full | 1.01 | 1.08 | 1.15 | 27% | 23% | 387 | 7.0 |
| Plan 3 B: bastion | 1.01 | 1.08 | 1.13 | 33% | 19% | 477 | 9.5 |
| Plan 3 B: Balanced | 0.92 | 0.76 | 0.58 | 6% | 25% | 572 | 14.7 |

SE about 0.1. In long games mpf2 leads in assets and points; Balanced falls to 0.6 of the average. The bastion
settings keep up in assets (60-70 gun turrets) but have far fewer points and half the research.

## Large map (plan 3 C, RANDOM_DESERT_50881 128x128, 200 turns, 24 games)

mpf2 1.39 assets (50% wins) but Balanced has more points (335 against 209, 62% pwin); bastion 0.76 and bastion_full
0.85, with 24-30 points: bad on a large map.

## Conclusions

- **Mines per factory 2** is the one change that helps everywhere in assets, and in long games also in points. In
  150-turn and 200-turn games it costs victory points and research: a game won on points before turn 200 favours
  Balanced. Candidate for 8b: mpf2 as a preset ("Economy") or as the new Balanced value, with an eco-sphere/research
  push to keep the points (to test).
- Early defense 20, radar cover and more surveyors add nothing measurable on top of mpf2; heavy turret defense
  (bastion) loses points and research and is bad on large maps. The new values stay as options, Off by default.
- Minimum mines with growth hurts again (as in plans 1 and 2).

## Engine findings during the runs

- The safety net of cd380cf (a unit offered to the tasks more than 200 times in a turn waits for the next turn) fired
  in 84 of 1,344 plan 4 A games, 50 of 768 B, 22 of 48 C and 9 of 48 plan 3 B; mostly escorts, supply trucks, assault
  guns, submarines and infiltrators: more take-and-give-back loops to find.
- The 40-round limit of end-of-turn reminders (2ac2c57) ended a computer turn in 761 of 1,344 plan 4 A games and in
  every long game: a large share of computer turn time; worth a look under item 86.
