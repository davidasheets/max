# Set AL: one exchange value for Sets P and Q (items 301-306)

Written 2026-12-20 after the review of Sets P and Q (`set-p-results.md`, `set-q-results.md`, commit 1feb2e29). Start
after Plan 16 is read: its results decide which of the current switches are kept as baselines and which are retired.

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

Route: Opus throughout (AI behaviour). One commit per item; each raises `AI_VERSION` (the switch arms change).

## 301: the exchange value

### Inputs

`AiUnitCombatStats` as today (attack, shots, range, armor, hits, speed, scan, type, stationary) with **cost in
material** (`UnitInfo_GetNormalRateBuildCost`: 3 a build turn for factory units, 2 for buildings, 1 for infantry), the
team's current values including upgrades (`TeamUnits::GetCurrentUnitValues` for its own, the spotted unit's values for
the enemy).

A force is a list of `AiForceEntry { AiUnitCombatStats stats; float count; }`, aggregated by unit type and values, so the
cost of a call is (types of A) x (types of B), at most a few hundred pairs, not units x units.

### Unit against unit

Damage follows the game (`UnitsManager_GetAttackDamage`): `dmg = attack - armor`, at least 1; bombers and alien planes
do half against submarines. Only targets in the attacker's domain count (`AiEnemyModel_ValidTargetDomain` against
`AiEnemyModel_UnitDomain`): artillery does not hit aircraft, AA hits only aircraft.

    dpt(a, t)   = dmg(a, t) * shots(a)                 damage per turn
    kill(a, t)  = min(1, dpt(a, t) / hits(t))           share of one t destroyed per turn

### Force against force (Lanchester)

Material of B that A destroys per turn, with B's mix as the target distribution:

    K(A -> B) = sum over a in A: count(a) * sum over t in B: share_B(t) * kill(a, t) * cost(t) * reach(a, t)

where `share_B(t)` is t's share of B's material among the types a can hit (a unit fires at what it can hit), and
`reach(a, t)` is the range term below. With `S_A`, `S_B` the material of each side:

    T_A = S_B / K(A -> B)       turns for A to destroy B
    T_B = S_A / K(B -> A)       turns for B to destroy A
    E(A, B) = T_B / T_A = (S_A * K(A -> B)) / (S_B * K(B -> A))

`E > 1`: A wins the exchange; `E = 2`: A would destroy B in half the time B needs to destroy A. Since K grows with the
size of a force, E grows with the square of the size ratio (Lanchester's square law): concentration pays, which is what
223 wants. `K(B -> A) = 0` (B cannot hit A at
all) gives `E = kMaxExchange` (e.g. 8).

### Range

- `reach(a, t) = 1` when ranges are equal or both are mobile with similar speed.
- a outranges a **stationary** t: a fires from outside t's reach, so t's fire on a counts only for the share of a's
  units that cannot stand off: in `K(B -> A)` the term for that pair is multiplied by `kStandOffLeak` (start 0.2:
  approach, spotting and pathing errors).
- a outranges a mobile t: a gets the first volley: `reach = 1 + kFirstVolley` (start 0.3).
- Scan below range limits a unit to its scan without a spotter; the caller passes `has_spotter` (a scanner or awac in
  the group) and range is `min(range, scan)` otherwise. This is the 194b scanner support, measured instead of assumed.

All constants live in one struct `AiExchangeParams` with defaults, so tests and the evolve tool (item 129) can tune them.

### API

    struct AiForceEntry { AiUnitCombatStats stats; float count; };
    struct AiExchangeParams { float stand_off_leak{0.2f}; float first_volley{0.3f}; float max_exchange{8.0f}; };

    float AiExchange_Value(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b, bool a_has_spotter,
                           const AiExchangeParams& params = {});
    /* change of E per material when one unit of `candidate` joins A: the counter value of 219 */
    float AiExchange_MarginalValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                   const AiUnitCombatStats& candidate, const AiExchangeParams& params = {});
    /* change of E per gold when every unit of `type` in A gets `step` more of `attribute`: the upgrade value of 221 */
    float AiExchange_UpgradeValue(const std::vector<AiForceEntry>& a, const std::vector<AiForceEntry>& b,
                                  ResourceID type, int32_t attribute, int32_t step, int32_t gold_cost,
                                  const AiExchangeParams& params = {});

### Enemy model additions

- `std::vector<AiForceEntry> GetEnemyMix(uint16_t enemy_team) const` (`PLAYER_TEAM_MAX`: all teams), counts weighted by
  the existing decay, grouped by type and values.
- `std::vector<AiForceEntry> GetDefenseNear(x, y, radius) const`: known turrets whose reach covers the square plus
  mobile units within the radius, as `EvaluateLocalDefense` collects them.
- `float GetIntelConfidence(uint16_t enemy_team) const` in [0, 1]: `min(1, known_material / kIntelReference)` times
  the average decay of the mobile entries. `kIntelReference` from the turn (an enemy fields more later): start with
  `40 * turn`, capped at 6000, checked against the `enemy_true_mobile` / `enemy_known_mobile` metrics of Plan 14-16.
- Own force: `AiPlayer::GetOwnForce()` from the team's armed mobile units, cached per turn like the model.

### Unit tests (`test/aiexchange.cpp`)

- symmetric forces give E = 1; doubling one side gives about 4 (square law) for equal units;
- armor above attack: damage 1, E strongly against the attacker;
- artillery against aircraft: no contribution; AA against tanks: none; bombers against submarines: half;
- artillery (range 6) against gun turrets (range 4): E well above 1 with `stand_off_leak` 0.2, near 1 with 1.0;
- a unit with range above its scan and no spotter loses its range advantage;
- marginal value: against an air-heavy mix FIGHTER / SP_FLAK rank first; against turrets ARTILLRY / MISSLLCH; against
  tanks TANK beats SCOUT per material;
- upgrade value: shots 1 -> 2 doubles a unit's K; range past the enemy turret range jumps (the old breakpoints follow
  from the function: check that they do);
- empty B or no hits on either side: defined values (no NaN, no division by zero).

## 302: counter-building and upgrades

- Behind `adaptive_counter` = 2 and `adaptive_upgrades` = 2 (1 stays the current algorithm, so the arms compare).
- Counter: for each candidate in the filtered weight table, `m = MarginalValue(own, enemy_mix, candidate)`; multiplier
  `100 * m / mean(m)` clamped to [70, 175], then shrunk toward 100 by confidence: `100 + c * (mult - 100)`. Seeding of
  missing counters (`GetSeedCounterUnits`) only when c >= 0.5 and the seed ranks in the top 3 by m.
- AA turret demand (`TaskDefenseReserve`): from the air share of the mix times c, not a fixed boost.
- Upgrades: `ConsiderUpgrade` weight times `UpgradeValue / mean UpgradeValue` of the candidates of that turn, shrunk by
  c; the fixed breakpoint table goes. Research: the same per topic, summed over the team's fielded types with
  `count >= 3`. Gold reserve: off (Plan 14 showed it costs).
- Metrics to watch: research_levels, gold converted, factory_idle_turns, losses to air (against Air), AA turrets built.

## 303: local force

- Behind `local_force` = 2.
- Commit when `E(group, GetDefenseNear(target, 10)) >= kCommitExchange` (test 1.2, 1.5); the gather hold (3 turns,
  fortified targets only) and the waiver of the per-unit profit check use the same E.
- Unscouted target (no entry of the defense seen within the last `kStaleTurns`, start 8): the attack asks for recon
  (`RequestReconUnit`) and holds at most 2 turns; with no recon it goes on as Auto does (no waiver).
- The fixed group minimum of `AiAttack_HasCoordinatedSuperiority` (144 material since version 35) goes. It only keeps
  single units from passing a 125% material test against a tiny or half-seen defense, and a fixed value is too much
  early (2-3 tanks) and nothing late. In its place: the exchange threshold (a lone unit cannot reach E >= 1.2 against a
  real defense: the square law), at least 3 armed units for "together", and a margin that grows with stale intel
  (`kCommitExchange` x (1 + 0.5 x (1 - c)), c the confidence of the defense near the target; no waiver below c 0.3).
- Attack size (270): the share is the material that brings E against the target's defense to `kCommitExchange`, found
  by scaling the own force (E grows with the square of the share), clamped as today to [600, 65% of the military
  value]. Against the strongest enemy when there is no target.
- Flanking: drop the odd-id rotation; units pick approach squares outside the reach of the known turrets (304), which
  spreads them where the defense has gaps.
- Metrics: attacks launched, attacks_held_gather, K/L, turrets destroyed per material lost, first break-in turn
  against Turtle.

## 304: siege firing squares

- Behind `siege_turrets` = 2.
- For a siege attack, each unit that outranges the turrets of the cluster gets a firing square: within its range of the
  target and outside the reach of every known turret that can hit its domain (`IsCoveredByKnownTurret`), nearest by
  path cost; units without such a square wait at the gather point. Replaces the stand-off distance widening of
  `GetSafeDistances`.
- If the group has no unit that outranges the cluster (by the exchange value with `stand_off_leak`: E below 1 without
  the range term), the attack does not start; it raises the demand for artillery / missile launchers / bombers (bombers
  only when the cluster has no AA) through the attack reserve and waits.
- 276: rank base-threatening turrets by the material of own buildings in their reach; answer the top one first. Besides
  the strike, offer the build planner an own ARTYTRRT / ANTIMSSL in range of it when that is cheaper than the strike
  force (compare by the exchange value of the turret against the threat).
- Metrics: turrets destroyed, siege_turns, losses in turret reach, buildings lost to turrets.

## 305: strategy

Two arms, keep the better and retire the other:
- **Blend:** `adaptive_strategy` = 0 with 302 on: the strategy stays, the mix moves by the counter multipliers only.
- **Fitted switch:** `adaptive_strategy` = N with `RecommendStrategy` scores fitted from Plan 8 (8 064 games: each
  strategy against three Auto teams, standard / rich / poor) plus the enemy mix of the opponents in those games
  (from the jsonl class counts). Switch only to strategies whose factories the team has, or when the fitted gain
  exceeds the cost of the new factories. Teams on Auto only, as now.

## 306: repair by trip value

- Behind `early_repair` = 2.
- Repair when `unit value * p_die * kRepairBias > trip cost`, with `p_die` from the enemy damage potential where the
  unit stands (threat model) against its hits, and the trip cost = path turns to the nearest reachable repair site
  (depot, hangar, dock, barracks, repair unit) times the unit's material per turn of absence (e.g. 1% of its value a
  turn). No reachable site: the original 25% / 50% rule.
- Repair sites per team cached once a turn (the review's speed note).

## Testing

- Unit tests per item as above; `ctest` stays green; switches off give results identical to version 34 on 12 games
  of a normal spec (`same_result.py`).
- Plan 17 (after 301-303): arms Auto, `adaptive_counter`=2, `local_force`=2, both, and the best of Plan 16, against
  Auto (versus_first), Turtle, Air and Rush. Plan 18 (after 304-306) the same with siege, repair and strategy.
- Judge each item first by its own metric (above), then by the end score. Promotion to a default only for an arm whose
  paired difference against Auto is above 2 standard errors in one plan and positive in the next (a new seed set);
  arms that look promising but unresolved get more games, the rest are dropped early.
- The evolve tool (item 129) can tune `AiExchangeParams`, `kCommitExchange` and `kIntelReference` once an arm is
  ahead.

## Not in this set

Builder safety and rich ground (Set AK) come after; they can use `GetDefenseNear` and the confidence of 301.
