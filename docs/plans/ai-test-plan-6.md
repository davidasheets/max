# AI test plan 6: difficulty, strategies, turn modes, 8 teams, crash sweep, save and load, helpers

1,832 computer-only games in eight experiments (40 of them played as save and load pairs, 80 games). Specs:
`tools/aitest/specs/plan6/`. AI version 21. Run it after plan 5; no new AI economy values, it measures the game as it
is.

## Why

Plans 1-5 compared AI economy values on expert, simultaneous turns, 4 teams. Plan 6 looks at what those plans held
fixed, and at the robustness checks that were only run small in the cloud (items 107, 108, 109):

- **Difficulty:** does each level play stronger than the one below (assets, research, kills, points), and are the
  easy levels still sane (no stalls, no safety nets)?
- **Strategies:** which of the ten strategies are weak against a random-strategy field (candidates for tuning)?
- **Turn based against simultaneous:** do the computer players do as well in turn based games, and how much slower are
  those games?
- **8 teams on large maps:** time per turn, safety nets and failures with 8 computer players on 128x128 and 255x255.
- **Crash sweep at scale:** 1,000 games with random settings on the release build (the cloud sweep of item 108 played
  300 debug games).
- **Save and load round trips at scale:** 40 pairs (item 107 checked 5): is the state after a load always the same, and
  how far apart do the loaded games end?
- **Helpers team:** the auto units of a human team (item 109) on more seeds, at war and at peace, simultaneous and turn
  based.

## The experiments

Common: opponent expert, start gold 150, medium resources, no alien derelicts, simultaneous turns, clans and strategies
random (fixed by the seed), victory limit above the turns played. M4 = GREEN_3, DESERT_6, SNOW_2, CRATER_3.

| Spec | What | Layout | Maps x seeds | Turns | Games |
|---|---|---|---|---|---|
| `p6_a_difficulty` | Balanced, variants opponent expert (first, the base), clueless, apprentice, average, master, god | rotate | M4 x 6 | 150 | 144 |
| `p6_b_strategies` | vs a random strategy (base): each strategy 1-10 (defensive, missiles, air, sea, scout horde, tank horde, fast attack, combined arms, espionage, fortress), all Balanced | versus_first | M4 x 2 | 120 | 320 |
| `p6_c_playmode` | Balanced, variants simultaneous (base) and turn based | rotate | M4 x 6 | 150 | 48 |
| `p6_d_eight` | 8 teams: Balanced and mpf2 | rotate | RANDOM_DESERT_50881 (128x128), LARGE_GREEN (255x255) x 6 | 150 | 24 |
| `p6_e_sweep` | crash sweep: random teams (2-8), planets, rules, presets and AI economy values, turn modes, victory types | - | 1,000 random games, seed 61 | 40-120 | 1,000 |
| `p6_f_roundtrip` | save and load round trips: saved at turn 50, loaded as a player loads, played to turn 100, compared with the game played straight through | rotate (Balanced) | 40 of M4 x 10 | 100 | 40 pairs |
| `p6_g_helpers` | a human team with auto units (bulldozers, repair units, supply trucks, surveyors, scouts, AWAC) against three Balanced computers, war and peace | rotate | M4 x 4 | 100 | 128 |
| `p6_h_helpers_turn_based` | the same, turn based | rotate | M4 x 4 | 100 | 128 |

Timeouts: A, B 450 s, C 900 s (turn based), D 3,600 s, E 60 s per turn (at most 2,400 s), F 600 s, G and H as their
specs (item 109).

## Running it

```
tools\aitest\run_plan.bat tools/aitest/specs/plan6
```

`p6_f_roundtrip` is played by `roundtrip_plan.py` (run_plan.sh does that by itself). Each experiment can be run alone
with the filter, e.g. `tools\aitest\run_plan.bat tools/aitest/specs/plan6 0 p6_e_sweep`. A stopped run goes on where
it stopped, round trip pairs too.

Expected time on the 12-core PC (from plan 5's speed): A 5-8 minutes, B 8-12, C 3-5, D 30-45, E 30-45, F 5-10, G 4-6,
H 6-10: about 2 to 2.5 hours in all.

## What Claude will look at

- A: assets, research, kills and points per level against expert; the time per game; safety nets on every level.
- B: the strategies with the lowest relative assets and points against the random field, and what they build.
- C: assets and points turn based against simultaneous (game by game), the time per turn.
- D: time per turn, slowest turns, offer limit and round limit counts with 8 teams, failures.
- E: every failure (crash, timeout, hang), with the game settings to play it again (`aitest game`).
- F: any state difference after a load (a bug: something the save does not keep), and the spread of the final asset
  gaps.
- G/H: what the auto units of the human team do (the auto counters in the results) and whether they keep up with the
  computers, at war and at peace.
