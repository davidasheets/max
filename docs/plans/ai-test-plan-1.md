# AI test plan 1: a large data set for tuning the computer players

Ten experiments, 2,192 computer-only games, run with the aitest tools on David's PC. The spec files are in
`tools/aitest/specs/plan1/`; one command runs them all. Estimated time on a 12-core PC: 5 to 7 hours (an overnight
run). The results are for Claude to analyse afterwards (roadmap items 8b, 8d, 70 and 71).

## Questions the data answers

1. **Noise:** how much do the results of identical computer players differ by slot, map and seed? This sets the
   smallest difference that counts as a result in all other experiments.
2. **Presets:** which economy presets beat Balanced in 4-team and 8-team games after 150 turns, both in economy (mines,
   capacity, factories) and now in fighting (kills, losses, value exchange, territory)? (8b, 71)
3. **One value at a time:** which single AI economy values change the result: build speed modes, defense depth and
   orders, builders, mines per factory, mine cover, material priority, survey first, surveyors, first factory, and early
   mine growth? (8b, 8d)
4. **Strategies:** which of the ten military strategies is strong or weak against the random mix the game uses, and
   how much each one loses to raids? (70)
5. **Resources:** does the best preset depend on poor or rich resources? (71)
6. **Long games:** what happens after turn 150 (the late stall seen in earlier tests, maximum mines, defenses)?
7. **Raids (item 70):** how many mining stations and builders each team loses to enemies (`mines_lost`,
   `builders_lost`), in every experiment. If those losses are small, item 70 is dropped.

## Common settings

All experiments use: opponent `expert`, start gold 150, medium resources (except F), no alien derelicts, simultaneous
turns, victory limit 100, clans and strategies random (fixed by the seed, so each game is repeatable), the same seeds
everywhere (101 and up) so that experiments can be compared game by game.

The four 4-team maps (`M4`): `GREEN_3`, `DESERT_6`, `SNOW_2`, `CRATER_3`. All four were checked in a pilot (150 turns,
4 Balanced teams): every team built 1 to 5 mines and fought, nobody was cut off. The 8-team games use `LARGE_GREEN.WRL`
and `GREEN_3`.

Layouts (see `tools/aitest/README.md`):
- **rotate:** every game has all arms, rotated through the slots so each arm starts from every slot. For comparing
  arms with each other.
- **versus_first:** one variant against three Balanced teams, once per slot. For "is this value better than Balanced".

## The experiments

| # | Spec | Question | Arms | Maps x seeds | Turns | Layout | Games |
|---|---|---|---|---|---|---|---|
| A | `p1_a_noise` | 1 | 4 x Balanced | M4 x 12 | 150 | rotate | 48 |
| B1 | `p1_b1_presets` | 2 | Balanced, Expansion, Industry, Turtle | M4 x 12 | 150 | rotate | 192 |
| B2 | `p1_b2_presets` | 2 | Balanced, Fortress, Early Economy, Large Map | M4 x 12 | 150 | rotate | 192 |
| C | `p1_c_eight` | 2 | all 7 presets + a second Balanced, 8 teams | LARGE_GREEN, GREEN_3 x 6 | 150 | rotate | 96 |
| D1 | `p1_d1_values` | 3 | Balanced vs 10 variants: build speed 0 (by strategy), 2 (x1 only), 3 (by need), 4 (prefer x4), 5 (by surplus), 6 (early rush), 7 (military x4); defense depth 2 and 3 | M4 x 3 | 150 | versus_first | 480 |
| D2 | `p1_d2_values` | 3 | Balanced vs 10 variants: defense orders 2 and 3; builders 2 and 4; mines per factory 2; mine cover; material priority; survey first; surveyors 3; first factory after 4 mines; min mines 4 + one more every 20 turns | M4 x 3 | 150 | versus_first | 480 |
| E | `p1_e_strategies` | 4, 7 | random strategy vs each of the 10 strategies (Balanced economy) | M4 x 3 | 150 | versus_first | 480 |
| F1 | `p1_f1_poor` | 5 | Balanced, Expansion, Industry, Turtle; poor resources | M4 x 6 | 150 | rotate | 96 |
| F2 | `p1_f2_rich` | 5 | the same; rich resources | M4 x 6 | 150 | rotate | 96 |
| G | `p1_g_long` | 6 | Balanced, Expansion, Turtle, Early Economy | GREEN_3, DESERT_6 x 4 | 250 | rotate | 32 |
| | | | | | | | **2,192** |

Why these sizes: the earlier tests (docs/plans/8b-results.md) showed a Balanced team ends at 1.00 ± 0.22 relative
assets, so a difference of 0.05 needs about 80 team-games per arm to show. B1 and B2 give 192 team-games per arm; the
one-value variants give 48 team-games each (enough to find large effects and to pick the ones worth a bigger follow-up
run); A measures the noise again with the new combat metrics and 150 turns.

What changed since those tests: 150 turns instead of 100 (the fights decide most games after turn 100), the combat
metrics (item 68), and the raid losses (`mines_lost`, `builders_lost`, added for this plan).

## Running it

Every run builds the newest version first (a few minutes after pulling a bundle, a moment when nothing changed), so
you do not delete anything. Results of an older AI version (`ai_version` in each record) are played again by themselves.

From a Windows command prompt in `D:\Games\max-dev`:

```
tools\aitest\run_plan.bat tools/aitest/specs/plan1
```

or from WSL in `/mnt/d/Games/max-dev`:

```
tools/aitest/run_plan.sh tools/aitest/specs/plan1
```

- It runs the experiments in the order of the table (A first) and writes `tools/aitest/results/<name>/report.md` after
  each one. `tools/aitest/results/plan1-done.txt` lists each experiment and when it finished.
- Games at once: the number of cores less two by default; add a number to change it
  (`run_plan.bat tools/aitest/specs/plan1 8`). Fewer jobs leave the PC usable.
- It can be stopped at any time (Ctrl+C, closing the window, a restart or crash of the PC) and started again with the
  same command: finished games of the current AI version are skipped, and every game that did not finish (stopped, timed out, crashed) is played
  again from its start, so the data of a stopped game is lost but the full set is made in the end. Ctrl+C also stops the
  games that were running; game processes left from a run that was killed hard are stopped by the next run before it
  starts. A game is repeatable: playing it again gives the same metrics.
- A third argument runs only matching experiments, e.g. `run_plan.bat tools/aitest/specs/plan1 10 p1_a` for the noise
  games only. A good first step: run A alone (48 games, about 10 to 15 minutes) and look at its report.
- A game that takes longer than 3 x turns x 1 second x teams / 4 (450 s for 4 teams and 900 s for 8 teams of 150
  turns, about four and three times the slowest games seen) is stopped and noted in `failures.jsonl`; set
  `AITEST_SEC_PER_TURN` higher in WSL if many games time out.

### Time

Measured in the 2-core cloud container: a 4-team game of 150 turns takes 20 s to 3.5 min of one core depending on the
map and the fighting (the pilot: DESERT_6 22 s, GREEN_3 58 s, SNOW_2 226 s, CRATER_3 420 s with two games sharing two
cores). Assume about 1 to 1.5 minutes per 4-team game and 4 to 6 minutes per 8-team game on one core of David's PC.
With 10 games at once: A about 10 min, B1 and B2 about 30 min each, C about 45 min, D1, D2 and E about 1 hour each, F1
and F2 15 min each, G about 15 min. Total 5 to 7 hours.

### Disk

About 0.8 MB per 4-team game (metrics and log), about 2 GB for the whole plan.

## Handing the results back

When the run is done (or after each experiment), tell Claude in a session linked to the PC; Claude reads
`tools/aitest/results/` there directly (the folders `p1_*`, `plan1-done.txt`). Nothing has to be copied or uploaded. If
the PC is not linked, zip the `tools/aitest/results/p1_*` folders and attach the zip.

## What Claude will look at

- **A:** the noise of relative assets, mines, kills and losses at turns 50, 100, 150; the smallest difference that
  counts; whether any map or slot is unfair (the slot effect on each map).
- **B1, B2, C, F, G:** per preset, the relative assets, survival, head-to-head, mines and capacity over time, kills,
  value exchange, territory, the first attack turn, and raid losses; by map size and by resources.
- **D1, D2:** for each variant the paired difference to the Balanced teams of the same games; variants with a clear
  effect get a larger follow-up run (plan 2) before any preset is changed.
- **E:** the strength of each strategy against the mix, its value exchange, and `mines_lost`/`builders_lost` per
  strategy of the attacker and of the victim (is raiding a problem worth item 70).
- **All:** `turn_ms` spikes (one SNOW_2 pilot game had a 122 s computer turn; slow turns point at AI bugs), games that
  crashed or timed out (`failures.jsonl`), eliminations.

The outcome is a results document like docs/plans/8b-results.md with proposed preset values, the decision on items 70
and 71, and a plan 2 for the open questions.
