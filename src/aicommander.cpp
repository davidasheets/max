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

#include "aicommander_weights.hpp"
#include "aieconomy.hpp"
#include "aiplayer.hpp"
#include "airesearch.hpp"
#include "complex.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"
#include "world.hpp"

namespace {

struct AiCommanderTeamState {
    std::optional<AiCommanderPolicy> policy;
    AiCommanderDirectives directives{};
    int32_t last_eval_turn{-999};
    float cached_water_frac{-1.0f};
};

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

std::array<float, AiCommander_InputSize> EncodeFeatures(uint16_t team, AiCommanderTeamState& st) {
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

    return f;
}

}  // namespace

void AiCommander_SetTeamPolicy(int32_t team, const std::optional<AiCommanderPolicy>& policy) {
    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
        AiCommander_Teams[team].policy = policy;
        AiCommander_Teams[team].directives = AiCommanderDirectives{};
        AiCommander_Teams[team].last_eval_turn = -999;
        AiCommander_Teams[team].cached_water_frac = -1.0f;
    }
}

void AiCommander_ClearAll() {
    for (auto& st : AiCommander_Teams) {
        st.policy.reset();
        st.directives = AiCommanderDirectives{};
        st.last_eval_turn = -999;
        st.cached_water_frac = -1.0f;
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

    const auto features = EncodeFeatures(team, st);
    const auto out = AiCommander_Forward(*st.policy, features);
    st.directives = AiCommander_DecodeDirectives(out, ini_setting_victory_type == VICTORY_TYPE_ELIMINATION);
    st.last_eval_turn = turn;
}

int32_t AiCommander_GetEconomyOverride(int32_t team, int32_t value_id, int32_t base_value) {
    if (!AiCommander_IsActive(team)) {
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

    const auto& d = AiCommander_Teams[team].directives;
    switch (unit_type) {
        case TANK:
        case ARTILLRY:
        case ROCKTLCH:
        case MISSLLCH:
        case ALNTANK:
        case ALNASGUN: return d.bias_land_heavy;

        case SCOUT:
        case FASTBOAT: return d.bias_land_light;

        case BOMBER:
        case ALNPLANE: return d.bias_air;

        case FIGHTER:
        case SP_FLAK:
        case INFANTRY:
        case SCANNER: return d.bias_counter;

        case CORVETTE:
        case BATTLSHP:
        case SUBMARNE:
        case MSSLBOAT: return d.bias_sea;

        default: return 100;
    }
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
           strategy == AI_STRATEGY_BUILDER;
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

    const bool is_builder = (strategy == AI_STRATEGY_BUILDER);

    if (update_team_configs) {
        AiEconomyTeamConfigs economy = AiEconomy_GetTeamConfigs();
        AiResearchTeamConfigs research = AiResearch_GetTeamConfigs();

        economy.teams[team] = is_builder ? BuildBuilderEconomyConfig() : BuildEvolvedEconomyConfig();
        research.teams[team] = is_builder ? BuildBuilderResearchConfig() : BuildEvolvedResearchConfig();

        AiEconomy_SetTeamConfigs(economy);
        AiResearch_SetTeamConfigs(research);
    }

    AiEconomy_SetTeamPhaseConfig(team, is_builder ? BuildBuilderPhaseConfig() : BuildEvolvedPhaseConfig());

    if (strategy == AI_STRATEGY_APEX) {
        AiCommanderPolicy policy{};
        policy.interval = AiCommander_ApexInterval;
        policy.params = AiCommander_ApexParams;
        AiCommander_SetTeamPolicy(team, policy);

    } else if (strategy == AI_STRATEGY_SOVEREIGN) {
        AiCommanderPolicy policy{};
        policy.interval = AiCommander_SovereignInterval;
        policy.params = AiCommander_SovereignParams;
        AiCommander_SetTeamPolicy(team, policy);

    } else {
        AiCommander_SetTeamPolicy(team, std::nullopt);
    }
}

void AiCommander_ApplyStrategySettings(int32_t team, int32_t strategy) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return;
    }

    if (strategy == AI_STRATEGY_BUILDER) {
        AiEconomy_SetSettingsConfig(BuildBuilderEconomyConfig(), team);
        AiResearch_SetSettingsConfig(BuildBuilderResearchConfig(), team);

    } else if (AiCommander_IsEvolvedStrategy(strategy) || strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        AiEconomy_SetSettingsConfig(BuildEvolvedEconomyConfig(), team);
        AiResearch_SetSettingsConfig(BuildEvolvedResearchConfig(), team);
    }
}
