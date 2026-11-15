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
#include "autounits.hpp"

#include <algorithm>
#include <map>
#include <memory>

#include "access.hpp"
#include "ailog.hpp"
#include "complex.hpp"
#include "enemyrange.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

/* how far from the unit a square out of fire is looked for */
constexpr int32_t AutoUnits_MaxEscapeDistance{16};

struct AutoUnits_Escape {
    int32_t turn;
    Point from;
};

/* the last escape attempt of each unit, so that a failed move is not ordered again and again */
std::map<uint16_t, AutoUnits_Escape> AutoUnits_Escapes;

}  // namespace

bool AutoUnits_IsAuto(const UnitInfo* unit) {
    return unit->auto_survey || unit->auto_bulldozer || unit->auto_repair || unit->auto_upgrade ||
           unit->auto_supply;
}

bool AutoUnits_IsAvoidDangerOn() {
    return ResourceManager_GetSettings()->GetNumericValue("auto_units_avoid_danger", 1) != 0;
}

bool AutoUnits_AvoidsDanger(const UnitInfo* unit) {
    return UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER && AutoUnits_IsAvoidDangerOn() &&
           AutoUnits_IsAuto(unit);
}

uint8_t AutoUnits_GetPathCautionLevel(UnitInfo* unit) {
    /* a unit that stands in fire has to cross it to get out */
    return (AutoUnits_AvoidsDanger(unit) && !EnemyRange_IsThreatened(unit)) ? CAUTION_LEVEL_AVOID_ALL_DAMAGE
                                                                            : CAUTION_LEVEL_NONE;
}

uint8_t AutoUnits_GetCautionLevel(uint16_t team) {
    return (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER && !AutoUnits_IsAvoidDangerOn())
               ? CAUTION_LEVEL_NONE
               : CAUTION_LEVEL_AVOID_ALL_DAMAGE;
}

bool AutoUnits_LeaveDanger(UnitInfo* unit) {
    if (!AutoUnits_AvoidsDanger(unit) || unit->speed <= 0 || unit->hits <= 0 || !EnemyRange_IsThreatened(unit)) {
        return false;
    }

    const Point position(unit->grid_x, unit->grid_y);
    const auto known = AutoUnits_Escapes.find(unit->GetId());

    if (known != AutoUnits_Escapes.end() && known->second.turn == GameManager_TurnCounter &&
        known->second.from == position) {
        return false;
    }

    if (AutoUnits_Escapes.size() > 64) {
        AutoUnits_Escapes.clear();
    }

    AutoUnits_Escapes[unit->GetId()] = {GameManager_TurnCounter, position};

    /* the unit stands in fire, a map that keeps the squares in fire out of reach would have no way out: the way is
     * found without caution, the nearest square it reaches that is out of fire is the goal
     */
    TransporterMap map(unit, 2, CAUTION_LEVEL_NONE);
    bool found = false;
    Point best;
    int32_t best_distance{0};

    for (int32_t x = std::max(0, position.x - AutoUnits_MaxEscapeDistance);
         x <= std::min<int32_t>(ResourceManager_MapSize.x - 1, position.x + AutoUnits_MaxEscapeDistance); ++x) {
        for (int32_t y = std::max(0, position.y - AutoUnits_MaxEscapeDistance);
             y <= std::min<int32_t>(ResourceManager_MapSize.y - 1, position.y + AutoUnits_MaxEscapeDistance); ++y) {
            const Point square(x, y);
            const int32_t distance = Access_GetSquaredDistance(unit, square);

            if (distance == 0 || (found && distance >= best_distance) ||
                !Access_IsAccessible(unit->GetUnitType(), unit->team, x, y, AccessModifier_SameClassBlocks)) {
                continue;
            }

            if (map.Search(square) && !EnemyRange_IsSquareThreatened(unit, square)) {
                found = true;
                best = square;
                best_distance = distance;
            }
        }
    }

    if (!found) {
        AILOG(log, "Auto unit at [{},{}] is in enemy fire and has no safe square in reach.", position.x + 1,
              position.y + 1);

        return false;
    }

    AILOG(log, "Auto unit at [{},{}] leaves enemy fire for [{},{}].", position.x + 1, position.y + 1, best.x + 1,
          best.y + 1);

    unit->move_to_grid_x = best.x;
    unit->move_to_grid_y = best.y;

    UnitsManager_SetNewOrder(unit, ORDER_MOVE, ORDER_STATE_INIT);

    return true;
}

bool AutoUnits_RefillFromComplex(UnitInfo* unit, int32_t& blocked_turn, ResourceID access_type, const char* label) {
    if (blocked_turn == GameManager_TurnCounter) {
        return false;
    }

    struct Candidate {
        Complex* complex;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const building = it->Get();
        Complex* const complex = building->GetComplex();

        if (!complex || building->team != unit->team || building->hits <= 0 ||
            building->GetOrder() == ORDER_CLEAR || building->GetOrder() == ORDER_DISABLE ||
            complex->material <= 0 ||
            ResourceManager_GetUnit(building->GetUnitType()).GetCargoType() != Unit::CargoType::CARGO_TYPE_RAW) {
            continue;
        }

        bool known = false;

        for (const auto& candidate : candidates) {
            if (candidate.complex == complex) {
                known = true;
                break;
            }
        }

        if (!known) {
            candidates.push_back({complex, Access_GetApproximateDistance(building, unit)});
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.complex < b.complex;
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        const int32_t free_space = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - unit->storage;
        const int32_t amount = std::min(free_space, static_cast<int32_t>(candidate.complex->material));

        if (amount <= 0) {
            continue;
        }

        bool found = false;
        Point best;
        UnitInfo* best_building = nullptr;
        int32_t best_distance{0};

        for (auto building = UnitsManager_StationaryUnits.Begin(), building_end = UnitsManager_StationaryUnits.End();
             building != building_end; ++building) {
            if ((*building).GetComplex() != candidate.complex || (*building).hits <= 0) {
                continue;
            }

            const int32_t size = ((*building).flags & BUILDING) ? 2 : 1;

            /* the squares around the building, the ones next to its corners too */
            for (int32_t x = (*building).grid_x - 1; x <= (*building).grid_x + size; ++x) {
                for (int32_t y = (*building).grid_y - 1; y <= (*building).grid_y + size; ++y) {
                    if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                        (x >= (*building).grid_x && x < (*building).grid_x + size && y >= (*building).grid_y &&
                         y < (*building).grid_y + size)) {
                        continue;
                    }

                    const Point square(x, y);
                    const int32_t distance = Access_GetSquaredDistance(unit, square);

                    if ((found && distance >= best_distance) ||
                        !Access_IsAccessible(access_type, unit->team, x, y, AccessModifier_SameClassBlocks)) {
                        continue;
                    }

                    if (!map) {
                        map = std::make_unique<TransporterMap>(unit, 2, AutoUnits_GetCautionLevel(unit->team));
                    }

                    if (map->Search(square)) {
                        found = true;
                        best = square;
                        best_building = building->Get();
                        best_distance = distance;
                    }
                }
            }
        }

        if (found) {
            if (Task_IsAdjacent(best_building, unit->grid_x, unit->grid_y)) {
                AILOG(log, "{}: take {} material from the complex.", label, amount);

                unit->transfer_cargo = -amount;
                unit->SetParent(best_building);

                UnitsManager_SetNewOrder(unit, ORDER_TRANSFER, ORDER_STATE_INIT);

                return true;
            }

            if (unit->speed > 0) {
                unit->move_to_grid_x = best.x;
                unit->move_to_grid_y = best.y;

                UnitsManager_SetNewOrder(unit, ORDER_MOVE, ORDER_STATE_INIT);

                AILOG(log, "{}: drive to the complex for material.", label);

                return true;
            }
        }
    }

    if (unit->speed > 0) {
        /* no complex with material that it can reach: wait, and look again next turn */
        blocked_turn = GameManager_TurnCounter;
    }

    return false;
}
