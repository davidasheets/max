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

#include "aicommander.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "access.hpp"
#include "aicommander_weights.hpp"
#include "aieconomy.hpp"
#include "aiplayer.hpp"
#include "airesearch.hpp"
#include "autoplay.hpp"
#include "complex.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"
#include "world.hpp"

namespace {

struct AiCommanderTeamState {
    std::optional<AiCommanderPolicy> policy;
    AiCommanderDirectives directives{};
    /* version 2 policies */
    AiCommanderAdjustments adjustments{};
    int32_t last_eval_turn{-999};
    float cached_water_frac{-1.0f};

    /* the last evaluation, for the changes over an interval (version 2) */
    bool has_previous{false};
    int32_t previous_assets{0};
    int32_t previous_combat_value{0};
    int64_t previous_kills_value{0};
    int64_t previous_losses_value{0};
    int64_t previous_damage_taken{0};
    int64_t previous_builders_lost{0};
    int64_t previous_mines_lost{0};
    std::array<float, AiCommander_OutputSize> previous_outputs{};
};

/* combat counters of every team for the version 2 inputs, kept in every game (not only in test games) and not saved:
 * after a load they start from 0, so the first interval after a load sees no change
 */
struct AiCommanderCombat {
    int64_t kills_value{0};
    int64_t losses_value{0};
    int64_t damage_taken{0};
    int64_t builders_lost{0};
    int64_t mines_lost{0};
};

std::array<AiCommanderCombat, PLAYER_TEAM_MAX> AiCommander_Combat;

std::array<std::array<AiCommanderUse, AiCommander_OutputSize>, PLAYER_TEAM_MAX> AiCommander_Uses;

/* counts a read of output \p output by the AI and whether it changed the value */
int32_t CountUse(int32_t team, size_t output, int32_t base_value, int32_t value) {
    auto& use = AiCommander_Uses[team][output];

    ++use.reads;

    if (value != base_value) {
        ++use.changed;
    }

    return value;
}

static_assert(AiCommander_BuildSpeedByNeed == AI_BUILD_SPEED_BY_NEED);
static_assert(AiCommander_BuildSpeedPreferX4 == AI_BUILD_SPEED_PREFER_X4);
static_assert(AiCommander_BuildSpeedMilitaryX4 == AI_BUILD_SPEED_MILITARY_X4);
static_assert(AiCommander_BuildSpeedBySpareMining == AI_BUILD_SPEED_BY_SPARE_MINING);

std::array<AiCommanderTeamState, PLAYER_TEAM_MAX> AiCommander_Teams;

float SampleWaterFraction() {
    const World* world = ResourceManager_GetActiveWorld();
    if (!world || ResourceManager_MapSize.x <= 0 || ResourceManager_MapSize.y <= 0) {
        return 0.0f;
    }

    int32_t total = 0;
    int32_t water = 0;
    const int32_t step_x = std::max<int32_t>(1, ResourceManager_MapSize.x / 16);
    const int32_t step_y = std::max<int32_t>(1, ResourceManager_MapSize.y / 16);

    for (int32_t x = 0; x < ResourceManager_MapSize.x; x += step_x) {
        for (int32_t y = 0; y < ResourceManager_MapSize.y; y += step_y) {
            ++total;
            if (world->GetSurfaceType(x, y) == SURFACE_TYPE_WATER) {
                ++water;
            }
        }
    }

    return total > 0 ? static_cast<float>(water) / static_cast<float>(total) : 0.0f;
}

/* what the version 2 inputs need beyond the version 1 ones, gathered in the same walk of the units */
struct AiCommanderExtra {
    int32_t asset_value{0};
    int32_t combat_value{0};
    int32_t mined_raw{0};
    int32_t mined_fuel{0};
    int32_t mined_gold{0};
    int32_t factories{0};
    int32_t factories_idle{0};
    int32_t enemy_combat_value{0};
    float nearest_enemy_building{-1.0f};
    float nearest_enemy_combat{-1.0f};
    /* the enemy units and buildings seen whose value is better than the team's own for the same type */
    int32_t better_range{0}, better_armor{0}, better_attack{0}, better_scan{0};
    int32_t armed_seen{0}, seen{0};
    /* the squares of the team's buildings (not ground cover or connectors) */
    std::vector<Point> own_buildings;
};

/* an enemy unit or building in the team's list of spotted units */
void AddEnemySeen(uint16_t team, UnitInfo& unit, AiCommanderExtra& extra) {
    if (unit.team == team || unit.team >= PLAYER_TEAM_MAX) {
        return;
    }

    const ResourceID type = unit.GetUnitType();
    const SmartPointer<UnitValues> own = UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], type);
    UnitValues* const theirs = unit.GetBaseValues();

    if (!theirs) {
        return;
    }

    const bool armed = theirs->GetAttribute(ATTRIB_ATTACK) > 0;

    ++extra.seen;

    if (own) {
        if (theirs->GetAttribute(ATTRIB_ARMOR) > own->GetAttribute(ATTRIB_ARMOR)) {
            ++extra.better_armor;
        }

        if (theirs->GetAttribute(ATTRIB_SCAN) > own->GetAttribute(ATTRIB_SCAN)) {
            ++extra.better_scan;
        }

        if (armed) {
            if (theirs->GetAttribute(ATTRIB_RANGE) > own->GetAttribute(ATTRIB_RANGE)) {
                ++extra.better_range;
            }

            if (theirs->GetAttribute(ATTRIB_ATTACK) > own->GetAttribute(ATTRIB_ATTACK)) {
                ++extra.better_attack;
            }
        }
    }

    if (armed) {
        ++extra.armed_seen;
        extra.enemy_combat_value += theirs->GetAttribute(ATTRIB_TURNS);
    }

    const bool is_building = (unit.flags & STATIONARY) && !(unit.flags & (GROUND_COVER | CONNECTOR_UNIT));

    if (is_building || (armed && !(unit.flags & STATIONARY))) {
        float nearest = -1.0f;

        for (const Point& site : extra.own_buildings) {
            const float distance =
                static_cast<float>(Access_GetApproximateDistance(unit.grid_x - site.x, unit.grid_y - site.y) / 2);

            if (nearest < 0.0f || distance < nearest) {
                nearest = distance;
            }
        }

        if (nearest >= 0.0f) {
            float& target = is_building ? extra.nearest_enemy_building : extra.nearest_enemy_combat;

            if (target < 0.0f || nearest < target) {
                target = nearest;
            }
        }
    }
}

std::array<float, AiCommander_InputSize> EncodeFeatures(uint16_t team, AiCommanderTeamState& st,
                                                        AiCommanderExtra* extra = nullptr) {
    std::array<float, AiCommander_InputSize> f{};

    const int32_t turn = GameManager_TurnCounter;
    const bool is_elim = (ini_setting_victory_type == VICTORY_TYPE_ELIMINATION);
    const float vlim = static_cast<float>(std::max<int32_t>(1, ini_setting_victory_limit));

    if (st.cached_water_frac < 0.0f) {
        st.cached_water_frac = SampleWaterFraction();
    }

    int32_t active_teams = 0;
    int32_t leader_points = 0;
    for (int32_t t = PLAYER_TEAM_RED; t < PLAYER_TEAM_ALIEN; ++t) {
        if (UnitsManager_TeamInfo[t].team_type != TEAM_TYPE_NONE &&
            UnitsManager_TeamInfo[t].team_type != TEAM_TYPE_ELIMINATED) {
            ++active_teams;
            leader_points = std::max<int32_t>(leader_points, UnitsManager_TeamInfo[t].team_points);
        }
    }

    int32_t mines = 0, factories = 0, builders = 0, builders_idle = 0, ecospheres = 0;
    int32_t power_short = 0, research_centers = 0, turrets = 0;
    int32_t combat_land = 0, combat_air = 0, combat_sea = 0;
    int32_t asset_value = 0, combat_value = 0, damaged_units = 0;
    int32_t raw_stored = 0, gold_stored = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), end = UnitsManager_StationaryUnits.End(); it != end; ++it) {
        UnitInfo* u = it->Get();
        if (u->team != team || u->hits <= 0) {
            continue;
        }
        const ResourceID type = u->GetUnitType();
        const int32_t cost = u->GetBaseValues()->GetAttribute(ATTRIB_TURNS);
        asset_value += cost;

        if (u->hits * 2 < std::max<int32_t>(1, u->GetBaseValues()->GetAttribute(ATTRIB_HITS))) {
            ++damaged_units;
        }
        if (type == MININGST) {
            ++mines;
        } else if (type == LIGHTPLT || type == LANDPLT || type == AIRPLT || type == SHIPYARD || type == TRAINHAL) {
            ++factories;

            if (extra && u->GetOrder() != ORDER_BUILD) {
                ++extra->factories_idle;
            }
        } else if (type == GREENHSE) {
            ++ecospheres;
        } else if (type == RESEARCH) {
            ++research_centers;
        } else if (type == GUNTURRT || type == ARTYTRRT || type == ANTIMSSL || type == ANTIAIR) {
            ++turrets;
            combat_value += cost;
        }
        if (u->GetOrder() == ORDER_POWER_OFF && type != POWERSTN && type != POWGEN) {
            ++power_short;
        }

        if (extra && !(u->flags & (GROUND_COVER | CONNECTOR_UNIT))) {
            extra->own_buildings.emplace_back(u->grid_x, u->grid_y);
        }

        if (extra && type == MININGST && u->GetOrder() != ORDER_POWER_OFF && u->GetOrder() != ORDER_DISABLE) {
            extra->mined_raw += u->raw_mining;
            extra->mined_fuel += u->fuel_mining;
            extra->mined_gold += u->gold_mining;
        }
    }

    auto scan_mobile = [&](SmartList<UnitInfo>& list, bool is_air) {
        for (auto it = list.Begin(), end = list.End(); it != end; ++it) {
            UnitInfo* u = it->Get();
            if (u->team != team || u->hits <= 0) {
                continue;
            }
            const ResourceID type = u->GetUnitType();
            const int32_t cost = u->GetBaseValues()->GetAttribute(ATTRIB_TURNS);
            asset_value += cost;

            if (u->hits * 2 < std::max<int32_t>(1, u->GetBaseValues()->GetAttribute(ATTRIB_HITS))) {
                ++damaged_units;
            }
            if (type == CONSTRCT || type == ENGINEER) {
                ++builders;
                if (!u->GetTask() || u->GetOrder() == ORDER_AWAIT) {
                    ++builders_idle;
                }
            } else if (u->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0) {
                combat_value += cost;
                if (is_air) {
                    ++combat_air;
                } else if (u->flags & MOBILE_SEA_UNIT) {
                    ++combat_sea;
                } else {
                    ++combat_land;
                }
            }
        }
    };

    scan_mobile(UnitsManager_MobileLandSeaUnits, false);
    scan_mobile(UnitsManager_MobileAirUnits, true);

    if (UnitsManager_TeamInfo[team].team_units) {
        auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();
        for (auto it = complexes.Begin(), end = complexes.End(); it != end; ++it) {
            raw_stored += (*it).material;
            gold_stored += (*it).gold;
        }
    }

    const int32_t spare_raw = AiEconomy_GetSpareRaw(team);
    const int32_t own_points = UnitsManager_TeamInfo[team].team_points;

    int32_t sp_combat = 0, sp_air = 0, sp_sea = 0, sp_turret = 0, sp_stealth = 0;
    AiPlayer_Teams[team].GetSpottedUnits().ForEachRaw([&](SpottedUnit& s) {
        UnitInfo* u = s.GetUnit();
        if (!u || u->hits <= 0) {
            return;
        }

        if (extra) {
            AddEnemySeen(team, *u, *extra);
        }
        const ResourceID t = u->GetUnitType();
        if (t == COMMANDO || t == SUBMARNE) {
            ++sp_stealth;
        }
        if (u->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0) {
            ++sp_combat;
            if (u->flags & MOBILE_AIR_UNIT) {
                ++sp_air;
            } else if (u->flags & MOBILE_SEA_UNIT) {
                ++sp_sea;
            } else if (u->flags & STATIONARY) {
                ++sp_turret;
            }
        }
    });

    /* Context (0..7) */
    f[0] = is_elim ? std::min(2.0f, static_cast<float>(turn) / 150.0f) : static_cast<float>(turn) / vlim;
    f[1] = is_elim ? 1.0f : 0.0f;
    f[2] = static_cast<float>(ResourceManager_MapSize.x) / 112.0f - 1.0f;
    f[3] = st.cached_water_frac;
    f[4] = static_cast<float>(active_teams - 4) / 4.0f;
    f[5] = (turn <= 30) ? 1.0f : 0.0f;
    f[6] = (turn > 30 && turn <= 85) ? 1.0f : 0.0f;
    f[7] = (turn > 85) ? 1.0f : 0.0f;

    /* Economy (8..17) */
    f[8] = static_cast<float>(mines) / 8.0f;
    f[9] = static_cast<float>(factories) / 6.0f;
    f[10] = static_cast<float>(builders) / 8.0f;
    f[11] = static_cast<float>(builders_idle) / static_cast<float>(std::max(1, builders));
    f[12] = std::min(2.0f, static_cast<float>(raw_stored) / 200.0f);
    f[13] = std::min(2.0f, static_cast<float>(spare_raw) / 30.0f);
    f[14] = std::min(2.0f, static_cast<float>(gold_stored) / 150.0f);
    f[15] = static_cast<float>(ecospheres) / 6.0f;
    f[16] = power_short > 0 ? 1.0f : 0.0f;
    f[17] = static_cast<float>(research_centers) / 4.0f;

    /* Military (18..23) */
    f[18] = static_cast<float>(combat_land) / 15.0f;
    f[19] = static_cast<float>(combat_air) / 10.0f;
    f[20] = static_cast<float>(combat_sea) / 10.0f;
    f[21] = static_cast<float>(turrets) / 15.0f;
    f[22] = std::log1p(static_cast<float>(asset_value) / 200.0f) / 3.0f;
    f[23] = static_cast<float>(combat_value) / static_cast<float>(std::max(1, asset_value));

    /* Relative standing & sightings (24..31) */
    f[24] = static_cast<float>(own_points - leader_points) / static_cast<float>(std::max(10, leader_points));
    f[25] = (own_points >= leader_points && leader_points > 0) ? 1.0f : 0.0f;
    f[26] = std::min(2.0f, static_cast<float>(sp_combat) / 20.0f);
    f[27] = static_cast<float>(sp_air) / static_cast<float>(std::max(1, sp_combat));
    f[28] = static_cast<float>(sp_sea) / static_cast<float>(std::max(1, sp_combat));
    f[29] = static_cast<float>(sp_turret) / static_cast<float>(std::max(1, sp_combat));
    f[30] = sp_stealth > 0 ? 1.0f : 0.0f;
    f[31] = std::min(2.0f, static_cast<float>(damaged_units) / 5.0f);

    if (extra) {
        extra->asset_value = asset_value;
        extra->combat_value = combat_value;
        extra->factories = factories;
    }

    return f;
}

/* change over the interval against the level, -2..2 */
float Change(int64_t now, int64_t before, float floor) {
    return std::clamp(static_cast<float>(now - before) / std::max(floor, static_cast<float>(before)), -2.0f, 2.0f);
}

/* The version 2 inputs, see AiCommander2_InputSize: 0-31 as version 1, then
 * 32 assets and 33 combat value change over the interval; 34 kills value, 35 losses value, 36 damage taken, 37 builders
 * lost, 38 mines lost in the interval; 39-41 material, fuel and gold mined per turn; 42 the combat value of the enemies
 * seen against the team's; 43 distance from the team's buildings to the nearest enemy building seen and 44 to the
 * nearest enemy combat unit seen (map widths, 1 when none); 45 share of factories not building; 46-48 own research
 * levels (attack + shots, range + scan, armor + hits); 49 resource settings; 50-53 share and 54-57 number of the enemy
 * units and buildings seen with better range, armor, attack and scan than the team's own of the same type (range and
 * attack of armed ones only); 58-73 the outputs of the last evaluation. Counts and amounts are on a log scale
 * (kCounts).
 */
std::vector<float> EncodeFeaturesV2(uint16_t team, AiCommanderTeamState& st) {
    AiCommanderExtra extra;
    const auto base = EncodeFeatures(team, st, &extra);
    std::vector<float> f(base.begin(), base.end());
    const AiCommanderCombat& combat = AiCommander_Combat[team];
    const float map_width = static_cast<float>(std::max<int32_t>(1, ResourceManager_MapSize.x));

    if (!st.has_previous) {
        st.previous_assets = extra.asset_value;
        st.previous_combat_value = extra.combat_value;
        st.previous_kills_value = combat.kills_value;
        st.previous_losses_value = combat.losses_value;
        st.previous_damage_taken = combat.damage_taken;
        st.previous_builders_lost = combat.builders_lost;
        st.previous_mines_lost = combat.mines_lost;
        st.has_previous = true;
    }

    f.push_back(Change(extra.asset_value, st.previous_assets, 50.0f));
    f.push_back(Change(extra.combat_value, st.previous_combat_value, 20.0f));
    f.push_back(static_cast<float>(combat.kills_value - st.previous_kills_value) / 100.0f);
    f.push_back(static_cast<float>(combat.losses_value - st.previous_losses_value) / 100.0f);
    f.push_back(static_cast<float>(combat.damage_taken - st.previous_damage_taken) / 100.0f);
    f.push_back(static_cast<float>(combat.builders_lost - st.previous_builders_lost) / 3.0f);
    f.push_back(static_cast<float>(combat.mines_lost - st.previous_mines_lost) / 2.0f);

    f.push_back(static_cast<float>(extra.mined_raw) / 30.0f);
    f.push_back(static_cast<float>(extra.mined_fuel) / 30.0f);
    f.push_back(static_cast<float>(extra.mined_gold) / 15.0f);

    f.push_back(extra.armed_seen > 0 ? std::min(2.0f, static_cast<float>(extra.enemy_combat_value) /
                                                          static_cast<float>(std::max(10, extra.combat_value)))
                                     : 0.0f);
    f.push_back(extra.nearest_enemy_building < 0.0f ? 1.0f : extra.nearest_enemy_building / map_width);
    f.push_back(extra.nearest_enemy_combat < 0.0f ? 1.0f : extra.nearest_enemy_combat / map_width);
    f.push_back(extra.factories > 0 ? static_cast<float>(extra.factories_idle) / static_cast<float>(extra.factories)
                                    : 0.0f);

    const auto& topics = UnitsManager_TeamInfo[team].research_topics;

    f.push_back(
        static_cast<float>(topics[RESEARCH_TOPIC_ATTACK].research_level + topics[RESEARCH_TOPIC_SHOTS].research_level) /
        10.0f);
    f.push_back(
        static_cast<float>(topics[RESEARCH_TOPIC_RANGE].research_level + topics[RESEARCH_TOPIC_SCAN].research_level) /
        10.0f);
    f.push_back(
        static_cast<float>(topics[RESEARCH_TOPIC_ARMOR].research_level + topics[RESEARCH_TOPIC_HITS].research_level) /
        10.0f);

    const auto settings = ResourceManager_GetSettings();
    const int32_t resources = settings->GetNumericValue("raw_resource") + settings->GetNumericValue("fuel_resource") +
                              settings->GetNumericValue("gold_resource");

    f.push_back(static_cast<float>(resources) / 3.0f - 1.0f);

    const float armed = static_cast<float>(std::max(1, extra.armed_seen));
    const float seen = static_cast<float>(std::max(1, extra.seen));

    f.push_back(static_cast<float>(extra.better_range) / armed);
    f.push_back(static_cast<float>(extra.better_armor) / seen);
    f.push_back(static_cast<float>(extra.better_attack) / armed);
    f.push_back(static_cast<float>(extra.better_scan) / seen);
    f.push_back(static_cast<float>(extra.better_range) / 10.0f);
    f.push_back(static_cast<float>(extra.better_armor) / 10.0f);
    f.push_back(static_cast<float>(extra.better_attack) / 10.0f);
    f.push_back(static_cast<float>(extra.better_scan) / 10.0f);

    /* the counts of version 1 were scaled for small games: late in a large game they reach 5-20 and sit at the clamp
     * of 2, so version 2 takes them on a log scale (0 -> 0, 1 -> 0.33, 7 -> 1, 63 -> 2)
     */
    static constexpr size_t kCounts[] = {8,  9,  10, 12, 13, 14, 15, 17, 18, 19, 20, 21, 26,
                                         31, 34, 35, 36, 37, 38, 39, 40, 41, 54, 55, 56, 57};

    for (const size_t index : kCounts) {
        f[index] = std::log2(1.0f + std::max(0.0f, f[index])) / 3.0f;
    }

    for (const float output : st.previous_outputs) {
        f.push_back(output);
    }

    st.previous_assets = extra.asset_value;
    st.previous_combat_value = extra.combat_value;
    st.previous_kills_value = combat.kills_value;
    st.previous_losses_value = combat.losses_value;
    st.previous_damage_taken = combat.damage_taken;
    st.previous_builders_lost = combat.builders_lost;
    st.previous_mines_lost = combat.mines_lost;

    return f;
}

}  // namespace

void AiCommander_SetTeamPolicy(int32_t team, const std::optional<AiCommanderPolicy>& policy) {
    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
        AiCommander_Teams[team] = AiCommanderTeamState{};
        AiCommander_Teams[team].policy = policy;
        AiCommander_Uses[team] = {};
    }
}

void AiCommander_ClearAll() {
    for (auto& st : AiCommander_Teams) {
        st = AiCommanderTeamState{};
    }

    AiCommander_Combat.fill(AiCommanderCombat{});

    for (auto& uses : AiCommander_Uses) {
        uses = {};
    }
}

std::array<AiCommanderUse, AiCommander_OutputSize> AiCommander_GetUse(int32_t team) {
    return team >= 0 && team < PLAYER_TEAM_MAX ? AiCommander_Uses[team]
                                               : std::array<AiCommanderUse, AiCommander_OutputSize>{};
}

int32_t AiCommander_GetUnitClass(ResourceID unit_type) {
    switch (unit_type) {
        case TANK:
        case ARTILLRY:
        case ROCKTLCH:
        case MISSLLCH:
        case ALNTANK:
        case ALNASGUN:
            return 0;

        case SCOUT:
        case FASTBOAT:
            return 1;

        case BOMBER:
        case ALNPLANE:
            return 2;

        case CORVETTE:
        case BATTLSHP:
        case SUBMARNE:
        case MSSLBOAT:
            return 3;

        case FIGHTER:
        case SP_FLAK:
        case INFANTRY:
        case SCANNER:
            return 4;

        default:
            return -1;
    }
}

void AiCommander_RecordDamage(const UnitInfo* target, int32_t damage) {
    if (target && target->team < PLAYER_TEAM_MAX && damage > 0) {
        AiCommander_Combat[target->team].damage_taken += damage;
    }
}

void AiCommander_RecordKill(uint16_t attacker_team, const UnitInfo* target) {
    if (!target || target->team >= PLAYER_TEAM_MAX || attacker_team >= PLAYER_TEAM_MAX ||
        attacker_team == target->team || !(target->flags & SELECTABLE) ||
        (target->flags & (GROUND_COVER | EXPLODING | MISSILE_UNIT))) {
        return;
    }

    const int64_t value = target->GetNormalRateBuildCost();

    AiCommander_Combat[attacker_team].kills_value += value;
    AiCommander_Combat[target->team].losses_value += value;

    const ResourceID type = target->GetUnitType();

    if (type == MININGST) {
        ++AiCommander_Combat[target->team].mines_lost;

    } else if (type == CONSTRCT || type == ENGINEER || type == SURVEYOR) {
        ++AiCommander_Combat[target->team].builders_lost;
    }
}

bool AiCommander_IsActive(int32_t team) {
    return team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN && AiCommander_Teams[team].policy.has_value();
}

void AiCommander_BeginTurn(uint16_t team) {
    if (!AiCommander_IsActive(team)) {
        return;
    }

    auto& st = AiCommander_Teams[team];
    const int32_t turn = GameManager_TurnCounter;
    const int32_t interval = std::max<int32_t>(1, st.policy->interval);

    if (st.last_eval_turn >= 0 && turn - st.last_eval_turn < interval) {
        return;
    }

    const bool is_elimination = ini_setting_victory_type == VICTORY_TYPE_ELIMINATION;

    if (st.policy->version == 2) {
        const auto features = EncodeFeaturesV2(team, st);
        const auto out = AiCommander_ForwardAny(*st.policy, features);

        st.adjustments = AiCommander_DecodeAdjustments(out, is_elimination);
        st.previous_outputs = out;

        Autoplay_RecordCommander(team, turn, st.policy->version, features, {out.begin(), out.end()});

    } else {
        const auto features = EncodeFeatures(team, st);
        const auto out = AiCommander_Forward(*st.policy, features);

        st.directives = AiCommander_DecodeDirectives(out, is_elimination);

        Autoplay_RecordCommander(team, turn, st.policy->version, {features.begin(), features.end()},
                                 {out.begin(), out.end()});
    }

    st.last_eval_turn = turn;
}

bool AiCommander_IsRelative(int32_t team) {
    return AiCommander_IsActive(team) && AiCommander_Teams[team].policy->version == 2;
}

namespace {

/* the team's value moved by a version 2 adjustment, within the limits of the value */
int32_t AdjustEconomy(int32_t value_id, int32_t base_value, int32_t delta) {
    const auto& info = AiEconomy_GetValueInfo(value_id);

    return std::clamp(base_value + delta, info.minimum, info.maximum);
}

int32_t KeepOr(int32_t choice, int32_t base_value) { return choice >= 0 ? choice : base_value; }

int32_t EconomyAdjusted(int32_t team, const AiCommanderAdjustments& a, int32_t value_id, int32_t base_value) {
    switch (value_id) {
        case AI_ECONOMY_MINES_PER_FACTORY:
            return CountUse(team, 0, base_value, AdjustEconomy(value_id, base_value, a.mines_per_factory_delta));
        case AI_ECONOMY_FACTORY_SPARE:
            return CountUse(team, 1, base_value, AdjustEconomy(value_id, base_value, a.factory_spare_delta));
        case AI_ECONOMY_BUILD_SPEED:
            return CountUse(team, 2, base_value, KeepOr(a.build_speed, base_value));
        case AI_ECONOMY_ATTACK_MARGIN:
            return CountUse(team, 3, base_value, AdjustEconomy(value_id, base_value, a.attack_margin_delta));
        case AI_ECONOMY_DEFENSE_DEPTH:
            return CountUse(team, 4, base_value, AdjustEconomy(value_id, base_value, a.defense_depth_delta));
        case AI_ECONOMY_MINE_COVER:
            return CountUse(team, 5, base_value, KeepOr(a.mine_cover, base_value));
        case AI_ECONOMY_POINTS_CHASE:
        case AI_ECONOMY_ECOSPHERES_EARLY:
        case AI_ECONOMY_ECOSPHERE_COVER:
            return CountUse(team, 6, base_value, KeepOr(a.ecospheres, base_value));
        case AI_ECONOMY_MATERIAL_PRIORITY:
            return CountUse(team, 7, base_value, KeepOr(a.material_priority, base_value));
        default:
            return base_value;
    }
}

int32_t ResearchAdjusted(int32_t team, const AiCommanderAdjustments& a, int32_t topic_id, int32_t base_value) {
    int32_t percent = 100;
    size_t output = 0;

    switch (topic_id) {
        case RESEARCH_TOPIC_ATTACK:
        case RESEARCH_TOPIC_SHOTS:
            percent = a.research_offense;
            output = 13;
            break;
        case RESEARCH_TOPIC_RANGE:
        case RESEARCH_TOPIC_SCAN:
            percent = a.research_range_scan;
            output = 14;
            break;
        case RESEARCH_TOPIC_ARMOR:
        case RESEARCH_TOPIC_HITS:
        case RESEARCH_TOPIC_COST:
            percent = a.research_defense_cost;
            output = 15;
            break;
        default:
            return base_value;
    }

    if (percent == 100) {
        return CountUse(team, output, base_value, base_value);
    }

    const auto& info = AiResearch_GetValueInfo(topic_id);

    return CountUse(team, output, base_value, std::clamp((base_value * percent) / 100, info.minimum, info.maximum));
}

}  // namespace

int32_t AiCommander_GetEconomyOverride(int32_t team, int32_t value_id, int32_t base_value) {
    if (!AiCommander_IsActive(team)) {
        return base_value;
    }

    if (AiCommander_IsRelative(team)) {
        return EconomyAdjusted(team, AiCommander_Teams[team].adjustments, value_id, base_value);
    }

    /* a version 1 policy that has not run yet (after a load, until the team's next turn) keeps the team's values */
    if (AiCommander_Teams[team].last_eval_turn < 0) {
        return base_value;
    }

    /* frozen as trained (AI version 27): Apex and Sovereign were trained while mines per factory, factory spare and
     * the points chase were read from the team's configuration, so their outputs for these never acted; they keep
     * the team's values, and these two strategies play as they were measured
     */
    if (value_id == AI_ECONOMY_MINES_PER_FACTORY || value_id == AI_ECONOMY_FACTORY_SPARE ||
        value_id == AI_ECONOMY_POINTS_CHASE) {
        return base_value;
    }

    const auto& d = AiCommander_Teams[team].directives;
    switch (value_id) {
        case AI_ECONOMY_MINES_PER_FACTORY: return d.mines_per_factory;
        case AI_ECONOMY_FACTORY_SPARE: return d.factory_spare;
        case AI_ECONOMY_BUILD_SPEED: return d.build_speed;
        case AI_ECONOMY_BUILDERS: return d.builders;
        case AI_ECONOMY_DEFENSE_DEPTH: return d.defense_depth;
        case AI_ECONOMY_MINE_COVER: return d.mine_cover;
        case AI_ECONOMY_POINTS_CHASE: return d.points_chase;
        case AI_ECONOMY_ECOSPHERES_EARLY: return d.ecospheres_early;
        case AI_ECONOMY_ECOSPHERE_COVER: return d.ecosphere_cover;
        case AI_ECONOMY_MATERIAL_PRIORITY: return d.material_priority;
        default: return base_value;
    }
}

int32_t AiCommander_GetResearchOverride(int32_t team, int32_t topic_id, int32_t base_value) {
    if (!AiCommander_IsActive(team)) {
        return base_value;
    }

    if (AiCommander_IsRelative(team)) {
        return ResearchAdjusted(team, AiCommander_Teams[team].adjustments, topic_id, base_value);
    }

    if (AiCommander_Teams[team].last_eval_turn < 0) {
        return base_value;
    }

    const auto& d = AiCommander_Teams[team].directives;
    switch (topic_id) {
        case RESEARCH_TOPIC_ATTACK:
        case RESEARCH_TOPIC_SHOTS: return d.research_offense;
        case RESEARCH_TOPIC_RANGE:
        case RESEARCH_TOPIC_SCAN: return d.research_range_scan;
        case RESEARCH_TOPIC_ARMOR:
        case RESEARCH_TOPIC_HITS:
        case RESEARCH_TOPIC_COST: return d.research_defense_cost;
        default: return base_value;
    }
}

int32_t AiCommander_GetUnitWeightPercent(int32_t team, ResourceID unit_type) {
    if (!AiCommander_IsActive(team)) {
        return 100;
    }

    const int32_t unit_class = AiCommander_GetUnitClass(unit_type);

    if (unit_class < 0) {
        return 100;
    }

    if (AiCommander_IsRelative(team)) {
        const auto& a = AiCommander_Teams[team].adjustments;
        const int32_t percents[] = {a.bias_land_heavy, a.bias_land_light, a.bias_air, a.bias_sea, a.bias_counter};

        return CountUse(team, 8 + unit_class, 100, percents[unit_class]);
    }

    if (AiCommander_Teams[team].last_eval_turn < 0) {
        return 100;
    }

    const auto& d = AiCommander_Teams[team].directives;
    const int32_t percents[] = {d.bias_land_heavy, d.bias_land_light, d.bias_air, d.bias_sea, d.bias_counter};

    return percents[unit_class];
}

namespace {

AiEconomyConfig BuildEvolvedEconomyConfig() {
    AiEconomyConfig cfg = AiEconomy_GetPresetConfig(AI_ECONOMY_PRESET_BALANCED);
    cfg.values[AI_ECONOMY_SURPLUS_FUEL] = 1;
    cfg.values[AI_ECONOMY_STOCKPILE] = 10;
    cfg.values[AI_ECONOMY_MINE_COVER] = 1;
    cfg.values[AI_ECONOMY_ARTILLERY] = 1;
    cfg.values[AI_ECONOMY_REPAIR_GIVEUP] = 2;
    cfg.values[AI_ECONOMY_ATTACK_MARGIN] = 150;
    cfg.values[AI_ECONOMY_ATTACK_GATHER] = 100;
    return cfg;
}

AiResearchConfig BuildEvolvedResearchConfig() {
    AiResearchConfig cfg = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_BALANCED);
    cfg.values[RESEARCH_TOPIC_ATTACK] = 225;
    cfg.values[RESEARCH_TOPIC_SCAN] = 275;
    cfg.values[RESEARCH_TOPIC_COST] = 25;
    return cfg;
}

AiEconomyPhaseConfig BuildEvolvedPhaseConfig() {
    AiEconomyPhaseConfig phases{};
    phases.early_until = 35;
    phases.mid_until = 75;
    phases.early.values[AI_ECONOMY_BUILD_SPEED] = 0;
    phases.early.values[AI_ECONOMY_MINES_PER_FACTORY] = 1;
    phases.early.values[AI_ECONOMY_ECOSPHERES_EARLY] = 0;
    phases.mid.values[AI_ECONOMY_BUILD_SPEED] = 0;
    phases.mid.values[AI_ECONOMY_FACTORY_SPARE] = 0;
    phases.late.values[AI_ECONOMY_ECOSPHERES_EARLY] = 1;
    return phases;
}

/* elim144_rich evolution winner (g11_c11): 59% win rate vs Balanced (1v3, 250 turns, 576 games). */
AiEconomyConfig BuildBuilderEconomyConfig() {
    AiEconomyConfig cfg = AiEconomy_GetPresetConfig(AI_ECONOMY_PRESET_BALANCED);
    cfg.values[AI_ECONOMY_MIN_MINES] = 1;
    cfg.values[AI_ECONOMY_SURVEY_COORDINATION] = 1;
    cfg.values[AI_ECONOMY_MINES_PER_FACTORY] = 2;
    cfg.values[AI_ECONOMY_MATERIAL_PRIORITY] = 1;
    cfg.values[AI_ECONOMY_BUILD_SPEED] = 1;
    cfg.values[AI_ECONOMY_RADAR_COVER] = 1;
    cfg.values[AI_ECONOMY_ATTACK_MARGIN] = 125;
    cfg.values[AI_ECONOMY_FACTORY_SPARE] = 6;
    return cfg;
}

AiResearchConfig BuildBuilderResearchConfig() {
    AiResearchConfig cfg = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_BALANCED);
    cfg.values[RESEARCH_TOPIC_SHOTS] = 125;
    cfg.values[RESEARCH_TOPIC_RANGE] = 250;
    return cfg;
}

AiEconomyPhaseConfig BuildBuilderPhaseConfig() {
    AiEconomyPhaseConfig phases{};
    phases.early_until = 35;
    phases.mid_until = 60;
    phases.early.values[AI_ECONOMY_FACTORY_SPARE] = 0;
    phases.mid.values[AI_ECONOMY_BUILD_SPEED] = 0;
    phases.mid.values[AI_ECONOMY_ECOSPHERES_EARLY] = 0;
    phases.late.values[AI_ECONOMY_MINES_PER_FACTORY] = 3;
    return phases;
}

}  // namespace

bool AiCommander_IsEvolvedStrategy(int32_t strategy) {
    return strategy == AI_STRATEGY_VANGUARD || strategy == AI_STRATEGY_APEX || strategy == AI_STRATEGY_SOVEREIGN ||
           AiCommander_IsBuilderStrategy(strategy);
}

bool AiCommander_IsBuilderStrategy(int32_t strategy) {
    return strategy == AI_STRATEGY_BUILDER || strategy == AI_STRATEGY_CREEPER;
}

void AiCommander_ApplyStrategyProfile(int32_t team, int32_t strategy, bool update_team_configs) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return;
    }

    if (!AiCommander_IsEvolvedStrategy(strategy)) {
        AiEconomy_SetTeamPhaseConfig(team, std::nullopt);
        AiCommander_SetTeamPolicy(team, std::nullopt);
        return;
    }

    AiStrategyProfile profile;

    (void)AiCommander_GetStrategyProfile(strategy, profile);

    if (update_team_configs) {
        AiEconomyTeamConfigs economy = AiEconomy_GetTeamConfigs();
        AiResearchTeamConfigs research = AiResearch_GetTeamConfigs();

        economy.teams[team] = profile.economy;
        research.teams[team] = profile.research;

        AiEconomy_SetTeamConfigs(economy);
        AiResearch_SetTeamConfigs(research);
    }

    AiEconomy_SetTeamPhaseConfig(team, profile.phases);
    AiCommander_SetTeamPolicy(team, profile.policy);
}

bool AiCommander_GetStrategyProfile(int32_t strategy, AiStrategyProfile& profile) {
    if (!AiCommander_IsEvolvedStrategy(strategy)) {
        return false;
    }

    const bool is_builder = AiCommander_IsBuilderStrategy(strategy);

    profile.economy = is_builder ? BuildBuilderEconomyConfig() : BuildEvolvedEconomyConfig();
    profile.research = is_builder ? BuildBuilderResearchConfig() : BuildEvolvedResearchConfig();
    profile.phases = is_builder ? BuildBuilderPhaseConfig() : BuildEvolvedPhaseConfig();
    profile.policy = std::nullopt;

    if (strategy == AI_STRATEGY_APEX) {
        AiCommanderPolicy policy{};
        policy.interval = AiCommander_ApexInterval;
        policy.params.assign(AiCommander_ApexParams.begin(), AiCommander_ApexParams.end());
        profile.policy = policy;

    } else if (strategy == AI_STRATEGY_SOVEREIGN) {
        AiCommanderPolicy policy{};
        policy.interval = AiCommander_SovereignInterval;
        policy.params.assign(AiCommander_SovereignParams.begin(), AiCommander_SovereignParams.end());
        profile.policy = policy;
    }

    return true;
}

void AiCommander_ApplyStrategySettings(int32_t team, int32_t strategy) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return;
    }

    if (AiCommander_IsBuilderStrategy(strategy)) {
        AiEconomy_SetSettingsConfig(BuildBuilderEconomyConfig(), team);
        AiResearch_SetSettingsConfig(BuildBuilderResearchConfig(), team);

    } else if (AiCommander_IsEvolvedStrategy(strategy) || strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        AiEconomy_SetSettingsConfig(BuildEvolvedEconomyConfig(), team);
        AiResearch_SetSettingsConfig(BuildEvolvedResearchConfig(), team);
    }
}
