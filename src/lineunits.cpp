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


#include "lineunits.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>

#include "access.hpp"
#include "autotransfer.hpp"
#include "constructorblocks.hpp"
#include "game_manager.hpp"
#include "groundpath.hpp"
#include "hash.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

enum LineWaitStage : int32_t {
    /* the engineer stands before the square with the unit */
    LINE_WAIT_WAITING,
    /* skipping: on its way round the unit to the square after it */
    LINE_WAIT_MOVING,
};

struct LineWait {
    uint32_t unit_id;
    ResourceID unit_type;
    int32_t build_rate;
    /* the square with the unit, the end of the line, and the square the engineer goes on from when it skips */
    Point next;
    Point end;
    Point start;
    /* it skips the square instead of waiting */
    bool skip;
    LineWaitStage stage;
};

std::vector<LineWait> LineUnits_List;

bool LineUnits_IsGroundUnit(const UnitInfo& unit) {
    return (unit.flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT)) && !(unit.flags & STATIONARY) && unit.hits > 0 &&
           !(unit.GetOrder() == ORDER_IDLE && unit.GetOrderState() == ORDER_STATE_STORE);
}

std::vector<SmartPointer<UnitInfo>> LineUnits_GetUnits(int32_t grid_x, int32_t grid_y) {
    std::vector<SmartPointer<UnitInfo>> units;

    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return units;
    }

    if (const auto list = Hash_MapHash[Point(grid_x, grid_y)]) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if (LineUnits_IsGroundUnit(*it)) {
                units.emplace_back(it->Get());
            }
        }
    }

    return units;
}

/* an own unit that only waits: idle or on sentry (an auto helper between jobs waits too), not a builder at work, a
 * bulldozer clearing or a unit that moves
 */
bool LineUnits_IsMovable(const UnitInfo& unit, uint16_t team) {
    return unit.team == team && unit.speed > 0 && unit.GetUnitType() != ENGINEER && unit.GetUnitType() != CONSTRCT &&
           ((unit.GetOrder() == ORDER_AWAIT && unit.GetOrderState() == ORDER_STATE_EXECUTING_ORDER) ||
            (unit.GetOrder() == ORDER_SENTRY && unit.GetOrderState() == ORDER_STATE_EXECUTING_ORDER));
}

/* the squares of the line from \p from to \p to, both included */
std::vector<Point> LineUnits_GetLine(Point from, Point to) {
    std::vector<Point> squares;
    const int32_t dx = (to.x > from.x) - (to.x < from.x);
    const int32_t dy = (to.y > from.y) - (to.y < from.y);
    Point square = from;

    for (int32_t guard = 0; guard < 1024; ++guard) {
        squares.push_back(square);

        if (square == to) {
            break;
        }

        square.x += dx;
        square.y += dy;
    }

    return squares;
}

enum LineStart { LINE_START_FAILED, LINE_START_PENDING, LINE_START_DONE };

/* the engineer builds the rest of the line, from its square to the end (as a chained line starts, item 205) */
LineStart LineUnits_StartLine(LineWait& wait, UnitInfo* unit) {
    if (unit->grid_x != wait.end.x && unit->grid_y != wait.end.y) {
        return LINE_START_FAILED;
    }

    if (AutoRoadBridge_IsActive(unit)) {
        wait.unit_type = AutoRoadBridge_GetTypeForSquare(unit->grid_x, unit->grid_y);
    }

    unit->GetBuildList().Clear();
    unit->GetBuildList().PushBack(&wait.unit_type);
    unit->SetBuildRate(wait.build_rate);

    const int32_t cost = AutoTransfer_GetItemCost(unit, wait.unit_type);

    if (unit->storage < cost) {
        const bool pending = AutoTransfer_Request(unit, cost) == AUTO_TRANSFER_PENDING;

        unit->GetBuildList().Clear();

        return pending ? LINE_START_PENDING : LINE_START_FAILED;
    }

    unit->move_to_grid_x = unit->grid_x;
    unit->move_to_grid_y = unit->grid_y;
    unit->path = nullptr;

    if (unit->grid_x != wait.end.x || unit->grid_y != wait.end.y) {
        unit->path = new (std::nothrow) GroundPath(wait.end.x, wait.end.y);
        unit->path->AppendLinearSteps(wait.end.x - unit->grid_x, wait.end.y - unit->grid_y);
    }

    unit->BuildOrder();

    GameManager_UpdateDrawBounds();

    return LINE_START_DONE;
}

/* returns false when the wait is over (the line goes on, or ends) */
bool LineUnits_Step(LineWait& wait, UnitInfo* unit) {
    const bool is_waiting = unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;

    if (wait.stage == LINE_WAIT_MOVING) {
        if (unit->GetOrder() == ORDER_MOVE) {
            return true;
        }

        if (!is_waiting || unit->grid_x != wait.start.x || unit->grid_y != wait.start.y) {
            SDL_Log("Line units: unit %i did not get round to %i,%i, its line ends.", unit->GetId(), wait.start.x,
                    wait.start.y);

            return false;
        }

        return LineUnits_StartLine(wait, unit) == LINE_START_PENDING;
    }

    if (!is_waiting) {
        /* another order of the player */
        return false;
    }

    if (!LineUnits_IsOccupied(wait.next.x, wait.next.y)) {
        return LineUnits_StartLine(wait, unit) == LINE_START_PENDING;
    }

    if (!wait.skip) {
        return true;
    }

    /* the first square after the unit that is free, the engineer goes round to it */
    const std::vector<Point> rest = LineUnits_GetLine(wait.next, wait.end);

    for (size_t index = 1; index < rest.size(); ++index) {
        const Point square = rest[index];

        if (!LineUnits_IsOccupied(square.x, square.y) &&
            Access_IsAccessible(unit->GetUnitType(), unit->team, square.x, square.y, AccessModifier_SameClassBlocks)) {
            SDL_Log("Line units: unit %i skips %i,%i, a unit stands there.", unit->GetId(), wait.next.x, wait.next.y);

            wait.start = square;
            wait.stage = LINE_WAIT_MOVING;

            unit->move_to_grid_x = square.x;
            unit->move_to_grid_y = square.y;
            unit->path = nullptr;

            UnitsManager_SetNewOrder(unit, ORDER_MOVE, ORDER_STATE_INIT);

            return true;
        }
    }

    SDL_Log("Line units: the rest of the line of unit %i is taken by units, the line ends.", unit->GetId());

    return false;
}

}  // namespace

bool LineUnits_IsSkipMode() {
    return ResourceManager_GetSettings()->GetNumericValue("line_units_in_way", 0) == 0;
}

bool LineUnits_IsMoveOwnOn() {
    return ResourceManager_GetSettings()->GetNumericValue("line_move_own_units", 1) != 0;
}

bool LineUnits_IsOccupied(int32_t grid_x, int32_t grid_y) { return !LineUnits_GetUnits(grid_x, grid_y).empty(); }

bool LineUnits_IgnoringUnits(const std::vector<Point>& squares, const std::function<bool()>& check) {
    /* not in network games, where every computer has to see the same units in the way */
    if (Remote_IsNetworkGame) {
        return check();
    }

    std::vector<SmartPointer<UnitInfo>> units;

    for (const Point& square : squares) {
        for (auto& unit : LineUnits_GetUnits(square.x, square.y)) {
            if (std::find(units.begin(), units.end(), unit) == units.end()) {
                units.push_back(unit);
            }
        }
    }

    for (auto& unit : units) {
        Hash_MapHash.Remove(&*unit);
    }

    const bool result = check();

    /* the check may take a unit out of the map and put it back itself (a constructor's series checks its sites
     * without the constructor): such a unit is in the map again now and would have two entries (bug reports
     * 063/064, a ghost constructor that could not start its series)
     */
    for (auto& unit : units) {
        Hash_MapHash.Remove(&*unit);
        Hash_MapHash.Add(&*unit);
    }

    return result;
}

int32_t LineUnits_MoveOwnUnitsAside(const UnitInfo* builder, const std::vector<Point>& squares,
                                    const std::vector<Point>& keep_clear) {
    std::vector<Point> taken;
    int32_t count = 0;

    const auto is_kept_clear = [&](Point point) {
        return std::find(keep_clear.begin(), keep_clear.end(), point) != keep_clear.end() ||
               std::find(squares.begin(), squares.end(), point) != squares.end() ||
               std::find(taken.begin(), taken.end(), point) != taken.end();
    };

    for (const Point& square : squares) {
        for (auto& unit : LineUnits_GetUnits(square.x, square.y)) {
            if (unit.Get() == builder || !LineUnits_IsMovable(*unit, builder->team)) {
                continue;
            }

            Point best(-1, -1);
            int32_t best_score = INT32_MAX;

            for (int32_t y = square.y - 2; y <= square.y + 2; ++y) {
                for (int32_t x = square.x - 2; x <= square.x + 2; ++x) {
                    const Point point(x, y);
                    const int32_t ring = std::max(std::abs(x - square.x), std::abs(y - square.y));
                    const int32_t score = ring * 100 + std::abs(x - unit->grid_x) + std::abs(y - unit->grid_y);

                    if (ring == 0 || x < 0 || y < 0 || x >= ResourceManager_MapSize.x ||
                        y >= ResourceManager_MapSize.y || score >= best_score || is_kept_clear(point) ||
                        LineUnits_IsOccupied(x, y) ||
                        !Access_IsAccessible(unit->GetUnitType(), unit->team, x, y, AccessModifier_SameClassBlocks)) {
                        continue;
                    }

                    best = point;
                    best_score = score;
                }
            }

            if (best.x < 0) {
                continue;
            }

            SDL_Log("Line units: unit %i steps aside from %i,%i to %i,%i for the line of unit %i.", unit->GetId(),
                    square.x, square.y, best.x, best.y, builder->GetId());

            taken.push_back(best);

            unit->move_to_grid_x = best.x;
            unit->move_to_grid_y = best.y;
            unit->path = nullptr;

            UnitsManager_SetNewOrder(&*unit, ORDER_MOVE, ORDER_STATE_INIT);

            ++count;
        }
    }

    return count;
}

bool LineUnits_OnEngineerBlocked(UnitInfo* unit, Point next) {
    if (!unit || Remote_IsNetworkGame || unit->GetUnitType() != ENGINEER || unit->GetOrder() != ORDER_BUILD ||
        UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER || unit->GetBuildList().GetCount() == 0 ||
        !LineUnits_IsOccupied(next.x, next.y)) {
        return false;
    }

    const Point end(unit->move_to_grid_x, unit->move_to_grid_y);

    /* a line: the next square is between the engineer and the end */
    if ((next.x != end.x && next.y != end.y) || (unit->grid_x == end.x && unit->grid_y == end.y)) {
        return false;
    }

    const std::vector<Point> rest = LineUnits_GetLine(next, end);
    const int32_t moved = LineUnits_IsMoveOwnOn() ? LineUnits_MoveOwnUnitsAside(unit, {next}, rest) : 0;

    LineWait wait{unit->GetId(), unit->GetConstructedUnitType(), unit->GetBuildRate(), next, end, next,
                  moved == 0 && LineUnits_IsSkipMode(), LINE_WAIT_WAITING};

    std::erase_if(LineUnits_List, [unit](const LineWait& other) { return other.unit_id == unit->GetId(); });

    LineUnits_List.push_back(wait);

    SDL_Log("Line units: unit %i finds a unit on %i,%i of its line, it %s.", unit->GetId(), next.x, next.y,
            wait.skip ? "skips the square" : "waits");

    return true;
}

bool LineUnits_IsPending(const UnitInfo* unit) {
    return unit && std::any_of(LineUnits_List.begin(), LineUnits_List.end(),
                               [unit](const LineWait& wait) { return wait.unit_id == unit->GetId(); });
}

void LineUnits_Tick() {
    if (LineUnits_List.empty() || GameManager_GameState == GAME_STATE_9_END_TURN) {
        return;
    }

    for (size_t index = 0; index < LineUnits_List.size();) {
        UnitInfo* const unit = Hash_UnitHash[LineUnits_List[index].unit_id];

        if (unit && unit->hits > 0 && !GameManager_IsActiveTurn(unit->team)) {
            ++index;

            continue;
        }

        if (!unit || unit->hits <= 0 || !LineUnits_Step(LineUnits_List[index], unit)) {
            LineUnits_List.erase(LineUnits_List.begin() + static_cast<std::ptrdiff_t>(index));

        } else {
            ++index;
        }
    }
}

void LineUnits_Clear() { LineUnits_List.clear(); }
