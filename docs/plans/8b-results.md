# Batch 8b results: AI-only test games and AI economy presets

Written 2026-11-10 by the Sonnet session of batch 8b. The code is staged, nothing is committed. The preset values in
`src/aieconomy.cpp` are NOT changed; the table in "Proposed presets" is a proposal for the coordinating session.

**Short version.** Over 178 games no preset changed the final asset value of a computer player by more than the noise
(a team ends within about 0.2 to 0.3 of the mean of its game just from position and seed). What the presets do change is
the mining capacity (Expansion and Large Map about +20% on the 112 maps, Large Map +50% in 8-team games on the large
map) and, in the 8-team games, Turtle came out best. Industry is the one preset the data speak against: it ends with the
fewest mines (and the lowest capacity) in 8-team games and was the weakest on Poor resources. The proposal therefore
changes few values and says how weak the evidence is for each.

## Correction 2026-11-10 (coordinating session)

The B4 sweep ("one value at a time") is void: every B4 config gave a preset and values over it, and the autoplay config
reader applied the keys in alphabetical order, so `"preset"` came after the values and replaced them. All 92 B4 games
played the plain preset, which is why no B4 value showed an effect. Fixed in `Autoplay_ParseTeam` (the preset first).
B1, B2, B3 and B5 used plain preset names and are not affected. Separately, the computer players hardly reached their
minimum mines because mine sites were only accepted for the material that was short, and the gold held back for a
communication tower always made gold the short one; mines for the minimum now take any rich enough site (see
fortress-strategy.md). Presets with Minimum mines (Expansion, Industry, Large Map) build more mines than in these tests.

## Tooling

### Autoplay (`src/autoplay.cpp/.hpp`)
Set `MAX_AUTOPLAY` to a JSON file and the game plays it without any menu and exits with code 0 at the end (2 when the
file cannot be used). Format: see `docs/plans/batch-8b.md` A1. Additions: `victory_limit` (default 100, because the
computer players read the victory limit, below 100 / below 200 / above that give three different behaviours, 100 keeps
it constant and independent of the number of turns played), per team `clan` and `strategy` (default random, as in a
normal game), and an economy object may have a `preset` key to start from a preset instead of Balanced. Worlds are
`GREEN_3`-style names or a custom map file name.

What autoplay changes (every branch is behind `Autoplay_IsOn()`, which is false unless `MAX_AUTOPLAY` is set):
- `main.cpp`: after the resources are loaded, `Autoplay_Run()` replaces intro, logos and main menu. It applies the
  settings (including the per-team AI economy through `AiEconomy_SetSettingsTeamConfigs`, so the normal start reads
  them), loads the custom mission and calls `GameManager_GameLoop(GAME_STATE_6_GAME_SETUP)`, the same call as the custom
  game menu after Done. Landing, purchases and sites are done by the computer players as in a game against computers.
- `game_manager.cpp`: the seed (`Remote_RngSeed`) comes from the file; `Autoplay_TurnStart()` is called at the top of
  every turn of the game loop (metrics, stop); `GameManager_RenderMap` returns at once; `GameManager_ProcessTick` does
  its work on every call instead of waiting for the 1/24 s frame budget.
- `menu.cpp`: `menu_check_end_game_conditions` returns false (no end-of-game dialogs); autoplay ends the game itself.
- `svga.cpp`: `Svga_BackgroundProcess` presents no frames. This was the big saving: with `SDL_VIDEODRIVER=offscreen`
  the software GL renderer (llvmpipe) used about two thirds of the CPU. `SDL_RENDER_DRIVER=software` was slower.
- `settings.cpp`: `Settings::Save` writes nothing in autoplay. Autosaves are off (`auto_save` 0), the process ends with
  `_Exit` (no destructors).
- Settings set by autoplay: no sound/movies, `effects` 0, `fast_movement` 1, `timer` 0, `endturn` 180 (a turn that
  takes 3 minutes is cut off like the normal turn timer).
A normal game never takes any of these branches; checked by the harness (main menu comes up as before) and by the unit
tests (66 pass, 1 skipped).

### Metrics
One JSON line per team at the start of each turn and a final line per team (`"final":1`, state after the last turn;
`turn` 101 for a 100 turn game). Fields as in A2 of the plan, plus `final`, `wall_ms`, and the factory counts per type
(`factories_light/land/ship/air/train`, `factories` is their sum). `capacity_*` is the maximum mining of the mining
stations (`raw_mining_max` etc.), `units_combat` counts every unit and turret with an attack, `asset_value` is
`UnitInfo::GetNormalRateBuildCost()` of every live selectable unit and finished building. A team without units is
`eliminated` 1; the game ends when one team is left. Lines of an eliminated team stop after the first one.

### Runner and aggregation (`tools/aitest/`)
- `run.py EXPERIMENT.json [--jobs 2] [--only ID,ID]`: runs the games of a list two at a time, each with its own home
  (a minimal `settings.json`, `XDG_DATA_DIRS=/home/claude/run`, `SDL_VIDEODRIVER=offscreen`, dummy audio), skips games
  with a final record, kills a game after 3 x turns x `--sec-per-turn`, logs failures to `failures.jsonl` and goes on.
- `aggregate.py DIR... [--csv F] [--md F] [--group label|slot]`, `pairs.py b4.csv` (paired B4 analysis),
  `gen_experiments.py` (writes `experiments/b1..b5.json`), `run_all.sh`.
- Build: `build/linux-x64-release` (tests off); the debug build is only used for the unit tests.

### Speed and determinism
- 4 teams on a 112x112 map, two games on the two cores: about 1.8 s per turn up to turn 10, about 1.3 s per turn
  averaged over the first 80 turns, and 3 to 4 s per turn in the late turns of a game with fighting. A 100 turn game
  takes 1 to 7 minutes (median about 2). 8 teams on `LARGE_GREEN.WRL`: 30 s for 20 turns, 8 to 10 minutes for 100 turns.
  The 178 games used about 6.5 hours of game time in 3.7 hours of wall time.
- **Not deterministic.** The same config twice gives different metrics (the first difference was `stored_raw` 12 vs 24
  at turn 2): the path finder runs in worker threads and the AI does a time-limited amount of work per tick, both
  depend on the machine speed. A seed fixes the map resources and the starting positions only. All findings below
  therefore come from several games.
- The position matters: in B1 slot 2 ends at 1.09 and slot 3 at 0.92 (relative asset value, 8 seeds), and with only 4
  (map, seed) layouts in B2 the slot differences are even larger (slot 1 1.30, slot 2 0.71) because the same few layouts
  repeat in all 16 games of a map and seed. B2 results are therefore also given corrected for the (map, seed, slot) cell.

### A5 checks
| Check | Result |
|---|---|
| 2 teams, 10 turns | runs, writes 22 lines, exits 0 in 6 s |
| same config twice | not identical (see above) |
| 8 teams `LARGE_GREEN.WRL`, 20 turns | 30 s |
| normal game without `MAX_AUTOPLAY` | main menu as before (harness screenshot); unit tests 66 pass, 1 skipped |

## Experiments
Common: expert, simultaneous moves, start gold 150, alien derelicts off, 100 turns, raw/fuel/gold Medium unless stated,
clans and strategies random. Maps: `GREEN_3` (64% land, one connected 63%) and `DESERT_6` (64% land, 44% in the largest
piece) both 112x112, and `LARGE_GREEN.WRL` (255x255, 80% land). "Relative asset value" is the asset value divided by the
mean of the team's game (1.00 is even); each cell is mean ± standard deviation of team-games. 178 games, 3 failed at the
first try (see Crashes), all three were re-run once and finished (the b2 game after 276 s).

### B1 baseline noise: 4 x Balanced, 2 maps x 4 seeds (8 games)
### Relative asset value (1.00 = the mean of the game)

| label | n | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|---|
| Balanced | 32 | 1.00 ± 0.16 | 1.00 ± 0.16 | 1.00 ± 0.19 | 1.00 ± 0.21 | 1.00 ± 0.22 |

A Balanced team ends at 1.00 ± 0.22 (turn 100). **Differences between presets below about 0.05 are not results** (the
standard error with 48 team-games is 0.04 to 0.05). Nobody was eliminated.

### B2 presets head-to-head: 4 teams, 2 maps x 2 seeds x 16 games (64 of 64)
Every game has Balanced and three of the other four presets; 4 such sets, each in the 4 cyclic slot rotations.
### Relative asset value (1.00 = the mean of the game)

| label | n | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|---|
| Balanced | 64 | 1.00 ± 0.21 | 1.02 ± 0.21 | 1.02 ± 0.25 | 1.01 ± 0.30 | 1.02 ± 0.31 |
| Expansion | 48 | 1.00 ± 0.21 | 0.98 ± 0.22 | 0.98 ± 0.27 | 0.96 ± 0.31 | 0.97 ± 0.32 |
| Industry | 48 | 1.00 ± 0.23 | 1.00 ± 0.26 | 1.00 ± 0.31 | 1.00 ± 0.35 | 1.01 ± 0.36 |
| Large Map | 48 | 1.01 ± 0.22 | 0.99 ± 0.20 | 0.98 ± 0.24 | 0.98 ± 0.30 | 0.98 ± 0.30 |
| Turtle | 48 | 0.99 ± 0.19 | 1.01 ± 0.20 | 1.02 ± 0.25 | 1.04 ± 0.27 | 1.02 ± 0.31 |

### Survival and rank at the end

| label | team-games | survival | mean rank by asset_value | mean rank / teams |
|---|---|---|---|---|
| Balanced | 64 | 100% | 2.45 | 0.48 |
| Expansion | 48 | 100% | 2.65 | 0.55 |
| Industry | 48 | 100% | 2.40 | 0.47 |
| Large Map | 48 | 100% | 2.60 | 0.53 |
| Turtle | 48 | 98% | 2.42 | 0.47 |

### Head-to-head: share of games in which the row ended with more assets than the column (n)

| | Balanced | Expansion | Industry | Large Map | Turtle |
|---|---|---|---|---|---|
| Balanced | - | 54% (48) | 48% (48) | 56% (48) | 48% (48) |
| Expansion | 46% (48) | - | 41% (32) | 53% (32) | 41% (32) |
| Industry | 52% (48) | 59% (32) | - | 59% (32) | 44% (32) |
| Large Map | 44% (48) | 47% (32) | 41% (32) | - | 56% (32) |
| Turtle | 52% (48) | 59% (32) | 56% (32) | 44% (32) | - |

Corrected for the (map, seed, slot) cell, mean difference to the cell mean ± standard error, at the end:

| | Balanced | Expansion | Industry | Large Map | Turtle |
|---|---|---|---|---|---|
| relative asset value | +0.02 ± 0.02 | -0.03 ± 0.03 | +0.01 ± 0.03 | -0.02 ± 0.03 | +0.02 ± 0.03 |
| mining capacity | -8.3 ± 1.9 | +6.1 ± 3.7 | -1.7 ± 2.4 | +5.2 ± 3.7 | +1.5 ± 2.3 |
| mines | -0.48 ± 0.11 | +0.37 ± 0.21 | -0.13 ± 0.14 | +0.31 ± 0.21 | +0.08 ± 0.13 |
| factories | +0.16 ± 0.15 | -0.23 ± 0.22 | +0.45 ± 0.23 | -0.63 ± 0.23 | +0.20 ± 0.24 |
| units built | +0.3 ± 1.0 | -0.7 ± 1.5 | -0.1 ± 1.4 | -0.9 ± 1.5 | +1.3 ± 1.3 |

### capacity (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 24 ± 7 | 37 ± 15 | 52 ± 18 | 61 ± 22 | 62 ± 22 |
| Expansion | 25 ± 7 | 37 ± 17 | 53 ± 24 | 76 ± 32 | 76 ± 32 |
| Industry | 24 ± 8 | 36 ± 17 | 51 ± 22 | 68 ± 26 | 69 ± 25 |
| Large Map | 24 ± 7 | 35 ± 20 | 55 ± 25 | 75 ± 31 | 75 ± 31 |
| Turtle | 24 ± 9 | 38 ± 16 | 56 ± 18 | 73 ± 20 | 72 ± 22 |

### mines (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 1.2 ± 0.4 | 2.0 ± 0.8 | 2.8 ± 1.0 | 3.3 ± 1.2 | 3.4 ± 1.2 |
| Expansion | 1.3 ± 0.4 | 2.0 ± 1.0 | 2.9 ± 1.4 | 4.2 ± 1.9 | 4.2 ± 1.9 |
| Industry | 1.2 ± 0.5 | 1.9 ± 1.0 | 2.7 ± 1.2 | 3.7 ± 1.4 | 3.7 ± 1.4 |
| Large Map | 1.2 ± 0.4 | 1.9 ± 1.1 | 3.0 ± 1.4 | 4.1 ± 1.8 | 4.1 ± 1.8 |
| Turtle | 1.2 ± 0.5 | 2.0 ± 0.9 | 3.0 ± 1.0 | 4.0 ± 1.1 | 3.9 ± 1.2 |

### factories (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 1.3 ± 0.6 | 2.0 ± 0.6 | 3.4 ± 1.3 | 5.4 ± 1.7 | 5.5 ± 1.7 |
| Expansion | 1.3 ± 0.7 | 1.9 ± 0.6 | 3.3 ± 1.1 | 5.1 ± 2.1 | 5.1 ± 2.1 |
| Industry | 1.2 ± 0.5 | 2.1 ± 0.8 | 3.5 ± 1.6 | 5.6 ± 2.1 | 5.8 ± 2.2 |
| Large Map | 1.3 ± 0.5 | 2.1 ± 0.8 | 3.3 ± 1.3 | 4.7 ± 1.7 | 4.7 ± 1.7 |
| Turtle | 1.3 ± 0.5 | 2.1 ± 0.7 | 3.7 ± 1.4 | 5.6 ± 2.3 | 5.6 ± 2.4 |

Findings: the presets do what they say with the mines (Balanced has the fewest, about 14 less capacity than Expansion or
Large Map at turn 100) and with the factories (Industry the most, Large Map the fewest), but none of it shows in the asset
value, the survival or the head-to-head table; only one team in 64 games was eliminated (a Turtle).

### B3 big games: 8 teams, 5 presets plus 3 x Balanced, GREEN_3 and LARGE_GREEN x 3 seeds (6 games)
The order of the teams is rotated by 3 per seed.
### Relative asset value (1.00 = the mean of the game)

| label | n | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|---|
| Balanced | 24 | 0.99 ± 0.17 | 0.97 ± 0.18 | 0.96 ± 0.17 | 0.96 ± 0.22 | 0.96 ± 0.22 |
| Expansion | 6 | 1.00 ± 0.14 | 1.05 ± 0.10 | 1.08 ± 0.09 | 1.08 ± 0.17 | 1.08 ± 0.17 |
| Industry | 6 | 1.03 ± 0.13 | 1.05 ± 0.12 | 1.06 ± 0.16 | 1.01 ± 0.18 | 1.00 ± 0.18 |
| Large Map | 6 | 1.00 ± 0.14 | 0.99 ± 0.15 | 0.93 ± 0.13 | 0.95 ± 0.20 | 0.96 ± 0.20 |
| Turtle | 6 | 1.00 ± 0.11 | 1.02 ± 0.13 | 1.07 ± 0.16 | 1.13 ± 0.27 | 1.13 ± 0.27 |

### Survival and rank at the end

| label | team-games | survival | mean rank by asset_value | mean rank / teams |
|---|---|---|---|---|
| Balanced | 24 | 100% | 4.83 | 0.55 |
| Expansion | 6 | 100% | 3.83 | 0.40 |
| Industry | 6 | 100% | 4.67 | 0.52 |
| Large Map | 6 | 100% | 4.83 | 0.55 |
| Turtle | 6 | 100% | 3.33 | 0.33 |

### capacity (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 24 ± 9 | 35 ± 14 | 52 ± 21 | 67 ± 23 | 67 ± 23 |
| Expansion | 24 ± 9 | 55 ± 11 | 81 ± 25 | 85 ± 37 | 85 ± 37 |
| Industry | 26 ± 10 | 41 ± 18 | 47 ± 20 | 50 ± 23 | 50 ± 23 |
| Large Map | 23 ± 7 | 46 ± 24 | 75 ± 35 | 102 ± 49 | 102 ± 49 |
| Turtle | 26 ± 9 | 52 ± 10 | 63 ± 17 | 72 ± 29 | 72 ± 29 |

### mines (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 1.2 ± 0.5 | 1.8 ± 0.8 | 2.8 ± 1.1 | 3.6 ± 1.2 | 3.6 ± 1.2 |
| Expansion | 1.2 ± 0.4 | 3.0 ± 0.6 | 4.5 ± 1.4 | 4.7 ± 2.1 | 4.7 ± 2.1 |
| Industry | 1.3 ± 0.5 | 2.2 ± 1.0 | 2.5 ± 1.0 | 2.7 ± 1.2 | 2.7 ± 1.2 |
| Large Map | 1.2 ± 0.4 | 2.5 ± 1.5 | 4.2 ± 2.1 | 5.7 ± 2.8 | 5.7 ± 2.8 |
| Turtle | 1.3 ± 0.5 | 2.7 ± 0.5 | 3.3 ± 0.8 | 3.8 ± 1.5 | 3.8 ± 1.5 |

Only 6 team-games per preset, so these are hints. On `GREEN_3` (8 teams on a 112 map): Turtle 1.18 ± 0.18 (n=3), others
0.95 to 1.02. On `LARGE_GREEN`: Expansion 1.17 ± 0.11, Turtle 1.07 ± 0.16, Industry 0.98, Balanced 0.97, **Large Map
0.90 ± 0.17** although it has the most mines (5.7) and the largest capacity (102 against 67 for Balanced). The expected
advantage of Large Map on the large map did not show in assets. Industry ends with the fewest mines (2.7) and the lowest
capacity (50). Turtle has the best mean rank (3.3 of 8) and beat Balanced in 67% of the pairings.

### B5 resources: Balanced, Expansion, Industry, Balanced; Poor and Rich, 2 maps x 2 seeds (8 games)
Relative asset value, Poor and Rich together (Poor: Balanced 1.08, Expansion 1.04, Industry 0.79; Rich: 1.04, 0.93,
1.00; n = 3 to 8 each):
### Relative asset value (1.00 = the mean of the game)

| label | n | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|---|
| Balanced | 16 | 1.08 ± 0.11 | 1.05 ± 0.10 | 1.06 ± 0.14 | 1.07 ± 0.19 | 1.07 ± 0.19 |
| Expansion | 8 | 0.94 ± 0.10 | 1.01 ± 0.16 | 1.00 ± 0.24 | 0.97 ± 0.26 | 0.97 ± 0.26 |
| Industry | 8 | 0.89 ± 0.12 | 0.90 ± 0.19 | 0.88 ± 0.25 | 0.90 ± 0.30 | 0.90 ± 0.30 |

### factories (mean ± sd)

| label | turn 25 | turn 50 | turn 75 | turn 100 | final |
|---|---|---|---|---|---|
| Balanced | 1.4 ± 0.5 | 2.1 ± 0.4 | 4.3 ± 1.4 | 6.8 ± 1.3 | 6.8 ± 1.3 |
| Expansion | 1.2 ± 0.5 | 2.1 ± 0.6 | 3.8 ± 1.5 | 5.8 ± 1.8 | 5.8 ± 1.8 |
| Industry | 1.1 ± 0.4 | 2.0 ± 0.8 | 3.5 ± 1.5 | 5.2 ± 2.7 | 5.2 ± 2.7 |

Industry is the weakest on Poor resources (0.79 ± 0.15, n=4): its surplus of 3 raw and 2 fuel has to be mined first. On
Rich resources the presets are indistinguishable. No preset is clearly better with a resource level.

### B4 one value at a time: variant vs Balanced, slots swapped, 1 seed per map (92 games)
The variant is the named preset with the one value (or pair of values) changed, so `exp_min4`, `ind_div3_t40`...
reproduce the original preset where the value equals it; `sur_0_0` is Balanced against Balanced (a control). Large Map
variants ran on `LARGE_GREEN` only, the rest on `GREEN_3` and `DESERT_6`. Each cell is the mean of 2 games (variant in
slot 1, then in slot 2) of the variant minus the Balanced team. **Large differences in "rel asset diff" (about 1.0 or
more) always come with an eliminated team** (last column): that is a fight won or lost, not the economy, and with
3 eliminations in 92 games it cannot be attributed to a value. The control `sur_0_0` shows the noise: -0.14 and 0.00.
| variant | map | games | rel asset diff | capacity diff | mines diff | factories diff | games with an eliminated team |
|---|---|---|---|---|---|---|---|
| exp_min2 | desert6 | 2 | -0.02 | +18 | +1.0 | +0.0 | 0 |
| exp_min2 | green3 | 2 | -1.26 | -54 | -3.0 | -4.0 | 0 |
| exp_min4 | desert6 | 2 | +0.07 | +42 | +2.5 | -0.5 | 0 |
| exp_min4 | green3 | 2 | +0.00 | -2 | +0.0 | +0.5 | 0 |
| exp_min6 | desert6 | 2 | -0.01 | +16 | +1.0 | -0.5 | 0 |
| exp_min6 | green3 | 2 | -0.39 | -1 | +0.0 | -2.0 | 0 |
| exp_surv2 | desert6 | 2 | -0.05 | -5 | +0.0 | -0.5 | 0 |
| exp_surv2 | green3 | 2 | -0.03 | +17 | +1.0 | +0.0 | 0 |
| exp_surv3 | desert6 | 2 | +0.13 | +34 | +2.0 | +0.0 | 0 |
| exp_surv3 | green3 | 2 | -0.02 | -9 | -0.5 | -0.5 | 0 |
| ind_div2_t30 | desert6 | 2 | +0.05 | +2 | +0.0 | +0.5 | 0 |
| ind_div2_t30 | green3 | 2 | -0.01 | +8 | +0.5 | -1.5 | 0 |
| ind_div2_t40 | desert6 | 2 | +0.01 | -18 | -1.0 | +1.0 | 0 |
| ind_div2_t40 | green3 | 2 | +0.00 | -0 | +0.0 | +0.5 | 0 |
| ind_div2_t60 | desert6 | 2 | -0.01 | -17 | -1.0 | +0.0 | 0 |
| ind_div2_t60 | green3 | 2 | -0.29 | -10 | -0.5 | -1.0 | 0 |
| ind_div3_t30 | desert6 | 2 | +0.01 | +32 | +2.0 | +0.0 | 0 |
| ind_div3_t30 | green3 | 2 | -1.14 | -35 | -2.0 | -1.0 | 1 |
| ind_div3_t40 | desert6 | 2 | -0.08 | +0 | +0.0 | +1.0 | 0 |
| ind_div3_t40 | green3 | 2 | +0.07 | +8 | +0.5 | +0.5 | 0 |
| ind_div3_t60 | desert6 | 2 | +0.07 | -8 | -0.5 | -1.0 | 0 |
| ind_div3_t60 | green3 | 2 | +1.08 | +44 | +2.5 | +0.5 | 1 |
| lm_min4 | largegreen | 2 | -0.97 | +34 | +2.0 | -3.0 | 0 |
| lm_min6 | largegreen | 2 | -0.21 | +25 | +1.5 | -1.5 | 0 |
| lm_min8 | largegreen | 2 | -0.08 | +44 | +2.5 | -0.5 | 0 |
| lm_surv2 | largegreen | 2 | -0.23 | +34 | +2.0 | -2.0 | 0 |
| lm_surv3 | largegreen | 2 | -0.01 | +26 | +1.5 | +0.0 | 0 |
| lm_surv4 | largegreen | 2 | +0.02 | +45 | +2.5 | -0.5 | 0 |
| sur_0_0 | desert6 | 2 | -0.14 | +10 | +0.5 | -1.0 | 0 |
| sur_0_0 | green3 | 2 | +0.00 | +26 | +1.5 | +0.0 | 0 |
| sur_2_1 | desert6 | 2 | +0.02 | -8 | -0.5 | -0.5 | 0 |
| sur_2_1 | green3 | 2 | -0.33 | -11 | -0.5 | -0.5 | 0 |
| sur_4_2 | desert6 | 2 | +0.04 | -8 | -0.5 | +2.0 | 0 |
| sur_4_2 | green3 | 2 | +0.12 | +18 | +1.0 | +0.0 | 0 |
| tur_max10 | desert6 | 2 | +0.11 | +0 | +0.0 | +2.5 | 0 |
| tur_max10 | green3 | 2 | +0.02 | -7 | -0.5 | -1.0 | 0 |
| tur_max12 | desert6 | 2 | +0.03 | +10 | +0.5 | -1.0 | 0 |
| tur_max12 | green3 | 2 | -0.04 | +0 | +0.0 | -1.0 | 0 |
| tur_max16 | desert6 | 2 | +0.12 | +2 | +0.0 | -0.5 | 0 |
| tur_max16 | green3 | 2 | -1.30 | -44 | -2.5 | -3.0 | 1 |
| tur_stock120 | desert6 | 2 | +0.01 | -16 | -1.0 | -1.0 | 0 |
| tur_stock120 | green3 | 2 | +0.49 | +20 | +1.0 | +0.5 | 0 |
| tur_stock150 | desert6 | 2 | +0.00 | +0 | +0.0 | -1.0 | 0 |
| tur_stock150 | green3 | 2 | -0.42 | -6 | +0.0 | -1.5 | 0 |
| tur_stock180 | desert6 | 2 | -0.04 | +11 | +0.5 | -0.5 | 0 |
| tur_stock180 | green3 | 2 | -1.16 | -46 | -2.5 | -4.0 | 0 |

Findings per value, with the noise from B1 (0.2 per team-game, so about 0.15 for the mean of 2 games, 0.3 for the
difference of the two teams of a game):
- Large Map values on `LARGE_GREEN`: every variant raises capacity by 25 to 45 and mines by 1.5 to 2.5 against Balanced
  with the asset value unchanged (`min_mines` 4: one eliminated team). The largest capacity gain is with 4 surveyors
  (+45, asset diff +0.02) and with `min_mines` 8 (+44, -0.08); 3 surveyors +26, 2 surveyors +34 (asset -0.23).
- Expansion `min_mines` 2/4/6 and `surveyors` 2/3: capacity differences between -54 and +42 with no pattern (the -54 is
  the game with an eliminated team); on `DESERT_6` 3 surveyors +34 capacity and +0.13 assets, on `GREEN_3` nothing.
- Industry `factory_divisor` 2/3 x `factory_turns` 30/40/60: no effect on the number of factories beyond +-1 and no effect
  on the assets (the +1.08 and -1.14 are the two games with an eliminated team).
- Turtle `stockpile` 120/150/180 and `max_mines` 10/12/16: nothing outside the noise (again the large values are the
  eliminated-team games). `max_mines` 16 and 10 differ by 0 in mines on average: a limit of 10 to 16 is never reached
  (the computer players have 3 to 6 mines at turn 100), so `max_mines` has no effect at these game lengths.
- Surplus raw/fuel 0/0, 2/1, 4/2: no effect on assets (0.00, -0.33 with an eliminated team, +0.12); capacity within +-26.

## Crashes and failures
178 games, 3 failed at the first try, none failed the re-run (same config and seed, the games are not deterministic).
The crash reports are kept in `tools/aitest/results/crashes/`.

| Game | Failure | Turn | Top frames |
|---|---|---|---|
| `b1_green3_s100` (4 x Balanced, GREEN_3) | SIGSEGV after 323 s | 99 | `UnitInfo::Move()`, `UnitsManager_ProcessUnitOrders`, `UnitsManager_ProcessOrders`, `GameManager_ProcessTick` |
| `b5_rich_desert6_s501` (Rich, DESERT_6) | SIGSEGV after 113 s | 97 | `Task_IsReadyToTakeOrders(UnitInfo*)`, `TaskEscort::IssueOrders`, `TaskMove::Finished`, `TaskMove::Execute`, `TaskManager::ExecuteReminders` |
| `b2_desert6_s201_nolar_r1` (Balanced, Expansion, Industry, Turtle) | no end after 1800 s (turn 70) | 70 | not a crash: from about turn 60 a turn took minutes (turn 69 at 1464 s, turn 70 at 1645 s) while all teams reported "mining: no known site" or normal AI lines; the re-run finished in 276 s  |

Both crashes are in the normal game code (a unit or task pointer used after the unit is gone are the likely cause), not in
autoplay, and both are late in a game (turn 97 and 99) with fighting. The crash report prints the play mode as
"1 (turn based)" while simultaneous moves is 1 (`PLAY_MODE_SIMULTANEOUS_MOVES`), the labels in `crash_reporter.cpp` look
shifted by one. The slow turns of the third game should be looked at (a stuck path or task loop), they cost 30 minutes.

## Proposed presets

### Reading the data
1. At 4 teams on 112 maps no preset is better than Balanced in assets, survival or head to head, and Balanced is not
   worse. The AI economy values change the economy (capacity, mines, factories) but the end result is dominated by
   position, fights and noise. A preset can therefore only be justified by the mechanism it changes, not by winning more.
2. Expansion and Large Map reliably raise mining capacity (+13 at turn 100, 8 team games +20 to +35) without costing
   units built; they do cost factories (Large Map 4.7 against 5.5).
3. Turtle is the only preset with a tendency in assets (8 teams: 1.13 ± 0.27, mean rank 3.3 of 8, 67% against Balanced,
   n=6) (in B2 it is neutral: 1.01 against 1.02 for Balanced).
4. Industry builds the most factories, but only +0.5 and it ends with fewer mines (2.7 in 8-team games), with the lowest
   capacity, and was the weakest on Poor resources.
5. `max_mines` seems never to bind at 100 turns (3 to 6 mines at turn 100); stockpile, factory divisor and factory turns changed nothing measurable.

### Table
Same format as the README. Changes against the current provisional values are in bold; Balanced stays the original game.

| Preset | Raw / Fuel / Gold surplus | Stockpile | Factory divisor | Factory every | Economy first | Minimum mines | Mine every | Maximum mines | Surveyors | Coordinated surveyors | Intent |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Balanced | 0 / 0 / 0 | 100% | 3 | Off | Off | 0 | Off | No limit | 1 | Off | the defaults, the original game |
| Expansion | 0 / 0 / 0 | 70% | 3 | Off | On | 4 | 30 turns | No limit | 2 | On | claims resources early with more mines and surveyors |
| Industry | **2 / 1** / 0 | 100% | 2 | 40 turns | Off | **3** | **40 turns** | No limit | 1 | On | more factories without starving the mines |
| Turtle | 4 / 4 / 0 | 150% | 4 | Off | Off | 0 | Off | 12 | 1 | On | a slow and safe economy with a big reserve and few mines |
| Large Map | 0 / 0 / 0 | 80% | 3 | Off | On | 6 | 25 turns | No limit | **4** | On | many surveyors and early, growing mines for big maps |
| Crowded (new, tentative) | 3 / 3 / 0 | 130% | 3 | Off | Off | 2 | Off | 10 | 1 | On | many opponents on one map: a reserve and a few safe mines |

Justification:
- **Balanced**: unchanged. Nothing beat it in 4-team games.
- **Expansion**: unchanged. Capacity +13 against Balanced at turn 100 (B2) and +18 on average in 8-team games, mean assets
  -0.03 ± 0.03 (within noise); the B4 sweep of `min_mines` and `surveyors` shows no value that is better than the
  others, so there is no data to move them.
- **Industry**: surplus 3/2 to 2/1, minimum mines 2 to 3 and mine every 60 to 40 turns. It had the fewest mines and the
  lowest capacity in the big games and the worst result on Poor resources, which points to the raw and fuel surplus that
  it tries to mine first and a slow mine growth. The factory values (divisor 2, one more every 40 turns) stay: it is
  the only preset with more factories than Balanced (+0.45 ± 0.23) and B4 shows no better factory values. The new values
  are untested; if it is wanted proven, run B2-style games with it.
- **Turtle**: unchanged, best result in the 8-team games and never worse than Balanced. `max_mines` 12 is harmless but
  never binds in 100 turns; it only matters in long games.
- **Large Map**: surveyors 3 to 4, the one value with the best capacity gain in B4 (+45, asset +0.02) and no loss. It
  produced the most mines and capacity on the large map, but not more assets (0.90 ± 0.17 in B3, n=3), so the intent
  line should say what it does (mines and surveyors) and not promise strength.
- **Crowded (new, tentative)**: no direct test. It is the Turtle idea adapted to what the 8-team games on `GREEN_3` showed
  (Turtle 1.18 ± 0.18): a reserve (surplus 3/3, stockpile 130%) and a few mines, but at least 2 mines (Turtle has none
  required) and at most 10. It needs its own B3-style games (6 or more seeds) before it is added; if those do not show
  an advantage over Turtle it should be dropped.
- No preset for Rich or Poor resources (B5 shows no preset effect on Rich, and the weakness of Industry on Poor is dealt
  with above) and none for small crowded maps beyond Crowded: B2 on the 112 maps found no style that wins there.

### "Auto" choice
The data only support a conservative rule: 2 to 5 teams on a 112 map: Balanced (nothing is better); 6 to 8 teams on a
map up to 112x112: Turtle (or Crowded once confirmed); a map larger than 112 (for example `LARGE_GREEN`, 255x255):
Large Map when the aim is a bigger economy (it has the largest capacity), Expansion when the aim is strength (B3: 1.17 ±
0.11, n=3). Poor resources: not Industry.

## Caveats
- Games are not deterministic and the position effect is large; 48 team-games per preset in B2 give a standard error of
  0.04 to 0.05 on the relative asset value, 6 team-games per preset in B3 and 3 to 8 in B5 only hints.
- B4 had one seed per map (two games per variant and map); more seeds were not run, the budget allowed it
  (6.5 of the 10 hours) but B2 had already shown that asset differences are below the noise.
- Only expert opponents, default AI targeting and research, 100 turns, simultaneous moves. A longer game (200+ turns, where
  `max_mines` and `stockpile` may bind) was not tested.
- Raw results: `tools/aitest/results/b1` to `b5` (`*.jsonl` metrics, `*.json` configs, `failures.jsonl`), the CSVs
  `b1.csv` to `b5.csv`, the aggregates `b1.md` to `b5.md`, `b4_pairs.md`, and `crashes/`. These are not staged.
