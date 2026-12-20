# Set Q Test Plan 15 Results (2026-12-20)

Test Plan 15 (`tools/aitest/specs/plan15/`, `1,023 / 1,024` games finished at `AI_VERSION = 33`, `0` offer-limit units,
`14` round-limit turns total, `1` crash caught and fixed below).

## Headline Results

| Experiment | Games | Arm | rel end ± SE | vs base ± SE | Win % | Pts lead | Assets | K/L | Turrets / gm | Held gather |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `p15_a_vs_auto` | 512 | `Siege` (`siege_turrets=1`) | 1.017 ± 0.061 | +0.023 ± 0.081 | 22% | 24% | 3216 | 1.033 | 4.21 | 6.4 |
| | | `EarlyRepair` (`early_repair=1`) | 1.015 ± 0.062 | +0.020 ± 0.083 | 27% | 27% | 3237 | 1.042 | 4.23 | 7.1 |
| | | `Auto` (base) | 1.003 ± 0.017 | — | 25% | 26% | 3201 | 1.001 | 3.88 | ~6.4 |
| | | `SetQ` (all 3) | 0.972 ± 0.058 | -0.038 ± 0.078 | 22% | 21% | 3154 | 0.977 | 3.79 | 10.2 |
| | | `LocalForce` (`local_force=1`) | 0.965 ± 0.058 | -0.046 ± 0.077 | 24% | 22% | 3135 | 0.935 | 3.48 | 10.2 |
| `p15_b_vs_turtle` | 256 | `Siege` | 1.237 ± 0.077 | +0.316 ± 0.103 | 34% | 44% | 4133 | 1.073 | 10.03 | 6.3 |
| | | `Auto` | 1.223 ± 0.084 | +0.297 ± 0.111 | 33% | 42% | 4129 | 1.062 | 9.55 | 6.0 |
| | | `LocalForce` | 1.208 ± 0.075 | +0.277 ± 0.100 | 36% | 48% | 4193 | 0.985 | 9.89 | 11.8 |
| | | `SetQ` (all 3) | 1.197 ± 0.076 | +0.263 ± 0.102 | 38% | 44% | 4138 | 1.066 | 8.97 | 12.7 |
| `p15_c_vs_air` | 128 | `Air` (base) | 1.064 ± 0.052 | — | 29% | 29% | 2896 | 1.069 | 4.18 | — |
| | | `SetQ` (all 3) | 0.820 ± 0.092 | -0.240 ± 0.122 | 16% | 11% | 2360 | 0.820 | 1.75 | 7.7 |
| | | `Auto` | 0.798 ± 0.095 | -0.269 ± 0.127 | 12% | 14% | 2157 | 0.792 | 1.58 | 4.8 |
| `p15_d_vs_rush` | 127 | `Auto` | 1.342 ± 0.144 | +0.457 ± 0.192 | 48% | 61% | 3609 | 1.120 | 8.89 | 3.7 |
| | | `SetQ` (all 3) | 1.275 ± 0.124 | +0.366 ± 0.166 | 54% | 57% | 3609 | 1.098 | 7.22 | 8.5 |

## Findings

1. **`siege_turrets=1` (items 276, 222+194b): no measurable difference** (+0.023 ± 0.081 against `Auto`, far inside
   the noise; the leads below are hints, not results). Ahead of `Auto` in both `p15_a_vs_auto` (`1.017`, K/L `1.033`, `+8.5%` turrets destroyed) and `p15_b_vs_turtle` (`1.237`, K/L `1.073`, `10.03` vs `9.55` turrets destroyed, `100%` survival).
2. **`early_repair=1` (item 224): no measurable difference** (+0.020 ± 0.083 against `Auto`). Highest K/L (`1.042`), highest final assets (`3237`), highest win% (`27%`), highest pts lead (`27%`), `-5.3%` lower losses (`1342` vs `1417`), `+9%` turrets destroyed in `p15_a_vs_auto`, and `0` safety-net triggers.
3. **`local_force=1` (items 223+270): two bugs dragged `SetQ` down.**
   - `AiAttack_HasCoordinatedSuperiority` reused `HasLocalForceSuperiority()`, which returned `true` after the 6-turn gather timeout — letting weak waived attacks bypass `AiAttack_IsAttackProfitable` and trade poorly into turrets (`K/L` `0.935` vs `Auto`, `0.985` vs `Turtle`).
   - Shrinking `task_limit` in `AiPlayer::UpdatePriorityTasks` while holding attacks up to 6 turns doubled `attacks_held_gather` (`6.0 -> 11.8` vs Turtle, `3.7 -> 8.5` vs Rush) and cut total attacks launched by ~30%.
4. **Crash (`p15_d_vs_rush_snow_2_s3_setq_p3`, turn 192, SIGSEGV at `0xf0`).**
   - `PathsManager::DispatchJobs -> TaskPathRequest::Finish -> TaskMove::FullPathResultCallback -> RequestFullPath -> TaskFindPath::Init -> UnitInfo::AddTask -> UnitInfo::GetTask` on a null `passenger` after `TaskMove` was cancelled while a `PathRequest` was in flight.

## Fixes Applied Before Test Plan 16 (`AI_VERSION` stays 33)

- **`src/taskmove.cpp`:** added `if (!move || !move->passenger) { return; }` to `PathResultCallback`, `FullPathResultCallback`, `DirectPathResultCallback`, `BlockedPathResultCallback`, and `ActualPathResultCallback`, plus `if (!passenger) { return; }` in `RequestFullPath`.
- **`src/aiplayer.cpp`:** kept baseline `task_limit` when `local_force` is on; only raise `attack_value_share` using `ComputeScaledAttackShare`.
- **`src/taskattack.{hpp,cpp}` & `src/aiattack.cpp`:** added unwaived `TaskAttack::HasActualLocalSuperiority()` for `AiAttack_HasCoordinatedSuperiority` (with minimum group value `48`); restricted `HasLocalForceSuperiority()` gather holds to fortified sectors (`turret_count >= 2`) with a 3-turn cap; kept `IsGatherShareReached()` timeout at `5`.

## Test Plan 16 (`tools/aitest/specs/plan16/`, 1,216 games)

Confirms `SiegeRepair` (`siege_turrets=1, early_repair=1`), tests fixed `SetQv2`, re-tests `SetPv2`, and tests `SetPQ` combined across `Auto` (512), `Turtle` (256), `Air` (256), and `Rush` (192). All switches stay off by default pending Plan 16 results.

## Review fixes (2026-12-20, `AI_VERSION` 33 -> 34, before Plan 16 ran again)

A review of the Set P and Q code found these, fixed before Plan 16 was started again (its first run was stopped):

- **Cost units:** the enemy model counted cost in build turns, the AI's own force (`TaskAttack::GetUnitValue`,
  `AiPlayer::GetMilitaryValue`) in material (3 a turn for factory units, 2 for buildings, 1 for infantry). The
  local-force checks compared the two, so an attack "outweighed" a defense at about 40% of its value, and the scaled
  attack share (`ComputeScaledAttackShare`) almost never rose above its 600 floor (item 270 did nearly nothing). The
  model now gives the defense (`AiLocalDefense::material_cost`) and the enemy force (`total_combat_material`) in
  material; without a team the share scales with the strongest enemy team, not all of them together.
- **Unknown defense:** `HasActualLocalSuperiority` counted a target with no known defense as outweighed, which let
  groups skip the per-unit profit check against unscouted targets; it is false there now.
- **`early_repair`:** the extra repair pass in `TaskAttack::BeginTurn` repeated what `TaskAttack::Execute`,
  `TaskKillUnit::Execute` and `TaskSupportAttack` already do with the earlier threshold of `Task_IsRepairDue`; removed.
  The cause of the `TaskMove` null-passenger crash was not found; the guards stay.
- **`adaptive_strategy`:** goes through `AiPlayer::SetStrategy` (it skipped the greenhouse and minefield rolls), only
  for teams on Auto and not for evolved strategies, and runs on turns divisible by N.
- **Follow-ups (`AI_VERSION` 35):** the group minimum for attacking together is 144 material (it was 48, a build-turn
  figure); an enemy team the model has not seen counts as 0 instead of falling back to the strongest team.
- **Save and load:** the model held mobile units 25 turns past the team's own spotted-unit memory, and the time of the
  last strategy check was not saved; the model is now exactly the saved spotted units, so a loaded game plays on the
  same.
