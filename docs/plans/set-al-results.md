# Set AL Test Plan 17 Results (2026-12-20, `AI_VERSION` = 37)

All `1,216 / 1,216` games finished cleanly (`0` failed, `0` crashes, `0` offer-limit hits, `8` round-limit turns total).
Bit-for-bit parity confirmed for `Auto`, `SiegeRepair`, and `SetQv2` against Plan 16 (switches `0` and `1` untouched).

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | paired vs Auto ± SE | Win % | Pts lead | K/L | Turrets killed | Held gather |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `p17_a_vs_auto` | 512 | `SiegeRepair` | 1.019 ± 0.060 | +0.025 ± 0.080 | — | 24% | 21% | 1.041 | 4.2 | 6.3 |
| | | `ALLocalForce` | 1.017 ± 0.061 | +0.023 ± 0.082 | — | 28% | 29% | 1.027 | 4.2 | 13.3 |
| | | `Auto` (base) | 1.001 ± 0.018 | — | — | 25% | 25% | 1.006 | — | — |
| | | `ALBoth` | 0.979 ± 0.064 | -0.028 ± 0.085 | — | 23% | 24% | 0.920 | 3.3 | 13.5 |
| | | `ALCounter` | 0.973 ± 0.060 | -0.036 ± 0.080 | — | 20% | 23% | 0.942 | 3.5 | 6.8 |
| `p17_b_vs_turtle` | 256 | `SetQv2` | 1.264 ± 0.078 | +0.352 ± 0.104 | +0.041 ± 0.035 (z=+1.18) | 38% | 48% | 1.079 | 9.8 | 17.0 |
| | | `ALLocalForce` | 1.223 ± 0.082 | +0.298 ± 0.110 | +0.000 ± 0.024 (z=+0.01) | 36% | 50% | 1.050 | 9.4 | 20.1 |
| | | `Auto` | 1.223 ± 0.084 | +0.297 ± 0.111 | — | 33% | 42% | 1.062 | 9.5 | 6.0 |
| | | `ALBoth` | 1.160 ± 0.082 | +0.214 ± 0.109 | -0.063 ± 0.026 (z=-2.37) | 34% | 42% | 0.984 | 8.0 | 18.4 |
| | | `Turtle` (base) | 0.927 ± 0.019 | — | — | 22% | 18% | — | — | — |
| `p17_c_vs_air` | 256 | `Air` (base) | 1.082 ± 0.038 | — | — | 29% | 29% | — | — | — |
| | | `SiegeRepair` | 0.800 ± 0.100 | -0.266 ± 0.134 | +0.002 ± 0.056 (z=+0.04) | 12% | 12% | 0.776 | 1.5 | 4.3 |
| | | `Auto` | 0.798 ± 0.095 | -0.269 ± 0.127 | — | 12% | 14% | 0.792 | 1.6 | 4.8 |
| | | `ALCounter` | 0.722 ± 0.087 | -0.371 ± 0.117 | -0.076 ± 0.043 (z=-1.78) | 17% | 14% | 0.744 | 1.1 | 5.3 |
| | | `ALBoth` | 0.691 ± 0.086 | -0.411 ± 0.114 | -0.107 ± 0.041 (z=-2.58) | 14% | 11% | 0.698 | 1.2 | 9.2 |
| `p17_d_vs_rush` | 192 | `Auto` | 1.342 ± 0.144 | +0.457 ± 0.192 | — | 48% | 61% | 1.120 | 8.9 | 3.7 |
| | | `ALBoth` | 1.244 ± 0.134 | +0.325 ± 0.178 | -0.098 ± 0.045 (z=-2.19) | 48% | 55% | 0.986 | 6.8 | 12.4 |
| | | `ALLocalForce` | 1.227 ± 0.131 | +0.303 ± 0.175 | -0.115 ± 0.038 (z=-3.03) | 47% | 56% | 0.997 | 6.5 | 11.0 |
| | | `Rush` (base) | 0.910 ± 0.032 | — | — | 17% | 14% | — | — | — |

## Conclusions & Decisions (Option A)

1. **Item 302 (`ALCounter`: `adaptive_counter=2, adaptive_upgrades=2`) dropped as a promotion candidate.**
   - Lost vs `Auto` (`-0.036`), vs `Air` (`-0.076`, `z=-1.78`), and dragged `ALBoth` down vs `Turtle` (`-0.063`, `z=-2.37`).
   - Same failure pattern as `SetPv2`: fewer factories (`6.3` vs `7.0` vs Air), fewer mines (`3.5` vs `4.0`), fewer AA turrets (`8.5` vs `9.6`), and lower K/L. Adjusting production/upgrade weights off 5–10% intel (and seeding extra unit types) costs economy more than it gains in composition. Switches remain `0`.
2. **Item 303 (`ALLocalForce`: `local_force=2`) tightened for Rush (`AI_VERSION = 38`).**
   - Positive vs `Auto` (`1.017`, `28%` win, `29%` pts lead, `3314` assets) and flat vs `Turtle` (`1.223`, `50%` pts lead), but lost vs `Rush` (`-0.115 ± 0.038`, `z=-3.03`, `held = 11.0` vs `3.7`).
   - Root causes fixed before Plan 18:
     - `TaskAttack::HasLocalForceSuperiority` ran the stale-target recon hold before checking `turret_count < 2`, stalling attacks on unfortified Rush targets.
     - `AiPlayer::UpdatePriorityTasks` scaled `attack_value_share` globally against the strongest enemy's entire army, hoarding up to 65% of military into one task against Rush. Global scaling removed for mode `2`, and per-target `TaskKillUnit::IsAttackShareLeft` scaling restricted to fortified targets (`turret_count >= 2`).
3. **Next:** Implement Items 304–306 behind switches (`siege_turrets=2`, Plan 8-fitted `adaptive_strategy=N`, `early_repair=2`) and run Test Plan 18.

---

# Set AL Test Plan 18 Results (2026-12-21, `AI_VERSION` = 41)

All `1,216 / 1,216` games finished cleanly (`0` failed, `0` crashes, `0` offer-limit hits, `14` round-limit turns total: `13` in `p18_a_vs_auto`, `1` in `p18_d_vs_rush`).
Bit-for-bit parity confirmed against Plans 16–17: `Auto` `64/64` in Turtle, Air, and Rush; `SetQv2` `64/64` in Turtle (switches `0` and `1` untouched).

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | paired vs Auto ± SE (`z`) | Win % | Pts lead | K/L | Turrets killed | Held gather |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `p18_a_vs_auto` | 512 | `ALSiege` | 1.007 ± 0.061 | +0.009 ± 0.082 | +0.009 ± 0.082 (`+0.11`) | 26% | 20% | 1.022 | 3.9 | 8.2 |
| | | `ALCombo` | 1.004 ± 0.061 | +0.005 ± 0.081 | +0.005 ± 0.081 (`+0.06`) | 24% | 24% | 1.012 | 3.8 | 13.3 |
| | | `ALStrategy` | 1.000 ± 0.062 | +0.000 ± 0.082 | +0.000 ± 0.082 (`+0.00`) | 25% | 25% | 1.000 | 4.0 | 7.0 |
| | | `Auto` (base) | 1.000 ± 0.018 | — | — | 25% | 26% | 0.996 | — | — |
| | | `ALRepair` | 0.993 ± 0.061 | -0.009 ± 0.081 | -0.009 ± 0.081 (`-0.11`) | 27% | 23% | 1.011 | 3.7 | 7.0 |
| `p18_b_vs_turtle` | 256 | `SetQv2` | 1.264 ± 0.078 | +0.352 ± 0.104 | +0.041 ± 0.035 (`+1.18`) | 38% | 48% | 1.079 | 9.8 | 17.0 |
| | | `ALCombo` | 1.240 ± 0.080 | +0.320 ± 0.107 | +0.017 ± 0.038 (`+0.45`) | 36% | 48% | 1.075 | 9.3 | 20.4 |
| | | `Auto` | 1.223 ± 0.084 | +0.297 ± 0.111 | — | 33% | 42% | 1.062 | 9.5 | 6.0 |
| | | `ALSiege` | 1.218 ± 0.078 | +0.291 ± 0.104 | -0.005 ± 0.031 (`-0.16`) | 30% | 38% | 1.064 | 8.6 | 8.6 |
| | | `Turtle` (base) | 0.921 ± 0.019 | — | — | 22% | 19% | — | — | — |
| `p18_c_vs_air` | 256 | `Air` (base) | 1.059 ± 0.036 | — | — | 28% | 28% | — | — | — |
| | | `ALRepair` | 0.879 ± 0.107 | -0.162 ± 0.143 | +0.081 ± 0.072 (`+1.11`) | 22% | 19% | 0.837 | 1.6 | 5.0 |
| | | `ALCombo` | 0.817 ± 0.098 | -0.244 ± 0.131 | +0.019 ± 0.063 (`+0.29`) | 16% | 14% | 0.796 | 1.6 | 8.2 |
| | | `ALStrategy` | 0.798 ± 0.095 | -0.269 ± 0.127 | +0.000 ± 0.000 (`0/64 diff`) | 12% | 14% | 0.792 | 1.6 | 4.8 |
| | | `Auto` | 0.798 ± 0.095 | -0.269 ± 0.127 | — | 12% | 14% | 0.792 | 1.6 | 4.8 |
| `p18_d_vs_rush` | 192 | `Auto` | 1.342 ± 0.144 | +0.457 ± 0.192 | — | 48% | 61% | 1.120 | 9.0 | 3.8 |
| | | `ALRepair` | 1.330 ± 0.135 | +0.440 ± 0.180 | -0.013 ± 0.037 (`-0.34`) | 52% | 61% | 1.122 | 7.7 | 3.9 |
| | | `ALCombo` | 1.265 ± 0.130 | +0.354 ± 0.173 | -0.077 ± 0.056 (`-1.37`) | 52% | 58% | 1.080 | 7.4 | 12.2 |
| | | `Rush` (base) | 0.896 ± 0.031 | — | — | 16% | 13% | — | — | — |

## Conclusions

1. **`ALRepair` (`early_repair=2`, Item 306) is the cleanest arm, but below 2 SE.**
   - Best arm vs Air: `+0.081 ± 0.072` (`z=+1.11`, win `22%` vs `12%`, K/L `0.837` vs `0.792`, ahead in `28` games vs behind in `19`, `17` ties), neutral vs Auto (`-0.009 ± 0.081`) and Rush (`-0.013 ± 0.037`, `+45` assets, win `52%` vs `48%`), with no extra `attacks_held_gather`.
2. **`ALStrategy` (`adaptive_strategy=25`, Item 305) effectively never switched in Plan 18.**
   - `0/64` games diverged from `Auto` in `p18_c_vs_air`, and `30/32` map-seed groups in `p18_a_vs_auto` were identical across all 4 slots (only `2/128` games differed, by 9 assets).
   - At standard resources (`raw_resource=1`), `Auto` starts on `CombinedArms` (`base=60`) on Continent; the enemy-mix bonuses (`+18*c` vs turrets, `+10*c` vs Air) cannot clear the `+18` hysteresis threshold over `Missiles` (`56`) or `Air` (`36`).
3. **`ALSiege` (`siege_turrets=2`, Item 304) is flat vs Auto and slightly behind `Auto` / `SetQv2` vs Turtle.**
   - Best K/L in `p18_a_vs_auto` (`1.022`, `+0.009 ± 0.082`), but trailed `Auto` (`-0.005 ± 0.031`, `8.6` vs `9.5` turrets killed) and `SetQv2` (`+0.041 ± 0.035`) against Turtle.
4. **`ALCombo` (`siege_turrets=2, early_repair=2, local_force=2`) improved on Plan 17 vs Rush but still lagged `Auto`.**
   - Cut Plan 17's Rush regression from `-0.115 ± 0.038 (z=-3.03)` to `-0.077 ± 0.056 (z=-1.37)` (`52%` vs `48%` win), but still held `12.2` attacks per game vs `Auto`'s `3.8` and destroyed fewer turrets (`7.4` vs `9.0`).
5. **Verdict:** No arm clears Set AL's `2 SE` promotion rule. All Set AL switches remain `0`; stock `Auto` stays the default.

---

# Note 2026-12-21: errors clustered by map and seed, plans 16-18 pooled

The slots of one map and seed are not independent, so the errors above are not exact. Clustered, against Auto (rel):

| Arm | rel | z |
|---|---:|---:|
| `ALCounter` (`adaptive_counter=2`, `adaptive_upgrades=2`) | -0.050 | -2.4 |
| `SetPv2` (`adaptive_counter=1`, `adaptive_strategy=25`, `adaptive_upgrades=1`) | -0.055 | -2.5 |
| `ALBoth` (`ALCounter` + `local_force=2`) | -0.065 | -3.6 |
| `ALLocalForce` | -0.017 (Rush -0.115, z -2.6) | |
| `ALStrategy` (`adaptive_strategy`) | 0.000 | |
| `ALSiege`, `ALCombo`, `SiegeRepair`, `SetQv2`, `SetPQ` | -0.010 to +0.011 | |
| `ALRepair` (`early_repair=2`) | +0.012, win +4.2% (z +1.9) | +0.5 |

`adaptive_counter=2`, `adaptive_upgrades=2` and `adaptive_strategy` are removed from the code in AI version 45.
`early_repair=2` is the one candidate left and runs in Test Plan 22 (`set-ak-results.md`).
