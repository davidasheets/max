# Raid-loss audit (item 121): is "AI defends mines" (item 70) worth building?

David 2026-12-05, done 2026-12-08 from existing results only (no new runs).

## Data

`tools/aitest/raid_audit.py` read every finished game of plans 3-7, the elim144 baselines and confirmation, and all
Commander training and confirmation runs (`results/commander`): 12 801 games, 57 928 team-games, AI versions 11 to 25.
Per team-game: the cumulative `mines_lost` and `builders_lost` (a mining station, or a constructor, engineer or
surveyor destroyed by an enemy) and `losses_value` at turns 50, 100 and 150 and at the end, the mines and builders
owned, and the outcome (relative final assets = asset share x teams, 1.0 = average; best assets of the game).

## How much is lost

| results | team-games | mines lost by t100 / t150 | teams losing a mine by t100 | builders lost by t100 / t150 |
|---|---|---|---|---|
| Commander runs (elim144) | 28 336 | 0.20 / 0.82 | 14% | 2.8 / 6.3 |
| elim144 baseline + confirm | 2 684 | 0.35 / 1.0 | 23% | 4.7 / 8.9 |
| plans 3-5, 4 teams, 150 turns | 19 932 | 0.18-0.23 / 0.43-0.72 | 14-16% | 2.9-3.2 / 5.8-6.8 |
| plans 3-5 large maps | 192 | 0.43-0.54 / 0.79-0.89 | 27-40% | 2.3-3.6 / 4.2-6.1 |
| plan 6 (difficulty, strategies, play mode, 8 teams) | 2 236 | 0.11-0.29 / 0.21-0.52 | 8-23% | 2.1-3.5 / 3.5-6.5 |
| plan 7 random AI values | 3 972 | 0.19 / 0.50 | 14% | 3.0 / 6.4 |
| **all** | **57 928** | **0.20 / 0.68** | **15%** | **3.0 / 6.3** (0.96 by t50) |

- **Mines:** 4% of a team's mines are lost by turn 100 (lost / (lost + owned)); only 8% of teams lose more than a fifth
  of their mines by then. The same as plan 1 found (0.1-0.2 by turn 100).
- **Builders:** about 19% of a team's builders are lost by turn 100 (3 of about 16); a fifth of the teams lose more
  than 30%. Late games lose 20-27 builders by turn 300.

## What it costs (within-game comparison)

Teams of the same game compared with each other (game means removed), 55 853 team-games that reached turn 150. Final
relative assets against the losses by turn 100:

| model | builders lost (each) | mines lost (each) | losses value (per 100) |
|---|---|---|---|
| alone | -0.079 | -0.326 | -0.120 |
| together, plus total losses value and first-hit turn | **-0.044** | **-0.169** | -0.039 |

Teams that lost a mine by turn 100 end 0.44 lower than teams of the same game that lost none and are the best team 13%
of the time against 30%; teams that lost 4+ builders end 0.42 lower than those that lost 0-1 (best 15% against 36%).

These are associations, not effects: the team that is attacked loses mines, builders and everything else, and
`losses_value` and the first-hit turn only partly control for that. They are an upper bound of what a defence could
win back.

- **Mines:** at 0.2 a team by turn 100, even the upper bound (0.17 each) is worth about 0.03 relative assets per team.
- **Builders:** 3 a team by turn 100 at 0.044 each is up to about 0.13: the one loss that could matter.
- The existing defence values do not change builder losses: the defence-heavy arms of plan 3 A (`defense_depth` 2,
  `defense_orders` 2, `early_defense` 30, artillery) lose 2.6-3.4 builders by turn 100 against 3.1 for Balanced.
  Early eco-spheres raise them (4.4-4.9; their builders work far from the base), and those arms also do worst.

## Decision

- **Item 70 as specified (defend mines: combat units respond to raids on mines, a turret order): close.** Mines are
  rarely lost, by every result set, map size, team count, strategy and the Commander runs.
- **Builders are lost often and it likely matters**, but where they die is not known: a raid on a lone builder, a
  builder walking into the front, or one caught at a site the attack reaches. Before any AI change, a metric for that:
  for each builder lost, the distance to the nearest own building and whether an enemy was in range of the site when
  the job started (`builders_lost_far`, `builders_lost_in_known_fire`). If most die far from the base or at sites in
  known fire, an AI change in the spirit of item 51 (AI builders skip sites and paths in known enemy fire and leave a
  site when an enemy comes in range) is the follow-up, measured by builders lost and relative assets against
  Balanced. The metric was added on 2026-12-08 (`builders_lost_far`, `_working`, `_seen`, `_to_turrets`, `_to_air`,
  `_constructors`, `_distance_sum`; docs/plans/commander-metrics.md section 1).
