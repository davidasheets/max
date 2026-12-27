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

#include "pathchain.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "autotransfer.hpp"
#include "constructorblocks.hpp"
#include "game_manager.hpp"
#include "groundpath.hpp"
#include "hash.hpp"
#include "lineunits.hpp"
#include "paths.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

enum PathChainStage : int32_t {
    /* building a line */
    PATH_CHAIN_BUILDING,
    /* on its way to the first square of the next line */
    PATH_CHAIN_LEAVING,
};

struct Chain {
    uint32_t unit_id;
    ResourceID unit_type;
    int32_t build_rate;
    /* the end of the line under way, then the ends of the lines after it */
    std::vector<Point> ends;
    /* the line under way ends at ends[current] */
    size_t current;
    PathChainStage stage;
};

std::vector<Chain> PathChain_List;

/* the engineer is done with its line: it waits in the last building it finished, or stands idle */
bool PathChain_IsLineDone(const UnitInfo* unit) {
    const UnitInfo* const building = unit->GetParent();

    if (unit->path) {
        return false;
    }

    if (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY && building &&
        building->GetOrder() == ORDER_IDLE && building->GetOrderState() == ORDER_STATE_BUILDING_READY) {
        return true;
    }

    return unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;
}

/* the line of \p chain that ends at ends[current] starts at the engineer's square: it gets the material for the first
 * building and starts the line; false ends the chain
 */
bool PathChain_StartLine(Chain& chain, UnitInfo* unit) {
    const Point end = chain.ends[chain.current];

    if (unit->grid_x != end.x && unit->grid_y != end.y) {
        SDL_Log("Path chain: unit %i is not in line with its next end, the chain ends.", unit->GetId());

        return false;
    }

    /* the engineer stands on the square it builds on first: it is left out of the check, as in the constructor series
     */
    bool is_free;

    {
        const MapHashIgnore ignore{unit};

        if (AutoRoadBridge_IsActive(unit)) {
            chain.unit_type = AutoRoadBridge_GetTypeForSquare(unit->grid_x, unit->grid_y);
        }

        /* item 244: a first square that already has the item is skipped when the line starts */
        is_free = (AutoRoadBridge_IsActive(unit)
                       ? AutoRoadBridge_IsSquareAccessible(unit->team, unit->grid_x, unit->grid_y)
                       : UnitsManager_IsBlockAccessible(unit->team, chain.unit_type, unit->grid_x, unit->grid_y)) ||
                  ((unit->grid_x != end.x || unit->grid_y != end.y) &&
                   TerrainSkip_IsSkippable(unit->team, chain.unit_type, AutoRoadBridge_IsActive(unit), unit->grid_x,
                                           unit->grid_y));
    }

    if (!is_free) {
        SDL_Log(
            "Path chain: the next line of unit %i is blocked, the chain ends (at %i,%i to %i,%i, order %i state %i).",
            unit->GetId(), unit->grid_x, unit->grid_y, end.x, end.y, unit->GetOrder(), unit->GetOrderState());

        return false;
    }

    unit->GetBuildList().Clear();
    unit->GetBuildList().PushBack(&chain.unit_type);
    unit->SetBuildRate(chain.build_rate);

    const int32_t cost = AutoTransfer_GetItemCost(unit, chain.unit_type);

    if (unit->storage < cost) {
        if (AutoTransfer_Request(unit, cost) == AUTO_TRANSFER_PENDING) {
            unit->GetBuildList().Clear();

            return true;
        }

        SDL_Log("Path chain: unit %i has not the material for its next line, the chain ends.", unit->GetId());

        unit->GetBuildList().Clear();

        return false;
    }

    unit->path = nullptr;

    if (unit->grid_x != end.x || unit->grid_y != end.y) {
        unit->path = new (std::nothrow) GroundPath(end.x, end.y);
        unit->path->AppendLinearSteps(end.x - unit->grid_x, end.y - unit->grid_y);
    }

    unit->BuildOrder(ORDER_REQUEST_COMMAND, {.move_to = Point(unit->grid_x, unit->grid_y)});

    chain.stage = PATH_CHAIN_BUILDING;

    GameManager_UpdateDrawBounds();

    return true;
}

/* returns true when the chain goes on */
bool PathChain_Step(Chain& chain, UnitInfo* unit) {
    /* a disabled engineer takes no order: the chain goes on when it recovers */
    if (unit->IsDisabled()) {
        return true;
    }

    if (chain.stage == PATH_CHAIN_LEAVING) {
        /* on its way: the step out of the building or the move */
        if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
            return unit->GetOrder() == ORDER_ACTIVATE || unit->GetOrder() == ORDER_MOVE ||
                   unit->GetOrder() == ORDER_TRANSFER ||
                   (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY);
        }

        const Point start = PathChain_GetLineStart(chain.ends[chain.current - 1], chain.ends[chain.current]);

        if (unit->grid_x != start.x || unit->grid_y != start.y) {
            SDL_Log("Path chain: unit %i did not arrive at its next line, the chain ends.", unit->GetId());

            return false;
        }

        return PathChain_StartLine(chain, unit);
    }

    /* item 244b: the line waits for a unit in the way, or goes round it */
    if (LineUnits_IsPending(unit)) {
        return true;
    }

    if (!PathChain_IsLineDone(unit)) {
        /* building, between two buildings of the line, or taking material; the orders of the player end the chain
         * (GameManager_SetUnitOrder), so does any other order
         */
        return unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING ||
               unit->GetOrder() == ORDER_ACTIVATE || unit->GetOrder() == ORDER_MOVE ||
               unit->GetOrder() == ORDER_TRANSFER || unit->GetOrder() == ORDER_AWAIT;
    }

    if (chain.current + 1 >= chain.ends.size()) {
        return false;
    }

    const Point from = chain.ends[chain.current];
    const Point to = chain.ends[chain.current + 1];

    /* a line that stopped short (a blocked square) ends the chain */
    if (std::abs(unit->grid_x - from.x) > 1 || std::abs(unit->grid_y - from.y) > 1) {
        SDL_Log("Path chain: unit %i stopped before the end of its line, the chain ends.", unit->GetId());

        return false;
    }
    const Point start = PathChain_GetLineStart(from, to);

    if (!Access_IsAccessible(unit->GetUnitType(), unit->team, start.x, start.y, AccessModifier_SameClassBlocks)) {
        SDL_Log("Path chain: the first square of the next line of unit %i is blocked, the chain ends.", unit->GetId());

        return false;
    }

    ++chain.current;
    chain.stage = PATH_CHAIN_LEAVING;

    if (unit->GetOrder() == ORDER_BUILD) {
        /* it leaves the building it finished onto the first square of the next line */
        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE, ORDER_STATE_IN_TRANSITION,
                                 {.move_to = start});

    } else {
        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = start});
    }

    return true;
}

UnitInfo* PathChain_FindUnit(uint32_t id) {
    UnitInfo* const unit = Hash_UnitHash[id];

    return (unit && unit->GetUnitType() == ENGINEER) ? unit : nullptr;
}

}  // namespace

bool PathChain_IsAvailable(const UnitInfo* unit) {
    return unit && unit->GetUnitType() == ENGINEER && !Remote_IsNetworkGame &&
           ResourceManager_GetSettings()->GetNumericValue("chained_paths", 1) != 0 &&
           UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER;
}

Point PathChain_GetLineStart(Point from, Point to) {
    const int32_t dx = (to.x > from.x) - (to.x < from.x);
    const int32_t dy = (to.y > from.y) - (to.y < from.y);

    return Point(from.x + dx, from.y + dy);
}

void PathChain_Begin(UnitInfo* unit, ResourceID unit_type, int32_t build_rate, Point first_end,
                     const std::vector<Point>& ends) {
    PathChain_End(unit);

    if (!ends.empty()) {
        std::vector<Point> all{first_end};

        all.insert(all.end(), ends.begin(), ends.end());

        PathChain_List.push_back({unit->GetId(), unit_type, build_rate, all, 0, PATH_CHAIN_BUILDING});

        SDL_Log("Path chain: unit %i builds %i lines.", unit->GetId(), static_cast<int32_t>(all.size()));
    }
}

std::optional<Point> PathChain_GetLastEnd(const UnitInfo* unit) {
    if (!unit) {
        return std::nullopt;
    }

    for (const Chain& chain : PathChain_List) {
        if (chain.unit_id == unit->GetId() && !chain.ends.empty()) {
            return chain.ends.back();
        }
    }

    if (unit->GetOrder() == ORDER_BUILD && unit->path != nullptr) {
        /* while the engineer builds the first square of its line it is still ordered to that square, only the path
         * knows the end of the line (the path of a builder in an old save has no end)
         */
        if (const auto* const path = dynamic_cast<const GroundPath*>(unit->path.Get())) {
            return Point(path->GetEndX(), path->GetEndY());
        }

        return Point(unit->move_to_grid_x, unit->move_to_grid_y);
    }

    return std::nullopt;
}

void PathChain_Append(UnitInfo* unit, const std::vector<Point>& ends) {
    if (!unit || ends.empty()) {
        return;
    }

    for (Chain& chain : PathChain_List) {
        if (chain.unit_id == unit->GetId()) {
            chain.ends.insert(chain.ends.end(), ends.begin(), ends.end());

            SDL_Log("Path chain: unit %i continues with %i more lines.", unit->GetId(),
                    static_cast<int32_t>(ends.size()));

            return;
        }
    }

    const std::optional<Point> end = PathChain_GetLastEnd(unit);

    if (end && unit->GetBuildList().GetCount() > 0) {
        PathChain_Begin(unit, *unit->GetBuildList()[0], unit->GetBuildRate(), *end, ends);
    }
}

bool PathChain_IsActive(const UnitInfo* unit) {
    return std::any_of(PathChain_List.begin(), PathChain_List.end(),
                       [unit](const Chain& chain) { return chain.unit_id == unit->GetId(); });
}

void PathChain_End(const UnitInfo* unit) {
    std::erase_if(PathChain_List, [unit](const Chain& chain) { return chain.unit_id == unit->GetId(); });
}

std::vector<std::pair<Point, Point>> PathChain_GetRemainingLines(const UnitInfo* unit) {
    std::vector<std::pair<Point, Point>> lines;

    for (const Chain& chain : PathChain_List) {
        if (chain.unit_id == unit->GetId()) {
            /* an engineer on its way to the next line has not started it yet */
            const size_t first = chain.stage == PATH_CHAIN_LEAVING ? chain.current : chain.current + 1;

            for (size_t i = std::max<size_t>(first, 1); i < chain.ends.size(); ++i) {
                lines.emplace_back(PathChain_GetLineStart(chain.ends[i - 1], chain.ends[i]), chain.ends[i]);
            }
        }
    }

    return lines;
}

void PathChain_Tick() {
    if (PathChain_List.empty() || GameManager_GameState == GAME_STATE_9_END_TURN) {
        return;
    }

    for (size_t i = 0; i < PathChain_List.size();) {
        UnitInfo* const unit = PathChain_FindUnit(PathChain_List[i].unit_id);

        if (!unit || unit->hits <= 0 || !PathChain_IsAvailable(unit) || !GameManager_IsActiveTurn(unit->team) ||
            !PathChain_Step(PathChain_List[i], unit)) {
            if (unit && !GameManager_IsActiveTurn(unit->team)) {
                /* the chain waits for the turn of the team */
                ++i;
                continue;
            }

            SDL_Log("Path chain: the chain of unit %i ends (order %i, state %i).", PathChain_List[i].unit_id,
                    unit ? unit->GetOrder() : -1, unit ? unit->GetOrderState() : -1);

            PathChain_List.erase(PathChain_List.begin() + i);

        } else {
            ++i;
        }
    }
}

void PathChain_Clear() { PathChain_List.clear(); }

std::string PathChain_SaveState() {
    nlohmann::json data = nlohmann::json::array();

    for (const auto& chain : PathChain_List) {
        nlohmann::json ends = nlohmann::json::array();

        for (const auto& end : chain.ends) {
            ends.push_back({end.x, end.y});
        }

        data.push_back({{"unit", chain.unit_id},
                        {"type", static_cast<int32_t>(chain.unit_type)},
                        {"rate", chain.build_rate},
                        {"ends", ends},
                        {"current", chain.current},
                        {"stage", static_cast<int32_t>(chain.stage)}});
    }

    return data.dump();
}

bool PathChain_LoadState(const std::string& text) {
    PathChain_Clear();

    try {
        const auto data = nlohmann::json::parse(text);

        for (const auto& entry : data) {
            Chain chain{
                entry.at("unit").get<uint32_t>(),  static_cast<ResourceID>(entry.at("type").get<int32_t>()),
                entry.at("rate").get<int32_t>(),   {},
                entry.at("current").get<size_t>(), static_cast<PathChainStage>(entry.at("stage").get<int32_t>())};

            for (const auto& end : entry.at("ends")) {
                chain.ends.emplace_back(end.at(0).get<int32_t>(), end.at(1).get<int32_t>());
            }

            if (chain.ends.size() > 1 && chain.current < chain.ends.size()) {
                PathChain_List.push_back(chain);
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Path chain: the saved state is damaged (%s).", e.what());

        PathChain_Clear();

        return false;
    }

    return true;
}
