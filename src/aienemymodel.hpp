/* Copyright (c) 2026 M.A.X. Port Team
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef AIENEMYMODEL_HPP
#define AIENEMYMODEL_HPP

#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "aiautostrategy.hpp"
#include "enums.hpp"
#include "resourcetable.hpp"

/* Set P (items 218-221, 194a): pure-logic enemy army model, damage-efficiency counter-building, mid-game strategy
 * re-evaluation, and enemy-answering research / breakpoint-aware Gold upgrade scoring. Depends only on plain value
 * structs and standard headers so unit tests exercise it without the full game runtime.
 */

enum AiEnemyClass : uint8_t {
    AI_ENEMY_CLASS_LAND_HEAVY = 0,
    AI_ENEMY_CLASS_LAND_LIGHT,
    AI_ENEMY_CLASS_ARTILLERY,
    AI_ENEMY_CLASS_AIR,
    AI_ENEMY_CLASS_SEA,
    AI_ENEMY_CLASS_TURRET_GUN,
    AI_ENEMY_CLASS_TURRET_AA,
    AI_ENEMY_CLASS_TURRET_MISSILE,
    AI_ENEMY_CLASS_STEALTH,
    AI_ENEMY_CLASS_ECONOMY,
    AI_ENEMY_CLASS_COUNT
};

enum AiTargetDomain : uint32_t {
    AI_DOMAIN_NONE = 0,
    AI_DOMAIN_GROUND = 1u << 0,
    AI_DOMAIN_SEA = 1u << 1,
    AI_DOMAIN_AIR = 1u << 2,
    AI_DOMAIN_STATIONARY = 1u << 3
};

static constexpr uint32_t AI_FACTORY_LAND = 1u << 0;
static constexpr uint32_t AI_FACTORY_AIR = 1u << 1;
static constexpr uint32_t AI_FACTORY_SEA = 1u << 2;

struct AiUnitCombatStats {
    ResourceID unit_type{INVALID_ID};
    int16_t attack{0};
    int16_t shots{0};
    int16_t range{0};
    int16_t armor{0};
    int16_t hits{1};
    int16_t speed{0};
    int16_t scan{0};
    int16_t cost{1};
    bool is_stationary{false};
};

struct AiForceEntry {
    AiUnitCombatStats stats{};
    float count{0.0f};
};

struct AiEnemyObservation {
    uint32_t unit_id{0};
    uint16_t enemy_team{0};
    AiUnitCombatStats stats{};
    AiUnitCombatStats own_reference{};
    bool has_own_reference{false};
    int16_t x{0};
    int16_t y{0};
    int32_t last_seen_turn{0};
    bool visible{false};
};

struct AiKnownTurret {
    uint32_t unit_id{0};
    uint16_t enemy_team{0};
    ResourceID unit_type{INVALID_ID};
    int16_t x{0};
    int16_t y{0};
    int16_t range{0};
    int16_t attack{0};
    int16_t armor{0};
    int16_t hits{1};
    int16_t shots{1};
    bool hits_air{false};
    bool hits_ground{false};
};

struct AiGridPoint {
    int16_t x{0};
    int16_t y{0};
};

struct AiBuildingFootprint {
    int16_t x{0};
    int16_t y{0};
    int32_t material_cost{0};
};

struct AiBaseThreatTurret {
    uint32_t unit_id{0};
    int32_t threatened_material{0};
    int16_t x{0};
    int16_t y{0};
    int16_t range{0};
    ResourceID unit_type{INVALID_ID};
};

struct AiTurretCluster {
    int16_t center_x{0};
    int16_t center_y{0};
    int32_t turret_count{0};
    int32_t aa_turret_count{0};
    int32_t ground_turret_count{0};
    int32_t max_ground_range{0};
    int32_t max_air_range{0};
    int32_t total_cost{0};
    uint32_t nearest_aa_turret_id{0};
    uint32_t nearest_outer_turret_id{0};
};

struct AiLocalDefense {
    /* in build turns; material_cost is total_cost in material, to compare with TaskAttack::GetUnitValue() */
    int32_t total_cost{0};
    int32_t material_cost{0};
    int32_t turret_cost{0};
    int32_t mobile_cost{0};
    int32_t combat_power{0};
    int32_t turret_count{0};
    int32_t aa_turret_count{0};
    int32_t mobile_count{0};
    int32_t max_ground_range{0};
    int32_t max_air_range{0};
};

struct AiEnemyTeamSummary {
    std::array<float, AI_ENEMY_CLASS_COUNT> class_cost{};
    /* cost is counted in build turns; total_combat_material is the same total in material, the unit of the AI's own
     * military value and attack values (TaskAttack::GetUnitValue(), AiPlayer::GetMilitaryValue())
     */
    float total_combat_cost{0.0f};
    float total_combat_material{0.0f};
    float stealth_land_cost{0.0f};
    float stealth_sea_cost{0.0f};
    float better_range_share{0.0f};
    float better_attack_share{0.0f};
    float better_armor_share{0.0f};
    float better_scan_share{0.0f};
    float common_enemy_attack{0.0f};
    float common_enemy_armor{0.0f};
    int32_t max_turret_range{0};
    int32_t max_aa_turret_range{0};
    int32_t max_unit_range{0};
    int32_t known_turret_count{0};

    [[nodiscard]] float ClassShare(AiEnemyClass cls) const {
        return total_combat_cost > 0.0f ? class_cost[cls] / total_combat_cost : 0.0f;
    }

    [[nodiscard]] float TurretShare() const {
        return ClassShare(AI_ENEMY_CLASS_TURRET_GUN) + ClassShare(AI_ENEMY_CLASS_TURRET_AA) +
               ClassShare(AI_ENEMY_CLASS_TURRET_MISSILE);
    }

    [[nodiscard]] float GroundTurretShare() const {
        return ClassShare(AI_ENEMY_CLASS_TURRET_GUN) + ClassShare(AI_ENEMY_CLASS_TURRET_MISSILE);
    }
};

[[nodiscard]] AiEnemyClass AiEnemyModel_ClassifyUnit(ResourceID unit_type);
[[nodiscard]] uint32_t AiEnemyModel_ValidTargetDomain(ResourceID unit_type);
[[nodiscard]] uint32_t AiEnemyModel_UnitDomain(ResourceID unit_type, bool is_stationary);
[[nodiscard]] int32_t AiEnemyModel_MaterialCost(const AiUnitCombatStats& stats);
void AiEnemyModel_MergeForceEntry(std::vector<AiForceEntry>& entries, const AiUnitCombatStats& stats, float count);
[[nodiscard]] int32_t AiEnemyModel_GetGoldReserve(int32_t gold_resource_setting);

class AiEnemyModel {
    std::map<uint32_t, AiEnemyObservation> observations;
    std::vector<AiKnownTurret> turrets;
    std::map<uint16_t, AiEnemyTeamSummary> per_enemy;
    AiEnemyTeamSummary all_enemies{};
    int32_t last_synced_turn{-1};

    void RebuildSummaries(int32_t current_turn);
    [[nodiscard]] float ComputeDecay(const AiEnemyObservation& obs, int32_t current_turn) const;

public:
    void Reset();
    void RecordObservation(const AiEnemyObservation& obs);
    void RemoveSeenDestroyed(uint32_t unit_id);
    void SyncFromSpotted(const std::vector<AiEnemyObservation>& spotted, int32_t current_turn);

    [[nodiscard]] const AiEnemyTeamSummary& GetAllEnemies() const { return all_enemies; }
    [[nodiscard]] const AiEnemyTeamSummary* GetEnemy(uint16_t enemy_team) const;
    [[nodiscard]] const std::vector<AiKnownTurret>& GetKnownTurrets() const { return turrets; }
    [[nodiscard]] size_t GetObservationCount() const { return observations.size(); }

    [[nodiscard]] int32_t CountTurretsNear(int32_t x, int32_t y, int32_t radius, bool ground_only) const;
    [[nodiscard]] bool IsCoveredByKnownTurret(int32_t x, int32_t y, bool is_air) const;

    /* Set Q (items 222, 223, 270, 276): turret clusters, base-threatening turrets, local defense, scaled attack share. */
    [[nodiscard]] AiTurretCluster AnalyzeTurretCluster(int32_t target_x, int32_t target_y, int32_t radius,
                                                       int32_t approach_x, int32_t approach_y) const;
    [[nodiscard]] std::vector<uint32_t> FindBaseThreateningTurrets(
        const std::vector<AiGridPoint>& friendly_buildings, int32_t buffer_squares) const;
    /* Set AL (item 304): base-threatening turrets ranked descending by total own-building material in reach. */
    [[nodiscard]] std::vector<AiBaseThreatTurret> RankBaseThreateningTurrets(
        const std::vector<AiBuildingFootprint>& friendly_buildings, int32_t buffer_squares) const;
    [[nodiscard]] AiLocalDefense EvaluateLocalDefense(int32_t x, int32_t y, int32_t radius) const;
    /* Set AL (item 301): aggregated forces and intel confidence for the exchange value. */
    [[nodiscard]] std::vector<AiForceEntry> GetEnemyMix(uint16_t enemy_team = PLAYER_TEAM_MAX) const;
    [[nodiscard]] std::vector<AiForceEntry> GetDefenseNear(int32_t x, int32_t y, int32_t radius) const;
    [[nodiscard]] float GetIntelConfidence(uint16_t enemy_team = PLAYER_TEAM_MAX) const;
    [[nodiscard]] float GetLocalIntelConfidence(int32_t x, int32_t y, int32_t radius) const;
    /* in material; for a team without a summary (PLAYER_TEAM_MAX) the strongest enemy team */
    [[nodiscard]] int32_t GetEnemyMilitaryAndDefenseCost(uint16_t enemy_team) const;
    /* all three values in material: own military value, the result and \p local_defense_cost (material_cost) */
    [[nodiscard]] int32_t ComputeScaledAttackShare(int32_t own_military_value, uint16_t enemy_team,
                                                   int32_t local_defense_cost) const;
    [[nodiscard]] int32_t GetAirDefenseBoostPercent() const;

    /* Item 219: percentage multipliers per candidate (clamped to [70, 175]; 100 when total_combat_cost < 24). */
    [[nodiscard]] std::vector<int32_t> ComputeCounterMultipliers(
        const std::vector<AiUnitCombatStats>& candidates) const;
    [[nodiscard]] std::vector<ResourceID> GetSeedCounterUnits(bool allow_sea) const;

    /* Item 220: mid-game strategy recommendation with hysteresis. */
    [[nodiscard]] int32_t RecommendStrategy(int32_t current_strategy, AiMapKind map_kind, bool has_water) const;
    /* Set AL (item 305): Plan 8-fitted strategy scores with resource richness, factory ownership and confidence. */
    [[nodiscard]] int32_t RecommendStrategyFitted(int32_t current_strategy, AiMapKind map_kind, int32_t raw_resource,
                                                  bool has_water, uint32_t owned_factory_mask, float confidence) const;

    /* Items 221 + 194a: research weight multipliers ([80, 170]) and breakpoint upgrade multipliers ([50, 260]). */
    [[nodiscard]] int32_t GetResearchWeightPercent(int32_t research_topic, int32_t own_max_siege_range,
                                                   int32_t own_avg_attack, int32_t own_avg_armor,
                                                   int32_t current_turn) const;
    [[nodiscard]] int32_t GetUpgradeBreakpointPercent(const AiUnitCombatStats& unit, int32_t research_topic,
                                                      int32_t step) const;
};

#endif /* AIENEMYMODEL_HPP */
