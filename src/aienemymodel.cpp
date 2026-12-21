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

#include "aienemymodel.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool IsAirType(ResourceID unit_type) {
    return unit_type == FIGHTER || unit_type == BOMBER || unit_type == ALNPLANE || unit_type == AWAC ||
           unit_type == AIRTRANS;
}

bool IsSeaType(ResourceID unit_type) {
    return unit_type == FASTBOAT || unit_type == CORVETTE || unit_type == BATTLSHP || unit_type == MSSLBOAT ||
           unit_type == JUGGRNT || unit_type == SUBMARNE || unit_type == SEATRANS || unit_type == CARGOSHP;
}

bool IsTurretType(ResourceID unit_type) {
    return unit_type == GUNTURRT || unit_type == ARTYTRRT || unit_type == ANTIAIR || unit_type == ANTIMSSL;
}

bool IsPureAntiAirType(ResourceID unit_type) {
    return unit_type == FIGHTER || unit_type == SP_FLAK || unit_type == ANTIAIR || unit_type == FASTBOAT;
}

bool IsRangedUpgradeUnit(ResourceID unit_type) {
    return unit_type == ARTILLRY || unit_type == MISSLLCH || unit_type == ROCKTLCH || unit_type == MSSLBOAT ||
           unit_type == BATTLSHP || unit_type == BOMBER || unit_type == ANTIMSSL || unit_type == GUNTURRT ||
           unit_type == ARTYTRRT || unit_type == ANTIAIR || unit_type == TANK;
}

bool IsReconOrStealthCounterUnit(ResourceID unit_type) {
    return unit_type == SCANNER || unit_type == RADAR || unit_type == AWAC || unit_type == FASTBOAT ||
           unit_type == SCOUT || unit_type == CORVETTE || unit_type == INFANTRY;
}

bool IsCombatClass(AiEnemyClass cls) { return cls != AI_ENEMY_CLASS_ECONOMY; }

/* material per build turn at normal speed, as UnitInfo_GetNormalRateBuildCost() counts it: a constructor uses 2 a turn,
 * a training hall 1 and the factories 3; the attack census and the military value of the AI count units this way
 */
int32_t MaterialPerTurn(ResourceID unit_type, bool is_stationary) {
    if (is_stationary) {
        return 2;
    }
    if (unit_type == COMMANDO || unit_type == INFANTRY) {
        return 1;
    }
    return 3;
}

struct SummaryAccum {
    AiEnemyTeamSummary summary{};
    float armed_cost{0.0f};
    float ground_attacker_cost{0.0f};
    float ground_attack_sum{0.0f};
    float armor_weight_sum{0.0f};
    float armor_sum{0.0f};
    float ref_cost{0.0f};
    float ref_armed_cost{0.0f};
    float better_range_cost{0.0f};
    float better_attack_cost{0.0f};
    float better_armor_cost{0.0f};
    float better_scan_cost{0.0f};

    void Add(const AiEnemyObservation& obs, float weight) {
        if (weight <= 0.0f) {
            return;
        }

        const AiEnemyClass cls = AiEnemyModel_ClassifyUnit(obs.stats.unit_type);
        summary.class_cost[cls] += weight;

        if (!IsCombatClass(cls)) {
            return;
        }

        summary.total_combat_cost += weight;
        summary.total_combat_material +=
            weight * static_cast<float>(MaterialPerTurn(obs.stats.unit_type, obs.stats.is_stationary));
        armor_weight_sum += weight;
        armor_sum += weight * static_cast<float>(obs.stats.armor);

        if (obs.stats.unit_type == COMMANDO) {
            summary.stealth_land_cost += weight;
        } else if (obs.stats.unit_type == SUBMARNE) {
            summary.stealth_sea_cost += weight;
        }

        const bool is_armed = obs.stats.attack > 0;
        const uint32_t valid_targets = AiEnemyModel_ValidTargetDomain(obs.stats.unit_type);
        const bool hits_ground = (valid_targets & (AI_DOMAIN_GROUND | AI_DOMAIN_STATIONARY)) != 0;
        const bool hits_air = (valid_targets & AI_DOMAIN_AIR) != 0;

        if (is_armed) {
            armed_cost += weight;
            if (obs.stats.range > summary.max_unit_range) {
                summary.max_unit_range = obs.stats.range;
            }
            if (hits_ground) {
                ground_attacker_cost += weight;
                ground_attack_sum += weight * static_cast<float>(obs.stats.attack);
            }
        }

        if (obs.stats.is_stationary && IsTurretType(obs.stats.unit_type)) {
            ++summary.known_turret_count;
            if (hits_ground && obs.stats.range > summary.max_turret_range) {
                summary.max_turret_range = obs.stats.range;
            }
            if (hits_air && obs.stats.range > summary.max_aa_turret_range) {
                summary.max_aa_turret_range = obs.stats.range;
            }
        }

        if (obs.has_own_reference) {
            ref_cost += weight;
            if (obs.stats.armor > obs.own_reference.armor) {
                better_armor_cost += weight;
            }
            if (obs.stats.scan > obs.own_reference.scan) {
                better_scan_cost += weight;
            }
            if (is_armed) {
                ref_armed_cost += weight;
                if (obs.stats.range > obs.own_reference.range) {
                    better_range_cost += weight;
                }
                if (obs.stats.attack > obs.own_reference.attack) {
                    better_attack_cost += weight;
                }
            }
        }
    }

    AiEnemyTeamSummary Finalize() const {
        AiEnemyTeamSummary out = summary;
        if (ground_attacker_cost > 0.0f) {
            out.common_enemy_attack = ground_attack_sum / ground_attacker_cost;
        }
        if (armor_weight_sum > 0.0f) {
            out.common_enemy_armor = armor_sum / armor_weight_sum;
        }
        if (ref_cost > 0.0f) {
            out.better_armor_share = better_armor_cost / ref_cost;
            out.better_scan_share = better_scan_cost / ref_cost;
        }
        if (ref_armed_cost > 0.0f) {
            out.better_range_share = better_range_cost / ref_armed_cost;
            out.better_attack_share = better_attack_cost / ref_armed_cost;
        }
        return out;
    }
};

}  // namespace

AiEnemyClass AiEnemyModel_ClassifyUnit(ResourceID unit_type) {
    switch (unit_type) {
        case TANK:
        case ALNTANK:
            return AI_ENEMY_CLASS_LAND_HEAVY;

        case SCOUT:
        case INFANTRY:
            return AI_ENEMY_CLASS_LAND_LIGHT;

        case ARTILLRY:
        case ALNASGUN:
        case ROCKTLCH:
        case MISSLLCH:
            return AI_ENEMY_CLASS_ARTILLERY;

        case FIGHTER:
        case BOMBER:
        case ALNPLANE:
        case AWAC:
        case AIRTRANS:
            return AI_ENEMY_CLASS_AIR;

        case FASTBOAT:
        case CORVETTE:
        case BATTLSHP:
        case MSSLBOAT:
        case JUGGRNT:
        case SEATRANS:
        case CARGOSHP:
            return AI_ENEMY_CLASS_SEA;

        case GUNTURRT:
        case ARTYTRRT:
            return AI_ENEMY_CLASS_TURRET_GUN;

        case ANTIAIR:
        case SP_FLAK:
            return AI_ENEMY_CLASS_TURRET_AA;

        case ANTIMSSL:
            return AI_ENEMY_CLASS_TURRET_MISSILE;

        case COMMANDO:
        case SUBMARNE:
            return AI_ENEMY_CLASS_STEALTH;

        default:
            return AI_ENEMY_CLASS_ECONOMY;
    }
}

uint32_t AiEnemyModel_ValidTargetDomain(ResourceID unit_type) {
    switch (unit_type) {
        case SCOUT:
        case COMMANDO:
        case INFANTRY:
        case CORVETTE:
        case BATTLSHP:
        case SUBMARNE:
        case MSSLBOAT:
        case BOMBER:
        case JUGGRNT:
        case ALNTANK:
        case ALNASGUN:
        case TANK:
        case ARTILLRY:
        case ROCKTLCH:
        case MISSLLCH:
        case GUNTURRT:
        case ARTYTRRT:
        case ANTIMSSL:
            return AI_DOMAIN_GROUND | AI_DOMAIN_SEA | AI_DOMAIN_STATIONARY;

        case FASTBOAT:
        case FIGHTER:
        case SP_FLAK:
        case ANTIAIR:
            return AI_DOMAIN_AIR;

        case ALNPLANE:
            return AI_DOMAIN_GROUND | AI_DOMAIN_SEA | AI_DOMAIN_AIR | AI_DOMAIN_STATIONARY;

        case LANDMINE:
        case SEAMINE:
            return AI_DOMAIN_GROUND | AI_DOMAIN_SEA;

        default:
            return AI_DOMAIN_NONE;
    }
}

uint32_t AiEnemyModel_UnitDomain(ResourceID unit_type, bool is_stationary) {
    if (IsAirType(unit_type)) {
        return AI_DOMAIN_AIR;
    }
    if (is_stationary) {
        return AI_DOMAIN_STATIONARY;
    }
    if (IsSeaType(unit_type)) {
        return AI_DOMAIN_SEA;
    }
    return AI_DOMAIN_GROUND;
}

int32_t AiEnemyModel_MaterialCost(const AiUnitCombatStats& stats) {
    return std::max<int32_t>(1, stats.cost) * MaterialPerTurn(stats.unit_type, stats.is_stationary);
}

void AiEnemyModel_MergeForceEntry(std::vector<AiForceEntry>& entries, const AiUnitCombatStats& stats, float count) {
    if (count <= 0.0f) {
        return;
    }

    for (AiForceEntry& entry : entries) {
        const AiUnitCombatStats& s = entry.stats;
        if (s.unit_type == stats.unit_type && s.attack == stats.attack && s.shots == stats.shots &&
            s.range == stats.range && s.armor == stats.armor && s.hits == stats.hits && s.speed == stats.speed &&
            s.scan == stats.scan && s.cost == stats.cost && s.is_stationary == stats.is_stationary) {
            entry.count += count;
            return;
        }
    }

    entries.push_back(AiForceEntry{stats, count});
}

int32_t AiEnemyModel_GetGoldReserve(int32_t gold_resource_setting) {
    if (gold_resource_setting <= 0) {
        return 10;
    }
    return 0;
}

void AiEnemyModel::Reset() {
    observations.clear();
    turrets.clear();
    per_enemy.clear();
    all_enemies = AiEnemyTeamSummary{};
    last_synced_turn = -1;
}

float AiEnemyModel::ComputeDecay(const AiEnemyObservation& obs, int32_t current_turn) const {
    if (obs.stats.is_stationary || obs.visible) {
        return 1.0f;
    }
    const int32_t age = std::max(0, current_turn - obs.last_seen_turn);
    return 1.0f / (1.0f + 0.12f * static_cast<float>(age));
}

void AiEnemyModel::RecordObservation(const AiEnemyObservation& obs) {
    observations[obs.unit_id] = obs;
    const int32_t sync_turn = std::max(last_synced_turn, obs.last_seen_turn);
    RebuildSummaries(sync_turn);
}

void AiEnemyModel::RemoveSeenDestroyed(uint32_t unit_id) {
    if (observations.erase(unit_id) > 0) {
        RebuildSummaries(last_synced_turn);
    }
}

void AiEnemyModel::SyncFromSpotted(const std::vector<AiEnemyObservation>& spotted, int32_t current_turn) {
    /* the model holds exactly the spotted units of the team: they are saved, and the team's own memory rules
     * (AiPlayer::ForgetSpottedUnits) drop them, so a saved and loaded game sees the same model; units out of sight
     * still fade by their last seen turn (ComputeDecay)
     */
    observations.clear();

    for (const AiEnemyObservation& obs : spotted) {
        observations[obs.unit_id] = obs;
    }

    last_synced_turn = current_turn;
    RebuildSummaries(current_turn);
}

void AiEnemyModel::RebuildSummaries(int32_t current_turn) {
    turrets.clear();
    per_enemy.clear();

    SummaryAccum total_acc;
    std::map<uint16_t, SummaryAccum> team_accs;

    for (const auto& [unit_id, obs] : observations) {
        const float cost = static_cast<float>(std::max<int16_t>(1, obs.stats.cost));
        const float weight = cost * ComputeDecay(obs, current_turn);

        total_acc.Add(obs, weight);
        team_accs[obs.enemy_team].Add(obs, weight);

        if (obs.stats.is_stationary && obs.stats.attack > 0 && IsTurretType(obs.stats.unit_type)) {
            const uint32_t valid_targets = AiEnemyModel_ValidTargetDomain(obs.stats.unit_type);
            AiKnownTurret t;
            t.unit_id = obs.unit_id;
            t.enemy_team = obs.enemy_team;
            t.unit_type = obs.stats.unit_type;
            t.x = obs.x;
            t.y = obs.y;
            t.range = obs.stats.range;
            t.attack = obs.stats.attack;
            t.armor = obs.stats.armor;
            t.hits = std::max<int16_t>(1, obs.stats.hits);
            t.shots = std::max<int16_t>(1, obs.stats.shots);
            t.hits_air = (valid_targets & AI_DOMAIN_AIR) != 0;
            t.hits_ground = (valid_targets & (AI_DOMAIN_GROUND | AI_DOMAIN_STATIONARY)) != 0;
            turrets.push_back(t);
        }
    }

    all_enemies = total_acc.Finalize();
    for (const auto& [team, acc] : team_accs) {
        per_enemy[team] = acc.Finalize();
    }
}

const AiEnemyTeamSummary* AiEnemyModel::GetEnemy(uint16_t enemy_team) const {
    const auto it = per_enemy.find(enemy_team);
    return it != per_enemy.end() ? &it->second : nullptr;
}

int32_t AiEnemyModel::CountTurretsNear(int32_t x, int32_t y, int32_t radius, bool ground_only) const {
    const int32_t r2 = radius * radius;
    int32_t count = 0;

    for (const AiKnownTurret& t : turrets) {
        if (ground_only && !t.hits_ground) {
            continue;
        }
        const int32_t dx = t.x - x;
        const int32_t dy = t.y - y;
        if (dx * dx + dy * dy <= r2) {
            ++count;
        }
    }

    return count;
}

bool AiEnemyModel::IsCoveredByKnownTurret(int32_t x, int32_t y, bool is_air) const {
    for (const AiKnownTurret& t : turrets) {
        if (is_air ? !t.hits_air : !t.hits_ground) {
            continue;
        }
        const int32_t dx = t.x - x;
        const int32_t dy = t.y - y;
        const int32_t r = static_cast<int32_t>(t.range);
        if (dx * dx + dy * dy <= r * r) {
            return true;
        }
    }

    return false;
}

AiTurretCluster AiEnemyModel::AnalyzeTurretCluster(int32_t target_x, int32_t target_y, int32_t radius,
                                                   int32_t approach_x, int32_t approach_y) const {
    AiTurretCluster cluster;
    const int32_t r2 = radius * radius;
    int64_t sum_x = 0;
    int64_t sum_y = 0;
    int64_t best_aa_d2 = INT64_MAX;
    int64_t best_outer_d2 = INT64_MAX;

    for (const AiKnownTurret& t : turrets) {
        const int64_t dx = static_cast<int64_t>(t.x) - target_x;
        const int64_t dy = static_cast<int64_t>(t.y) - target_y;
        const int64_t d2 = dx * dx + dy * dy;
        const int64_t tr = static_cast<int64_t>(std::max<int16_t>(0, t.range));
        if (d2 > r2 && d2 > tr * tr) {
            continue;
        }

        int32_t cost = 14;
        if (const auto it = observations.find(t.unit_id); it != observations.end()) {
            cost = std::max<int32_t>(1, it->second.stats.cost);
        }

        ++cluster.turret_count;
        cluster.total_cost += cost;
        sum_x += t.x;
        sum_y += t.y;

        if (t.hits_ground) {
            ++cluster.ground_turret_count;
            cluster.max_ground_range = std::max<int32_t>(cluster.max_ground_range, t.range);
        }
        if (t.hits_air) {
            cluster.max_air_range = std::max<int32_t>(cluster.max_air_range, t.range);
        }

        const int64_t adx = static_cast<int64_t>(t.x) - approach_x;
        const int64_t ady = static_cast<int64_t>(t.y) - approach_y;
        const int64_t ad2 = adx * adx + ady * ady;

        if (t.unit_type == ANTIAIR) {
            ++cluster.aa_turret_count;
            if (ad2 < best_aa_d2) {
                best_aa_d2 = ad2;
                cluster.nearest_aa_turret_id = t.unit_id;
            }
        }
        if (ad2 < best_outer_d2) {
            best_outer_d2 = ad2;
            cluster.nearest_outer_turret_id = t.unit_id;
        }
    }

    if (cluster.turret_count > 0) {
        cluster.center_x = static_cast<int16_t>(sum_x / cluster.turret_count);
        cluster.center_y = static_cast<int16_t>(sum_y / cluster.turret_count);
    } else {
        cluster.center_x = static_cast<int16_t>(target_x);
        cluster.center_y = static_cast<int16_t>(target_y);
    }

    return cluster;
}

std::vector<uint32_t> AiEnemyModel::FindBaseThreateningTurrets(
    const std::vector<AiGridPoint>& friendly_buildings, int32_t buffer_squares) const {
    std::vector<uint32_t> threatening;
    if (friendly_buildings.empty()) {
        return threatening;
    }

    const int32_t buffer = std::max(0, buffer_squares);
    for (const AiKnownTurret& t : turrets) {
        if (!t.hits_ground || t.range <= 0) {
            continue;
        }

        const int64_t reach = static_cast<int64_t>(t.range) + buffer;
        const int64_t reach2 = reach * reach;
        for (const AiGridPoint& b : friendly_buildings) {
            const int64_t dx = static_cast<int64_t>(t.x) - b.x;
            const int64_t dy = static_cast<int64_t>(t.y) - b.y;
            if (dx * dx + dy * dy <= reach2) {
                threatening.push_back(t.unit_id);
                break;
            }
        }
    }

    return threatening;
}

std::vector<AiBaseThreatTurret> AiEnemyModel::RankBaseThreateningTurrets(
    const std::vector<AiBuildingFootprint>& friendly_buildings, int32_t buffer_squares) const {
    std::vector<AiBaseThreatTurret> ranked;
    if (friendly_buildings.empty()) {
        return ranked;
    }

    const int32_t buffer = std::max(0, buffer_squares);
    for (const AiKnownTurret& t : turrets) {
        if (!t.hits_ground || t.range <= 0) {
            continue;
        }

        const int64_t reach = static_cast<int64_t>(t.range) + buffer;
        const int64_t reach2 = reach * reach;
        int32_t threatened_material = 0;

        for (const AiBuildingFootprint& b : friendly_buildings) {
            const int64_t dx = static_cast<int64_t>(t.x) - b.x;
            const int64_t dy = static_cast<int64_t>(t.y) - b.y;
            if (dx * dx + dy * dy <= reach2) {
                threatened_material += std::max(0, b.material_cost);
            }
        }

        if (threatened_material > 0) {
            ranked.push_back(AiBaseThreatTurret{t.unit_id, threatened_material, t.x, t.y, t.range, t.unit_type});
        }
    }

    std::sort(ranked.begin(), ranked.end(), [](const AiBaseThreatTurret& a, const AiBaseThreatTurret& b) {
        if (a.threatened_material != b.threatened_material) {
            return a.threatened_material > b.threatened_material;
        }
        return a.unit_id < b.unit_id;
    });

    return ranked;
}

AiLocalDefense AiEnemyModel::EvaluateLocalDefense(int32_t x, int32_t y, int32_t radius) const {
    AiLocalDefense def;
    const int64_t r2 = static_cast<int64_t>(std::max(0, radius)) * std::max(0, radius);

    for (const AiKnownTurret& t : turrets) {
        const int64_t dx = static_cast<int64_t>(t.x) - x;
        const int64_t dy = static_cast<int64_t>(t.y) - y;
        const int64_t d2 = dx * dx + dy * dy;
        const int64_t tr = static_cast<int64_t>(std::max<int16_t>(0, t.range));
        if (d2 > r2 && d2 > tr * tr) {
            continue;
        }

        int32_t cost = 14;
        if (const auto it = observations.find(t.unit_id); it != observations.end()) {
            cost = std::max<int32_t>(1, it->second.stats.cost);
        }

        def.turret_cost += cost;
        def.material_cost += cost * MaterialPerTurn(t.unit_type, true);
        def.combat_power += static_cast<int32_t>(t.attack) * std::max<int32_t>(1, t.shots);
        ++def.turret_count;
        if (t.unit_type == ANTIAIR) {
            ++def.aa_turret_count;
        }
        if (t.hits_ground) {
            def.max_ground_range = std::max<int32_t>(def.max_ground_range, t.range);
        }
        if (t.hits_air) {
            def.max_air_range = std::max<int32_t>(def.max_air_range, t.range);
        }
    }

    for (const auto& [unit_id, obs] : observations) {
        if (obs.stats.is_stationary || obs.stats.attack <= 0) {
            continue;
        }

        const int64_t dx = static_cast<int64_t>(obs.x) - x;
        const int64_t dy = static_cast<int64_t>(obs.y) - y;
        if (dx * dx + dy * dy > r2) {
            continue;
        }

        const float decay = ComputeDecay(obs, last_synced_turn);
        if (decay <= 0.1f) {
            continue;
        }

        const float cost = static_cast<float>(std::max<int16_t>(1, obs.stats.cost));
        const float power =
            static_cast<float>(obs.stats.attack) * static_cast<float>(std::max<int16_t>(1, obs.stats.shots));
        def.mobile_cost += static_cast<int32_t>(std::lround(cost * decay));
        def.material_cost += static_cast<int32_t>(
            std::lround(cost * decay * static_cast<float>(MaterialPerTurn(obs.stats.unit_type, false))));
        def.combat_power += static_cast<int32_t>(std::lround(power * decay));
        ++def.mobile_count;
    }

    def.total_cost = def.turret_cost + def.mobile_cost;
    return def;
}

std::vector<AiForceEntry> AiEnemyModel::GetEnemyMix(uint16_t enemy_team) const {
    std::vector<AiForceEntry> mix;

    for (const auto& [unit_id, obs] : observations) {
        if (enemy_team != PLAYER_TEAM_MAX && obs.enemy_team != enemy_team) {
            continue;
        }
        if (!IsCombatClass(AiEnemyModel_ClassifyUnit(obs.stats.unit_type)) || obs.stats.attack <= 0 ||
            obs.stats.shots <= 0) {
            continue;
        }

        const float decay = ComputeDecay(obs, last_synced_turn);
        if (decay <= 0.05f) {
            continue;
        }

        AiEnemyModel_MergeForceEntry(mix, obs.stats, decay);
    }

    return mix;
}

std::vector<AiForceEntry> AiEnemyModel::GetDefenseNear(int32_t x, int32_t y, int32_t radius) const {
    std::vector<AiForceEntry> defense;
    const int64_t r2 = static_cast<int64_t>(std::max(0, radius)) * std::max(0, radius);

    for (const AiKnownTurret& t : turrets) {
        const int64_t dx = static_cast<int64_t>(t.x) - x;
        const int64_t dy = static_cast<int64_t>(t.y) - y;
        const int64_t d2 = dx * dx + dy * dy;
        const int64_t tr = static_cast<int64_t>(std::max<int16_t>(0, t.range));
        if (d2 > r2 && d2 > tr * tr) {
            continue;
        }

        if (const auto it = observations.find(t.unit_id); it != observations.end()) {
            if (it->second.stats.attack > 0 && it->second.stats.shots > 0) {
                AiEnemyModel_MergeForceEntry(defense, it->second.stats, 1.0f);
            }
        } else {
            AiUnitCombatStats stats;
            stats.unit_type = t.unit_type;
            stats.attack = t.attack;
            stats.shots = std::max<int16_t>(1, t.shots);
            stats.range = t.range;
            stats.armor = t.armor;
            stats.hits = std::max<int16_t>(1, t.hits);
            stats.cost = 14;
            stats.is_stationary = true;
            AiEnemyModel_MergeForceEntry(defense, stats, 1.0f);
        }
    }

    for (const auto& [unit_id, obs] : observations) {
        if (obs.stats.is_stationary || obs.stats.attack <= 0 || obs.stats.shots <= 0) {
            continue;
        }

        const int64_t dx = static_cast<int64_t>(obs.x) - x;
        const int64_t dy = static_cast<int64_t>(obs.y) - y;
        if (dx * dx + dy * dy > r2) {
            continue;
        }

        const float decay = ComputeDecay(obs, last_synced_turn);
        if (decay <= 0.1f) {
            continue;
        }

        AiEnemyModel_MergeForceEntry(defense, obs.stats, decay);
    }

    return defense;
}

float AiEnemyModel::GetIntelConfidence(uint16_t enemy_team) const {
    float known_material = 0.0f;
    float mobile_decay_sum = 0.0f;
    int32_t mobile_count = 0;
    float stat_recency_sum = 0.0f;
    int32_t stat_count = 0;

    for (const auto& [unit_id, obs] : observations) {
        if (enemy_team != PLAYER_TEAM_MAX && obs.enemy_team != enemy_team) {
            continue;
        }
        if (!IsCombatClass(AiEnemyModel_ClassifyUnit(obs.stats.unit_type))) {
            continue;
        }

        const float decay = ComputeDecay(obs, last_synced_turn);
        const float mat = static_cast<float>(AiEnemyModel_MaterialCost(obs.stats));
        known_material += mat * decay;

        if (!obs.stats.is_stationary) {
            mobile_decay_sum += decay;
            ++mobile_count;
        } else {
            const int32_t age = obs.visible ? 0 : std::max(0, last_synced_turn - obs.last_seen_turn);
            stat_recency_sum += 1.0f / (1.0f + 0.12f * static_cast<float>(age));
            ++stat_count;
        }
    }

    if (known_material <= 0.0f) {
        return 0.0f;
    }

    const float ref_material = std::clamp(8.0f * static_cast<float>(std::max(1, last_synced_turn)), 200.0f, 1200.0f);
    const float coverage = std::min(1.0f, known_material / ref_material);
    const float freshness = (mobile_count > 0) ? (mobile_decay_sum / static_cast<float>(mobile_count))
                                               : (stat_count > 0 ? stat_recency_sum / static_cast<float>(stat_count)
                                                                 : 0.0f);

    return std::clamp(coverage * freshness, 0.0f, 1.0f);
}

float AiEnemyModel::GetLocalIntelConfidence(int32_t x, int32_t y, int32_t radius) const {
    const int64_t r2 = static_cast<int64_t>(std::max(0, radius)) * std::max(0, radius);
    float weighted_recency = 0.0f;
    float weight_sum = 0.0f;

    for (const auto& [unit_id, obs] : observations) {
        const int64_t dx = static_cast<int64_t>(obs.x) - x;
        const int64_t dy = static_cast<int64_t>(obs.y) - y;
        const int64_t d2 = dx * dx + dy * dy;
        const bool in_radius = d2 <= r2;
        bool covers_point = false;

        if (!in_radius && obs.stats.is_stationary && obs.stats.attack > 0 && IsTurretType(obs.stats.unit_type)) {
            const int64_t tr = static_cast<int64_t>(std::max<int16_t>(0, obs.stats.range));
            covers_point = d2 <= tr * tr;
        }

        if (!in_radius && !covers_point) {
            continue;
        }

        const int32_t age = obs.visible ? 0 : std::max(0, last_synced_turn - obs.last_seen_turn);
        const float recency = 1.0f / (1.0f + 0.15f * static_cast<float>(age));
        const float weight = static_cast<float>(AiEnemyModel_MaterialCost(obs.stats));
        weighted_recency += weight * recency;
        weight_sum += weight;
    }

    return weight_sum > 0.0f ? std::clamp(weighted_recency / weight_sum, 0.0f, 1.0f) : 0.0f;
}

int32_t AiEnemyModel::GetEnemyMilitaryAndDefenseCost(uint16_t enemy_team) const {
    if (enemy_team != PLAYER_TEAM_MAX) {
        const AiEnemyTeamSummary* summary = GetEnemy(enemy_team);
        return summary ? static_cast<int32_t>(std::lround(summary->total_combat_material)) : 0;
    }

    /* no specific team given (PLAYER_TEAM_MAX): an attack goes against one team, so the strongest one known */
    float strongest = 0.0f;

    for (const auto& [team, summary] : per_enemy) {
        strongest = std::max(strongest, summary.total_combat_material);
    }

    return static_cast<int32_t>(std::lround(strongest));
}

int32_t AiEnemyModel::ComputeScaledAttackShare(int32_t own_military_value, uint16_t enemy_team,
                                               int32_t local_defense_cost) const {
    const int32_t enemy_cost = GetEnemyMilitaryAndDefenseCost(enemy_team);
    const int32_t desired = std::max(local_defense_cost * 3 / 2, (enemy_cost * 40) / 100);
    const int32_t ceiling = std::max(600, (own_military_value * 65) / 100);
    return std::clamp(desired, 600, ceiling);
}

int32_t AiEnemyModel::GetAirDefenseBoostPercent() const {
    if (all_enemies.total_combat_cost < 20.0f) {
        return 100;
    }
    const float air_share = all_enemies.ClassShare(AI_ENEMY_CLASS_AIR);
    if (air_share < 0.20f) {
        return 100;
    }
    return std::clamp(100 + static_cast<int32_t>(std::lround((air_share - 0.15f) * 200.0f)), 110, 200);
}

std::vector<int32_t> AiEnemyModel::ComputeCounterMultipliers(const std::vector<AiUnitCombatStats>& candidates) const {
    std::vector<int32_t> multipliers(candidates.size(), 100);

    if (candidates.empty() || all_enemies.total_combat_cost < 24.0f) {
        return multipliers;
    }

    const float air_share = all_enemies.ClassShare(AI_ENEMY_CLASS_AIR);
    const float aa_share = all_enemies.ClassShare(AI_ENEMY_CLASS_TURRET_AA);
    const float stealth_sea_share = all_enemies.stealth_sea_cost / all_enemies.total_combat_cost;
    const float stealth_land_share = all_enemies.stealth_land_cost / all_enemies.total_combat_cost;

    std::vector<float> scores(candidates.size(), 0.0f);
    std::vector<bool> capped_low(candidates.size(), false);

    for (size_t i = 0; i < candidates.size(); ++i) {
        const AiUnitCombatStats& c = candidates[i];
        if (c.attack <= 0 || c.cost <= 0 || c.hits <= 0) {
            continue;
        }

        if (IsPureAntiAirType(c.unit_type) && air_share < 0.05f) {
            multipliers[i] = 60;
            capped_low[i] = true;
            continue;
        }

        const uint32_t c_valid_targets = AiEnemyModel_ValidTargetDomain(c.unit_type);
        const uint32_t c_domain = AiEnemyModel_UnitDomain(c.unit_type, c.is_stationary);
        const bool c_is_air = IsAirType(c.unit_type);
        const bool c_is_sea = IsSeaType(c.unit_type);
        const bool c_is_ground_only = !c_is_air && !c_is_sea;

        float score = 0.0f;

        for (const auto& [unit_id, obs] : observations) {
            const AiEnemyClass e_class = AiEnemyModel_ClassifyUnit(obs.stats.unit_type);
            if (!IsCombatClass(e_class)) {
                continue;
            }
            if (obs.stats.attack <= 0 && !(obs.stats.is_stationary && IsTurretType(obs.stats.unit_type))) {
                continue;
            }

            const uint32_t e_domain = AiEnemyModel_UnitDomain(obs.stats.unit_type, obs.stats.is_stationary);
            if ((c_valid_targets & e_domain) == 0) {
                continue;
            }

            const float w_e =
                static_cast<float>(std::max<int16_t>(1, obs.stats.cost)) * ComputeDecay(obs, last_synced_turn);
            if (w_e <= 0.0f) {
                continue;
            }

            float domain_scale = 1.0f;
            if (c_is_ground_only && (e_class == AI_ENEMY_CLASS_SEA || obs.stats.unit_type == SUBMARNE)) {
                domain_scale = 0.25f;
            }
            if (obs.stats.unit_type == SUBMARNE) {
                if (c.unit_type == CORVETTE) {
                    domain_scale = 1.8f;
                } else if (c.unit_type != SUBMARNE && c.unit_type != BATTLSHP && c.unit_type != MSSLBOAT) {
                    domain_scale *= 0.25f;
                }
            }
            if (obs.stats.unit_type == COMMANDO && c.unit_type == INFANTRY) {
                domain_scale = 1.6f;
            }

            int32_t eff_attack = c.attack;
            if (obs.stats.unit_type == SUBMARNE && (c.unit_type == BOMBER || c.unit_type == ALNPLANE)) {
                eff_attack /= 2;
            }

            const int32_t dmg = std::max(1, eff_attack - static_cast<int32_t>(obs.stats.armor));
            const int32_t dps = dmg * std::max<int32_t>(1, c.shots);
            const float kill_rate = std::min(1.0f, static_cast<float>(dps) / std::max(1.0f, static_cast<float>(obs.stats.hits)));
            const float cost_ratio =
                static_cast<float>(std::max<int16_t>(1, obs.stats.cost)) / static_cast<float>(std::max<int16_t>(1, c.cost));

            const uint32_t e_valid_targets = AiEnemyModel_ValidTargetDomain(obs.stats.unit_type);
            const bool enemy_can_hit = (obs.stats.attack > 0) && ((e_valid_targets & c_domain) != 0);

            float surv = 1.6f;
            if (enemy_can_hit) {
                const float range_factor =
                    (c.range > obs.stats.range) ? (obs.stats.is_stationary ? 1.8f : 1.45f)
                                                : ((obs.stats.range > c.range) ? 0.7f : 1.0f);
                const int32_t e_dmg = std::max(1, static_cast<int32_t>(obs.stats.attack) - static_cast<int32_t>(c.armor));
                const float e_kill_rate =
                    std::min(1.0f, static_cast<float>(e_dmg * std::max<int32_t>(1, obs.stats.shots)) /
                                       std::max(1.0f, static_cast<float>(c.hits)));
                surv = std::clamp(range_factor / (0.5f + e_kill_rate), 0.35f, 2.0f);
            }

            score += w_e * domain_scale * kill_rate * cost_ratio * surv;
        }

        if (score > 0.0f) {
            if (c.unit_type == BOMBER) {
                score *= 1.0f / (1.0f + 1.8f * aa_share);
            }
            if (IsPureAntiAirType(c.unit_type) && air_share >= 0.20f) {
                score *= 1.3f;
            }
            if (c.unit_type == CORVETTE && stealth_sea_share > 0.05f) {
                score *= 1.0f + 2.0f * stealth_sea_share;
            }
            if (c.unit_type == INFANTRY && stealth_land_share > 0.05f) {
                score *= 1.0f + 1.5f * stealth_land_share;
            }
        }

        scores[i] = score;
    }

    float sum = 0.0f;
    int32_t active = 0;
    for (size_t i = 0; i < scores.size(); ++i) {
        if (!capped_low[i] && scores[i] > 0.0f) {
            sum += scores[i];
            ++active;
        }
    }

    if (active <= 0 || sum <= 0.0f) {
        return multipliers;
    }

    const float mean = sum / static_cast<float>(active);

    for (size_t i = 0; i < scores.size(); ++i) {
        if (capped_low[i]) {
            continue;
        }
        if (candidates[i].attack <= 0 || candidates[i].cost <= 0 || candidates[i].hits <= 0) {
            multipliers[i] = 100;
            continue;
        }
        if (scores[i] <= 0.0f) {
            multipliers[i] = 60;
            continue;
        }
        const int32_t pct = static_cast<int32_t>(std::lround((scores[i] / mean) * 100.0f));
        multipliers[i] = std::clamp(pct, 70, 175);
    }

    return multipliers;
}

std::vector<ResourceID> AiEnemyModel::GetSeedCounterUnits(bool allow_sea) const {
    std::vector<ResourceID> seeds;

    if (all_enemies.total_combat_cost < 24.0f) {
        return seeds;
    }

    const float air_share = all_enemies.ClassShare(AI_ENEMY_CLASS_AIR);
    const float ground_turret_share = all_enemies.GroundTurretShare();
    const float stealth_sea_share = all_enemies.stealth_sea_cost / all_enemies.total_combat_cost;
    const float stealth_land_share = all_enemies.stealth_land_cost / all_enemies.total_combat_cost;

    if (air_share >= 0.25f) {
        seeds.push_back(FIGHTER);
        seeds.push_back(SP_FLAK);
    }
    if (ground_turret_share >= 0.35f) {
        seeds.push_back(ARTILLRY);
        seeds.push_back(MISSLLCH);
    }
    if (allow_sea && stealth_sea_share >= 0.08f) {
        seeds.push_back(CORVETTE);
    }
    if (stealth_land_share >= 0.08f) {
        seeds.push_back(INFANTRY);
    }

    return seeds;
}

int32_t AiEnemyModel::RecommendStrategy(int32_t current_strategy, AiMapKind map_kind, bool has_water) const {
    if (all_enemies.total_combat_cost < 36.0f) {
        return current_strategy;
    }

    const float air_share = all_enemies.ClassShare(AI_ENEMY_CLASS_AIR);
    const float aa_share = all_enemies.ClassShare(AI_ENEMY_CLASS_TURRET_AA);
    const float ground_turret_share = all_enemies.GroundTurretShare();
    const float heavy_share = all_enemies.ClassShare(AI_ENEMY_CLASS_LAND_HEAVY);
    const float light_share = all_enemies.ClassShare(AI_ENEMY_CLASS_LAND_LIGHT);
    const float sea_share = all_enemies.ClassShare(AI_ENEMY_CLASS_SEA);

    static constexpr int32_t kCandidates[] = {
        AI_STRATEGY_COMBINED_ARMS, AI_STRATEGY_MISSILES, AI_STRATEGY_FAST_ATTACK,
        AI_STRATEGY_AIR,           AI_STRATEGY_SEA,      AI_STRATEGY_DEFENSIVE,
        AI_STRATEGY_FORTRESS,
    };

    auto score_strategy = [&](int32_t strat) -> int32_t {
        int32_t score = 0;

        switch (strat) {
            case AI_STRATEGY_COMBINED_ARMS: {
                score = (map_kind == AI_MAP_KIND_ISLANDS) ? -30 : 25;
                if (map_kind != AI_MAP_KIND_ISLANDS && (light_share + heavy_share) >= 0.40f) {
                    score += 30;
                }
            } break;

            case AI_STRATEGY_MISSILES: {
                score = 20;
                if (ground_turret_share >= 0.25f || all_enemies.known_turret_count >= 5) {
                    score += 40;
                }
                if (heavy_share >= 0.30f) {
                    score += 20;
                }
            } break;

            case AI_STRATEGY_FAST_ATTACK: {
                score = (map_kind == AI_MAP_KIND_ISLANDS) ? 5 : 20;
                if (ground_turret_share >= 0.15f) {
                    score += 25;
                }
            } break;

            case AI_STRATEGY_AIR: {
                score = (map_kind == AI_MAP_KIND_ISLANDS) ? 35 : 20;
                if (aa_share < 0.08f && (ground_turret_share + heavy_share + light_share) > 0.30f) {
                    score += 45;
                }
                if (aa_share >= 0.22f) {
                    score -= 50;
                }
            } break;

            case AI_STRATEGY_SEA: {
                if (!has_water) {
                    return -1000;
                }
                score = (map_kind == AI_MAP_KIND_CONTINENT) ? -40 : 20;
                if (map_kind == AI_MAP_KIND_ISLANDS) {
                    score += 15;
                }
                if (sea_share >= 0.30f) {
                    score += 45;
                }
            } break;

            case AI_STRATEGY_DEFENSIVE: {
                score = 15;
                if (air_share >= 0.30f) {
                    score += 40;
                }
            } break;

            case AI_STRATEGY_FORTRESS: {
                score = 35;
                if (air_share >= 0.30f) {
                    score += 30;
                }
                if (ground_turret_share >= 0.25f) {
                    score += 15;
                }
            } break;

            case AI_STRATEGY_VANGUARD:
            case AI_STRATEGY_APEX:
                return 45;

            case AI_STRATEGY_SOVEREIGN:
                return 30;

            default:
                return 35;
        }

        return score;
    };

    const int32_t current_score = score_strategy(current_strategy);
    int32_t best_strategy = current_strategy;
    int32_t best_score = current_score;

    for (const int32_t strat : kCandidates) {
        if (strat == AI_STRATEGY_SEA && !has_water) {
            continue;
        }
        const int32_t s = score_strategy(strat);
        if (s > best_score) {
            best_score = s;
            best_strategy = strat;
        }
    }

    if (best_strategy != current_strategy && best_score >= current_score + 30) {
        return best_strategy;
    }

    return current_strategy;
}

int32_t AiEnemyModel::RecommendStrategyFitted(int32_t current_strategy, AiMapKind map_kind, int32_t raw_resource,
                                              bool has_water, uint32_t owned_factory_mask, float confidence) const {
    const float c = std::clamp(confidence, 0.0f, 1.0f);
    if (c < 0.25f) {
        return current_strategy;
    }

    const int32_t res = std::clamp(raw_resource, 0, 2);  // 0 poor, 1 standard, 2 rich
    const float air_share = all_enemies.ClassShare(AI_ENEMY_CLASS_AIR);
    const float aa_share = all_enemies.ClassShare(AI_ENEMY_CLASS_TURRET_AA);
    const float ground_turret_share = all_enemies.GroundTurretShare();
    const float heavy_share = all_enemies.ClassShare(AI_ENEMY_CLASS_LAND_HEAVY);
    const float light_share = all_enemies.ClassShare(AI_ENEMY_CLASS_LAND_LIGHT);

    static constexpr int32_t kCandidates[] = {
        AI_STRATEGY_COMBINED_ARMS, AI_STRATEGY_MISSILES, AI_STRATEGY_FAST_ATTACK,
        AI_STRATEGY_AIR,           AI_STRATEGY_SEA,      AI_STRATEGY_DEFENSIVE,
        AI_STRATEGY_FORTRESS,
    };

    auto base_continent = [res](int32_t strat) -> int32_t {
        static constexpr int32_t kComb[3] = {42, 60, 55};
        static constexpr int32_t kMssl[3] = {48, 56, 75};
        static constexpr int32_t kFast[3] = {68, 54, 64};
        static constexpr int32_t kAir[3] = {48, 36, 50};
        static constexpr int32_t kFort[3] = {20, 28, 22};
        static constexpr int32_t kDef[3] = {25, 40, 35};
        switch (strat) {
            case AI_STRATEGY_COMBINED_ARMS: return kComb[res];
            case AI_STRATEGY_MISSILES: return kMssl[res];
            case AI_STRATEGY_FAST_ATTACK: return kFast[res];
            case AI_STRATEGY_AIR: return kAir[res];
            case AI_STRATEGY_FORTRESS: return kFort[res];
            case AI_STRATEGY_DEFENSIVE: return kDef[res];
            case AI_STRATEGY_SEA: return -100;
            default: return 40;
        }
    };

    auto base_islands = [res, has_water](int32_t strat) -> int32_t {
        static constexpr int32_t kComb[3] = {34, 38, 40};
        static constexpr int32_t kMssl[3] = {46, 42, 52};
        static constexpr int32_t kFast[3] = {48, 32, 34};
        static constexpr int32_t kAir[3] = {55, 48, 52};
        static constexpr int32_t kFort[3] = {72, 60, 58};
        static constexpr int32_t kDef[3] = {30, 36, 32};
        switch (strat) {
            case AI_STRATEGY_COMBINED_ARMS: return kComb[res];
            case AI_STRATEGY_MISSILES: return kMssl[res];
            case AI_STRATEGY_FAST_ATTACK: return kFast[res];
            case AI_STRATEGY_AIR: return kAir[res];
            case AI_STRATEGY_FORTRESS: return kFort[res];
            case AI_STRATEGY_DEFENSIVE: return kDef[res];
            case AI_STRATEGY_SEA: return has_water ? 36 : -100;
            default: return 40;
        }
    };

    auto score_strategy = [&](int32_t strat, bool apply_factory_penalty) -> int32_t {
        int32_t score = 0;
        if (map_kind == AI_MAP_KIND_CONTINENT) {
            score = base_continent(strat);
        } else if (map_kind == AI_MAP_KIND_ISLANDS) {
            score = base_islands(strat);
        } else {
            score = (base_continent(strat) + base_islands(strat)) / 2;
        }

        if (strat == AI_STRATEGY_SEA && !has_water) {
            return -1000;
        }

        if (ground_turret_share >= 0.25f || all_enemies.known_turret_count >= 5) {
            if (strat == AI_STRATEGY_MISSILES) {
                score += static_cast<int32_t>(std::lround(18.0f * c));
            } else if (strat == AI_STRATEGY_AIR) {
                score += (aa_share < 0.12f) ? static_cast<int32_t>(std::lround(12.0f * c))
                                            : -static_cast<int32_t>(std::lround(15.0f * c));
            }
        }

        if (air_share >= 0.30f) {
            if (strat == AI_STRATEGY_MISSILES) {
                score += static_cast<int32_t>(std::lround(10.0f * c));
            } else if (strat == AI_STRATEGY_COMBINED_ARMS || strat == AI_STRATEGY_AIR) {
                score += static_cast<int32_t>(std::lround(8.0f * c));
            } else if (strat == AI_STRATEGY_FAST_ATTACK) {
                score -= static_cast<int32_t>(std::lround(10.0f * c));
            }
        }

        if (aa_share < 0.08f && (ground_turret_share + heavy_share + light_share) > 0.30f && strat == AI_STRATEGY_AIR) {
            score += static_cast<int32_t>(std::lround(14.0f * c));
        }

        if (aa_share >= 0.22f && strat == AI_STRATEGY_AIR) {
            score -= static_cast<int32_t>(std::lround(25.0f * c));
        }

        if (apply_factory_penalty) {
            if (strat == AI_STRATEGY_AIR && (owned_factory_mask & AI_FACTORY_AIR) == 0) {
                score -= 18;
            } else if (strat == AI_STRATEGY_SEA && (owned_factory_mask & AI_FACTORY_SEA) == 0) {
                score -= 22;
            } else if ((strat == AI_STRATEGY_COMBINED_ARMS || strat == AI_STRATEGY_MISSILES ||
                        strat == AI_STRATEGY_FAST_ATTACK) &&
                       (owned_factory_mask & AI_FACTORY_LAND) == 0) {
                score -= 15;
            }
        }

        return score;
    };

    const int32_t current_score = score_strategy(current_strategy, false);
    int32_t best_strategy = current_strategy;
    int32_t best_score = current_score;

    for (const int32_t strat : kCandidates) {
        if (strat == current_strategy || (strat == AI_STRATEGY_SEA && !has_water)) {
            continue;
        }
        const int32_t s = score_strategy(strat, true);
        if (s > best_score) {
            best_score = s;
            best_strategy = strat;
        }
    }

    if (best_strategy != current_strategy && best_score >= current_score + 18) {
        return best_strategy;
    }

    return current_strategy;
}

int32_t AiEnemyModel::GetResearchWeightPercent(int32_t research_topic, int32_t own_max_siege_range,
                                               int32_t own_avg_attack, int32_t own_avg_armor,
                                               int32_t current_turn) const {
    if (all_enemies.total_combat_cost < 10.0f) {
        return (research_topic == RESEARCH_TOPIC_SHOTS && current_turn >= 45) ? 125 : 100;
    }

    const float stealth_share =
        (all_enemies.stealth_land_cost + all_enemies.stealth_sea_cost) / all_enemies.total_combat_cost;
    int32_t pct = 100;

    switch (research_topic) {
        case RESEARCH_TOPIC_RANGE: {
            if (all_enemies.better_range_share > 0.15f) {
                pct = std::max(pct, 100 + static_cast<int32_t>(std::lround(all_enemies.better_range_share * 100.0f)));
            }
            if (all_enemies.max_turret_range > 0 && own_max_siege_range <= all_enemies.max_turret_range) {
                pct = std::max(pct, 165);
            }
            pct = std::min(pct, 165);
        } break;

        case RESEARCH_TOPIC_ATTACK: {
            if (all_enemies.better_armor_share > 0.15f) {
                pct = std::max(pct, 100 + static_cast<int32_t>(std::lround(all_enemies.better_armor_share * 90.0f)));
            }
            if (all_enemies.common_enemy_armor > 0.0f &&
                static_cast<float>(own_avg_attack) <= all_enemies.common_enemy_armor + 3.0f) {
                pct = std::max(pct, 165);
            }
            pct = std::min(pct, 165);
        } break;

        case RESEARCH_TOPIC_ARMOR: {
            if (all_enemies.better_attack_share > 0.20f) {
                pct = std::max(pct, 100 + static_cast<int32_t>(std::lround(all_enemies.better_attack_share * 90.0f)));
            }
            pct = std::min(pct, 160);
        } break;

        case RESEARCH_TOPIC_SCAN: {
            if (all_enemies.better_scan_share > 0.20f) {
                pct = std::max(pct, 100 + static_cast<int32_t>(std::lround(all_enemies.better_scan_share * 80.0f)));
            }
            if (stealth_share > 0.10f) {
                pct = std::max(pct, 155);
            }
            pct = std::min(pct, 155);
        } break;

        case RESEARCH_TOPIC_SHOTS: {
            if (current_turn >= 45) {
                pct = 125;
            }
        } break;

        default:
            pct = 100;
            break;
    }

    return std::clamp(pct, 80, 170);
}

int32_t AiEnemyModel::GetUpgradeBreakpointPercent(const AiUnitCombatStats& unit, int32_t research_topic,
                                                  int32_t step) const {
    const float stealth_share = all_enemies.total_combat_cost > 0.0f
                                    ? (all_enemies.stealth_land_cost + all_enemies.stealth_sea_cost) /
                                          all_enemies.total_combat_cost
                                    : 0.0f;
    int32_t pct = 100;

    switch (research_topic) {
        case RESEARCH_TOPIC_SHOTS: {
            if (unit.attack > 0 && step >= 1) {
                if (unit.shots == 1) {
                    pct = 260;
                } else if (unit.shots == 2) {
                    pct = 160;
                }
            }
        } break;

        case RESEARCH_TOPIC_RANGE: {
            if (IsRangedUpgradeUnit(unit.unit_type)) {
                if (all_enemies.max_turret_range > 0 && unit.range <= all_enemies.max_turret_range &&
                    unit.range + step > all_enemies.max_turret_range) {
                    pct = 250;
                } else if (all_enemies.max_turret_range > 0 && unit.range < all_enemies.max_turret_range) {
                    pct = 175;
                } else if (all_enemies.better_range_share > 0.15f) {
                    pct = 150;
                }
            }
        } break;

        case RESEARCH_TOPIC_ARMOR: {
            if (all_enemies.common_enemy_attack > 0.0f) {
                const float ea = all_enemies.common_enemy_attack;
                if (static_cast<float>(unit.armor) < ea && static_cast<float>(unit.armor + step) >= ea - 1.0f) {
                    pct = 210;
                } else if (static_cast<float>(unit.armor) < ea) {
                    pct = 145;
                } else {
                    pct = 50;
                }
            }
        } break;

        case RESEARCH_TOPIC_ATTACK: {
            if (all_enemies.common_enemy_armor > 0.0f &&
                static_cast<float>(unit.attack) <= all_enemies.common_enemy_armor + 2.0f &&
                static_cast<float>(unit.attack + step) > all_enemies.common_enemy_armor + 2.0f) {
                pct = 200;
            } else if (all_enemies.better_armor_share > 0.15f) {
                pct = 150;
            }
        } break;

        case RESEARCH_TOPIC_SPEED: {
            if (!unit.is_stationary && unit.speed > 0 &&
                ((unit.speed < 6 && unit.speed + step >= 6) || (unit.speed < 8 && unit.speed + step >= 8))) {
                pct = 150;
            } else if (unit.speed >= 12) {
                pct = 75;
            }
        } break;

        case RESEARCH_TOPIC_SCAN: {
            if (IsReconOrStealthCounterUnit(unit.unit_type) &&
                (all_enemies.better_scan_share > 0.20f || stealth_share > 0.10f ||
                 (all_enemies.max_turret_range > 0 && unit.scan <= all_enemies.max_turret_range))) {
                pct = 175;
            }
        } break;

        default:
            pct = 100;
            break;
    }

    return std::clamp(pct, 50, 260);
}
