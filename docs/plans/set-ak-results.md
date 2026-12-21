# Set AK Test Plan 19 Results (2026-12-21, `AI_VERSION` = 42)

All `1,280 / 1,280` games finished cleanly (`0` failed, `0` crashes, `2` offer-limit hits, `11` round-limit turns total).

## Parity Check & Fix

`Auto` matched Plan 18 in `59/64` Turtle, `51/64` Air, and `58/64` Rush games because `case CREATE_BUILDING_STATE_WAITING_FOR_SITE:` in `TaskCreateBuilding::EndTurn()` stopped falling through to `default: Execute(*builder)` when `builder_safety == 0`. Fixed in `AI_VERSION = 43` so `builder_safety == 0` executes the exact original path.

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | paired vs Auto ± SE (`z`) | Win % | Pts lead | K/L | Builders lost | Mines |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `p19_a_vs_auto` | 512 | `Auto` (base) | 1.011 ± 0.017 | — | — | 25% | 25% | 1.017 | — | 6.1 |
| | | `AKRich` | 0.998 ± 0.061 | -0.002 ± 0.081 | -0.002 ± 0.081 (`-0.03`) | 27% | 27% | 0.943 | 10.4 | 6.3 |
| | | `AKSafe` | 0.975 ± 0.060 | -0.033 ± 0.081 | -0.033 ± 0.081 (`-0.41`) | 25% | 27% | 0.971 | 10.9 | 5.7 |
| | | `AKSafeEscort` | 0.964 ± 0.059 | -0.048 ± 0.080 | -0.048 ± 0.080 (`-0.61`) | 22% | 23% | 0.968 | 10.5 | 5.7 |
| | | `AKBoth` | 0.926 ± 0.065 | -0.099 ± 0.087 | -0.099 ± 0.087 (`-1.13`) | 23% | 18% | 0.920 | 11.9 | 5.5 |
| `p19_b_vs_turtle` | 256 | **`AKRich`** | **1.367 ± 0.085** | **+0.489 ± 0.113** | **`+0.149 ± 0.051 (+2.91)`** | **47%** | **53%** | **1.119** | 9.4 | **9.0** |
| | | `AKBoth` | 1.241 ± 0.084 | +0.322 ± 0.111 | +0.023 ± 0.054 (`+0.43`) | 39% | 39% | 1.033 | 10.9 | 8.3 |
| | | `Auto` | 1.218 ± 0.083 | +0.291 ± 0.110 | — | 33% | 44% | 1.056 | 8.5 | 8.0 |
| | | `AKSafe` | 1.175 ± 0.089 | +0.233 ± 0.119 | -0.044 ± 0.042 (`-1.05`) | 27% | 44% | 1.032 | 10.1 | 7.4 |
| | | `Turtle` (base) | 0.917 ± 0.019 | — | — | 21% | 18% | — | — | — |
| `p19_c_vs_air` | 256 | `Air` (base) | 1.068 ± 0.039 | — | — | 28% | 29% | — | — | — |
| | | `AKSafe` | 0.843 ± 0.101 | -0.209 ± 0.135 | +0.035 ± 0.057 (`+0.61`) | 16% | 16% | 0.765 | 13.1 | 4.0 |
| | | `AKSafeEscort` | 0.830 ± 0.105 | -0.226 ± 0.140 | +0.022 ± 0.080 (`+0.27`) | 16% | 9% | 0.775 | 13.3 | 3.9 |
| | | `Auto` | 0.808 ± 0.095 | -0.255 ± 0.127 | — | 14% | 14% | 0.804 | 12.6 | 4.1 |
| | | `AKBoth` | 0.697 ± 0.096 | -0.404 ± 0.128 | -0.112 ± 0.100 (`-1.12`) | 17% | 9% | 0.730 | 14.6 | 3.6 |
| `p19_d_vs_rush` | 256 | `Auto` | 1.342 ± 0.144 | +0.456 ± 0.192 | — | 48% | 61% | 1.115 | 6.5 | 7.1 |
| | | `AKBoth` | 1.262 ± 0.140 | +0.350 ± 0.187 | -0.080 ± 0.102 (`-0.78`) | 50% | 55% | 1.070 | 7.6 | 7.2 |
| | | `AKSafe` | 1.227 ± 0.130 | +0.302 ± 0.173 | -0.115 ± 0.080 (`-1.45`) | 48% | 55% | 0.954 | 7.3 | 6.6 |
| | | `AKRich` | 1.179 ± 0.131 | +0.238 ± 0.175 | -0.164 ± 0.103 (`-1.60`) | 44% | 50% | 1.049 | 7.7 | 7.2 |
| | | `Rush` (base) | 0.916 ± 0.030 | — | — | 17% | 15% | — | — | — |

### `AKRich` Map-Group Split (`p19_a_vs_auto`)

| Group | Games | `rel` | `vs_Auto3 ± SE` | Win % | K/L |
|---|---:|---:|---:|---:|---:|
| Continent (`GREEN_3`, `DESERT_3`, `SNOW_2`, `CRATER_4`) | 64 | **1.068** | `+0.091 ± 0.113` | 26.6% | 1.017 |
| Island/mixed (`GREEN_1`, `DESERT_1`, `SNOW_1`, `CRATER_1`) | 64 | 0.928 | `-0.095 ± 0.118` | 28.1% | 0.862 |

Per-map `vs_Auto3`: `green_3 +0.241`, `crater_4 +0.116`, `snow_2 +0.046`, `desert_1 +0.031`, `desert_3 -0.038`, `crater_1 -0.086`, `green_1 -0.140`, `snow_1 -0.186`.

## Conclusions & Refinements (`AI_VERSION` = 43)

1. **Item 226 (`builder_safety=1/2`) dropped / closed.**
   - Lost *more* builders than `Auto` in every matchup (`10.9` vs `9.6` Auto, `10.1` vs `8.5` Turtle, `13.1` vs `12.6` Air, `7.3` vs `6.5` Rush), built fewer turrets (`11.7` vs `14.1` gun, `14.6` vs `16.3` AA in Turtle) and fewer mines, and hurt across Auto (`-0.033/-0.048`), Turtle (`-0.044`), and Rush (`-0.115`). Switch remains `0`.
2. **Item 227 (`hold_rich_ground`) beat Turtle decisively (`+0.149 ± 0.051, z=+2.91`, `+652` assets, `+14.1%` win, `K/L 1.119 vs 1.056`) and led on Continent maps vs Auto (`+0.091`).**
   - Two root causes explained its Island and Rush losses:
     - On Islands, `rich_reach = 22` marked rich deposits across water, leaving land constructors queuing unreachable mines (`mines_waiting` `2.48` vs `2.00`).
     - Against Rush, `AKRich` led at turn 150 (`1.28` vs `1.26`) but lost `-0.164` overall from 4 eliminations (`green_3_s1_p1`, `desert_3_s1_p3`, `desert_3_s2_p3`, `crater_4_s3_p1`), two wiped by turn 50 after claiming an early proactive mine with only 1 gun turret at turn 30.
3. **Refined for Test Plan 20 (`AI_VERSION = 43`):**
   - `AiChokepoint_BuildLandReachableMask()` restricts the extended `rich_reach = 22` scan to land/coast-reachable cells from owned non-platform/non-bridge buildings.
   - Proactive `is_rich_claim` waits until `turn >= 45`, core factories exist, `>= 2` ground turrets are built, and no known enemy threat is within `16` squares of `building_site`.
   - Forward chokepoint turret scoring waits until `turn >= 30`.
   - Ablation modes added: `hold_rich_ground=1` (`AKRichv2`, both), `=2` (`AKRichMines`, rich claiming only), `=3` (`AKRichTurrets`, mine/chokepoint turrets only).
   - **Next:** Test Plan 20 (`tools/aitest/specs/plan20`, `1,280` games: fresh seeds `[5..8]` vs Auto/Turtle/Air, seeds `[1..6]` vs Rush).
