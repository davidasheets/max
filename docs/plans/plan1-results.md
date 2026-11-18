# AI test plan 1: results

2,192 computer-only games (AI version 3, all finished), run on David's PC on 2026-11-18. Plan:
docs/plans/ai-test-plan-1.md. Measure: **relative assets** = a team's asset value / the mean of the teams of its game
(1.00 = average); "win" = the highest asset value of the game. Analysis scripts: /home/claude/ana (extract of the
results: tools/aitest/results/plan1_extract.jsonl.gz on the PC).

## The main caveat: every game really ended at turn 100

All specs used `victory_limit` 100, a turn limit. When it is reached the computer players treat the game as over:
from turn 100 on no team builds a single unit or building (units built 49.6 at turns 100, 125 and 150; buildings
15.9 / 16.1 / 15.9), only the fighting goes on and assets slowly fall. So the 150-turn games are 100-turn games with 50
turns of fighting added, and experiment G (250 turns) says nothing about late games. **All numbers below are taken at
turn 100.** In a real game the game ends at the limit, so this is not a bug in play; plan 2 must set the limit above
the number of turns.

Other general observations (Balanced, turn 100): research starts only around turn 90 (0.3-0.7 research levels at turn
100), eco-spheres around turn 90; at turn 150 9 of 10 builders are idle.

## 1. Noise (A, 48 games, 4 x Balanced)

- Relative assets of identical teams: SD 0.22 at turn 100 (0.17 at turn 50).
- No slot or map unfairness: slot means 0.98-1.02; slot means per map 0.91-1.08 with 12 games each, within noise.
- Smallest difference that counts (2 SE): about 0.045 between preset arms of B (192 team-games each), 0.06 for C and F
  (96), 0.065 for a D/E variant (48).
- Eliminations are rare (under 1% of teams by turn 100).

## 2. Presets (B1, B2, C, F1, F2, G at turn 100)

| Preset | B1/B2 | C (8 teams) | F1 poor | F2 rich | G | Mines | Factories | Wins (B) |
|---|---|---|---|---|---|---|---|---|
| Turtle | **1.07** | **1.12** | 1.01 | **1.09** | 1.11 | 3.8 | 5.4 | 42% |
| Balanced | 1.05 / **1.15** | 1.07 / 1.10 | 0.98 | 1.04 | 1.09 | 3.6 | 5.2 | 33% / 61% |
| Industry | 0.98 | 1.04 | **1.04** | 1.00 | | 4.8 | 4.6 | 19% |
| Expansion | 0.90 | 0.96 | 0.97 | 0.88 | 0.90 | 6.6 | 3.2 | 7% |
| Early Economy | 0.98 | 0.90 | | | 0.90 | 8.5 | 2.1 | 20% |
| Fortress | 0.95 | 0.89 | | | | 8.9 | 1.6 | 9% |
| Large Map | 0.93 | 0.92 | | | | 8.2 | 2.1 | 11% |

- **Balanced and Turtle are the best presets everywhere**: 4 and 8 teams, small and large map, poor, medium and rich
  resources. Turtle is ahead of Balanced by 0.02-0.05 (B1, F2, C), within about 1-2 SE; in F1 (poor) Industry leads by
  0.03-0.06, within noise.
- **The four mine-heavy presets lose clearly** (0.89-0.98): they build 6.5-9 mines and the most mining capacity but only
  1.3-3 factories, almost no research, a third of the gold upgrades, and fewer kills. Their capacity is not turned into
  units. Their common values: `min_mines` with growth (`mine_turns`), `first` = 1, `material_priority`, `mine_cover`,
  2-3 surveyors. D2 shows which of these hurt (below).
- Only Balanced and Turtle build eco-spheres: by turn 150 they have about 60 victory points, the mine-heavy presets 0-15.
  In a game won on points the others cannot win at all.
- Resources do not change the order (F1/F2), nor does map size or team count (C on LARGE_GREEN and GREEN_3).

## 3. One value at a time (D1, D2: variant vs 3 Balanced, 48 team-games each, turn 100)

| Variant | Rel. assets | z | Wins | Notes |
|---|---|---|---|---|
| first_factory = 4 (first factory after 4 mines) | **0.76** | -7.2 | 2% | 3.3 fewer factories |
| survey_first | **0.85** | -4.4 | 6% | 1.4 fewer factories |
| min_mines 4 + 1 every 20 turns | **0.89** | -4.5 | 6% | +3.4 mines, 2.3 fewer factories |
| material_priority | 0.97 | -1.6 | 19% | |
| build speed modes 0, 2, 3, 4, 6, 7 | 0.94-0.98 | -0.6 to -1.6 | 19-25% | none beats the default (1) |
| build speed 5 (by surplus) | 1.01 | 0.4 | 31% | |
| defense depth 2 / 3 | 1.03 / **1.04** | 0.9 / 1.5 | 31% / 40% | +9 / +13 combat units, fewer losses |
| mines_per_factory = 2 | **1.04** | 2.0 | 35% | +3 mines, 0.7 fewer factories, far fewer losses |
| mine_cover, surveyors 3, defense orders 2/3 | 0.99-1.01 | | | no effect |
| builders 2 / 4 | 1.00 | | | **no effect at all**: the games are identical; teams always have more builders than mines / N + 2 |

## 4. Strategies (E: one strategy vs 3 random, Balanced economy, 48 team-games each, turn 100)

- **Scout horde is clearly weak**: 0.83 (z -4.8), wins 6%, 1.9 fewer factories.
- Fortress strategy is the most uneven: 0.96 on average but wins 44% of its games (SE 0.06), with +7 kills, +100 value
  lost and the most victory points.
- Fast attack 0.95 (z -1.1). All other strategies 1.01-1.04, none clearly stronger than the mix.

## 5. Raids (item 70)

Mines lost to enemies per team: 0.1-0.2 by turn 100, 0.15-0.45 by turn 150, in every experiment and strategy. Raids on
mines are not a problem: **drop the mine part of item 70**. Builders lost: about 2.3 per team by turn 100 and 4-6 by
turn 150 (of about 10-12 builders); a smaller follow-up at most (escorts or a retreat rule for builders), if wanted.

## 6. Slow turns

167 of 333,600 computer turns took more than 10 s, the worst 174 s (`p1_d1_values_snow_2_s102_speed_7_milx4_p3` turn
116); 30-90 s turns in about 15 games, mostly D1/D2/E on SNOW_2 and CRATER_3. Candidates for `aitest game` checks.

## Decisions proposed

- **8b, preset values:** keep Balanced as the default. Candidates to move into Balanced (to test in plan 2):
  `mines_per_factory` 2, `defense_depth` 3, and Turtle's `stockpile` 150 / `surplus` 4 / `factory_divisor` 4. Fix the
  mine-heavy presets (Expansion, Early Economy, Fortress, Large Map): drop the `min_mines` growth and `first_factory`
  4 (Fortress), keep `mines_per_factory` 2; then test them again.
- **8d, economy drivers:** `survey_first` and `first_factory` 4 hurt clearly; `builders` never binds (it can go, or
  needs a lower floor than mines / N + 2 to mean anything).
- **71, "Auto" preset:** not worth it with today's presets: the order is the same on every map size, team count and
  resource level. Revisit after the mine-heavy presets are fixed.
- **70, AI defends mines:** drop; mines are almost never lost.
- **Strategies:** Scout horde needs a look (it starves its factories); Fortress strategy is all or nothing.

## Plan 2 (proposal)

1. `victory_limit` above `turns` in every spec (or autoplay raises it itself), and a check in `aitest` that warns when
   a spec's victory limit is lower than its turns.
2. Balanced against Balanced plus each candidate (`mines_per_factory` 2, `defense_depth` 3, Turtle values), 192
   team-games each, 150 turns played for real.
3. The four mine-heavy presets with the fixes above against Balanced.
4. A real long-game run (250 turns) for the late game.
5. The slowest turns of plan 1 replayed one by one with `aitest game`.
