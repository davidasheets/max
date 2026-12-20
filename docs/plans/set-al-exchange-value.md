# Set AL: one exchange value for Sets P and Q (items 301-306)

Written 2026-12-20 after the review of Sets P and Q (`set-p-results.md`, `set-q-results.md`, commit 1feb2e29).

## Baseline from Plan 16 (2026-12-20, `AI_VERSION` = 35)

Plan 16 (`1,216 / 1,216` games, `0` crashes, `0` offer-limit hits) locked in the Set AL starting point:

- **Default baseline:** stock **`Auto`** (all P/Q switches = `0`). No Set P or Set Q arm cleared 2 SE over `Auto`.
- **Kept as switch-`1` comparison arms (Plans 17–18):** `SiegeRepair` (`siege_turrets=1, early_repair=1`; `1.019` vs Auto, `+0.013` vs Turtle, `+0.002` vs Air, `-0.058` vs Rush) and `SetQv2` (`+0.041 ± 0.035` vs Turtle, `1.000` vs Auto, `-0.060` vs Rush).
- **Retired as a default candidate:** `SetPv2` (`0.965` vs Auto, `-0.073 ± 0.039` vs Air, `8.1` vs `9.6` AA turrets).
- **Intel calibration (`p16_a_vs_auto`):** `enemy_known_mobile` averaged `2.5/46.2` (`5.3%`) at t50, `9.0/89.1` (`10.1%`) at t100, `11.9/144.1` (`8.3%`) at t150, `16.4/212.5` (`7.7%`) at t200 (`enemy_known_buildings`: `8.5 / 63.5 / 108.2 / 137.9`). `kIntelReference` is calibrated from this to `clamp(8 * turn, 200, 1200)`.

## Why

Sets P and Q each judge combat strength their own way:

| item | how it judges strength today |
|---|---|
| 219 counter-building | per enemy unit: one-shot kill rate x cost ratio x a survival factor, normalised to the mean |
| 221 + 194a upgrades | fixed breakpoint percentages (260, 250, 210, 175 ...) and research multipliers (125-170) |
| 223 + 270 local force | material against material with a fixed 125% margin |
| 222 + 276 siege | the largest turret range around the target only |
| 220 strategy | hand-set scores (35, 45, +30 ...) with a hysteresis of 30 |
| 224 repair | 45% / 55% of hits when the team has any repair site anywhere |

None of them beat Auto measurably (Plans 14, 15). The numbers are guesses, the items can disagree with each other (219
builds against a mix that 223 then misjudges), and material is a poor stand-in for strength: turrets give much more fire
per material than mobile units. Plan 14 also showed that the AI knows only 5-11% of the enemy's mobile units, yet
decisions switch on hard intel thresholds (12, 24, 36 build turns).

Goal: one tested function that answers "how does force A fare against force B", used by every item, and decisions that
scale with how much the team knows.

## Items

| # | Item | Size | Depends on |
|---|---|---|---|
| 301 | Exchange value core: `src/aiexchange.{hpp,cpp}`, pure, unit tested; the enemy model gives an aggregated enemy mix and an intel confidence | M | - |
| 302 | Counter-building (219) and upgrades/research (221, 194a) on the exchange value, scaled by confidence | M | 301 |
| 303 | Local force (223, 270) on the exchange value; recon before committing to an unscouted target | M | 301 |
| 304 | Siege firing squares and holding back without outranging units (222, 276) | M-L | 301 |
| 305 | Strategy (220): blend instead of switch, or scores fitted from Plan 8; retire whichever loses | S-M | 302 |
| 306 | Repair by trip value (224): reachability and distance of the repair site, cached per turn | S | - |

Route: Opus throughout (AI behaviour). Item 301 is purely additive (no switch changes, no `AI_VERSION` bump); items 302-306 each commit separately and raise `AI_VERSION` as their switch arms change.

## 301: the exchange value

### Inputs

`AiUnitCombatStats` as today (attack, shots, range, armor, hits, speed, scan, type, stationary). `AiUnitCombatStats::cost` stays in **build turns** (preserving Set P/Q compatibility and avoiding unit-mismatch footguns); `AiEnemyModel_MaterialCost(stats)` converts build turns to material (`2` stationary, `1` commando/infantry, `3` other mobile, matching `UnitInfo_GetNormalRateBuildCost()`) inside `AiExchange` and `AiEnemyModel`. Values are the team's current values including upgrades (`TeamUnits::GetCurrentUnitValues` for its own, the spotted unit's values for the enemy).

A force is a list of `AiForceEntry { AiUnitCombatStats stats; float count; }` (defined in `aienemymodel.hpp`), aggregated by unit type and identical stats via `AiEnemyModel_MergeForceEntry`, so the cost of a call is (types of A) x (types of B), at most a few hundred pairs, not units x units.

### Unit against unit

Damage follows the game (`UnitsManager_GetAttackDamage`): `dmg = attack - armor`, at least 1; bombers and alien planes do half against submarines. Only targets in the attacker's domain count (`AiEnemyModel_ValidTargetDomain` against `AiEnemyModel_UnitDomain`): artillery does not hit aircraft, AA hits only aircraft.

    dpt(a, t)   = dmg(a, t)                 damage per shot
    kill(a, t)  = shots(a) * min(1, dmg(a, t) / hits(t))   expected targets destroyed per turn

Capping per shot models single-shot overkill while allowing multi-shot units to switch targets between shots so `ROUNDS` upgrades scale accurately.

### Force against force (discrete attrition)

Rather than a lumped `K(A -> B)` ratio (which lets untargetable units inflate `S_A` and lets conditional target shares over-credit rare target domains forever), simulate simultaneous discrete attrition over `sim_rounds = 24` steps of `sim_dt = 0.25` turns (6 turns of combat) on the aggregated `AiForceEntry` lists:

- Each round, each surviving `a[i]` splits its fire across surviving hittable entries `b[j]` proportional to their exposed material (`rem_b[j] * mat(b[j]) * reach(a[i], b[j]) / exposed_b`), so stationary turrets concentrate fire on in-range units instead of standoff units outside their reach. Once all hittable enemies die, `a[i]` stops dealing damage.
- Symmetrically for `b[j]` firing at `a[i]`. Both sides apply losses simultaneously, clamped at 0.
- Edge cases: both empty -> `1.0`; `S_B <= 0` and `S_A > 0` -> `max_exchange`; `S_A <= 0` or `lost_B <= 0` -> `0.0`.
- Otherwise, with `eps = loss_floor_share * S_B` (`loss_floor_share = 0.05`):

      E(A, B) = clamp((lost_B + eps) / (lost_A + eps), 0, max_exchange)

`E > 1`: A wins the exchange. Symmetric forces give exact `E = 1.0`, Lanchester concentration pays (doubling a force beats 2.5x+), untargetable units that deal 0 damage give strictly `0` marginal value, and excess AA stops gaining value once enemy air is dead.

Inside `AiExchange_MarginalValue` and `AiExchange_UpgradeValue`, **material-match** `B`'s counts so `S_B == S_A` (or `cand_mat` when `A` is empty) before simulating; this keeps `E` near the sensitive region around 1.0 instead of saturating at `max_exchange` when only 5-11% of the enemy army is spotted.

### Range

- Effective range is `has_spotter ? range : min(range, scan)` (194b scanner support, measured instead of assumed).
- Stationary defender firing at a mobile attacker, with `target_adv = eff_range(target) - eff_range(attacker)`:
  - `target_adv >= 2`: `stand_off_leak` (default `0.1`)
  - `target_adv == 1`: `lerp(1.0, stand_off_leak, 0.75)` (`0.325` at default `0.1`, `1.0` at `1.0`)
  - `target_adv == 0`: `lerp(1.0, stand_off_leak, 0.12)` (`0.892` at default `0.1`, `1.0` at `1.0`)
  - `target_adv == -1`: `lerp(1.0, stand_off_leak, 0.05)` (`0.955` at default `0.1`, `1.0` at `1.0`)
  - `target_adv <= -2`: `1.0`
  This avoids discounting equal-range tanks, gives multi-step range upgrades partial credit while keeping a clear jump when crossing `+1` / `+2`, and ensures `stand_off_leak = 1.0` disables the standoff bonus completely.
- Mobile unit outranging a mobile target (`adv = eff_range(attacker) - eff_range(target) > 0`):
  `reach = 1 + first_volley * min(1, adv / 2)` (default `first_volley = 0.3`).

All constants live in one struct `AiExchangeParams` with defaults, so tests and the evolve tool (item 129) can tune them.

### API

`AiForceEntry` lives in `src/aienemymodel.hpp`; `AiExchangeParams` and the functions live in `src/aiexchange.hpp`:

    struct AiForceEntry { AiUnitCombatStats stats{}; float count{0.0f}; };
    struct AiExchangeParams {
        float stand_off_leak{0.1f};
        float first_volley{0.3f};
        float max_exchange{8.0f};
        int32_t sim_rounds{24};
        float sim_dt{0.25f};
        float loss_floor_share{0.05f};
    };

    float AiExchange_Value(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                           bool a_has_spotter = true, const AiExchangeParams& params = {});
    /* change of E per material when one unit of `candidate` joins A (B material-matched to A): counter value of 219 */
    float AiExchange_MarginalValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                   const AiUnitCombatStats& candidate, bool a_has_spotter = true,
                                   const AiExchangeParams& params = {});
    /* change of E per gold when every unit of `type` in A gets `step` more of `research_topic` (B material-matched to A) */
    float AiExchange_UpgradeValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                  ResourceID type, int32_t research_topic, int32_t step, int32_t gold_cost,
                                  bool a_has_spotter = true, const AiExchangeParams& params = {});

### Enemy model additions

- `std::vector<AiForceEntry> GetEnemyMix(uint16_t enemy_team = PLAYER_TEAM_MAX) const` (`PLAYER_TEAM_MAX`: all teams), combat units weighted by the existing decay, grouped by identical stats.
- `std::vector<AiForceEntry> GetDefenseNear(int32_t x, int32_t y, int32_t radius) const`: known armed turrets whose reach covers the square plus armed mobile units within the radius, as `EvaluateLocalDefense` collects them.
- `float GetIntelConfidence(uint16_t enemy_team = PLAYER_TEAM_MAX) const` in [0, 1]: `min(1, known_material / kIntelReference)` times average freshness (mobile decay average when mobile entries exist, else stationary recency average). `kIntelReference` = `clamp(8 * turn, 200, 1200)`, calibrated against Plan 16's `enemy_known_mobile` (`5.3%-10.1%` across turns 50-200).
- `float GetLocalIntelConfidence(int32_t x, int32_t y, int32_t radius) const` in [0, 1]: observation-recency confidence near `(x, y)` weighted by material (covering entries within `radius` and turrets reaching `(x, y)`), distinct from team-wide `GetIntelConfidence` and handling turret-only clusters where mobile count is 0.
- Own force: `AiPlayer::GetOwnForce(bool include_stationary = false)` from the team's armed mobile units (plus armed stationary turrets when `include_stationary` is true, for 302 upgrades/research), cached per turn like the model.

### Unit tests (`test/aiexchange.cpp`, `test/aienemymodel.cpp`)

- symmetric forces give E = 1; doubling one side gives >= 2.5 (Lanchester concentration) for equal units;
- armor above attack: damage 1, E strongly against the attacker;
- artillery against aircraft: 0; AA against tanks: 0; bombers against submarines: half;
- artillery (range 6) against gun turrets (range 4): E well above 1 with `stand_off_leak` 0.2, near 1 with 1.0;
- a unit with range above its scan and no spotter loses its range advantage;
- untargetable unit (`FIGHTER` vs ground-only `B`) has `MarginalValue == 0`;
- against 100 Tanks + 1 Bomber, `FIGHTER` marginal value drops near 0 once A already has anti-air to kill the Bomber;
- marginal value: against an air-heavy mix FIGHTER / SP_FLAK rank first; against turrets ARTILLRY / MISSLLCH; against tanks TANK beats SCOUT per material;
- low-sample `B` vs large `A` does not saturate `MarginalValue` to 0;
- upgrade value: shots 1 -> 2 is strongly positive; multi-step range upgrade (6 -> 7 vs turret range 8) is positive and crossing 8 -> 9 jumps higher; unmodeled topics (SPEED, COST) return 0;
- empty A, empty B, both empty, mutually non-hitting forces: finite defined values (no NaN, no division by zero).

## 302: counter-building and upgrades

- Behind `adaptive_counter` = 2 and `adaptive_upgrades` = 2 (1 stays the current algorithm, so the arms compare).
- Counter: for each candidate in the filtered weight table, `m = MarginalValue(own, enemy_mix, candidate)`; multiplier
  `100 * m / mean(m)` clamped to [70, 175], then shrunk toward 100 by confidence: `100 + c * (mult - 100)`. Seeding of
  missing counters (`GetSeedCounterUnits`) only when c >= 0.5 and the seed ranks in the top 3 by m.
- AA turret demand (`TaskDefenseReserve`): from the air share of the mix times c, not a fixed boost.
- Upgrades: for combat-modeled topics (`ATTACK`, `SHOTS`, `RANGE`, `ARMOR`, `HITS`, plus `SCAN` only when `scan < range`), `ConsiderUpgrade` weight times `UpgradeValue / mean UpgradeValue` (clamped `[70, 175]`, shrunk by `c`; fallback to `100%` when mean `<= 0`), using `GetOwnForce(true)` so armed stationary turrets are included. Unmodeled topics (`SPEED`, `COST`, `AMMO`, `RADAR`/`SCANNER` `SCAN`) stay at `100%` of base `AiResearch_Get` weight instead of starving to weight `1`. The fixed breakpoint table goes. Research: the same per topic, summed over the team's fielded types with `count >= 3`. Gold reserve: off (Plan 14 showed it costs).
- Metrics to watch: research_levels, gold converted, factory_idle_turns, losses to air (against Air), AA turrets built.

## 303: local force

- Behind `local_force` = 2.
- Commit when `E(group, GetDefenseNear(target, 10)) >= kCommitExchange` (test 1.2, 1.5); the gather hold (3 turns,
  fortified targets only) and the waiver of the per-unit profit check use the same E.
- Unscouted target (no entry of the defense seen within the last `kStaleTurns`, start 8): call `FindReconUnit` first to borrow an existing scout/scanner/AWAC, and only hold up to 2 turns if one is available/en route (use `RequestReconUnit` only as a longer-term build ask; don't stall 2 turns on every stale target with no scout nearby). With no recon, go on as Auto does (no waiver).
- The fixed group minimum of `AiAttack_HasCoordinatedSuperiority` (144 material since version 35) goes. It only keeps
  single units from passing a 125% material test against a tiny or half-seen defense, and a fixed value is too much
  early (2-3 tanks) and nothing late. In its place: the exchange threshold (a lone unit cannot reach E >= 1.2 against a
  real defense), at least 3 armed units for "together", and a margin that grows with stale intel
  (`kCommitExchange` x (1 + 0.5 x (1 - c)), where `c` is the **local** confidence from `GetLocalIntelConfidence(target, 10)`; no waiver below `c` 0.3).
- Attack size (270): the share is the material that brings E against the target's defense to `kCommitExchange`, found
  by bisection on the scale factor of the own force (guarded when `E <= 0`: fall back to base share, no division by
  zero), clamped as today to [600, 65% of the military value]. Against the strongest enemy when there is no target.
- Flanking: drop the odd-id rotation; units pick approach squares outside the reach of the known turrets (304), which
  spreads them where the defense has gaps.
- Metrics: attacks launched, attacks_held_gather, K/L, turrets destroyed per material lost, first break-in turn
  against Turtle.

## 304: siege firing squares

- Behind `siege_turrets` = 2.
- For a siege attack, reuse `AiAttack_ChooseSiteForAttacker` with a `0`-damage / `!IsCoveredByKnownTurret` constraint so each unit that outranges the turrets picks a safe firing square in range of the target (outside every known turret that can hit its domain); units without such a square (or that cannot outrange the cluster) wait at the gather point. Replaces the stand-off distance widening of `GetSafeDistances` without duplicating site search.
- If the group has no unit that outranges the cluster (by the exchange value with `stand_off_leak`: E below 1 without
  the range term), the attack does not start; it raises the demand for artillery / missile launchers / bombers (bombers
  only when the cluster has no AA) through `TaskObtainUnits` / `AiPlayer` build weights (not `TaskAttackReserve`) and
  waits — skipping/capping the hold if the team has no factory capable of building an outranging unit so attacks cannot
  deadlock.
- 276: rank base-threatening turrets by the material of own buildings in their reach; answer the top one first. Besides
  the strike, offer the build planner an own ARTYTRRT / ANTIMSSL in range of it when that is cheaper than the strike
  force (compare by the exchange value of the turret against the threat) and the build site itself lies outside the
  enemy turret's range and is reachable by a constructor.
- Metrics: turrets destroyed, siege_turns, losses in turret reach, buildings lost to turrets.

## 305: strategy

Two arms, keep the better and retire the other:
- **Blend:** `adaptive_strategy` = 0 with 302 on: the strategy stays, the mix moves by the counter multipliers only.
- **Fitted switch:** `adaptive_strategy` = N with `RecommendStrategy` scores fitted from Plan 8 (8 064 games: each
  strategy against three Auto teams, standard / rich / poor) plus Plans 14-16 opponent mixes (Turtle / Air / Rush, since
  Plan 8 only has Auto opponents). Switch only to strategies whose factories the team has, or when the fitted gain
  exceeds the cost of the new factories. Teams on Auto only, and not evolved strategies (`AiCommander_IsEvolvedStrategy`).

## 306: repair by trip value

- Behind `early_repair` = 2.
- Repair when `unit value * p_die * kRepairBias > trip cost`, with `p_die` taken from the enemy damage potential where the
  unit stands (threat model) against its hits **with a damage-fraction baseline floor** (and keeping the original 25% /
  50% floor) so heavily damaged units standing on a safe square (`GetDamagePotential == 0`) still repair. Trip cost uses
  cached repair-site positions (depot, hangar, dock, barracks, repair unit) with Chebyshev distance / `speed` and
  domain reachability (no per-tick A* pathfinding in `Task_IsRepairDue`), times the unit's material per turn of absence
  (e.g. 1% of its value a turn). No reachable site: the original 25% / 50% rule.
- Repair sites per team cached once a turn (the review's speed note).

## Testing

- Unit tests per item as above; `ctest` stays green; switches off give results identical to version 34 on 12 games
  of a normal spec (`same_result.py`).
- Plan 17 (after 301-303): arms `Auto` (baseline), `adaptive_counter`=2, `local_force`=2, both, `SiegeRepair` (switch `1`), and `SetQv2` (switch `1`), against Auto (versus_first), Turtle, Air and Rush. Plan 18 (after 304-306) the same with siege, repair and strategy.
- Judge each item first by its own metric (above), then by the end score. Promotion to a default only for an arm whose
  paired difference against Auto is above 2 standard errors in one plan and positive in the next (a new seed set);
  arms that look promising but unresolved get more games, the rest are dropped early.
- The evolve tool (item 129) can tune `AiExchangeParams`, `kCommitExchange` and `kIntelReference` once an arm is
  ahead.

## Not in this set

Builder safety and rich ground (Set AK) come after; they can use `GetDefenseNear` and the confidence of 301.
