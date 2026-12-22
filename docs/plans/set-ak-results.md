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

---

# Set AK Test Plan 20 Results (2026-12-21, `AI_VERSION` = 43)

All `1,280 / 1,280` games finished cleanly (`0` failed, `0` crashes, `0` offer-limit hits, `22` round-limit turns total).
Parity restored **100%**: `p20_d_vs_rush` `Auto` (seeds `1..4`) matched Plan 18 `Auto` **`64 / 64` bit-for-bit**.

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | paired vs Auto ± SE (`z`) | Assets diff | Win % (diff) | Pts lead | K/L | Mines |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `p20_a_vs_auto` *(seeds 5..8)* | 384 | **`AKRichv2`** (`=1`) | **1.053 ± 0.064** | **+0.071 ± 0.085** | **+0.071 ± 0.085 (`+0.83`)** | **+322** | **30%** (+6%) | **27%** | 0.997 | **6.2** |
| | | `AKRichTurrets` (`=3`) | 1.029 ± 0.058 | +0.039 ± 0.077 | +0.039 ± 0.077 (`+0.50`) | +180 | 27% (+3%) | 28% | 1.024 | 6.1 |
| | | `AKRichMines` (`=2`) | 1.020 ± 0.067 | +0.027 ± 0.089 | +0.027 ± 0.089 (`+0.30`) | +58 | 27% (+3%) | 26% | 0.959 | 6.1 |
| | | `Auto` (base) | 0.989 ± 0.020 | — | — | — | 24% | 24% | 1.003 | 5.6 |
| `p20_b_vs_turtle` *(seeds 5..8)* | 256 | **`AKRichMines`** | **1.177 ± 0.061** | **+0.235 ± 0.082** | **`+0.058 ± 0.028 (+2.08)`** | **+328** | **38%** (+12.5%) | 42% | 1.056 | **8.2** |
| | | `Auto` | 1.119 ± 0.058 | +0.158 ± 0.077 | — | — | 25% | 45% | 1.065 | 7.4 |
| | | `AKRichv2` | 1.113 ± 0.062 | +0.151 ± 0.083 | -0.006 ± 0.047 (`-0.12`) | +132 | 34% (+9.4%) | 34% | 1.085 | 7.9 |
| | | `AKRichTurrets` | 1.102 ± 0.056 | +0.136 ± 0.074 | -0.017 ± 0.041 (`-0.41`) | +45 | 31% (+6.2%) | 39% | 1.120 | 7.6 |
| | | `Turtle` (base) | 0.957 ± 0.017 | — | — | — | 23% | 20% | — | — |
| `p20_c_vs_air` *(seeds 5..8)* | 256 | `Air` (base) | 1.024 ± 0.033 | — | — | — | 27% | 30% | — | — |
| | | **`AKRichv2`** | **0.983 ± 0.096** | **-0.022 ± 0.128** | **+0.085 ± 0.084 (`+1.01`)** | **+213** | 20% (+1.6%) | 8% | 0.828 | **5.2** |
| | | `AKRichTurrets` | 0.925 ± 0.081 | -0.101 ± 0.108 | +0.027 ± 0.069 (`+0.39`) | +30 | 16% (-3.1%) | 8% | 0.828 | 4.5 |
| | | `AKRichMines` | 0.900 ± 0.111 | -0.133 ± 0.147 | +0.002 ± 0.061 (`+0.04`) | +51 | 23% (+4.7%) | 11% | 0.841 | 4.9 |
| | | `Auto` | 0.898 ± 0.094 | -0.136 ± 0.125 | — | — | 19% | 14% | 0.880 | 4.6 |
| `p20_d_vs_rush` *(seeds 1..6)* | 384 | **`AKRichv2`** | **1.373 ± 0.114** | **+0.497 ± 0.151** | **+0.074 ± 0.074 (`+1.00`)** | **+433** | **55%** (+7.3%) | 60% | **1.168** | **7.7** |
| | | `Auto` | 1.299 ± 0.114 | +0.399 ± 0.151 | — | — | 48% | 61% | 1.140 | 6.8 |
| | | `AKRichTurrets` | 1.290 ± 0.103 | +0.386 ± 0.137 | -0.009 ± 0.076 (`-0.12`) | +159 | 53% (+5.2%) | 62% | 1.073 | 6.9 |
| | | `AKRichMines` | 1.288 ± 0.113 | +0.383 ± 0.150 | -0.011 ± 0.037 (`-0.30`) | +163 | 55% (+7.3%) | 58% | 1.054 | 7.1 |
| | | `Rush` (base) | 0.896 ± 0.022 | — | — | — | 16% | 13% | — | — |

### Pooled Across All 4 Matchups (`352` paired games per arm)

| Arm | `d_rel ± SE` (`z`) | `d_assets ± SE` (`z`) | `d_win ± SE` (`z`) |
|---|---:|---:|---:|
| **`AKRichv2` (`hold_rich_ground=1`)** | **`+0.0603 ± 0.0409 (+1.47)`** | **`+282.7 ± 109.3 (+2.59)`** | **`+6.6% ± 2.7% (+2.41)`** |
| `AKRichMines` (`=2`) | `+0.0177 ± 0.0362 (+0.49)` | `+154.9 ± 99.3 (+1.56)` | `+5.9% ± 2.4% (+2.45)` |
| `AKRichTurrets` (`=3`) | `+0.0134 ± 0.0377 (+0.36)` | `+117.4 ± 96.6 (+1.22)` | `+3.1% ± 2.7% (+1.17)` |

## Decision (`AI_VERSION` = 44)

- **Promoted `hold_rich_ground = 1` (`AKRichv2`) to default and closed Set AK.**
  - Island fix (`AiChokepoint_BuildLandReachableMask`) flipped `G1/D1/S1/C1` vs `Auto` from `0.928` (`-0.095`) in Plan 19 to `1.102` (`+0.136`, `31.2%` win, K/L `1.012`), while Continent stayed positive (`1.004`, `29.7%` win).
  - Rush-opening guard (`turn >= 45`, `>= 2` ground turrets, no enemy within 16, chokepoints `turn >= 30`) flipped Rush from `-0.164` (`z=-1.60`) in Plan 19 to `+0.074 ± 0.074` (`+433` assets, `+7.3%` win, K/L `1.168 vs 1.140`; seeds `1..4`: `+0.005`, fresh seeds `5..6`: **`+0.211 ± 0.071, z=+2.99`**).
  - Both halves reinforce each other: `AKRichMines` cleared `2 SE` vs Turtle (`+0.058 ± 0.028, z=+2.08`), `AKRichTurrets` boosted Islands (`+0.130`) and K/L (`1.024` Auto, `1.120` Turtle), and `AKRichv2` beat both individually across pooled assets (`z=+2.59`) and win rate (`z=+2.41`) with zero matchup regressions.
  - Switch `hold_rich_ground=0` remains available in autoplay to compare against the previous rule.

> **Corrections (2026-12-21).** The errors above treat the four slots of one map and seed as independent games; clustered
> by map and seed the pooled `AKRichv2` is `+0.060 ± 0.033` (`z=+1.8`), assets `+283` (`z=+3.3`), win `+6.6%` (`z=+2.7`),
> victory points `-8.4` (`z=-0.8`). The "island fix" is not what the data shows: of `G1/D1/S1/C1` only DESERT_1 is not a
> continent by the game's own map kind (it is mixed), and none is an island map. By map kind, Plan 19 -> Plan 20 vs `Auto`:
> continent `-0.016 -> +0.061`, mixed (DESERT_1) `+0.031 -> +0.150`, islands (SNOW_2) `+0.046 -> +0.049`; SNOW_1 (`+0.37`), a
> continent, drives the change. "Zero matchup regressions" holds within the errors only (Turtle `-0.006`).

---

# Set AK Test Plan 21 Results (2026-12-21, `AI_VERSION` = 44)

All `1,280 / 1,280` games finished (16 turns ended by the round limit, 3 units offered too often). `OldAuto` =
`hold_rich_ground=0` against three stock Auto teams, 256 games, 8 maps x 2 seeds, errors clustered by map and seed
(`plan_report.py`, "Paired with Auto"):

| Measure | OldAuto minus Auto | SE | z |
|---|---:|---:|---:|
| rel assets | -0.130 | 0.026 | -5.0 |
| assets | -518 | 91 | -5.7 |
| win % | -7.8 | 2.3 | -3.3 |
| victory points | -29.6 | 12.6 | -2.3 |

| Group | rel | SE | z |
|---|---:|---:|---:|
| continent / islands | -0.160 / -0.101 | 0.046 / 0.023 | -3.5 / -4.5 |
| standard / rich resources | -0.078 / -0.182 | 0.032 / 0.044 | -2.5 / -4.1 |
| start gold 150 / 250 | -0.106 / -0.154 | 0.050 / 0.027 | -2.1 / -5.6 |

**`hold_rich_ground=1` stays the default:** it is ahead in every group tested. The differences between the groups are
not significant (`z` at most 1.8). Not tested: poor resources, mixed maps, and Turtle, Air and Rush on rich ground or
with 250 gold. The other arm, `Auto295`, is in `ai-auto-strategy-193.md`.

# AI version 45 and Test Plan 22

- `builder_safety` (226) is removed from the code.
- The enemy check before a rich claim looks within 16 squares of the base (`building_site`), while the mine can be 22 or
  more squares away. `hold_rich_ground=4` is mode 1 with the check at each mine site: a mine near enemies is not
  claimed, and enemies near the base no longer stop a claim on a quiet side. The default stays 1 until Plan 22 is read;
  stock Auto plays as in version 44 (24 games of Plan 21 played again, all the same).
- **Test Plan 22** (`tools/aitest/specs/plan22`, 4,416 games, about 6 hours by the pace of Plan 21): `tools\aitest\run_plan.bat tools/aitest/specs/plan22`

| Part | Choice |
|---|---|
| Arms | `Auto` (reference), `OldAuto` (`hold_rich_ground=0`), `Site` (`=4`), `Repair` (`early_repair=2`), `New` (`Site` + `Repair`) |
| Opponents | Auto 1,536 games; Turtle, Air, Rush 960 each |
| Settings | poor, standard, rich x start gold 150, 250; each with its own seeds (21-32 vs Auto, 33-38 vs the styles) |
| Maps | none of plans 19-21 but DESERT_1: continent GREEN_1 SNOW_4 CRATER_1, mixed DESERT_1 DESERT_4, islands GREEN_4 SNOW_3 CRATER_3 |

Rules set before the run, read from "All experiments together" (rel):

1. `Site` becomes the default when it is not worse than Auto (`z` above -1) overall and has no opponent, map kind or
   resource group below `z` -2: it is a safety fix, so no gain is asked of it.
2. `Repair` becomes the default when it is ahead with `z` of 2 or more overall and no such group is below `z` -2.
3. If both pass, `New` must also not be behind Auto; otherwise only the better one is taken.
4. `hold_rich_ground` stays on unless `OldAuto` is ahead of Auto with `z` of 2 or more; when that is so only in one
   resource group (poor is the one to watch), it is switched off for that group after a check on new seeds.

## Results of Test Plan 22 (played 2026-12-21 to 22, 4,416 games, none failed)

Difference to Auto over all four opponents, 960 games per arm (`z` in brackets):

| Arm | rel | assets | win % | Rule | Outcome |
|---|---|---|---|---|---|
| `Site` | +0.002 (+0.8) | +0 (+0.1) | -0.4 (-1.2) | 1 | **passes**: not worse, lowest group `z` -0.8 (mixed maps) |
| `Repair` | -0.000 (-0.0) | -9 (-0.4) | -0.8 (-0.9) | 2 | **fails**: needed `z` 2; best group is poor, +0.020 (+1.8) |
| `New` | +0.001 (+0.1) | -10 (-0.4) | -0.3 (-0.4) | 3 | does not apply, `Repair` failed |
| `OldAuto` | -0.030 (-1.6) | -181 (-4.0) | -4.5 (-3.3) | 4 | `hold_rich_ground` **stays on**, also on poor maps (-0.034, -1.2) |

- `Site` seldom changes a game: 502 of the 576 games against Turtle, Air and Rush ended the same as with Auto.
- The gain of `hold_rich_ground` in rel is smaller than in Plan 21 (0.130 there), on other maps and with other
  opponents. Assets and wins still show it clearly.
- Against Auto, `Repair` and `New` survive a little less often (-1.5 and -1.4 points, both `z` -2.0).
- **Nothing is switched yet.** The default changes only after Plan 23, by its rules 1 to 3: `Site` as a candidate that
  passed, `Repair` and `New` as arms that failed and could still be rescued.

# Test Plan 23: the presets, large elimination games

Plan 22 has no elimination games and no Builder team (Auto never picks Builder; Vanguard and Apex are there only when
Auto picks them). Builder won 60% of its games in Plan 228: 144x144 maps, rich, 250 gold, elimination. Plan 23 plays the
Plan 22 candidates in those games against the full presets (`profile`: own economy, research, phases and Commander).

**Test Plan 23** (`tools/aitest/specs/plan23`, 1,280 games of 250 turns, AI version 45, run after Plan 22):
`tools\aitest\run_plan.bat tools/aitest/specs/plan23`

| Part | Choice |
|---|---|
| Arms | `Auto` (reference), `Site` (`hold_rich_ground=4`), `Repair` (`early_repair=2`), `New` (both); one arm team against three preset teams (a to d) |
| `p23_a_vs_builder` | Builder; every team has its own clan and start units, as in the game (seeds 41, 42) |
| `p23_b_vs_builder_ef` | Builder; every team has Axis Inc. and the Engineers Full start, as in Plan 228 (seeds 43, 44) |
| `p23_c_vs_vanguard` | Vanguard; own clan and start units (seeds 45, 46) |
| `p23_d_vs_apex` | Apex; own clan and start units (seeds 47, 48) |
| `p23_e_builder_vs_auto` | the other way round: one Builder team without (`Builder`) and with `early_repair=2` (`BuilderRepair`) against three Auto teams; own clan and start units (seeds 49 to 52, 128 games per arm) |
| Maps | the eight `ELIM144_*` maps, rich, 250 gold, elimination |

With Axis Inc. Auto cannot pick Vanguard, Apex or Fast attack (they are not strategies of that clan), so only
`p23_b` has the fixed clan.

Builder teams play with the switch `counter_build=1`: the game counts armed enemy units twice for a Builder team, but
not in autoplay (Plan 228 played Builder without it).

`hold_rich_ground=4` is not in part e: it changed nothing in eleven pairs of Builder games before the plan (five maps at
150 turns, four of them again at 250 turns, two with `counter_build=1`; the same assets for every team). Builder seldom meets the conditions of a
rich claim (two ground turrets, a heavy vehicle factory, no mine waiting).

All arms are played whatever Plan 22 says, so the plan can start as soon as Plan 22 has finished. Each arm of parts
a to d is 64 games. Time: about 10 hours by the pace of Plan 228, up to 20 by four test games played beside Plan 22 (454 to 806 s
each). Change no default before both plans are played: that raises the AI version, and `Auto` would no longer be the same
reference.

Rules set before the run. Parts a to d (does it help Auto) are read from "All experiments together", part e (does it
help Builder) from its own table, "Paired with Builder". "Ahead" and "behind" are `z` of 2 or more and -2 or less in
rel or alive.

1. An arm that passed Plan 22 and is not behind here, over parts a to d or against one opponent, becomes the default.
2. An arm that passed Plan 22 but is behind here becomes the default only for games that are not elimination.
3. An arm that failed Plan 22 but is ahead here, over parts a to d, against one opponent or in part e, is not dropped: it
   is played again on new seeds, only in the setup where it won. With many arms, opponents and measures a few pass `z` 2
   by chance. When it is ahead again it is switched on for that case only (for example Builder, or elimination games).
4. If `BuilderRepair` is behind, `early_repair` stays off for Builder, also when it becomes the default for the others.
5. The plan is small: 64 games per arm and part on 16 map and seed pairs (part e 128 on 32). It finds large effects, not small ones.

## Results of Test Plan 23 (played 2026-12-22, 1,280 games, none failed)

Parts a to d, difference to Auto, 256 games per arm (`z` in brackets):

| Arm | rel | alive % | assets | win % | Rule | Outcome |
|---|---|---|---|---|---|---|
| `Site` | +0.019 (+1.4) | -0.4 (-0.3) | +172 (+1.6) | -3.1 (-2.0) | 1 | **becomes the default**: passed Plan 22, not behind here overall or against one opponent |
| `Repair` | +0.011 (+0.5) | -0.8 (-0.5) | +39 (+0.3) | -2.3 (-1.1) | 3 | **dropped**: failed Plan 22, not ahead anywhere |
| `New` | -0.002 (-0.1) | +0.0 (+0.0) | -18 (-0.1) | -0.8 (-0.4) | 3 | **dropped**, the same |

- **Part e:** `BuilderRepair` against `Builder` (128 games each): rel -0.049 (-1.7), alive -1.6 (-0.8). Not ahead, so
  `early_repair` is not rescued for Builder either. It stays off everywhere.
- **`Site` and wins:** the rules do not count wins. A win is the highest asset value at turn 250. 14 of 256 games changed
  hands, 11 of them away from `Site`; its mean rank is 0.047 worse (`z` +1.9) while its assets are higher. 6 of the 14
  are in part b. Plan 22 had -0.4 (`z` -1.2). With this many measures one `z` of -2.0 is expected by chance now and
  then, but it is the number to watch in the next plan.
- **The presets against Auto** (one Auto team against three preset teams; not a question of the plan, and the errors are
  not clustered by map and seed): Auto is ahead of Vanguard by 0.35 +/- 0.12 rel and of Apex by 0.59 +/- 0.15. Against Builder it is
  about even: +0.20 +/- 0.11 with own clans, -0.08 +/- 0.15 with the fixed clan, and one Builder team against three Auto
  teams is at -0.09 +/- 0.13. Builder won 30% of those games, not the 60% of Plan 228 (other clans, start units and
  `counter_build`).
- **Switched on David's word (2026-12-22):** `hold_rich_ground=4` is the default, AI version 46. It now holds for every
  computer team; in the plans only the arm team had it. Checked in four positions of Plan 23, 90 turns: with the rivals
  set to `hold_rich_ground=1` the games are the same as the stored `Site` games, with all teams at 1 as the `Auto` games.
