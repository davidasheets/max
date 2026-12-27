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


#include "stopdanger.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <memory>

#include "access.hpp"
#include "enemyrange.hpp"
#include "fogmemory.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "heatmap.hpp"
#include "searcher.hpp"
#include "text.hpp"
#include "turnreach.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "unitvalues.hpp"

namespace {

/* what the squares that a unit reaches depend on */
struct StopDanger_Key {
    const UnitInfo* unit{nullptr};
    uint32_t unit_id{0};
    int32_t grid_x{-1};
    int32_t grid_y{-1};
    int32_t speed{0};
    int32_t move_fraction{0};
    int32_t turn{-1};
    uint64_t sight{0};

    bool operator==(const StopDanger_Key& other) const = default;
};

StopDanger_Key StopDanger_GetKey(const UnitInfo* unit) {
    const auto& heat_map = UnitsManager_TeamInfo[unit->team].heat_map;

    return {unit,        unit->GetId(),       unit->grid_x,           unit->grid_y,
            unit->speed, unit->move_fraction, GameManager_TurnCounter, heat_map ? heat_map->GetChangeCounter() : 0};
}

/* an aircraft flies straight and as far as its speed goes, as Paths_GetAirPath() does it */
std::optional<Point> StopDanger_FindAirStop(const UnitInfo* unit, Point square) {
    const int32_t distance_x = square.x - unit->grid_x;
    const int32_t distance_y = square.y - unit->grid_y;
    int32_t distance = std::sqrt(distance_x * distance_x + distance_y * distance_y) * 4.0 + 0.5;
    const int32_t max_distance = unit->speed * 4;

    distance = std::max(distance - unit->move_fraction, 2);

    if (max_distance >= distance) {
        return square;
    }

    const Point stop((distance_x * max_distance) / distance + unit->grid_x,
                     (distance_y * max_distance) / distance + unit->grid_y);

    if (stop == Point(unit->grid_x, unit->grid_y)) {
        return std::nullopt;
    }

    return stop;
}

/* the last square of the way that the unit pays for with its speed, step by step as the game does it when it moves */
std::optional<Point> StopDanger_FollowPath(const UnitInfo* unit, const AccessMap& map, const PathResult& path) {
    Point position(unit->grid_x, unit->grid_y);
    int32_t speed = unit->speed;
    int32_t fraction = unit->move_fraction;
    bool has_moved = false;

    for (const PathStep& step : path.steps) {
        const Point next(position.x + step.x, position.y + step.y);
        int32_t cost = map(next.x, next.y) & 0x1F;

        if (step.x && step.y) {
            cost = (cost * 3) / 2;
        }

        cost -= std::min(fraction, cost);

        const int32_t speed_cost = (cost + 3) / 4;

        if (speed_cost > speed) {
            break;
        }

        speed -= speed_cost;
        fraction = speed_cost * 4 - cost;
        position = next;
        has_moved = true;
    }

    return has_moved ? std::optional<Point>(position) : std::nullopt;
}

std::optional<Point> StopDanger_FindGroundStop(UnitInfo* unit, Point square, CostMaps& cost_maps,
                                               const TurnReach& reach) {
    if (reach.GetSpeedLeft(square) >= 0) {
        return square;
    }

    return StopDanger_FindStopOnMap(unit, cost_maps.Get(unit), square);
}

bool StopDanger_IsOnMap(Point square) {
    return square.x >= 0 && square.y >= 0 && square.x < ResourceManager_MapSize.x &&
           square.y < ResourceManager_MapSize.y;
}

bool StopDanger_CanMoveTo(const UnitInfo* unit, Point square) {
    return StopDanger_IsOnMap(square) && square != Point(unit->grid_x, unit->grid_y) && unit->speed > 0 &&
           !GameManager_RealTime;
}

/* the flags of the unit on the square: an aircraft is in the air unless it lands on a pad there */
uint32_t StopDanger_GetTargetFlags(UnitInfo* unit, Point stop) {
    uint32_t flags = unit->flags;

    if (flags & MOBILE_AIR_UNIT) {
        const UnitInfo* const receiver = Access_GetReceiverUnit(unit, stop.x, stop.y);

        if (receiver && receiver->GetUnitType() == LANDPAD) {
            flags &= ~HOVERING;

        } else {
            flags |= HOVERING;
        }
    }

    return flags;
}

/* A turret can come into view without its square, when it is fired at: then the turret itself counts. */
bool StopDanger_IsInView(const FogMark& mark, uint16_t team) {
    const auto units = Hash_MapHash[Point(mark.grid_x, mark.grid_y)];

    if (units) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).team == mark.team && (*it).GetUnitType() == mark.unit_type && (*it).IsVisibleToTeam(team)) {
                return true;
            }
        }
    }

    return false;
}

}  // namespace

std::optional<Point> StopDanger_FindStopOnMap(const UnitInfo* unit, AccessMap map, Point square) {
    /* as PathsManager::BuildAccessMap() does it */
    map(unit->grid_x, unit->grid_y) = 2;

    PathSearchContext search(map, Point(unit->grid_x, unit->grid_y), square, false, INT16_MAX);
    const auto path = search.RunSearch();

    return path ? StopDanger_FollowPath(unit, map, *path) : std::nullopt;
}

std::optional<Point> StopDanger_FindStop(UnitInfo* unit, Point square) {
    if (!StopDanger_CanMoveTo(unit, square)) {
        return std::nullopt;
    }

    if (unit->flags & MOBILE_AIR_UNIT) {
        return StopDanger_FindAirStop(unit, square);
    }

    CostMaps cost_maps;
    const TurnReach reach(unit, cost_maps);

    return StopDanger_FindGroundStop(unit, square, cost_maps, reach);
}

int32_t StopDanger_GetDamage(UnitInfo* unit, Point stop) {
    if (UnitInfo_IsStealthy(unit->GetUnitType(), stop) && !unit->IsDetectedByOtherTeam()) {
        return 0;
    }

    const uint32_t flags = StopDanger_GetTargetFlags(unit, stop);
    int32_t damage = 0;

    for (auto* list : {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* const enemy = it->Get();

            if (enemy->shots > 0 && EnemyRange_IsKnownArmedEnemy(enemy, unit->team) &&
                EnemyRange_CanFireAtSquare(enemy, unit, flags, stop)) {
                damage += enemy->shots * UnitsManager_GetAttackDamage(enemy, unit, 0);
            }
        }
    }

    /* with everything on the map in sight there is nothing to remember */
    if (!GameManager_AllVisible) {
        for (const FogMark& mark : FogMemory_Get(unit->team)) {
            if (mark.attack > 0 && mark.shots > 0 && !StopDanger_IsInView(mark, unit->team) &&
                Access_IsValidAttackTarget(mark.unit_type, ResourceManager_GetUnit(mark.unit_type).GetFlags(),
                                           unit->GetUnitType(), flags, stop) &&
                Access_IsWithinAttackRange(mark.unit_type, Point(mark.grid_x, mark.grid_y), stop.x, stop.y,
                                           mark.range)) {
                UnitValues values;

                values.SetAttribute(ATTRIB_ATTACK, mark.attack);

                damage += mark.shots * UnitsManager_GetAttackDamage(mark.unit_type, &values, unit->GetUnitType(),
                                                                    unit->GetBaseValues(), 0);
            }
        }
    }

    return damage;
}

StopDangerInfo StopDanger_Get(UnitInfo* unit, Point square) {
    static StopDanger_Key last_key;
    static std::unique_ptr<CostMaps> cost_maps;
    static std::unique_ptr<TurnReach> reach;
    static Point last_square{-1, -1};
    static std::optional<Point> stop;

    StopDangerInfo info;

    if (!StopDanger_CanMoveTo(unit, square)) {
        return info;
    }

    if (unit->flags & MOBILE_AIR_UNIT) {
        stop = StopDanger_FindAirStop(unit, square);
        last_square = Point(-1, -1);

    } else {
        const StopDanger_Key key = StopDanger_GetKey(unit);

        if (key != last_key || !reach) {
            cost_maps = std::make_unique<CostMaps>();
            reach = std::make_unique<TurnReach>(unit, *cost_maps);
            last_key = key;
            last_square = Point(-1, -1);
        }

        if (square != last_square) {
            stop = StopDanger_FindGroundStop(unit, square, *cost_maps, *reach);
            last_square = square;
        }
    }

    if (stop) {
        info.stop = *stop;
        info.is_on_way = *stop != square;
        info.damage = StopDanger_GetDamage(unit, *stop);
    }

    return info;
}

std::string StopDanger_GetText(const UnitInfo* unit, const StopDangerInfo& info) {
    char text[200];

    if (info.damage <= 0) {
        return {};
    }

    const bool is_deadly = info.damage >= unit->hits;

    if (info.is_on_way) {
        if (is_deadly) {
            SDL_snprintf(text, sizeof(text), _(e2a4), info.stop.x + 1, info.stop.y + 1, info.damage);

        } else {
            SDL_snprintf(text, sizeof(text), _(e2a3), info.stop.x + 1, info.stop.y + 1, info.damage, unit->hits);
        }

    } else if (is_deadly) {
        SDL_snprintf(text, sizeof(text), _(e2a2), info.damage);

    } else {
        SDL_snprintf(text, sizeof(text), _(e2a1), info.damage, unit->hits);
    }

    return text;
}
