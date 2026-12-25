# The Creeper in games decided by points (item 321)

David 2026-12-25: let the Creeper turn to eco-spheres in a points or turns game when opponents get ahead of it in points.
Built as the test switch `points_race`, off by default. A working eco-sphere gives its team one point per turn, so an early one
counts most.

## Why the Creeper falls behind

- It leads in assets, but at turn 100 it has 0.4 eco-spheres and the Autos have 1.5 to 2. At turn 200 it has more than they do, too late.
- It knows from about turn 75 that it is behind. Its first eco-sphere works at turn 124 even when eco-spheres go before the factories:
  in 375 of 480 logged turns the planner said "every constructor has enough jobs", because 6 to 11 mines that wait for a constructor fill the
  queue. An eco-sphere that is planned then waits behind the same mines.
- The setting Points chase (`ai_economy_points_chase`) starts after turn 40 at 20% behind and asks for 10 eco-spheres per 10
  factories. The Creeper plans 7 to 12 anyway, so it changes little without a higher share.

## The rules (`src/pointsrace.hpp`)

Once a turn the team adds up what every rival will have at the end (points + eco-spheres x turns left; both numbers are on the Reports screen)
and how many eco-spheres it needs to pass that. A score victory ends when the first team gets there. `points_race` is a sum of:

| Value | Rule |
|---:|---|
| 1 | build the needed eco-spheres before the other growth |
| 2 | no new step of the tower chain while behind |
| 4 | build them at up to x2 |
| 8 | up to two of them go before the waiting mines |
| 16 | expect the rivals to go on adding eco-spheres |

## Results

One Creeper against three Autos, whole games, half standard with 150 gold, half rich with 250. Points and assets: 1.00 = average team, even wins
= 25%, `z` in brackets.

First trials, 200 turns, 32 games each, eight maps:

| Creeper | Points | Change | Assets | Wins |
|---|---:|---:|---:|---:|
| today | 0.89 | | 1.26 | 31% |
| Points chase | 1.01 | +0.12 (1.8) | 1.16 | 28% |
| Points chase and Eco-sphere cover | 1.01 | +0.12 (1.8) | 1.18 | 34% |
| Eco-spheres early | 1.04 | +0.15 (2.0) | 1.14 | 31% |
| Points chase, share 15 | 1.18 | +0.29 (4.3) | 1.19 | 34% |
| `points_race` 1 | 1.04 | +0.15 (2.7) | 1.21 | 31% |
| 3 (chain waits) | 1.04 | +0.15 (2.1) | 1.17 | 28% |
| 5 (x2) | 1.09 | +0.20 (2.8) | 1.21 | 34% |
| 7 | 1.11 | +0.22 (3.4) | 1.20 | 34% |
| 9 (before the mines) | 1.08 | +0.19 (2.8) | 1.19 | 31% |
| 13 | 1.15 | +0.26 (3.2) | 1.20 | 38% |
| 25 | 1.15 | +0.26 (3.8) | 1.15 | 44% |
| 31 (all) | 1.15 | +0.26 (4.0) | 1.16 | 34% |

Confirmation on twelve other maps with new seeds, 48 games each:

| Creeper | 200 turns: points | Change | Assets | Wins | 100 turns: points | Change | Wins |
|---|---:|---:|---:|---:|---:|---:|---:|
| today | 0.74 | | 1.17 | 19% | 0.31 | | 12% |
| Points chase, share 15 | 1.06 | +0.32 (6.2) | 1.15 | 38% | 0.41 | +0.10 (1.2) | 12% |
| **`points_race` 25** | 1.07 | +0.33 (5.7) | 1.08 | 42% | 0.57 | +0.25 (3.7) | 21% |
| 29 (25 and x2) | 1.06 | +0.32 (4.5) | 1.07 | 46% | 0.62 | +0.31 (4.0) | 19% |
| 25 and share 15 | 1.06 | +0.32 (5.0) | 1.07 | 38% | 0.64 | +0.33 (3.1) | 23% |

Score victory at 300 points, 16 games each on four maps: 0.42 to 0.81 points (+0.39, z 2.8), wins 12% to 38%. As many Creepers survive with the rule as
without it, in every batch.

- **Best choice: 25.** It holds on new maps, helps in short games too, and has fewer rules than 29, which is not proven better.
- It costs about 8% of the assets in 200-turn games (z -2.1 in the confirmation, -3.0 by maps over all 80 pairs).
- The pause of the tower chain (2) gives no points and halves the blocks. It can go.
- In 100-turn games nearly all of the gain is on islands. On continents the Creeper stays weak: the first eco-sphere comes too late for so short a
  game, whatever the priority.

## Next

1. `points_race` = 25 becomes the Creeper's default (new AI version), rules 2 and 4 are removed. Waits for David's yes.
2. Try it on Builder, which has the same base and the same queue.
3. Then ask again whether Auto may pick the Creeper in long games for points (1.07 of an average team's points, 42% wins against three Autos).
