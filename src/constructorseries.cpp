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

#include "constructorseries.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "autotransfer.hpp"
#include "constructorblocks.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "lineunits.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct Series {
    uint32_t unit_id;
    ResourceID unit_type;
    int32_t build_rate;
    std::vector<SeriesSite> sites;
    /* the site the constructor builds on (or has just left for) */
    size_t current;
    /* the constructor has been sent onto the next site and has not arrived */
    bool is_leaving;
    /* the series waits for a unit to move off the next site or the square out of the block (logged once) */
    bool is_waiting_logged{false};
    /* item 244b: the own units in the way were sent aside (once per site), some of them went */
    bool moved_aside{false};
    bool units_sent_aside{false};
    /* item 244b: the constructor was sent onto a site it did not step onto (once per site) */
    bool move_tried{false};
};

std::vector<Series> ConstructorSeries_List;

UnitInfo* ConstructorSeries_FindUnit(uint32_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id) {
            return it->Get();
        }
    }

    return nullptr;
}

/* the constructor waits in the building or the block of roads or platforms it has finished */
bool ConstructorSeries_IsFinished(const UnitInfo* unit) {
    const UnitInfo* const building = unit->GetParent();

    return (unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY && !unit->path &&
            building && building->GetOrder() == ORDER_IDLE &&
            building->GetOrderState() == ORDER_STATE_BUILDING_READY) ||
           ConstructorBlocks_IsWaitingInBlock(unit);
}

/* a mobile unit other than the constructor stands on one of the squares: it can move away, the series waits for it */
bool ConstructorSeries_IsUnitInTheWay(const UnitInfo* unit, int32_t ulx, int32_t uly, int32_t size) {
    for (int32_t y = uly; y < uly + size; ++y) {
        for (int32_t x = ulx; x < ulx + size; ++x) {
            const auto units = Hash_MapHash[Point(x, y)];

            if (units) {
                for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                    if (it->Get() != unit && ((*it).flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT)) && (*it).hits > 0 &&
                        (*it).GetOrder() != ORDER_IDLE) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

/* the series waits for the unit in the way (item 230): true, with one log line */
bool ConstructorSeries_Wait(Series& series, const UnitInfo* unit, int32_t x, int32_t y) {
    if (!series.is_waiting_logged) {
        series.is_waiting_logged = true;

        SDL_Log("Constructor series: a unit stands at %i,%i in the way of unit %i, the series waits for it.", x, y,
                unit->GetId());
    }

    return true;
}

/* item 244: a 2x2 site of a block that has the item on every square (bug report 060): the series passes over it */
bool ConstructorSeries_IsSiteCovered(UnitInfo* unit, ResourceID unit_type, const SeriesSite& site) {
    const bool auto_rb = AutoRoadBridge_IsActive(unit);

    if (!auto_rb && !ConstructorBlocks_IsBlock(unit, unit_type)) {
        return false;
    }

    const MapHashIgnore ignore{unit};

    return ConstructorBlocks_IsSiteCovered(unit->team, unit_type, auto_rb, site.x, site.y,
                                           AccessModifier_SameClassBlocks);
}

/* item 244: the constructor stands on a site that needs nothing: it goes on to a square of the next site */
bool ConstructorSeries_PassOver(Series& series, UnitInfo* unit) {
    if (series.current + 1 >= series.sites.size()) {
        SDL_Log("Constructor series: the last site of unit %i needs nothing, the series ends.", unit->GetId());

        return false;
    }

    const SeriesSite& next = series.sites[series.current + 1];
    int32_t best_distance = INT32_MAX;
    Point best(-1, -1);

    for (int32_t y = next.y; y < next.y + 2; ++y) {
        for (int32_t x = next.x; x < next.x + 2; ++x) {
            const int32_t distance = std::abs(x - unit->grid_x) + std::abs(y - unit->grid_y);

            if (distance < best_distance &&
                Access_IsAccessible(unit->GetUnitType(), unit->team, x, y, AccessModifier_SameClassBlocks)) {
                best_distance = distance;
                best = Point(x, y);
            }
        }
    }

    if (best.x < 0) {
        if (ConstructorSeries_IsUnitInTheWay(unit, next.x, next.y, 2)) {
            return ConstructorSeries_Wait(series, unit, next.x, next.y);
        }

        SDL_Log("Constructor series: unit %i cannot reach its next site %i,%i, the series ends.", unit->GetId(),
                next.x, next.y);

        return false;
    }

    SDL_Log("Constructor series: unit %i passes over the site %i,%i, it needs nothing.", unit->GetId(),
            series.sites[series.current].x, series.sites[series.current].y);

    ++series.current;
    series.is_leaving = true;
    series.is_waiting_logged = false;
    series.moved_aside = false;
    series.units_sent_aside = false;

    unit->path = nullptr;

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = best});

    return true;
}

/* item 244b: units stand on the 2x2 square at (x, y) in the way of the series: the player's waiting units are sent
 * aside once (the series waits for them), otherwise the series waits, or with \p can_skip and the preference to skip,
 * goes on without the site (true: the series goes on)
 */
bool ConstructorSeries_InTheWay(Series& series, UnitInfo* unit, int32_t x, int32_t y, int32_t size, bool can_skip,
                                bool* skipped) {
    *skipped = false;

    if (!series.moved_aside && LineUnits_IsMoveOwnOn()) {
        std::vector<Point> squares;
        std::vector<Point> keep_clear;

        series.moved_aside = true;

        for (int32_t sy = y; sy < y + size; ++sy) {
            for (int32_t sx = x; sx < x + size; ++sx) {
                squares.emplace_back(sx, sy);
            }
        }

        for (size_t index = series.current; index < series.sites.size(); ++index) {
            for (int32_t sy = series.sites[index].y; sy < series.sites[index].y + 2; ++sy) {
                for (int32_t sx = series.sites[index].x; sx < series.sites[index].x + 2; ++sx) {
                    keep_clear.emplace_back(sx, sy);
                }
            }
        }

        series.units_sent_aside = LineUnits_MoveOwnUnitsAside(unit, squares, keep_clear) > 0;
    }

    if (can_skip && LineUnits_IsSkipMode() && !series.units_sent_aside) {
        *skipped = true;

        return true;
    }

    return ConstructorSeries_Wait(series, unit, x, y);
}

/* returns true when the series goes on */
bool ConstructorSeries_Step(Series& series, UnitInfo* unit) {
    /* a disabled constructor takes no order: the series goes on when it recovers */
    if (unit->IsDisabled()) {
        return true;
    }

    if (series.is_leaving) {
        /* on its way: the order of leaving, the step out of the tape and the move to the square */
        if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
            return unit->GetOrder() == ORDER_ACTIVATE || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING ||
                   unit->GetOrder() == ORDER_MOVE;
        }

        const SeriesSite& site = series.sites[series.current];

        /* it stands on the next site: material, then the building */
        if (unit->grid_x < site.x || unit->grid_x > site.x + 1 || unit->grid_y < site.y || unit->grid_y > site.y + 1) {
            /* item 244b: after a site that was left out it is sent onto the next one, once */
            if (!series.move_tried) {
                series.move_tried = true;

                for (int32_t y = site.y; y < site.y + 2; ++y) {
                    for (int32_t x = site.x; x < site.x + 2; ++x) {
                        if (Access_IsAccessible(unit->GetUnitType(), unit->team, x, y,
                                                AccessModifier_SameClassBlocks)) {
                            unit->path = nullptr;

                            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT,
                                                     {.move_to = Point(x, y)});

                            return true;
                        }
                    }
                }
            }

            SDL_Log("Constructor series: unit %i did not arrive on its next site, the series ends.", unit->GetId());

            return false;
        }

        series.move_tried = false;

        if (ConstructorSeries_IsSiteCovered(unit, series.unit_type, site)) {
            return ConstructorSeries_PassOver(series, unit);
        }

        std::vector<SeriesSite> next{site};

        if (!ConstructorSeries_AreSitesFree(unit, series.unit_type, next)) {
            if (ConstructorSeries_IsUnitInTheWay(unit, site.x, site.y, 2)) {
                bool skipped;
                const bool goes_on = ConstructorSeries_InTheWay(series, unit, site.x, site.y, 2, true, &skipped);

                if (skipped) {
                    SDL_Log("Constructor series: unit %i leaves out the site %i,%i, a unit stands on it.",
                            unit->GetId(), site.x, site.y);

                    return ConstructorSeries_PassOver(series, unit);
                }

                return goes_on;
            }

            SDL_Log("Constructor series: the next site %i,%i of unit %i is blocked, the series ends.", site.x, site.y,
                    unit->GetId());

            return false;
        }

        unit->GetBuildList().Clear();
        unit->GetBuildList().PushBack(&series.unit_type);
        unit->SetBuildRate(series.build_rate);

        const int32_t cost = AutoTransfer_GetItemCost(unit, series.unit_type);

        if (unit->storage < cost) {
            /* from any complex next to the 2x2 site or reaching into it through connectors, not only next to the
             * square the constructor stands on (item 230, bug report 022)
             */
            const Footprint area{site.x, site.y, 2};

            if (AutoTransfer_Request(unit, cost, &area) == AUTO_TRANSFER_PENDING) {
                unit->GetBuildList().Clear();

                return true;
            }

            SDL_Log("Constructor series: unit %i cannot get the material for its next building, the series ends.",
                    unit->GetId());

            unit->GetBuildList().Clear();

            return false;
        }

        unit->path = nullptr;
        unit->BuildOrder(ORDER_REQUEST_COMMAND, {.move_to = Point(site.x, site.y)});

        series.is_leaving = false;

        return true;
    }

    if (!ConstructorSeries_IsFinished(unit)) {
        /* building, or the player took over (any other order ends the series) */
        return unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_AWAIT_TAPE_POSITIONING ||
               unit->GetOrder() == ORDER_ACTIVATE;
    }

    if (series.current + 1 >= series.sites.size()) {
        return false;
    }

    const SeriesSite& built = series.sites[series.current];
    const SeriesSite& next = series.sites[series.current + 1];
    const SeriesSite exit = BuilderSeries_GetExit(built, next, unit->grid_x, unit->grid_y);

    if (!Access_IsAccessible(unit->GetUnitType(), unit->team, exit.x, exit.y, AccessModifier_SameClassBlocks)) {
        if (ConstructorSeries_IsUnitInTheWay(unit, exit.x, exit.y, 1)) {
            bool skipped;

            return ConstructorSeries_InTheWay(series, unit, exit.x, exit.y, 1, false, &skipped);
        }

        SDL_Log("Constructor series: unit %i cannot step out to %i,%i toward its next site, the series ends.",
                unit->GetId(), exit.x, exit.y);

        return false;
    }

    if (!ConstructorSeries_AreSitesFree(unit, series.unit_type, {next})) {
        if (ConstructorSeries_IsUnitInTheWay(unit, next.x, next.y, 2)) {
            bool skipped;
            const bool goes_on = ConstructorSeries_InTheWay(series, unit, next.x, next.y, 2, true, &skipped);

            if (skipped) {
                /* item 244b: the site is left out, the next tick goes on with the one after it */
                SDL_Log("Constructor series: unit %i leaves out the site %i,%i, a unit stands on it.", unit->GetId(),
                        next.x, next.y);

                series.sites.erase(series.sites.begin() + static_cast<std::ptrdiff_t>(series.current + 1));
                series.moved_aside = false;
                series.units_sent_aside = false;
            }

            return goes_on;
        }

        SDL_Log("Constructor series: the next site %i,%i of unit %i is blocked, the series ends.", next.x, next.y,
                unit->GetId());

        return false;
    }

    ++series.current;
    series.is_leaving = true;
    series.is_waiting_logged = false;
    series.moved_aside = false;
    series.units_sent_aside = false;

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE, ORDER_STATE_IN_TRANSITION,
                             {.move_to = Point(exit.x, exit.y)});

    return true;
}

}  // namespace

bool ConstructorSeries_IsAvailable(const UnitInfo* unit) {
    return unit && unit->GetUnitType() == CONSTRCT && AutoTransfer_IsOn() &&
           ResourceManager_GetSettings()->GetNumericValue("constructor_series") != 0 &&
           UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER;
}

void ConstructorSeries_Begin(UnitInfo* unit, ResourceID unit_type, int32_t build_rate,
                             const std::vector<SeriesSite>& sites) {
    ConstructorSeries_End(unit);

    if (sites.size() > 1) {
        ConstructorSeries_List.push_back({unit->GetId(), unit_type, build_rate, sites, 0, false});
    }
}

bool ConstructorSeries_IsActive(const UnitInfo* unit) {
    return std::any_of(ConstructorSeries_List.begin(), ConstructorSeries_List.end(),
                       [unit](const Series& series) { return series.unit_id == unit->GetId(); });
}

std::optional<SeriesSite> ConstructorSeries_GetLastSite(const UnitInfo* unit) {
    for (const Series& series : ConstructorSeries_List) {
        if (series.unit_id == unit->GetId() && !series.sites.empty()) {
            return series.sites.back();
        }
    }

    return std::nullopt;
}

void ConstructorSeries_Append(const UnitInfo* unit, const std::vector<SeriesSite>& sites) {
    for (Series& series : ConstructorSeries_List) {
        if (series.unit_id == unit->GetId()) {
            series.sites.insert(series.sites.end(), sites.begin(), sites.end());

            SDL_Log("Constructor series: unit %i continues with %i more sites.", unit->GetId(),
                    static_cast<int32_t>(sites.size()));

            return;
        }
    }
}

std::vector<SeriesSite> ConstructorSeries_GetRemainingSites(const UnitInfo* unit) {
    for (const Series& series : ConstructorSeries_List) {
        if (series.unit_id == unit->GetId()) {
            /* a constructor on its way to the next site has not started it yet */
            const size_t first = series.is_leaving ? series.current : series.current + 1;

            if (first >= series.sites.size()) {
                return {};
            }

            return std::vector<SeriesSite>(series.sites.begin() + static_cast<std::ptrdiff_t>(first),
                                           series.sites.end());
        }
    }

    return {};
}

void ConstructorSeries_End(const UnitInfo* unit) {
    std::erase_if(ConstructorSeries_List, [unit](const Series& series) { return series.unit_id == unit->GetId(); });
    AutoRoadBridge_SetActive(unit, false);
}

bool ConstructorSeries_AreSitesFree(UnitInfo* unit, ResourceID unit_type, const std::vector<SeriesSite>& sites,
                                    bool ignore_units) {
    /* item 244b: units on the sites do not keep the player from picking them */
    if (ignore_units) {
        std::vector<Point> squares;

        for (const auto& site : sites) {
            for (int32_t y = site.y; y < site.y + 2; ++y) {
                for (int32_t x = site.x; x < site.x + 2; ++x) {
                    squares.emplace_back(x, y);
                }
            }
        }

        return LineUnits_IgnoringUnits(
            squares, [unit, unit_type, &sites]() { return ConstructorSeries_AreSitesFree(unit, unit_type, sites); });
    }

    bool result = true;
    const bool auto_rb = AutoRoadBridge_IsActive(unit);
    const MapHashIgnore ignore{unit};

    /* item 244: a block of roads, bridges or platforms leaves the squares that need none */
    const bool is_block = auto_rb || ConstructorBlocks_IsBlock(unit, unit_type);

    for (const auto& site : sites) {
        /* a site that needs nothing is passed over (bug report 060) */
        if (is_block ? !ConstructorBlocks_IsSiteBuildable(unit->team, unit_type, auto_rb, site.x, site.y,
                                                          AccessModifier_SameClassBlocks) &&
                           !ConstructorBlocks_IsSiteCovered(unit->team, unit_type, auto_rb, site.x, site.y,
                                                            AccessModifier_SameClassBlocks)
                     : !UnitsManager_IsBlockAccessible(unit->team, unit_type, site.x, site.y)) {
            result = false;
            break;
        }

        /* a water platform is built on water, the square is judged by the unit type, like a building's */
        if (Access_GetModifiedSurfaceType(site.x, site.y) == SURFACE_TYPE_AIR) {
            result = false;
            break;
        }
    }

    return result;
}

bool ConstructorSeries_HasWork(UnitInfo* unit, ResourceID unit_type, const std::vector<SeriesSite>& sites) {
    return std::any_of(sites.begin(), sites.end(), [unit, unit_type](const SeriesSite& site) {
        return !ConstructorSeries_IsSiteCovered(unit, unit_type, site);
    });
}

bool ConstructorSeries_PassOverCurrent(UnitInfo* unit) {
    for (Series& series : ConstructorSeries_List) {
        if (series.unit_id == unit->GetId() && !series.is_leaving && series.current < series.sites.size() &&
            ConstructorSeries_IsSiteCovered(unit, series.unit_type, series.sites[series.current])) {
            /* the leaving step of the next tick finds it on the site and goes on */
            series.is_leaving = true;

            return true;
        }
    }

    return false;
}

void ConstructorSeries_Tick() {
    if (ConstructorSeries_List.empty() || GameManager_GameState == GAME_STATE_9_END_TURN) {
        return;
    }

    for (size_t i = 0; i < ConstructorSeries_List.size();) {
        UnitInfo* const unit = ConstructorSeries_FindUnit(ConstructorSeries_List[i].unit_id);

        if (!unit || unit->hits <= 0 || !ConstructorSeries_IsAvailable(unit) ||
            !ConstructorSeries_Step(ConstructorSeries_List[i], unit)) {
            ConstructorSeries_List.erase(ConstructorSeries_List.begin() + i);

        } else {
            ++i;
        }
    }
}

void ConstructorSeries_Clear() { ConstructorSeries_List.clear(); }

std::string ConstructorSeries_SaveState() {
    nlohmann::json data = nlohmann::json::array();

    for (const auto& series : ConstructorSeries_List) {
        nlohmann::json sites = nlohmann::json::array();

        for (const auto& site : series.sites) {
            sites.push_back({site.x, site.y});
        }

        data.push_back({{"unit", series.unit_id},
                        {"type", static_cast<int32_t>(series.unit_type)},
                        {"rate", series.build_rate},
                        {"sites", sites},
                        {"current", series.current},
                        {"leaving", series.is_leaving}});
    }

    return data.dump();
}

bool ConstructorSeries_LoadState(const std::string& text) {
    ConstructorSeries_Clear();

    try {
        const auto data = nlohmann::json::parse(text);

        for (const auto& entry : data) {
            Series series{entry.at("unit").get<uint32_t>(),  static_cast<ResourceID>(entry.at("type").get<int32_t>()),
                          entry.at("rate").get<int32_t>(),   {},
                          entry.at("current").get<size_t>(), entry.at("leaving").get<bool>()};

            for (const auto& site : entry.at("sites")) {
                series.sites.push_back({site.at(0).get<int32_t>(), site.at(1).get<int32_t>()});
            }

            if (series.sites.size() > 1 && series.current < series.sites.size()) {
                ConstructorSeries_List.push_back(series);
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Constructor series: the saved state is damaged (%s).", e.what());

        ConstructorSeries_Clear();

        return false;
    }

    return true;
}
