# Set P Test Plan 14 Results (2026-12-20)

All 5 experiments of Test Plan 14 (`tools/aitest/specs/plan14/`, 1,024 / 1,024 games, `AI_VERSION = 32`, 0 failures)
finished cleanly with 1 offer-limit unit and 6 round-limit turns total.

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | Win % | Pts lead | Assets | K/L ratio |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| `p14_a_vs_auto` | 512 | `Auto` (base) | 1.005 ± 0.016 | — | 25% | 25% | 3216 | 1.01 |
| | | `Strategy` (`adaptive_strategy=25`) | 0.992 ± 0.057 | -0.010 ± 0.077 | 23% | 26% | 3161 | 0.98 |
| | | `Upgrades` (`adaptive_upgrades=1`) | 0.984 ± 0.057 | -0.022 ± 0.077 | 25% | 21% | 3165 | 0.96 |
| | | `Counter` (`adaptive_counter=1`) | 0.981 ± 0.055 | -0.026 ± 0.074 | 27% | 23% | 3169 | 0.95 |
| | | `SetP` (all 3) | 0.979 ± 0.057 | -0.028 ± 0.076 | 27% | 25% | 3111 | 0.97 |
| `p14_b_vs_turtle` | 128 | `Auto` | 1.220 ± 0.084 | +0.293 ± 0.112 | 34% | 42% | 4104 | 1.05 |
| | | `SetP` | 1.207 ± 0.079 | +0.277 ± 0.106 | 30% | 45% | 4044 | 0.99 |
| `p14_c_vs_rush` | 128 | `Auto` | 1.347 ± 0.144 | +0.463 ± 0.193 | 48% | 59% | 3609 | 1.14 |
| | | `SetP` | 1.291 ± 0.130 | +0.388 ± 0.173 | 50% | 55% | 3645 | 1.05 |
| `p14_d_vs_air` | 128 | `Air` (base) | 1.088 ± 0.055 | — | 29% | 29% | 2853 | 1.09 |
| | | `Auto` | 0.798 ± 0.098 | -0.269 ± 0.131 | 14% | 14% | 2131 | 0.79 |
| | | `SetP` | 0.671 ± 0.091 | -0.438 ± 0.121 | 9% | 11% | 1801 | 0.71 |
| `p14_e_vs_naval` | 128 | `Auto` | 1.233 ± 0.090 | +0.311 ± 0.120 | 36% | 41% | 3509 | 1.05 |
| | | `SetP` | 1.165 ± 0.085 | +0.220 ± 0.113 | 34% | 41% | 3291 | 0.95 |

Verdict: keep all three Set P switches off by default. `AiEnemyModel` (item 218) worked cleanly and is now reused by Set Q.

## Root Causes Found in Logs & Telemetry

1. **`adaptive_strategy=25` (item 220):**
   - Evolved/fortress strategies (`FORTRESS`, `VANGUARD`, `APEX`) fell through to `default: 35`, while `SEA` scored `65` on any `ISLANDS` map regardless of enemy fleet size — causing 158/247 switches in `p14_a_vs_auto` and 64/68 switches in `p14_e_vs_naval` to switch into `SEA` (jumping `factories_ship` and dragging paired `FORTRESS` starts down `1.391 -> 1.148`).
   - Against `3x Air`, `FAST_ATTACK` outscored `DEFENSIVE` (`70` vs `45`), so `SetP` never switched to `DEFENSIVE` and instead switched `MISSILES`/`COMBINED_ARMS` into `FAST_ATTACK` (dropping `COMBINED_ARMS` `0.691 -> 0.430` and `MISSILES` `0.904 -> 0.760`).
2. **`adaptive_upgrades=1` (items 221 + 194a):**
   - `own_avg_armor + 2 < common_enemy_attack` fired almost constantly, locking `ARMOR` research at `185%` (and `RANGE` at `200%`), starving `ATTACK`, `HITS`, `SPEED`, and `SCAN` (total `research_levels` fell `8.27 -> 7.78`).
   - Holding a 15-Gold reserve on medium maps and scanning all units with `count >= 2` lowered total Gold converted into upgrades (`552 -> 513` in `p14_a`, `515 -> 413` in `p14_e`).
3. **`adaptive_counter=1` (item 219):**
   - `TaskAttackReserve` only builds mobile units, so against `3x Air` `SetP` ended with fewer AA turrets (`7.5` vs `9.5`) and more builders lost to air (`8.1` vs `6.9`) than `Auto`.
   - Seeding `BOMBER` when `aa_share < 0.05` forced unwanted `AIRPLT` builds in ground strategies, raising `factory_idle_turns` (`140 -> 146`) while mobile vision remained sparse (`5%–11%` known mobile).

## Set P v2 Fixes Incorporated Alongside Set Q (still behind off-by-default Set P switches)

- **`RecommendStrategy`:** raised intel floor (`20 -> 36`) and hysteresis (`25 -> 30`); added explicit scores for `FORTRESS`, `VANGUARD`, `APEX`, `SOVEREIGN`; stopped forcing `SEA` on islands without `sea_share >= 0.30`; removed `air_share` bonus from `FAST_ATTACK`; boosted `DEFENSIVE` and `FORTRESS` against `air_share >= 0.30`.
- **`GetResearchWeightPercent`:** removed the broken `own_avg_armor + 2 < common_enemy_attack` trigger; capped `RANGE`/`ATTACK` at `165`, `ARMOR` at `160`, `SCAN` at `155`, `SHOTS` at `125` starting turn `45`; overall clamp `[80, 170]`.
- **`AiEnemyModel_GetGoldReserve`:** `10` on poor maps, `0` on medium and rich maps.
- **`ComputeCounterMultipliers` / `GetSeedCounterUnits`:** raised intel floor (`12 -> 24`), tightened multiplier clamp `[70, 175]` (zero-air AA cap `60`), stopped seeding `BOMBER` when `aa_share < 0.05`.
- **`TaskDefenseReserve::PlanNeeds`:** when `adaptive_counter` is on, scales `threat_air` by `AiEnemyModel::GetAirDefenseBoostPercent()`.
- **`AiPlayer::ChooseUpgrade`:** raised tracked-unit extra scan threshold from `count >= 2` to `count >= 3`.

Plan to re-test Set P v2 after Set Q's Test Plan 15 results are reviewed.

Review fixes of 2026-12-20 (`AI_VERSION` 34) that also touch Set P (model memory, `adaptive_strategy` only for Auto
teams through `SetStrategy`, costs in material): `docs/plans/set-q-results.md`, "Review fixes".
