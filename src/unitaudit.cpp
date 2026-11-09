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

#include "unitaudit.hpp"

#include <SDL3/SDL_log.h>

#include <format>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "game_manager.hpp"
#include "hash.hpp"
#include "paths_manager.hpp"
#include "resource_manager.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "unitstate.hpp"

namespace {

/* at most this many findings are logged one by one per run, the summary counts all */
constexpr int32_t UnitAudit_LogLimit{40};

struct UnitAudit {
    const char* when;
    int32_t findings{0};
    std::map<std::string, int32_t> kinds;

    void Report(const char* kind, const std::string& detail) {
        ++findings;
        ++kinds[kind];

        if (findings <= UnitAudit_LogLimit) {
            SDL_Log("UnitAudit (%s, turn %i): %s: %s.", when, GameManager_TurnCounter, kind, detail.c_str());
        }
    }
};

/* the containers whose storage counts units, not material */
bool UnitAudit_IsUnitContainer(const UnitInfo& unit) {
    switch (unit.GetUnitType()) {
        case SEATRANS:
        case AIRTRANS:
        case CLNTRANS:
        case DEPOT:
        case HANGAR:
        case DOCK:
        case BARRACKS: {
            return true;
        } break;

        default: {
            return false;
        } break;
    }
}

}  // namespace

int32_t UnitAudit_Run(const char* when, bool units_settled) {
    UnitAudit audit{when};
    std::set<UnitInfo*> listed;
    std::map<UnitInfo*, int32_t> stored_counts;

    SmartList<UnitInfo>* const lists[] = {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits,
                                          &UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits};

    for (SmartList<UnitInfo>* list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            listed.insert(it->Get());
        }
    }

    /* every square each unit is listed on in the map hash */
    std::map<UnitInfo*, std::set<std::pair<int32_t, int32_t>>> squares;

    for (const auto& entry : Hash_MapHash.GetEntries()) {
        UnitInfo* const unit = entry.unit.Get();

        if (!listed.contains(unit)) {
            audit.Report("map entry of a unit that is not in the game",
                         std::format("{} at {},{}", UnitState_Describe(*unit), entry.grid_x + 1, entry.grid_y + 1));

        } else if (!squares[unit].insert({entry.grid_x, entry.grid_y}).second) {
            audit.Report("duplicate map entry",
                         std::format("{} at {},{}", UnitState_Describe(*unit), entry.grid_x + 1, entry.grid_y + 1));
        }
    }

    for (SmartList<UnitInfo>* list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo& unit = *it;
            const bool stored = UnitState_IsStored(unit);

            if (unit.team >= PLAYER_TEAM_MAX || unit.grid_x < 0 || unit.grid_x >= ResourceManager_MapSize.x ||
                unit.grid_y < 0 || unit.grid_y >= ResourceManager_MapSize.y) {
                audit.Report("team or square out of range", UnitState_Describe(unit));

                continue;
            }

            if (list != &UnitsManager_GroundCoverUnits && unit.hits == 0 && unit.GetOrder() != ORDER_EXPLODE &&
                unit.GetOrderState() != ORDER_STATE_DESTROY) {
                audit.Report("unit without hits in the game", UnitState_Describe(unit));
            }

            if (unit.GetId() != 0xFFFF && Hash_UnitHash[unit.GetId()] != &unit) {
                audit.Report("unit missing from the unit hash", UnitState_Describe(unit));
            }

            UnitInfo* const parent = unit.GetParent();
            const auto order = unit.GetOrder();

            /* the parent of a finished building or unit is the unit that built it, it may be long gone; it matters
             * only while the parent is the container or the partner of an action
             */
            const bool parent_matters = stored || order == ORDER_MOVE_TO_UNIT || order == ORDER_LOAD ||
                                        order == ORDER_UNLOAD || order == ORDER_ACTIVATE || order == ORDER_CLEAR ||
                                        order == ORDER_AWAIT_TAPE_POSITIONING;

            if (parent && parent_matters && !listed.contains(parent)) {
                audit.Report("parent no longer in the game",
                             std::format("{}, parent {}", UnitState_Describe(unit), UnitState_Describe(*parent)));
            }

            const auto& unit_squares = squares[&unit];

            if (stored) {
                if (!unit_squares.empty()) {
                    audit.Report("stored unit on the map", UnitState_Describe(unit));
                }

                if (parent && UnitAudit_IsUnitContainer(*parent)) {
                    ++stored_counts[parent];

                    if (parent->team != unit.team) {
                        audit.Report("stored in a container of another team", UnitState_Describe(unit));
                    }
                }

                continue;
            }

            /* units that are being scaled into or out of a container, or landing in one, are left to finish */
            if (unit.GetOrder() == ORDER_AWAIT_SCALING || UnitState_IsAirTransition(unit) ||
                (unit.GetOrder() == ORDER_IDLE && parent)) {
                continue;
            }

            std::set<std::pair<int32_t, int32_t>> expected{{unit.grid_x, unit.grid_y}};

            if (unit.flags & BUILDING) {
                expected.insert({unit.grid_x + 1, unit.grid_y});
                expected.insert({unit.grid_x, unit.grid_y + 1});
                expected.insert({unit.grid_x + 1, unit.grid_y + 1});
            }

            for (const auto& square : expected) {
                if (!unit_squares.contains(square)) {
                    audit.Report(
                        "unit missing from the map on its square",
                        std::format("{} at {},{}", UnitState_Describe(unit), square.first + 1, square.second + 1));
                }
            }

            for (const auto& square : unit_squares) {
                if (!expected.contains(square)) {
                    const Point target = unit.GetInTransitTarget();

                    if (!(unit.IsInTransit() && target.x == square.first && target.y == square.second)) {
                        audit.Report(
                            "map entry away from the unit",
                            std::format("{} at {},{}", UnitState_Describe(unit), square.first + 1, square.second + 1));
                    }
                }
            }

            if (units_settled && UnitState_IsBusy(unit)) {
                if (ResourceManager_GetPathsManager().HasRequest(&unit) && unit.GetOrder() != ORDER_MOVE &&
                    unit.GetOrder() != ORDER_MOVE_TO_UNIT && unit.GetOrder() != ORDER_MOVE_TO_ATTACK) {
                    /* a computer player's request that waits for the path finder, not saved, the task asks again */
                    audit.Report("path request waiting at a stable moment", UnitState_Describe(unit));

                } else {
                    audit.Report("unit busy at a stable moment", UnitState_Describe(unit));
                }
            }
        }
    }

    for (SmartList<UnitInfo>* list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo& unit = *it;

            if (UnitAudit_IsUnitContainer(unit)) {
                const int32_t count = stored_counts[&unit];
                const int32_t capacity = unit.GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

                if (unit.storage != count || count > capacity) {
                    audit.Report("container count differs from the units inside",
                                 std::format("{} counts {}, holds {}, room for {}", UnitState_Describe(unit),
                                             unit.storage, count, capacity));
                }
            }
        }
    }

    if (audit.findings) {
        std::string summary;

        for (const auto& [kind, count] : audit.kinds) {
            summary += std::format("{}{} {}", summary.empty() ? "" : ", ", count, kind);
        }

        SDL_Log("UnitAudit (%s, turn %i): %i findings: %s.", when, GameManager_TurnCounter, audit.findings,
                summary.c_str());

    } else {
        SDL_Log("UnitAudit (%s, turn %i): no findings.", when, GameManager_TurnCounter);
    }

    return audit.findings;
}
