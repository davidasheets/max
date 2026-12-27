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

#include "economyreport.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "aidifficulty.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "enums.hpp"
#include "idlecost.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

static std::array<std::vector<EconomyHistoryEntry>, PLAYER_TEAM_MAX> EconomyReport_History;

/* a building that is still being put down by its builder is marked by this order and state (see
 * UnitsManager_BuildingReady), disabled units do not take part in the economy */
static bool EconomyReport_IsActive(UnitInfo* unit) {
    return !(unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_BUILDING_READY) &&
           !unit->IsDisabled();
}

/* the same factor as Cargo_GetNetProduction uses for the output of a mine, in quarters */
int32_t EconomyReport_GetDifficultyFactor(uint16_t team) {
    int32_t factor{4};

    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        const int32_t opponent = AiDifficulty_GetLevel(team);

        if (opponent == OPPONENT_TYPE_MASTER) {
            factor = 5;

        } else if (opponent == OPPONENT_TYPE_GOD) {
            factor = 6;
        }
    }

    return factor;
}

static void EconomyReport_AddBuilding(UnitInfo* unit, EconomyStats& stats) {
    const ResourceID type = unit->GetUnitType();
    const Cargo cargo = Cargo_GetNetProduction(unit);

    /* now */
    if (cargo.life > 0) {
        stats[ECONOMY_WORKERS_AVAILABLE] += cargo.life;
    } else {
        stats[ECONOMY_WORKERS_USED] -= cargo.life;
    }

    if (cargo.raw > 0) {
        stats[ECONOMY_RAW_MINED] += cargo.raw;
    } else {
        stats[ECONOMY_RAW_USED] -= cargo.raw;
    }

    if (cargo.fuel > 0) {
        stats[ECONOMY_FUEL_MINED] += cargo.fuel;
    } else {
        stats[ECONOMY_FUEL_USED] -= cargo.fuel;
    }

    if (cargo.gold > 0) {
        stats[ECONOMY_GOLD_MINED] += cargo.gold;
    } else {
        stats[ECONOMY_GOLD_USED] -= cargo.gold;
    }

    if (cargo.power > 0) {
        stats[ECONOMY_POWER_GENERATED] += cargo.power;
    } else {
        stats[ECONOMY_POWER_USED] -= cargo.power;
    }

    /* max */
    const int32_t raw_rate = Cargo_GetRawConsumptionRate(type, unit->GetMaxAllowedBuildRate());
    const int32_t fuel_rate = Cargo_GetFuelConsumptionRate(type);
    const int32_t power_rate = Cargo_GetPowerConsumptionRate(type);
    const int32_t life_rate = Cargo_GetLifeConsumptionRate(type);
    const int32_t gold_rate = Cargo_GetGoldConsumptionRate(type);

    if (raw_rate > 0) {
        stats[ECONOMY_RAW_MAX_USED] += raw_rate;
    }

    if (fuel_rate > 0) {
        stats[ECONOMY_FUEL_MAX_USED] += fuel_rate;
    }

    if (gold_rate > 0) {
        stats[ECONOMY_GOLD_MAX_USED] += gold_rate;
    }

    if (power_rate > 0) {
        stats[ECONOMY_POWER_MAX_USED] += power_rate;

    } else if (power_rate < 0) {
        stats[ECONOMY_POWER_MAX_GENERATED] -= power_rate;
    }

    if (life_rate > 0) {
        stats[ECONOMY_WORKERS_NEEDED] += life_rate;

    } else if (life_rate < 0) {
        stats[ECONOMY_WORKERS_MAX_AVAILABLE] -= life_rate;
    }

    if (UnitsManager_IsMiningStation(type)) {
        const int32_t factor = EconomyReport_GetDifficultyFactor(unit->team);

        stats[ECONOMY_RAW_MAX_MINED] += (unit->raw_mining_max * factor) / 4;
        stats[ECONOMY_FUEL_MAX_MINED] += (unit->fuel_mining_max * factor) / 4;
        stats[ECONOMY_GOLD_MAX_MINED] += (unit->gold_mining_max * factor) / 4;
    }
}

/* the stats of the finished buildings of the team that belong to the complex (any complex when it is null) */
static EconomyStats EconomyReport_GetBuildingStats(uint16_t team, Complex* complex) {
    EconomyStats stats{};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* unit = it->Get();

        if (unit->team == team && unit->GetComplex() != nullptr &&
            (complex == nullptr || unit->GetComplex() == complex) && EconomyReport_IsActive(unit)) {
            EconomyReport_AddBuilding(unit, stats);
        }
    }

    return stats;
}

static void EconomyReport_CountUnit(UnitInfo* unit, EconomyStats& stats) {
    const ResourceID type = unit->GetUnitType();
    const uint32_t flags = unit->flags;

    if (flags & STATIONARY) {
        if (type == GUNTURRT || type == ANTIAIR || type == ARTYTRRT || type == ANTIMSSL) {
            ++stats[ECONOMY_TURRETS];
        }

    } else if (flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) {
        if (type == CONSTRCT || type == ENGINEER) {
            ++stats[ECONOMY_BUILDERS];

        } else if (UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[unit->team], type)
                       ->GetAttribute(ATTRIB_ATTACK) > 0) {
            ++stats[ECONOMY_COMBAT_UNITS];

        } else {
            ++stats[ECONOMY_SUPPORT_UNITS];
        }

        if (flags & MOBILE_AIR_UNIT) {
            ++stats[ECONOMY_AIR_UNITS];
        }

        if ((flags & MOBILE_SEA_UNIT) && !(flags & MOBILE_LAND_UNIT)) {
            ++stats[ECONOMY_SEA_UNITS];
        }
    }
}

EconomyStats EconomyReport_GetTeamStats(uint16_t team) {
    EconomyStats stats = EconomyReport_GetBuildingStats(team, nullptr);

    for (SmartList<UnitInfo>* list :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* unit = it->Get();

            if (unit->team == team && (unit->flags & SELECTABLE) && !(unit->flags & GROUND_COVER) &&
                EconomyReport_IsActive(unit)) {
                EconomyReport_CountUnit(unit, stats);
            }
        }
    }

    return stats;
}

EconomyStats EconomyReport_GetComplexStats(uint16_t team, Complex* complex) {
    if (complex == nullptr) {
        return EconomyStats{};
    }

    return EconomyReport_GetBuildingStats(team, complex);
}

int32_t EconomyReport_GetBuildingCount(uint16_t team, Complex* complex) {
    int32_t count{0};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* unit = it->Get();

        if (unit->team == team && unit->GetComplex() == complex && (unit->flags & BUILDING) &&
            EconomyReport_IsActive(unit)) {
            ++count;
        }
    }

    return count;
}

std::vector<Complex*> EconomyReport_GetComplexes(uint16_t team) {
    std::vector<std::pair<int32_t, Complex*>> counted;
    std::vector<Complex*> result;

    if (team >= PLAYER_TEAM_MAX || UnitsManager_TeamInfo[team].team_units == nullptr) {
        return result;
    }

    auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

    complexes.ForEachRaw([&counted](Complex& complex) { counted.emplace_back(0, &complex); });

    if (counted.empty()) {
        return result;
    }

    /* all complexes are counted in one walk (as EconomyReport_GetBuildingCount() counts one); neighbours in the unit
     * list mostly belong to the same complex
     */
    size_t last{0};

    UnitsManager_StationaryUnits.ForEachRaw([&counted, &last, team](UnitInfo& unit) {
        if (unit.team != team || !(unit.flags & BUILDING) || !EconomyReport_IsActive(&unit)) {
            return;
        }

        const Complex* const complex = unit.GetComplex();

        if (counted[last].second != complex) {
            const auto it = std::find_if(counted.begin(), counted.end(),
                                         [complex](const auto& entry) { return entry.second == complex; });

            if (it == counted.end()) {
                return;
            }

            last = it - counted.begin();
        }

        ++counted[last].first;
    });

    std::erase_if(counted, [](const auto& entry) { return entry.first <= 0; });

    /* most buildings first, the list order of equal complexes stays */
    std::stable_sort(counted.begin(), counted.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

    for (const auto& entry : counted) {
        result.push_back(entry.second);
    }

    return result;
}

/* the stats of the team with its idle builders and factories, without losses */
static EconomyStats EconomyReport_GetStatsWithIdle(uint16_t team) {
    EconomyStats stats = EconomyReport_GetTeamStats(team);
    const IdleCost idle = IdleCost_Count(team);

    stats[ECONOMY_IDLE_BUILDERS] = idle.builders;
    stats[ECONOMY_IDLE_FACTORIES] = idle.factories;

    return stats;
}

EconomyStats EconomyReport_GetCurrentStats(uint16_t team) {
    EconomyStats stats = EconomyReport_GetStatsWithIdle(team);
    const auto& history = EconomyReport_GetHistory(team);

    if (!history.empty()) {
        stats[ECONOMY_RAW_LOST] = history.back().stats[ECONOMY_RAW_LOST];
        stats[ECONOMY_FUEL_LOST] = history.back().stats[ECONOMY_FUEL_LOST];
    }

    return stats;
}

void EconomyReport_SetLoss(uint16_t team, int32_t turn, int32_t raw, int32_t fuel) {
    if (team < PLAYER_TEAM_MAX && !EconomyReport_History[team].empty() &&
        EconomyReport_History[team].back().turn == turn) {
        EconomyStats& stats = EconomyReport_History[team].back().stats;

        stats[ECONOMY_RAW_LOST] = raw;
        stats[ECONOMY_FUEL_LOST] = fuel;
    }
}

void EconomyReport_ClearHistory() {
    for (auto& history : EconomyReport_History) {
        history.clear();
    }
}

void EconomyReport_RecordTurn(int32_t turn) {
    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_NONE ||
            UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_ELIMINATED) {
            continue;
        }

        auto& history = EconomyReport_History[team];

        if (!history.empty() && history.back().turn >= turn) {
            /* the turn is recorded already (a turn is never recorded twice) */
            continue;
        }

        EconomyHistoryEntry entry;

        entry.turn = turn;
        entry.stats = EconomyReport_GetStatsWithIdle(team);

        history.push_back(entry);

        if (history.size() > static_cast<size_t>(ECONOMY_HISTORY_DEPTH)) {
            history.erase(history.begin(), history.end() - ECONOMY_HISTORY_DEPTH);
        }
    }
}

const std::vector<EconomyHistoryEntry>& EconomyReport_GetHistory(uint16_t team) {
    static const std::vector<EconomyHistoryEntry> empty;

    return team < PLAYER_TEAM_MAX ? EconomyReport_History[team] : empty;
}

std::string EconomyReport_SaveState() {
    json data;
    json teams = json::object();

    data["version"] = 1;
    data["metrics"] = ECONOMY_METRIC_COUNT;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (EconomyReport_History[team].empty()) {
            continue;
        }

        json rows = json::array();

        for (const auto& entry : EconomyReport_History[team]) {
            json row = json::array();

            row.push_back(entry.turn);

            for (const int32_t value : entry.stats) {
                row.push_back(value);
            }

            rows.push_back(row);
        }

        teams[std::to_string(team)] = rows;
    }

    data["teams"] = teams;

    return data.dump();
}

bool EconomyReport_LoadState(const std::string& text) {
    EconomyReport_ClearHistory();

    try {
        const json data = json::parse(text);

        if (!data.is_object() || !data.contains("teams") || !data["teams"].is_object()) {
            return false;
        }

        for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            const auto key = std::to_string(team);

            if (!data["teams"].contains(key) || !data["teams"][key].is_array()) {
                continue;
            }

            for (const auto& row : data["teams"][key]) {
                if (!row.is_array() || row.empty() || !row[0].is_number_integer()) {
                    continue;
                }

                EconomyHistoryEntry entry;

                entry.turn = row[0].get<int32_t>();

                /* extra values are ignored, missing ones stay 0 */
                for (size_t i = 0; i < entry.stats.size() && i + 1 < row.size(); ++i) {
                    if (row[i + 1].is_number_integer()) {
                        entry.stats[i] = row[i + 1].get<int32_t>();
                    }
                }

                if (EconomyReport_History[team].empty() || EconomyReport_History[team].back().turn < entry.turn) {
                    EconomyReport_History[team].push_back(entry);
                }
            }

            auto& history = EconomyReport_History[team];

            if (history.size() > static_cast<size_t>(ECONOMY_HISTORY_DEPTH)) {
                history.erase(history.begin(), history.end() - ECONOMY_HISTORY_DEPTH);
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Economy history is damaged (%s).", e.what());

        EconomyReport_ClearHistory();

        return false;
    }

    return true;
}
