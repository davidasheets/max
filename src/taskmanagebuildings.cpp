/* Copyright (c) 2022 M.A.X. Port Team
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

#include "taskmanagebuildings.hpp"

#include <array>
#include <string_view>

#include "access.hpp"
#include "accessmap.hpp"
#include "ai.hpp"
#include "aichokepoint.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aifavorite.hpp"
#include "aifortress.hpp"
#include "ailog.hpp"
#include "aiopening.hpp"
#include "aiplayer.hpp"
#include "aistyle.hpp"
#include "autoplay.hpp"
#include "builder.hpp"
#include "buildmenu.hpp"
#include "game_manager.hpp"
#include "missionmanager.hpp"
#include "mouseevent.hpp"
#include "pointsrace.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "sitemarker.hpp"
#include "survey.hpp"
#include "task_manager.hpp"
#include "taskconnectionassistant.hpp"
#include "taskcreatebuilding.hpp"
#include "taskcreateunit.hpp"
#include "taskdefenseassistant.hpp"
#include "taskhabitatassistant.hpp"
#include "taskpowerassistant.hpp"
#include "taskradarassistant.hpp"
#include "taskraid.hpp"
#include "taskremoverubble.hpp"
#include "tasktowerchain.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "world.hpp"
#include "zonewalker.hpp"

enum AreaMapMarkers {
    AREA_BLOCKED = 0x0,
    AREA_RESERVED = 0x1,
    AREA_WATER_BLOCKED = 0x2,
    AREA_WATER_RESERVED = 0x3,
    AREA_FREE = 0x4,
    AREA_PATHWAY = 0x5,
    AREA_OBSTRUCTED = 0x6,
    AREA_DANGERZONE = 0x7,
    AREA_AIRZONE = 0x8,
    AREA_BUILT_IN = 0x9,
};

enum ConnectionMapMarkers {
    MARKER_EMPTY_SQUARE,
    MARKER_PLANNED_SQUARE,
    MARKER_BUILT_SQUARE,
    MARKER_CONNECTED_SQUARE,
    MARKER_CONSTRUCTION_SQUARE,
    MARKER_CONNECTED_CONSTRUCTION,
};

/* Units enter and leave a repair shop on every side, and supply trucks and repair units drive up to the aircraft on a
 * landing pad, so the ring this many cells wide around a shop holds no other building. Connectors and ground cover may
 * stand there.
 */
static constexpr int32_t TaskManageBuildings_ShopRing{2};

/* The least distance in cells between the centers of two repair shops of one type. A larger complex spaces them by the
 * radius of its base circle.
 */
static constexpr int32_t TaskManageBuildings_ShopSpacing{6};

/* With an enemy base known, a repair shop faces it from inside an own base circle or from at most this many cells
 * beyond its edge.
 */
static constexpr int32_t TaskManageBuildings_ShopBaseMargin{3};

static bool TaskManageBuildings_IsSiteValuable(Point site, uint16_t team);

/* the turn a team last found no site for a mine it wanted, for the surveyors (item 271) */
static std::array<int32_t, PLAYER_TEAM_MAX> TaskManageBuildings_NoMineSiteTurn{-100, -100, -100, -100, -100,
                                                                               -100, -100, -100, -100};

bool TaskManageBuildings_IsShortOfMineSites(uint16_t team) {
    return team < PLAYER_TEAM_MAX && GameManager_TurnCounter - TaskManageBuildings_NoMineSiteTurn[team] <= 5;
}

void TaskManageBuildings_ClearMineSiteRecords() { TaskManageBuildings_NoMineSiteTurn.fill(-100); }
static bool TaskManageBuildings_IsUnitAvailable(uint16_t team, SmartList<UnitInfo>* units, ResourceID unit_type);
static bool TaskManageBuildings_IsRepairShop(ResourceID unit_type);
static bool TaskManageBuildings_IsChainOrder(TaskCreateBuilding& task);
static Rect TaskManageBuildings_GetShopRing(const Rect& bounds);
static void TaskManageBuildings_MarkCells(std::vector<uint8_t>& cells, const Rect& bounds);
static int32_t TaskManageBuildings_GetEdgeDistance(Point site, const BaseCircle& base);

static const char* TaskManageBuildings_ConnectionStrings[] = {"empty square",        "planned square",
                                                              "built square",        "connected square",
                                                              "construction square", "connected construction"};

bool TaskManageBuildings_IsSiteValuable(Point site, uint16_t team) {
    uint32_t cargo_site;
    bool result;

    cargo_site = ResourceManager_CargoMap[ResourceManager_MapSize.x * site.y + site.x];

    if ((cargo_site & UnitsManager_TeamInfo[team].team_units->hash_team_id) && (cargo_site & 0x1F) >= 8) {
        result = true;

    } else {
        result = false;
    }

    return result;
}

bool TaskManageBuildings_IsChainOrder(TaskCreateBuilding& task) {
    Task* const parent = task.GetParent();

    return parent && parent->GetType() == TaskType_TaskTowerChain;
}

bool TaskManageBuildings_IsUnitAvailable(uint16_t team, SmartList<UnitInfo>* units, ResourceID unit_type) {
    for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
        if ((*it).team == team && (*it).GetUnitType() == unit_type) {
            return true;
        }
    }

    return false;
}

/* The repair shops, the landing pad among them: a landed aircraft is serviced there by supply trucks and repair units.
 */
bool TaskManageBuildings_IsRepairShop(ResourceID unit_type) {
    return unit_type == DEPOT || unit_type == HANGAR || unit_type == DOCK || unit_type == BARRACKS ||
           unit_type == LANDPAD;
}

/* A shop's cells with its ring, cut at the map edge.
 */
Rect TaskManageBuildings_GetShopRing(const Rect& bounds) {
    Rect result;

    result.ulx = std::max(0, bounds.ulx - TaskManageBuildings_ShopRing);
    result.uly = std::max(0, bounds.uly - TaskManageBuildings_ShopRing);
    result.lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), bounds.lrx + TaskManageBuildings_ShopRing);
    result.lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), bounds.lry + TaskManageBuildings_ShopRing);

    return result;
}

/* The distance from the site to the edge of the base circle, in the units of Access_GetApproximateDistance(), about
 * twice the cells; negative inside the circle.
 */
int32_t TaskManageBuildings_GetEdgeDistance(Point site, const BaseCircle& base) {
    return Access_GetApproximateDistance(site, base.center) - 2 * base.radius;
}

void TaskManageBuildings_MarkCells(std::vector<uint8_t>& cells, const Rect& bounds) {
    const int32_t ulx = std::max(0, bounds.ulx);
    const int32_t uly = std::max(0, bounds.uly);
    const int32_t lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), bounds.lrx);
    const int32_t lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), bounds.lry);

    for (int32_t x = ulx; x < lrx; ++x) {
        for (int32_t y = uly; y < lry; ++y) {
            cells[y * ResourceManager_MapSize.x + x] = 1;
        }
    }
}

TaskManageBuildings::TaskManageBuildings(uint16_t team, Point site)
    : Task(team, nullptr, TASK_PRIORITY_MANAGE_BUILDINGS) {
    building_site = site;
}

TaskManageBuildings::~TaskManageBuildings() {}

void TaskManageBuildings::BuildBridge(Point site, Task* task) {
    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        Rect bounds;

        (*it).GetBounds(&bounds);

        if (Access_IsInsideBounds(&bounds, &site)) {
            return;
        }
    }

    SmartPointer<TaskCreateBuilding> create_building_task(
        new (std::nothrow) TaskCreateBuilding(task, task->GetPriority(), BRIDGE, site, this));

    AddCreateOrder(&*create_building_task);
}

void TaskManageBuildings::FillMap(uint16_t** construction_map, int32_t ulx, int32_t uly, int32_t lrx, int32_t lry,
                                  int32_t fill_value) {
    ulx = std::max(0, ulx);
    uly = std::max(0, uly);
    lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), lrx);
    lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), lry);

    for (int32_t x = ulx; x < lrx; ++x) {
        for (int32_t y = uly; y < lry; ++y) {
            construction_map[x][y] = fill_value;
        }
    }
}

uint16_t** TaskManageBuildings::CreateMap() {
    uint16_t** construction_map = new (std::nothrow) uint16_t*[ResourceManager_MapSize.x];

    for (int32_t i = 0; i < ResourceManager_MapSize.x; ++i) {
        construction_map[i] = new (std::nothrow) uint16_t[ResourceManager_MapSize.y];
    }

    FillMap(construction_map, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y, AREA_FREE);

    return construction_map;
}

void TaskManageBuildings::DeleteMap(uint16_t** construction_map) {
    for (int32_t i = 0; i < ResourceManager_MapSize.x; ++i) {
        delete[] construction_map[i];
    }

    delete[] construction_map;
}

/* The parts of "hold rich ground" (item 227, test switch hold_rich_ground): 4 (the default) mines and turrets with the
 * enemy check at the site of the mine, 1 the same with the check at the base, 2 the mines only, 3 the turrets only,
 * 0 off.
 */
static int32_t TaskManageBuildings_GetRichGroundMode(uint16_t team) {
    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_HOLD_RICH_GROUND, 4);
}

static bool TaskManageBuildings_IsRichMinesOn(uint16_t team) {
    const int32_t mode = TaskManageBuildings_GetRichGroundMode(team);

    return mode == 1 || mode == 2 || mode == 4;
}

static bool TaskManageBuildings_IsRichTurretsOn(uint16_t team) {
    const int32_t mode = TaskManageBuildings_GetRichGroundMode(team);

    return mode == 1 || mode == 3 || mode == 4;
}

static bool TaskManageBuildings_IsRichSiteChecked(uint16_t team) {
    return TaskManageBuildings_GetRichGroundMode(team) == 4;
}

/* the number of mines from which gold refineries come at the priority of stores, 0 = never (test switch
 * gold_refineries); on since test plan 26 (docs/plans/ai-waste.md)
 */
static int32_t TaskManageBuildings_GetRefineryMines(uint16_t team) {
    const int32_t usual = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_GOLD_REFINERIES, 8);
    const int32_t parts = AiPlayer_GetRangeRaceParts(team);

    return parts != 0 ? AiRangeRace_GetRefineryMines(parts, AiPlayer_GetRangeRace(team), usual) : usual;
}

/* no turret or armed unit of an enemy that the team knows of within 16 squares, nor a turret that reaches the place */
static bool TaskManageBuildings_IsFreeOfEnemies(uint16_t team, Point site) {
    return AiPlayer_Teams[team].GetEnemyModel().EvaluateLocalDefense(site.x, site.y, 16).material_cost == 0;
}

void TaskManageBuildings::MarkMiningAreas(uint16_t** construction_map) {
    uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
    bool mining_station_found = false;

    AILOG(log, "Mark mining areas.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            /* a mine for the minimum may also go a little farther out */
            const int32_t reach = (mining_for_minimum || mining_for_expansion)
                                      ? Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_MINE_REACH, 14)
                                      : 10;

            FillMap(construction_map, bounds.ulx - reach, bounds.uly - reach, bounds.lrx + reach, bounds.lry + reach,
                    AREA_BLOCKED);

            if ((*it).GetUnitType() == MININGST) {
                mining_station_found = true;
            }
        }
    }

    for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
        for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
            if (construction_map[x][y] == AREA_BLOCKED ||
                (!mining_station_found && construction_map[x][y] != AREA_RESERVED)) {
                uint32_t cargo = ResourceManager_CargoMap[ResourceManager_MapSize.x * y + x];

                /* A mine for the minimum also takes squares with less: human players build mines on squares of 2 to 4
                 * as well (they add storage and a little of everything), the best sites still come first.
                 */
                if ((cargo & hash_team_id) &&
                    (cargo & 0x1F) >= ((mining_for_minimum || mining_for_expansion) ? 2 : 8)) {
                    FillMap(construction_map, x - 1, y - 1, x + 1, y + 1, AREA_RESERVED);

                } else {
                    construction_map[x][y] = AREA_FREE;
                }
            }
        }
    }
    if (TaskManageBuildings_IsRichMinesOn(m_team)) {
        const int32_t rich_reach = 22;
        const int32_t map_w = ResourceManager_MapSize.x;
        const int32_t map_h = ResourceManager_MapSize.y;
        std::vector<std::pair<int32_t, int32_t>> seeds;

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
                Rect bounds;

                (*it).GetBounds(&bounds);

                for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                    for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                        seeds.emplace_back(x, y);
                    }
                }
            }
        }

        const auto is_land_or_coast = [](int32_t x, int32_t y) {
            const int32_t s = Access_GetModifiedSurfaceType(x, y);
            return s == SURFACE_TYPE_LAND || s == SURFACE_TYPE_COAST;
        };
        const std::vector<uint8_t> land_reachable =
            AiChokepoint_BuildLandReachableMask(map_w, map_h, seeds, rich_reach, is_land_or_coast);

        for (int32_t x = 0; x < map_w; ++x) {
            for (int32_t y = 0; y < map_h; ++y) {
                if (construction_map[x][y] == AREA_FREE && land_reachable[static_cast<size_t>(y) * map_w + x] != 0) {
                    const uint32_t cargo = ResourceManager_CargoMap[map_w * y + x];

                    if ((cargo & hash_team_id) && (cargo & 0x1F) >= 10) {
                        FillMap(construction_map, x - 1, y - 1, x + 1, y + 1, AREA_RESERVED);
                    }
                }
            }
        }
    }
}

void TaskManageBuildings::MarkBuildingAreas(uint16_t** construction_map, int32_t area_expanse, int32_t area_offset) {
    AILOG(log, "Mark building areas.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            if (Access_GetSurfaceType(bounds.ulx, bounds.uly) == SURFACE_TYPE_WATER) {
                FillMap(construction_map, bounds.ulx - 10 - area_offset + 1, bounds.uly, bounds.lrx + 10, bounds.lry,
                        AREA_RESERVED);
                FillMap(construction_map, bounds.ulx, bounds.uly - 10 - area_offset + 1, bounds.lrx, bounds.lry + 10,
                        AREA_RESERVED);

            } else {
                FillMap(construction_map, bounds.ulx - area_expanse - area_offset + 1, bounds.uly,
                        bounds.lrx + area_expanse, bounds.lry, AREA_RESERVED);
                FillMap(construction_map, bounds.ulx, bounds.uly - area_expanse - area_offset + 1, bounds.lrx,
                        bounds.lry + area_expanse, AREA_RESERVED);
            }
        }
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            FillMap(construction_map, bounds.ulx - area_offset - 1, bounds.uly - area_offset - 1, bounds.lrx + 2,
                    bounds.lry + 2, AREA_FREE);
        }
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            FillMap(construction_map, bounds.ulx - area_offset, bounds.uly - area_offset + 1, bounds.lrx + 1,
                    bounds.lry, AREA_BLOCKED);
            FillMap(construction_map, bounds.ulx - area_offset + 1, bounds.uly - area_offset, bounds.lrx,
                    bounds.lry + 1, AREA_BLOCKED);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).IsActivelyBuilding() && (*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            FillMap(construction_map, bounds.ulx - area_offset, bounds.uly - area_offset + 1, bounds.lrx + 1,
                    bounds.lry, AREA_BLOCKED);
            FillMap(construction_map, bounds.ulx - area_offset + 1, bounds.uly - area_offset, bounds.lrx,
                    bounds.lry + 1, AREA_BLOCKED);
        }
    }
}

void TaskManageBuildings::ClearBuildingAreas(uint16_t** construction_map, TaskCreateBuilding* task) {
    AILOG(log, "Clear building areas.");

    int16_t** damage_potential_map =
        AiPlayer_Teams[m_team].GetDamagePotentialMap(ENGINEER, CAUTION_LEVEL_AVOID_ALL_DAMAGE);

    if (damage_potential_map) {
        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                if (damage_potential_map[x][y] > 0) {
                    construction_map[x][y] = AREA_DANGERZONE;
                }
            }
        }
    }

    if (!TaskManageBuildings_IsUnitAvailable(m_team, &UnitsManager_MobileLandSeaUnits, MINELAYR)) {
        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if ((*it).team == m_team && (*it).GetUnitType() == LANDMINE) {
                construction_map[(*it).grid_x][(*it).grid_y] = AREA_OBSTRUCTED;
            }
        }
    }

    if (!TaskManageBuildings_IsUnitAvailable(m_team, &UnitsManager_MobileLandSeaUnits, SEAMNLYR)) {
        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if ((*it).team == m_team && (*it).GetUnitType() == SEAMINE) {
                construction_map[(*it).grid_x][(*it).grid_y] = AREA_OBSTRUCTED;
            }
        }
    }

    {
        const bool has_bulldozers =
            TaskManageBuildings_IsUnitAvailable(m_team, &UnitsManager_MobileLandSeaUnits, BULLDOZR);
        SmartPointer<UnitInfo> bulldozer(new (std::nothrow) UnitInfo(BULLDOZR, m_team, UnitInfo::NO_ID));

        // rubble that no bulldozer of the team can clear now is an obstacle, judged anew at every search
        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if (((*it).GetUnitType() == LRGRUBLE || (*it).GetUnitType() == SMLRUBLE) &&
                (!has_bulldozers || !TaskRemoveRubble::IsClearable(*bulldozer, *it))) {
                Rect bounds;

                (*it).GetBounds(&bounds);

                FillMap(construction_map, bounds.ulx, bounds.uly, bounds.lrx, bounds.lry, AREA_OBSTRUCTED);
            }
        }
    }

    SmartList<UnitInfo>* const lists[] = {&UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits};

    /* The team's buildings are built in. Any other unit the team knows that keeps builders off its cell, such as a
     * landing pad, is no site and no way out of a finished building, so the side counts of the sites must not take
     * it. Another team's connectors and raised bridges, which builders pass, are no site only.
     */
    for (SmartList<UnitInfo>* const list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const bool is_own = (*it).team == m_team;
            Rect bounds;

            (*it).GetBounds(&bounds);

            if (is_own && list == &UnitsManager_StationaryUnits) {
                if ((*it).GetUnitType() != CNCT_4W) {
                    FillMap(construction_map, bounds.ulx, bounds.uly, bounds.lrx, bounds.lry, AREA_BUILT_IN);
                }

            } else if (is_own || (*it).IsVisibleToTeam(m_team) || (*it).IsDetectedByTeam(m_team)) {
                if (Access_IsBlockingStationaryUnit(*it, m_team)) {
                    FillMap(construction_map, bounds.ulx, bounds.uly, bounds.lrx, bounds.lry, AREA_DANGERZONE);

                } else if (!is_own && list == &UnitsManager_StationaryUnits) {
                    FillMap(construction_map, bounds.ulx, bounds.uly, bounds.lrx, bounds.lry, AREA_OBSTRUCTED);
                }
            }
        }
    }
}

void TaskManageBuildings::ClearPathways(uint16_t** construction_map, Rect bounds, int32_t unit_size) {
    Point location(bounds.ulx - 1, bounds.lry);
    Point directions[8];
    int32_t directions_index = 0;
    int32_t range = bounds.lrx - bounds.ulx;

    for (int32_t direction = 0; direction < 8; direction += 2) {
        for (int32_t i = 0; i < range; ++i) {
            location += DIRECTION_OFFSETS[direction];

            if (location.x >= 0 && location.x < ResourceManager_MapSize.x && location.y >= 0 &&
                location.y < ResourceManager_MapSize.y) {
                if (construction_map[location.x][location.y] < AREA_DANGERZONE) {
                    directions[directions_index] = location;
                    ++directions_index;
                }
            }
        }

        location += DIRECTION_OFFSETS[direction];
    }

    if (directions_index == 1) {
        construction_map[directions[0].x][directions[0].y] = AREA_PATHWAY;

    } else if (directions_index == 2 && unit_size == 2 &&
               (directions[0].x == directions[1].x || directions[0].y == directions[1].y)) {
        construction_map[directions[0].x][directions[0].y] = AREA_PATHWAY;
        construction_map[directions[1].x][directions[1].y] = AREA_PATHWAY;
    }
}

void TaskManageBuildings::ClearPlannedBuildings(uint16_t** construction_map, TaskCreateBuilding* task,
                                                ResourceID unit_type, uint16_t task_priority) {
    AILOG(log, "Clear planned buildings.");

    int32_t unit_size = ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING ? 2 : 1;

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if (it->Get() != task && (*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != WTRPLTFM &&
            (*it).HasCommittedToSite()) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            if ((*it).GetUnitType() == BRIDGE) {
                if ((*it).IsActivelyBuilding()) {
                    construction_map[bounds.ulx][bounds.uly] = AREA_OBSTRUCTED;
                }

            } else {
                FillMap(construction_map, bounds.ulx, bounds.uly, bounds.lrx, bounds.lry, AREA_BUILT_IN);
            }
        }
    }

    bool is_water = ResourceManager_GetUnit(unit_type).GetLandType() == SURFACE_TYPE_WATER;
    bool needs_land_access = unit_type == LIGHTPLT || unit_type == LANDPLT || unit_type == DEPOT ||
                             unit_type == TRAINHAL || unit_type == LANDPAD;

    if (task_priority <= TASK_PRIORITY_LAND_ACCESS_THRESHOLD) {
        needs_land_access = false;
    }

    auto world = ResourceManager_GetActiveWorld();

    for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
        for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
            int32_t surface_type = world->GetSurfaceType(x, y);
            int32_t marker_type;

            switch (surface_type) {
                case SURFACE_TYPE_WATER: {
                    marker_type = construction_map[x][y];

                    switch (marker_type) {
                        case AREA_BLOCKED: {
                            construction_map[x][y] = AREA_WATER_BLOCKED;
                        } break;

                        case AREA_RESERVED: {
                            construction_map[x][y] = AREA_WATER_RESERVED;
                        } break;

                        default: {
                            if (needs_land_access) {
                                construction_map[x][y] = AREA_BUILT_IN;
                            }
                        } break;
                    }

                } break;

                case SURFACE_TYPE_COAST: {
                    if (is_water) {
                        construction_map[x][y] = AREA_AIRZONE;

                    } else if (construction_map[x][y] < AREA_FREE) {
                        construction_map[x][y] = AREA_WATER_RESERVED;
                    }
                } break;

                case SURFACE_TYPE_AIR: {
                    construction_map[x][y] = AREA_AIRZONE;
                } break;

                case SURFACE_TYPE_LAND: {
                    if (is_water) {
                        construction_map[x][y] = AREA_AIRZONE;
                    }
                } break;
            }
        }
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == WTRPLTFM) {
            if (is_water) {
                construction_map[(*it).grid_x][(*it).grid_y] = AREA_BUILT_IN;

            } else {
                int32_t marker_type = construction_map[(*it).grid_x][(*it).grid_y];

                switch (marker_type) {
                    case AREA_WATER_BLOCKED: {
                        construction_map[(*it).grid_x][(*it).grid_y] = AREA_BLOCKED;
                    } break;

                    case AREA_WATER_RESERVED: {
                        construction_map[(*it).grid_x][(*it).grid_y] = AREA_RESERVED;
                    } break;
                }
            }
        }
    }

    /* No building but a connector stands on a bridge, so every bridge the team knows is no site, lowered or raised. */
    SmartList<UnitInfo>* const lists[] = {&UnitsManager_GroundCoverUnits, &UnitsManager_StationaryUnits};

    for (SmartList<UnitInfo>* const list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).GetUnitType() == BRIDGE && ((*it).team == m_team || (*it).IsDetectedByTeam(m_team))) {
                construction_map[(*it).grid_x][(*it).grid_y] = AREA_OBSTRUCTED;
            }
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team &&
            ((*it).GetUnitType() == BARRACKS || (*it).GetUnitType() == DEPOT || (*it).GetUnitType() == DOCK ||
             (*it).GetUnitType() == TRAINHAL || (*it).GetUnitType() == LIGHTPLT || (*it).GetUnitType() == LANDPLT ||
             (*it).GetUnitType() == SHIPYARD)) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            ClearPathways(construction_map, bounds, unit_size);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if (it->Get() != task && (*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != BRIDGE &&
            (*it).GetUnitType() != WTRPLTFM && (*it).HasCommittedToSite()) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            ClearPathways(construction_map, bounds, unit_size);
        }
    }
}

/* The team's repair shops, built or planned, other than the task's own. A planned shop counts before its builder sets
 * out, as a ring could not be cleared once a building stands in it. Landing pads are ground cover.
 */
void TaskManageBuildings::FindShops(std::vector<Shop>& shops, TaskCreateBuilding* task) {
    SmartList<UnitInfo>* const lists[] = {&UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits};

    shops.clear();

    for (SmartList<UnitInfo>* const list : lists) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == m_team && TaskManageBuildings_IsRepairShop((*it).GetUnitType())) {
                Shop shop;

                shop.unit_type = (*it).GetUnitType();
                (*it).GetBounds(&shop.bounds);

                shops.push_back(shop);
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if (it->Get() != task && TaskManageBuildings_IsRepairShop((*it).GetUnitType())) {
            Shop shop;

            shop.unit_type = (*it).GetUnitType();
            (*it).GetBounds(&shop.bounds);

            shops.push_back(shop);
        }
    }
}

/* A shop's ring is no site for another building, but stays passable ground for the exit and pathway checks.
 */
void TaskManageBuildings::MarkShopRings(uint16_t** construction_map, TaskCreateBuilding* task) {
    std::vector<Shop> shops;

    FindShops(shops, task);

    for (const Shop& shop : shops) {
        const Rect ring = TaskManageBuildings_GetShopRing(shop.bounds);

        for (int32_t x = ring.ulx; x < ring.lrx; ++x) {
            for (int32_t y = ring.uly; y < ring.lry; ++y) {
                if (construction_map[x][y] < AREA_OBSTRUCTED) {
                    construction_map[x][y] = AREA_OBSTRUCTED;
                }
            }
        }
    }
}

/* The buildings a new repair shop's ring may not hold: the team's own, built or planned, and those of other teams it
 * sees or has detected.
 */
void TaskManageBuildings::FindShopObstacles(ShopSite& shop_site, TaskCreateBuilding* task) {
    shop_site.buildings.assign(ResourceManager_MapSize.x * ResourceManager_MapSize.y, 0);

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() != CNCT_4W &&
            ((*it).team == m_team || (*it).IsVisibleToTeam(m_team) || (*it).IsDetectedByTeam(m_team))) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            TaskManageBuildings_MarkCells(shop_site.buildings, bounds);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        const ResourceID unit_type = (*it).GetUnitType();

        if (it->Get() != task && unit_type != CNCT_4W &&
            !(ResourceManager_GetUnit(unit_type).GetFlags() & GROUND_COVER)) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            TaskManageBuildings_MarkCells(shop_site.buildings, bounds);
        }
    }
}

/* The shop's cells and its ring hold none of the buildings.
 */
bool TaskManageBuildings::IsShopRingFree(const ShopSite& shop_site, Point site, int32_t unit_size) {
    Rect bounds;

    rect_init(&bounds, site.x, site.y, site.x + unit_size, site.y + unit_size);

    const Rect ring = TaskManageBuildings_GetShopRing(bounds);

    for (int32_t x = ring.ulx; x < ring.lrx; ++x) {
        for (int32_t y = ring.uly; y < ring.lry; ++y) {
            if (shop_site.buildings[y * ResourceManager_MapSize.x + x]) {
                return false;
            }
        }
    }

    return true;
}

/* The radius of the own base circle that holds the site, the one with the nearest center if several do, or of the
 * circle with the nearest center if none does; at least TaskManageBuildings_ShopSpacing. Distances are taken in doubled
 * cell coordinates, in which the centers of 1x1 and 2x2 footprints are whole numbers.
 */
int32_t TaskManageBuildings::GetShopSpacing(Point site, int32_t unit_size) {
    const int64_t center_x = 2 * site.x + unit_size;
    const int64_t center_y = 2 * site.y + unit_size;
    int64_t minimum_distance = INT64_MAX;
    bool is_inside = false;
    int32_t result = TaskManageBuildings_ShopSpacing;

    for (const BaseCircle& base : AiPlayer_Teams[m_team].GetOwnBases()) {
        const int64_t dx = 2 * base.center.x + 1 - center_x;
        const int64_t dy = 2 * base.center.y + 1 - center_y;
        const int64_t distance = dx * dx + dy * dy;
        const bool is_base_inside = distance <= 4 * static_cast<int64_t>(base.radius) * base.radius;

        if ((is_base_inside && !is_inside) || (is_base_inside == is_inside && distance < minimum_distance)) {
            minimum_distance = distance;
            is_inside = is_base_inside;
            result = std::max(TaskManageBuildings_ShopSpacing, base.radius);
        }
    }

    return result;
}

/* The shop's center keeps its spacing from the center of every built or planned shop of its type.
 */
bool TaskManageBuildings::IsShopSpaced(const ShopSite& shop_site, Point site, int32_t unit_size) {
    const int64_t spacing = GetShopSpacing(site, unit_size);
    const int64_t center_x = 2 * site.x + unit_size;
    const int64_t center_y = 2 * site.y + unit_size;

    for (const Rect& shop : shop_site.same_type) {
        const int64_t dx = shop.ulx + shop.lrx - center_x;
        const int64_t dy = shop.uly + shop.lry - center_y;

        if (dx * dx + dy * dy < 4 * spacing * spacing) {
            return false;
        }
    }

    return true;
}

/* The enemy base circle whose edge lies nearest to the site, -1 while the team knows no enemy base.
 */
int32_t TaskManageBuildings::FindFrontBase(Point site) {
    const std::vector<BaseCircle>& bases = AiPlayer_Teams[m_team].GetEnemyBases();
    int32_t minimum_distance = INT32_MAX;
    int32_t result = -1;

    for (uint32_t i = 0; i < bases.size(); ++i) {
        const int32_t distance = TaskManageBuildings_GetEdgeDistance(site, bases[i]);

        if (distance < minimum_distance) {
            minimum_distance = distance;
            result = static_cast<int32_t>(i);
        }
    }

    return result;
}

/* A repair shop that faces an enemy base stays inside an own base circle or within the margin beyond its edge. Without
 * an enemy base or an own circle known, every site counts.
 */
bool TaskManageBuildings::IsShopNearBase(Point site) {
    const std::vector<BaseCircle>& own_bases = AiPlayer_Teams[m_team].GetOwnBases();
    bool result = AiPlayer_Teams[m_team].GetEnemyBases().empty() || own_bases.empty();

    for (uint32_t i = 0; i < own_bases.size() && !result; ++i) {
        const int32_t distance_x = site.x - own_bases[i].center.x;
        const int32_t distance_y = site.y - own_bases[i].center.y;
        const int32_t limit = own_bases[i].radius + TaskManageBuildings_ShopBaseMargin;

        result = distance_x * distance_x + distance_y * distance_y <= limit * limit;
    }

    return result;
}

bool TaskManageBuildings::FillBlockMap(int32_t ul1, int32_t lr1, int32_t ul2, int32_t lr2, int8_t* address_a,
                                       int8_t* address_b) {
    int32_t distance = ul1 - ul2;

    if (ul1 > ul2 && distance > *address_a) {
        *address_a = distance;
    }

    distance = lr2 - lr1;

    if (lr1 < lr2 && distance > *address_b) {
        *address_b = distance;
    }

    return lr1 + *address_b + *address_a - ul1 <= 6;
}

void TaskManageBuildings::ClearBlocks(uint16_t** construction_map, struct Block** block_map, Rect bounds,
                                      int32_t area_marker, int32_t unit_size) {
    Point position;
    bool flag;
    Rect limits;
    Rect limits2;

    limits.ulx = std::max(0, bounds.ulx - unit_size);
    limits.uly = std::max(0, bounds.uly - unit_size);
    limits.lrx = std::min(bounds.lrx + 1, static_cast<int32_t>(ResourceManager_MapSize.x));
    limits.lry = std::min(bounds.lry + 1, static_cast<int32_t>(ResourceManager_MapSize.y));

    for (int32_t x = limits.ulx; x < limits.lrx; ++x) {
        for (int32_t y = limits.uly; y < limits.lry; ++y) {
            if (construction_map[x][y] == AREA_BLOCKED) {
                limits2.ulx = std::max(0, x - 1);
                limits2.uly = std::max(0, y - 1);
                limits2.lrx = std::min(static_cast<int32_t>(ResourceManager_MapSize.x), x + 1 + unit_size);
                limits2.lry = std::min(static_cast<int32_t>(ResourceManager_MapSize.y), y + 1 + unit_size);

                flag = false;

                for (position.x = limits2.ulx; position.x < limits2.lrx; ++position.x) {
                    for (position.y = limits2.uly; position.y < limits2.lry; ++position.y) {
                        if (construction_map[position.x][position.y] == area_marker) {
                            flag = true;
                        }
                    }
                }

                if (flag) {
                    Block* block = &block_map[x][y];

                    if (!FillBlockMap(x, x + unit_size, bounds.ulx, bounds.lrx, &block->d1, &block->d2) ||
                        !FillBlockMap(y, y + unit_size, bounds.uly, bounds.lry, &block->d3, &block->d4)) {
                        construction_map[x][y] = AREA_PATHWAY;
                    }
                }
            }
        }
    }
}

void TaskManageBuildings::LimitBlockSize(uint16_t** construction_map, int32_t unit_size) {
    Point site;
    Block block;
    Block** block_map;
    int32_t marker;

    AILOG(log, "Limit block size.");

    block_map = new (std::nothrow) Block*[ResourceManager_MapSize.x];

    memset(&block, 0, sizeof(block));

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        block_map[site.x] = new (std::nothrow) Block[ResourceManager_MapSize.y];

        for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
            if (construction_map[site.x][site.y] == AREA_BLOCKED) {
                block_map[site.x][site.y] = block;
            }
        }
    }

    marker = AREA_BLOCKED;

    SiteMarker site_marker(construction_map);

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
            if (construction_map[site.x][site.y] == AREA_BUILT_IN) {
                ++marker;

                site_marker.Fill(site, marker + 10);
                ClearBlocks(construction_map, block_map, *site_marker.GetBounds(), marker + 10, unit_size);
            }
        }
    }

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        delete[] block_map[site.x];
    }

    delete[] block_map;
}

/* the constructors are kept for the first mines (\p mode as in GetMineCount()) */
bool TaskManageBuildings::IsMinesFirst(bool mode) {
    const int32_t rules = AiOpening_GetRules(m_team);

    return (rules & OPENING_MINES_FIRST) &&
           Opening_IsMinesFirst(rules, GameManager_TurnCounter, GetMineCount(mode), AiOpening_NeedsCover(m_team));
}

/* the squares, along both axes, to the nearest own building; 0 without any */
int32_t TaskManageBuildings::GetDistanceToBase(Point site) {
    int32_t nearest{INT32_MAX};

    units.ForEachRaw([&nearest, site](const UnitInfo& unit) {
        nearest = std::min(nearest, std::abs(unit.grid_x - site.x) + std::abs(unit.grid_y - site.y));
    });

    return nearest == INT32_MAX ? 0 : nearest;
}

int32_t TaskManageBuildings::EvaluateSiteValue(uint16_t** construction_map, Point site, ResourceID unit_type) {
    int32_t cargo_total;

    if (unit_type == MININGST) {
        int16_t raw;
        int16_t gold;
        int16_t fuel;

        Survey_GetTotalResourcesInArea(site.x, site.y, 1, &raw, &gold, &fuel, false, m_team);

        cargo_total = raw + gold + fuel;

        /* material priority: material counts double */
        if (AiEconomy_Get(m_team, AI_ECONOMY_MATERIAL_PRIORITY)) {
            cargo_total += raw;
        }

        if (cargo_demand.raw + raw < 0) {
            cargo_total += (cargo_demand.raw + raw) * 100;
        }

        if (cargo_demand.fuel + fuel < 0) {
            cargo_total += (cargo_demand.fuel + fuel) * 100;
        }

        if (cargo_demand.gold + gold < 0) {
            cargo_total += (cargo_demand.gold + gold) * 100;
        }

        /* item 271: a site on water waits for water platforms, often for many turns; land sites first (test switch
         * land_mines, 0 is the earlier rule)
         */
        bool is_land = true;
        for (int32_t dx = 0; dx < 2; ++dx) {
            for (int32_t dy = 0; dy < 2; ++dy) {
                if (site.x + dx < ResourceManager_MapSize.x && site.y + dy < ResourceManager_MapSize.y &&
                    Access_GetSurfaceType(site.x + dx, site.y + dy) == SURFACE_TYPE_WATER) {
                    is_land = false;
                }
            }
        }

        if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_LAND_MINES, 1) != 0 && !is_land) {
            for (int32_t dx = 0; dx < 2; ++dx) {
                for (int32_t dy = 0; dy < 2; ++dy) {
                    if (site.x + dx < ResourceManager_MapSize.x && site.y + dy < ResourceManager_MapSize.y &&
                        Access_GetSurfaceType(site.x + dx, site.y + dy) == SURFACE_TYPE_WATER) {
                        cargo_total -= 30;
                    }
                }
            }
        }

        if (TaskManageBuildings_IsRichMinesOn(m_team)) {
            cargo_total += AiChokepoint_RichSiteBonus(raw, fuel, gold, is_land);
        }

        if (const int32_t rules = AiOpening_GetRules(m_team); rules & OPENING_CLOSE_SITES) {
            cargo_total -= Opening_GetSitePenalty(rules, GetDistanceToBase(site));
        }

    } else {
        const int32_t front_base = TaskManageBuildings_IsRepairShop(unit_type) ? FindFrontBase(site) : -1;
        int32_t marker;

        if (front_base >= 0) {
            cargo_total =
                -TaskManageBuildings_GetEdgeDistance(site, AiPlayer_Teams[m_team].GetEnemyBases()[front_base]);

        } else {
            cargo_total = -Access_GetApproximateDistance(site, building_site);
        }

        marker = construction_map[site.x][site.y];

        switch (marker) {
            case AREA_WATER_BLOCKED: {
                cargo_total += -2000;
            } break;

            case AREA_WATER_RESERVED: {
                cargo_total += -3000;
            } break;

            case AREA_RESERVED: {
                cargo_total += -1000;
            } break;
        }
    }

    return cargo_total;
}

bool TaskManageBuildings::IsFavorableMiningSite(Point site) {
    int32_t cargo_total;
    int16_t raw;
    int16_t gold;
    int16_t fuel;
    bool result;

    Survey_GetTotalResourcesInArea(site.x, site.y, 1, &raw, &gold, &fuel, false, m_team);

    if (mining_for_rich_ground) {
        bool is_land = true;

        for (int32_t dx = 0; dx < 2; ++dx) {
            for (int32_t dy = 0; dy < 2; ++dy) {
                if (site.x + dx >= ResourceManager_MapSize.x || site.y + dy >= ResourceManager_MapSize.y ||
                    Access_GetSurfaceType(site.x + dx, site.y + dy) == SURFACE_TYPE_WATER) {
                    is_land = false;
                }
            }
        }

        return AiChokepoint_IsRichClaimSite(raw, fuel, gold, is_land) &&
               (!TaskManageBuildings_IsRichSiteChecked(m_team) || TaskManageBuildings_IsFreeOfEnemies(m_team, site));
    }

    const int32_t least_yield = (mining_for_minimum || mining_for_expansion)
                                    ? Opening_GetLeastYield(AiOpening_GetRules(m_team), GameManager_TurnCounter)
                                    : 10;

    if (raw + gold + fuel >= least_yield) {
        /* the gold the computer always holds back for a communication tower would allow only gold sites */
        if (mining_for_minimum || mining_for_expansion) {
            result = true;

        } else if (cargo_demand.raw < 0 || cargo_demand.gold < 0 || cargo_demand.fuel < 0) {
            cargo_total = -cargo_demand.raw;

            if (cargo_total < -cargo_demand.fuel) {
                cargo_total = -cargo_demand.fuel;
            }

            if (cargo_total < -cargo_demand.gold) {
                cargo_total = -cargo_demand.gold;
            }

            if (cargo_total > 8) {
                cargo_total = 8;
            }

            if (-cargo_demand.raw >= cargo_total && raw >= 8) {
                result = true;

            } else if (-cargo_demand.fuel >= cargo_total && fuel >= 8) {
                result = true;

            } else if (-cargo_demand.gold >= cargo_total && gold > 0) {
                result = true;

            } else {
                result = false;
            }

        } else {
            result = true;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskManageBuildings::IsViableMiningSite(uint16_t** construction_map, int32_t ulx, int32_t uly, int32_t lrx,
                                             int32_t lry, int32_t threshold) {
    Point site1;
    Point site2;

    ulx = std::max(1, ulx);
    uly = std::max(1, uly);
    lrx = std::min(lrx, ResourceManager_MapSize.x - 1);
    lry = std::min(lry, ResourceManager_MapSize.y - 1);

    for (site1.x = ulx; site1.x < lrx; ++site1.x) {
        for (site1.y = uly; site1.y < lry; ++site1.y) {
            if (construction_map[site1.x][site1.y] <= AREA_FREE) {
                uint32_t cargo_level = ResourceManager_CargoMap[site1.y * ResourceManager_MapSize.x + site1.x];

                if (static_cast<int32_t>(cargo_level & 0x1F) >= threshold) {
                    for (site2.x = site1.x - 1; site2.x <= site1.x; ++site2.x) {
                        for (site2.y = site1.y - 1; site2.y <= site1.y; ++site2.y) {
                            if (site2.x > 0 && site2.x < ResourceManager_MapSize.x - 1 && site2.y > 0 &&
                                site2.y < ResourceManager_MapSize.y - 1) {
                                bool is_found = false;

                                for (int32_t x = site2.x; x <= site2.x + 1; ++x) {
                                    for (int32_t y = site2.y; y <= site2.y + 1; ++y) {
                                        if (construction_map[x][y] > AREA_FREE) {
                                            is_found = true;
                                        }
                                    }
                                }

                                if (!is_found) {
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return false;
}

/* Survey first: the computer builds anything but mines, turrets, radar and connectors only where its team has surveyed
 * the site and the squares around it, so that it does not cover resources it does not know of yet.
 */
bool TaskManageBuildings::IsSurveyFirstType(ResourceID unit_type) {
    return unit_type != MININGST && unit_type != GUNTURRT && unit_type != ANTIAIR && unit_type != ANTIMSSL &&
           unit_type != ARTYTRRT && unit_type != RADAR && unit_type != CNCT_4W && unit_type != ROAD &&
           unit_type != BRIDGE && unit_type != WTRPLTFM;
}

bool TaskManageBuildings::IsSurveyedSite(Point site, ResourceID unit_type) {
    if (!AiEconomy_Get(m_team, AI_ECONOMY_SURVEY_FIRST) || !IsSurveyFirstType(unit_type)) {
        return true;
    }

    const int32_t size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? 2 : 1;
    const uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;

    for (int32_t x = site.x - 1; x <= site.x + size; ++x) {
        for (int32_t y = site.y - 1; y <= site.y + size; ++y) {
            if (x >= 0 && y >= 0 && x < ResourceManager_MapSize.x && y < ResourceManager_MapSize.y &&
                Access_GetSurfaceType(x, y) != SURFACE_TYPE_AIR &&
                !(ResourceManager_CargoMap[ResourceManager_MapSize.x * y + x] & hash_team_id)) {
                return false;
            }
        }
    }

    return true;
}

bool TaskManageBuildings::IsSafeSite(uint16_t** construction_map, Point site, ResourceID unit_type) {
    Rect site_bounds;
    Rect map_bounds;
    bool result;

    rect_init(&site_bounds, site.x, site.y, site.x + 1, site.y + 1);
    rect_init(&map_bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    if (unit_type == MININGST && !IsFavorableMiningSite(site)) {
        result = false;

    } else if (!IsSurveyedSite(site, unit_type)) {
        result = false;

    } else {
        if (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) {
            ++site_bounds.lrx;
            ++site_bounds.lry;
        }

        if (site_bounds.lrx <= ResourceManager_MapSize.x && site_bounds.lry <= ResourceManager_MapSize.y) {
            int32_t marker_index = 0;
            int32_t markers[12];
            int32_t marker;

            for (site.x = site_bounds.ulx; site.x < site_bounds.lrx; ++site.x) {
                for (site.y = site_bounds.uly; site.y < site_bounds.lry; ++site.y) {
                    if (construction_map[site.x][site.y] > AREA_FREE) {
                        return false;
                    }
                }
            }

            site.x = site_bounds.ulx - 1;
            site.y = site_bounds.lry;

            for (int32_t direction = 0; direction < 8; direction += 2) {
                for (int32_t range = 0; range < site_bounds.lrx - site_bounds.ulx + 1; ++range) {
                    site += DIRECTION_OFFSETS[direction];

                    if (!Access_IsInsideBounds(&map_bounds, &site)) {
                        return false;
                    }

                    marker = construction_map[site.x][site.y];

                    if (marker == AREA_AIRZONE && unit_type != MININGST) {
                        return false;
                    }

                    if ((!marker_index || markers[marker_index - 1] != marker) &&
                        marker_index < static_cast<int32_t>(std::size(markers))) {
                        markers[marker_index] = marker;
                        ++marker_index;
                    }
                }
            }

            if (marker_index > 1 && markers[0] == markers[marker_index - 1]) {
                --marker_index;
            }

            for (int32_t i = 0; i < marker_index - 1; ++i) {
                if (markers[i] >= 10) {
                    for (int32_t j = i + 1; j < marker_index; ++j) {
                        if (markers[i] == markers[j]) {
                            return false;
                        }
                    }
                }
            }

            int32_t site_count = 0;

            site.x = site_bounds.ulx - 1;
            site.y = site_bounds.lry;

            for (int32_t direction = 0; direction < 8; direction += 2) {
                for (int32_t range = 0; range < site_bounds.lrx - site_bounds.ulx; ++range) {
                    site += DIRECTION_OFFSETS[direction];

                    if (construction_map[site.x][site.y] < AREA_DANGERZONE) {
                        ++site_count;
                    }
                }

                site += DIRECTION_OFFSETS[direction];
            }

            if (site_count > 0) {
                /* survey first keeps squares of 4 or more free from buildings, defense and connectors keep the
                 * original 8 so that the base can still be defended and connected
                 */
                const bool is_survey_first =
                    AiEconomy_Get(m_team, AI_ECONOMY_SURVEY_FIRST) && IsSurveyFirstType(unit_type);

                if (unit_type == MININGST ||
                    !IsViableMiningSite(construction_map, site_bounds.ulx - 1, site_bounds.uly - 1, site_bounds.lrx + 1,
                                        site_bounds.lry + 1, is_survey_first ? 4 : 8)) {
                    result = true;

                } else {
                    result = false;
                }

            } else {
                result = false;
            }

        } else {
            result = false;
        }
    }

    return result;
}

bool TaskManageBuildings::EvaluateSite(uint16_t** construction_map, ResourceID unit_type, Point& site,
                                       const ShopSite* shop_site) {
    const int32_t unit_size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? 2 : 1;
    Point position;
    int32_t site_value;
    int32_t best_site_value{INT32_MIN};
    bool is_site_found = false;
    bool result;

    AILOG(log, "Find site / site map.");

    for (position.x = 0; position.x < ResourceManager_MapSize.x; ++position.x) {
        for (position.y = 0; position.y < ResourceManager_MapSize.y; ++position.y) {
            if (construction_map[position.x][position.y] < AREA_FREE) {
                site_value = EvaluateSiteValue(construction_map, position, unit_type);

                if ((!is_site_found || site_value > best_site_value) &&
                    IsSafeSite(construction_map, position, unit_type) &&
                    (!shop_site || (IsShopRingFree(*shop_site, position, unit_size) &&
                                    IsShopSpaced(*shop_site, position, unit_size) && IsShopNearBase(position)))) {
                    site = position;
                    best_site_value = site_value;
                    is_site_found = true;
                }
            }
        }
    }

    if (is_site_found) {
        Rect bounds;

        rect_init(&bounds, site.x, site.y, site.x + 1, site.y + 1);

        if (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) {
            ++bounds.lrx;
            ++bounds.lry;
        }

        for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
            if ((*it).GetUnitType() == BRIDGE && !(*it).IsActivelyBuilding()) {
                Point point = (*it).DeterminePosition();

                if (Access_IsInsideBounds(&bounds, &point)) {
                    (*it).RemoveSelf();
                }
            }
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

bool TaskManageBuildings::FindSite(ResourceID unit_type, TaskCreateBuilding* task, Point& site,
                                   uint16_t task_priority) {
    uint16_t** construction_map = CreateMap();
    int32_t unit_size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? 2 : 1;
    bool result;

    AILOG(log, "Find Site.");

    if (unit_type == MININGST) {
        MarkMiningAreas(construction_map);

    } else {
        int32_t area_expanse;

        if (unit_type == SHIPYARD || unit_type == DEPOT || unit_type == HANGAR || unit_type == DOCK ||
            unit_type == BARRACKS) {
            area_expanse = 10;

        } else {
            area_expanse = 4;
        }

        MarkBuildingAreas(construction_map, area_expanse, unit_size);
    }

    ClearBuildingAreas(construction_map, task);
    ClearPlannedBuildings(construction_map, task, unit_type, task_priority);
    MarkShopRings(construction_map, task);
    LimitBlockSize(construction_map, unit_size);

    if (TaskManageBuildings_IsRepairShop(unit_type)) {
        ShopSite shop_site;
        std::vector<Shop> shops;

        FindShopObstacles(shop_site, task);
        FindShops(shops, task);

        for (const Shop& shop : shops) {
            if (shop.unit_type == unit_type) {
                shop_site.same_type.push_back(shop.bounds);
            }
        }

        result = EvaluateSite(construction_map, unit_type, site, &shop_site);

        if (result) {
            AILOG_LOG(log, "{} site [{},{}] keeps {} cells from {} shops of its type.",
                      AiLog_GetUnitName(unit_type), site.x + 1, site.y + 1,
                      GetShopSpacing(site, unit_size), shop_site.same_type.size());

            const int32_t front_base = AiLog_IsEnabled() ? FindFrontBase(site) : -1;

            if (front_base >= 0) {
                const BaseCircle& base = AiPlayer_Teams[m_team].GetEnemyBases()[front_base];

                AILOG_LOG(
                    log, "{} site [{},{}] faces the enemy base of team {} at [{},{}], about {} cells from its edge.",
                    AiLog_GetUnitName(unit_type), site.x + 1, site.y + 1, base.team,
                    base.center.x + 1, base.center.y + 1, TaskManageBuildings_GetEdgeDistance(site, base) / 2);
            }
        }

    } else {
        result = EvaluateSite(construction_map, unit_type, site, nullptr);
    }

    DeleteMap(construction_map);

    return result;
}

int32_t TaskManageBuildings::GetUnitCount(ResourceID unit_type, uint16_t task_priority) {
    int32_t unit_count = 0;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == unit_type) {
            ++unit_count;
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == unit_type &&
            ((*it).IsActivelyBuilding() || (*it).ComparePriority(task_priority) <= 0)) {
            ++unit_count;
        }
    }

    return unit_count;
}

bool TaskManageBuildings::IsSupremeTeam(uint16_t team_) {
    int32_t team_points = UnitsManager_TeamInfo[team_].team_points;
    bool result;

    if (team_points > 0) {
        for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
            if (UnitsManager_TeamInfo[i].team_type != TEAM_TYPE_NONE) {
                if (static_cast<uint32_t>(team_points) <= UnitsManager_TeamInfo[i].team_points) {
                    return false;
                }
            }
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

int32_t TaskManageBuildings::GetHighestGreenHouseCount(uint16_t team_) {
    int32_t highest_greenhouse_count = 0;
    int32_t greenhouse_counts[PLAYER_TEAM_MAX];

    memset(greenhouse_counts, 0, sizeof(greenhouse_counts));

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() == GREENHSE) {
            ++greenhouse_counts[(*it).team];
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetUnitType() == CONSTRCT && (*it).GetOrder() == ORDER_BUILD &&
            (*it).GetOrderState() == ORDER_STATE_BUILD_IN_PROGRESS && (*it).GetConstructedUnitType() == GREENHSE) {
            ++greenhouse_counts[(*it).team];
        }
    }

    for (int32_t i = PLAYER_TEAM_RED; i < PLAYER_TEAM_MAX - 1; ++i) {
        if (i != team_) {
            highest_greenhouse_count = std::max(highest_greenhouse_count, greenhouse_counts[i]);
        }
    }

    return highest_greenhouse_count;
}

int32_t TaskManageBuildings::CountWaitingJobs(ResourceID unit_type) {
    int32_t result{0};

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        result += (*it).GetUnitType() == unit_type && !(*it).IsActivelyBuilding() ? 1 : 0;
    }

    return result;
}

bool TaskManageBuildings::CreateBuildings(int32_t building_demand, ResourceID unit_type, uint16_t task_priority) {
    if (Builder_IsBuildable(m_team, unit_type)) {
        building_demand -= GetUnitCount(unit_type, task_priority);

        for (int32_t i = 0; i < building_demand; ++i) {
            if (CreateBuilding(unit_type, this, task_priority)) {
                return true;
            }
        }
    }

    return false;
}

/* the kind of factory that builds the favorite unit of the team, INVALID_ID when the team has none or when its strategy
 * builds most of its factories of that kind anyway
 */
ResourceID TaskManageBuildings::GetFavoritePlant() const {
    const ResourceID favorite = AiFavorite_Get(m_team);

    if (favorite == INVALID_ID) {
        return INVALID_ID;
    }

    const ResourceID plant = Builder_GetBuilderType(m_team, favorite);
    ResourceID usual_plant;

    switch (AiPlayer_Teams[m_team].GetStrategy()) {
        case AI_STRATEGY_FORTRESS:
        case AI_STRATEGY_TANK_HORDE:
        case AI_STRATEGY_FAST_ATTACK:
        case AI_STRATEGY_COMBINED_ARMS: {
            usual_plant = LANDPLT;
        } break;

        case AI_STRATEGY_AIR: {
            usual_plant = AIRPLT;
        } break;

        default: {
            usual_plant = LIGHTPLT;
        } break;
    }

    return plant != usual_plant ? plant : INVALID_ID;
}

bool TaskManageBuildings::PlanNextBuildJob() {
    bool result;

    if (units.GetCount()) {
        if (GetUnitCount(LANDPLT, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
            heavy_plant_status = "project exists";
        }

        if (!GetUnitCount(LIGHTPLT, TASK_PRIORITY_BUILDING_LIGHT_PLANT) &&
            CreateBuilding(LIGHTPLT, this, TASK_PRIORITY_BUILDING_LIGHT_PLANT)) {
            result = true;

        } else if (!GetUnitCount(LANDPLT, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                   CreateBuilding(LANDPLT, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
            result = true;

        } else if (const ResourceID style_plant = AiStyle_GetFirstFactory(m_team);
                   style_plant != INVALID_ID && !GetUnitCount(style_plant, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                   CreateBuilding(style_plant, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
            /* a test opponent style (item 215) builds its own kind of factory third, right after the heavy plant */
            result = true;

        } else {
            int32_t unit_count_lightplant = GetUnitCount(LIGHTPLT, 0x00);
            int32_t unit_count_landplant = GetUnitCount(LANDPLT, 0x00);
            int32_t unit_count_airplant = GetUnitCount(AIRPLT, 0x00);
            int32_t unit_count_shipyard = GetUnitCount(SHIPYARD, 0x00);
            int32_t unit_count_trainhall = GetUnitCount(TRAINHAL, 0x00);
            int32_t total_unit_count = unit_count_lightplant + unit_count_landplant + unit_count_airplant +
                                       unit_count_shipyard + unit_count_trainhall;

            if (unit_count_lightplant > 0 && unit_count_landplant > 0) {
                /* Eco-spheres early: the first eco-sphere and its research center come before the air plant and all
                 * eco-spheres are planned at a higher priority. Eco-sphere share: the ratio is the value, and the
                 * eco-spheres of the ratio do not wait for the air plant.
                 */
                /* Points chase: a team far behind in victory points plays as with Eco-spheres early and a share of
                 * at least 10, the stronger of that and its own values
                 */
                const bool is_chase = AiEconomy_IsPointsChase(m_team);
                /* the race for victory points: the eco-spheres that the leader's points ask for */
                const int32_t needed_spheres = AiEconomy_GetNeededSpheres(m_team);
                const bool is_early =
                    is_chase || needed_spheres > 0 || AiEconomy_Get(m_team, AI_ECONOMY_ECOSPHERES_EARLY) != 0;
                const int32_t ecosphere_share = is_chase
                                                    ? std::max(10, AiEconomy_Get(m_team, AI_ECONOMY_ECOSPHERE_RATIO))
                                                    : AiEconomy_Get(m_team, AI_ECONOMY_ECOSPHERE_RATIO);
                const int32_t greenhouse_ratio =
                    ecosphere_share > 0 ? ecosphere_share : AiPlayer_Teams[m_team].GetGreenhouseRatio();
                const uint16_t greenhouse_priority =
                    is_early ? TASK_PRIORITY_BUILDING_GREENHOUSE_EARLY : TASK_PRIORITY_BUILDING_GREENHOUSE;
                const bool is_air_plant_needed = ecosphere_share == 0;

                if (!is_early && !GetUnitCount(AIRPLT, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                    CreateBuilding(AIRPLT, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                    return true;
                }

                if (!GetUnitCount(HABITAT, TASK_PRIORITY_BUILDING_HABITAT) &&
                    CreateBuilding(HABITAT, this, TASK_PRIORITY_BUILDING_HABITAT)) {
                    return true;
                }

                /* eco-spheres only score points; with elimination victory there are none to win */
                const bool eco_spheres = ini_setting_victory_type != VICTORY_TYPE_ELIMINATION;

                if (eco_spheres && !GetUnitCount(GREENHSE, greenhouse_priority) &&
                    CreateBuilding(GREENHSE, this, greenhouse_priority)) {
                    return true;
                }

                if (needed_spheres > 0) {
                    if (GetUnitCount(GREENHSE, greenhouse_priority) < needed_spheres &&
                        CountWaitingJobs(GREENHSE) < POINTSRACE_QUEUE &&
                        CreateBuilding(GREENHSE, this, TASK_PRIORITY_BUILDING_GREENHOUSE_RACE)) {
                        return true;
                    }

                    if (CreateBuildings(needed_spheres, GREENHSE, greenhouse_priority)) {
                        return true;
                    }
                }

                if (!GetUnitCount(RESEARCH, TASK_PRIORITY_BUILDING_UPGRADES) &&
                    CreateBuilding(RESEARCH, this, TASK_PRIORITY_BUILDING_UPGRADES)) {
                    return true;
                }

                if (is_early && !GetUnitCount(AIRPLT, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                    CreateBuilding(AIRPLT, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                    return true;
                }

                if ((unit_count_airplant > 0 || !is_air_plant_needed) && !eco_spheres) {
                    /* the share of the economy that would go to eco-spheres goes to research centers instead */
                    if (CreateBuildings((greenhouse_ratio * total_unit_count) / 10, RESEARCH,
                                        TASK_PRIORITY_BUILDING_UPGRADES)) {
                        return true;
                    }

                } else if (unit_count_airplant > 0 || !is_air_plant_needed) {
                    if (CreateBuildings((greenhouse_ratio * total_unit_count) / 10, GREENHSE, greenhouse_priority)) {
                        return true;
                    }

                    if (CreateBuildings(GetUnitCount(GREENHSE, TASK_PRIORITY_BUILDING_UPGRADES), RESEARCH,
                                        TASK_PRIORITY_BUILDING_UPGRADES)) {
                        return true;
                    }

                    if (IsSupremeTeam(m_team) &&
                        CreateBuildings(GetHighestGreenHouseCount(m_team) + 1, GREENHSE, greenhouse_priority)) {
                        return true;
                    }
                }
            }

            /* the original game grows the factories of the main type with a third of all factories */
            total_unit_count = total_unit_count / AiEconomy_Get(m_team, AI_ECONOMY_FACTORY_DIVISOR) +
                               AiEconomy_GetFactoryBonus(m_team) + AiEconomy_GetFactorySpareBonus(m_team);

            if (const int32_t mines_per_factory = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_FACTORY_PER_MINES, 0);
                mines_per_factory > 0) {
                total_unit_count += GetMineCount(false) / mines_per_factory;
            }

            /* item 225: stored material beyond 100 that waits unused asks for one more factory per 50 (test switch
             * stock_factories, 0 is the earlier rule)
             */
            if (const int32_t stock_per_factory = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_STOCK_FACTORIES, 50);
                stock_per_factory > 0) {
                int32_t stored_raw{0};

                for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
                    if (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() ==
                        Unit::CargoType::CARGO_TYPE_RAW) {
                        stored_raw += (*it).storage;
                    }
                }

                int32_t surplus = std::max(0, stored_raw - 100);

                /* item 298 (AiEconomy_GetSurplusTurns(), Builder only): the material that will pile up within that many
                 * turns at full mining asks for the factories already, so it is used before it is stored
                 */
                if (const int32_t surplus_turns = AiEconomy_GetSurplusTurns(m_team); surplus_turns > 0) {
                    surplus = std::max(surplus, AiEconomy_GetComingRaw(m_team, surplus_turns) - 100);
                }

                /* the next step of a tower chain is paid before extra factories */
                surplus = std::max(0, surplus - TaskTowerChain_GetReservedRaw(m_team));

                total_unit_count += surplus / stock_per_factory;
            }

            /* item 367: the favorite unit gets factories of its kind, as many as army_plants builds heavy ones */
            const ResourceID favorite_plant = GetFavoritePlant();

            if (favorite_plant != INVALID_ID) {
                if (const int32_t plants = AiWaste_GetHeavyPlants(total_unit_count); plants > 0) {
                    if (CreateBuildings(plants + 1, favorite_plant, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }

                    total_unit_count -= plants;
                }
            }

            switch (AiPlayer_Teams[m_team].GetStrategy()) {
                case AI_STRATEGY_DEFENSIVE:
                case AI_STRATEGY_VANGUARD:
                case AI_STRATEGY_APEX:
                case AI_STRATEGY_SOVEREIGN:
                case AI_STRATEGY_BUILDER:
                case AI_STRATEGY_CREEPER: {
                    /* the siege units against a fortress come from heavy vehicle plants (test switch siege_army): with
                     * light ones only, the factories stood idle when the scouts were capped
                     */
                    const ResourceID factory_type = AiFortress_IsSiegeArmy(m_team) ? LANDPLT : LIGHTPLT;

                    /* many light vehicle plants mostly make scouts to stay busy: some are heavy ones, on top of the
                     * one that every team has (test switch army_plants)
                     */
                    if (const int32_t heavy_plants = AiWaste_GetHeavyPlants(total_unit_count);
                        heavy_plants > 0 && favorite_plant != LANDPLT &&
                        Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_ARMY_PLANTS, 0) != 0) {
                        if (CreateBuildings(heavy_plants + 1, LANDPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                            return true;
                        }

                        total_unit_count -= heavy_plants;
                    }

                    if (CreateBuildings(total_unit_count, factory_type, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_FORTRESS: {
                    /* the late army comes from heavy vehicle plants */
                    if (CreateBuildings(total_unit_count, LANDPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_MISSILES: {
                } break;

                case AI_STRATEGY_AIR: {
                    if (!GetUnitCount(AIRPLT, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                        CreateBuilding(AIRPLT, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                        return true;
                    }

                    if (CreateBuildings(total_unit_count, AIRPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_SEA: {
                    if (!GetUnitCount(SHIPYARD, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                        CreateBuilding(SHIPYARD, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                        return true;
                    }

                    if (CreateBuildings(total_unit_count, SHIPYARD, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_SCOUT_HORDE: {
                    if (CreateBuildings(total_unit_count, LIGHTPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_TANK_HORDE: {
                    if (CreateBuildings(total_unit_count, LANDPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_FAST_ATTACK: {
                    if (CreateBuildings(total_unit_count / 2, LIGHTPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }

                    if (CreateBuildings(total_unit_count / 2, LANDPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_COMBINED_ARMS: {
                    if (CreateBuildings(total_unit_count, LANDPLT, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;

                case AI_STRATEGY_ESPIONAGE: {
                    if (!GetUnitCount(TRAINHAL, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                        CreateBuilding(TRAINHAL, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                        return true;
                    }

                    if (CreateBuildings(total_unit_count, TRAINHAL, TASK_PRIORITY_BUILDING_EXPANSION)) {
                        return true;
                    }
                } break;
            }

            if (GetUnitCount(LANDPLT, 0x00) && !GetUnitCount(DEPOT, TASK_PRIORITY_BUILDING_REPAIR_SHOP) &&
                CreateBuilding(DEPOT, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                result = true;

            } else if (GetUnitCount(AIRPLT, 0x00) && !GetUnitCount(HANGAR, TASK_PRIORITY_BUILDING_REPAIR_SHOP) &&
                       CreateBuilding(HANGAR, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                result = true;

            } else if (GetUnitCount(SHIPYARD, 0x00) && !GetUnitCount(DOCK, TASK_PRIORITY_BUILDING_REPAIR_SHOP) &&
                       CreateBuilding(DOCK, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                result = true;

            } else if (GetUnitCount(TRAINHAL, 0x00) && !GetUnitCount(BARRACKS, TASK_PRIORITY_MANAGE_BUILDINGS) &&
                       CreateBuilding(BARRACKS, this, TASK_PRIORITY_MANAGE_BUILDINGS)) {
                result = true;

            } else if (unit_count_airplant > 0 && !GetUnitCount(SHIPYARD, TASK_PRIORITY_BUILDING_HEAVY_PLANT) &&
                       CreateBuilding(SHIPYARD, this, TASK_PRIORITY_BUILDING_HEAVY_PLANT)) {
                result = true;

            } else {
                int32_t unit_count = Access_GetRepairShopClientCount(m_team, DEPOT);
                int32_t shop_capacity =
                    UnitsManager_TeamInfo[m_team].team_units->GetBaseUnitValues(DEPOT)->GetAttribute(ATTRIB_STORAGE);

                if (GetUnitCount(DEPOT, TASK_PRIORITY_BUILDING_REPAIR_SHOP) < (unit_count / (shop_capacity * 2)) &&
                    CreateBuilding(DEPOT, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                    result = true;

                } else {
                    unit_count = Access_GetRepairShopClientCount(m_team, HANGAR);
                    shop_capacity = UnitsManager_TeamInfo[m_team].team_units->GetBaseUnitValues(HANGAR)->GetAttribute(
                        ATTRIB_STORAGE);

                    if (GetUnitCount(HANGAR, TASK_PRIORITY_BUILDING_REPAIR_SHOP) < (unit_count / (shop_capacity * 2)) &&
                        CreateBuilding(HANGAR, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                        result = true;

                    } else {
                        unit_count = Access_GetRepairShopClientCount(m_team, DOCK);
                        shop_capacity = UnitsManager_TeamInfo[m_team].team_units->GetBaseUnitValues(DOCK)->GetAttribute(
                            ATTRIB_STORAGE);

                        if (GetUnitCount(DOCK, TASK_PRIORITY_BUILDING_REPAIR_SHOP) <
                                (unit_count / (shop_capacity * 2)) &&
                            CreateBuilding(DOCK, this, TASK_PRIORITY_BUILDING_REPAIR_SHOP)) {
                            result = true;

                        } else {
                            unit_count = Access_GetRepairShopClientCount(m_team, BARRACKS);
                            shop_capacity =
                                UnitsManager_TeamInfo[m_team].team_units->GetBaseUnitValues(BARRACKS)->GetAttribute(
                                    ATTRIB_STORAGE);

                            if (GetUnitCount(BARRACKS, TASK_PRIORITY_MANAGE_BUILDINGS) <
                                    (unit_count / (shop_capacity * 2)) &&
                                CreateBuilding(BARRACKS, this, TASK_PRIORITY_MANAGE_BUILDINGS)) {
                                result = true;

                            } else {
                                result = false;
                            }
                        }
                    }
                }
            }
        }

    } else {
        result = false;
    }

    return result;
}

void TaskManageBuildings::UpdateCargoDemand(int16_t* limit, int16_t* material, int32_t max_mining) {
    int16_t demand = -(*material);

    if (demand > 0) {
        if (demand > *limit) {
            demand = *limit;
        }

        if (demand > max_mining) {
            demand = max_mining;
        }

        *limit -= demand;
        *material += demand;
    }
}

void TaskManageBuildings::UpdateMiningNeeds() {
    AILOG(log, "Task Manage Buildings: Update Mining Needs");

    cargo_demand.Init();

    /* the material the builders carry counts as stock too (test switch builder_stock: only this percent of it) */
    const int32_t builder_stock = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_BUILDER_STOCK, 100);

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == m_team && ((*it).GetUnitType() == ENGINEER || (*it).GetUnitType() == CONSTRCT)) {
            cargo_demand.raw += ((*it).storage * builder_stock) / 100;

            if ((*it).GetUnitType() == ENGINEER) {
                cargo_demand.raw -= 20;

            } else {
                cargo_demand.raw -= 40;
            }
        }
    }

    cargo_demand.raw = (cargo_demand.raw - 50) / 10;
    cargo_demand.fuel -= 5;

    if (Builder_IsBuildable(m_team, COMMTWR)) {
        cargo_demand.gold -= Cargo_GetGoldConsumptionRate(COMMTWR);
    }

    const int32_t stockpile_weight = AiEconomy_Get(m_team, AI_ECONOMY_STOCKPILE);

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team) {
            cargo_demand.raw -= Cargo_GetRawConsumptionRate((*it).GetUnitType(), 1);
            cargo_demand.fuel -= Cargo_GetFuelConsumptionRate((*it).GetUnitType());
            cargo_demand.gold -= Cargo_GetGoldConsumptionRate((*it).GetUnitType());

            /* stored materials count against the needs, a tenth of the raw material and fuel and a twentieth of the
             * gold in the original game
             */
            switch (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType()) {
                case Unit::CargoType::CARGO_TYPE_RAW: {
                    cargo_demand.raw += ((*it).storage * stockpile_weight) / 1000;
                } break;

                case Unit::CargoType::CARGO_TYPE_FUEL: {
                    cargo_demand.fuel += ((*it).storage * stockpile_weight) / 1000;
                } break;

                case Unit::CargoType::CARGO_TYPE_GOLD: {
                    cargo_demand.gold += ((*it).storage * stockpile_weight) / 2000;
                } break;
            }
        }
    }

    int32_t cargo_gold = cargo_demand.gold;

    /* the production wanted beyond the needs, the gold for a communication tower is not held back by it */
    cargo_demand.raw -= AiEconomy_Get(m_team, AI_ECONOMY_SURPLUS_RAW);
    cargo_demand.fuel -= AiEconomy_Get(m_team, AI_ECONOMY_SURPLUS_FUEL);
    cargo_demand.gold -= AiEconomy_Get(m_team, AI_ECONOMY_SURPLUS_GOLD);

    if (const int32_t parts = AiPlayer_GetRangeRaceParts(m_team); parts != 0) {
        cargo_demand.gold -= AiRangeRace_GetGoldDemand(parts, AiPlayer_GetRangeRace(m_team), GetMineCount(false));
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        cargo_gold -= Cargo_GetGoldConsumptionRate((*it).GetUnitType());

        if ((*it).IsActivelyBuilding()) {
            cargo_demand.raw -= Cargo_GetRawConsumptionRate((*it).GetUnitType(), 1);
            cargo_demand.fuel -= Cargo_GetFuelConsumptionRate((*it).GetUnitType());
            cargo_demand.gold -= Cargo_GetGoldConsumptionRate((*it).GetUnitType());
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() == MININGST && (*it).team == m_team) {
            int16_t capacity_limit = 16;

            UpdateCargoDemand(&capacity_limit, &cargo_demand.fuel, (*it).fuel_mining_max);
            UpdateCargoDemand(&capacity_limit, &cargo_demand.raw, (*it).raw_mining_max);

            cargo_gold += std::min(capacity_limit, static_cast<int16_t>((*it).gold_mining_max));

            UpdateCargoDemand(&capacity_limit, &cargo_demand.gold, (*it).gold_mining_max);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == MININGST) {
            int16_t capacity_limit = 16;
            Rect bounds;
            int16_t raw;
            int16_t fuel;
            int16_t gold;

            (*it).GetBounds(&bounds);

            Survey_GetTotalResourcesInArea(bounds.ulx, bounds.uly, 1, &raw, &gold, &fuel, false, m_team);

            UpdateCargoDemand(&capacity_limit, &cargo_demand.fuel, fuel);
            UpdateCargoDemand(&capacity_limit, &cargo_demand.raw, raw);

            if ((*it).IsActivelyBuilding()) {
                cargo_gold += std::min(capacity_limit, gold);
            }

            UpdateCargoDemand(&capacity_limit, &cargo_demand.gold, gold);
        }
    }

    if (cargo_demand.raw < 0) {
        AILOG_LOG(log, "{} desired material", -cargo_demand.raw);
    }

    if (cargo_demand.fuel < 0) {
        AILOG_LOG(log, "{} desired fuel", -cargo_demand.fuel);
    }

    if (cargo_demand.gold < 0) {
        AILOG_LOG(log, "{} desired gold", -cargo_demand.gold);
    }

    if (TaskManageBuildings_GetRefineryMines(m_team) != 0) {
        PlanRefineries();
    }

    if (Cargo_GetGoldConsumptionRate(COMMTWR) <= cargo_gold) {
        CreateBuilding(COMMTWR, this, TASK_PRIORITY_BUILDING_UPGRADES);
    }
}

/* The refineries that the mined and the stored gold can feed are as urgent as stores (test switch gold_refineries): the
 * orders waited for a constructor behind all factories while the gold stores filled up. Orders that wait are raised, one
 * is made when there is none. True while such a refinery is planned or being built.
 */
bool TaskManageBuildings::PlanRefineries() {
    int32_t mined_gold = 0;
    int32_t stored_gold = 0;
    int32_t refineries = 0;

    if (GetMineCount(false) < TaskManageBuildings_GetRefineryMines(m_team)) {
        return false;
    }

    if (!Builder_IsBuildable(m_team, COMMTWR)) {
        return false;
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == MININGST) {
            mined_gold += (*it).gold_mining;

        } else if ((*it).GetUnitType() == COMMTWR) {
            ++refineries;

        } else if (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_GOLD) {
            stored_gold += (*it).storage;
        }
    }

    int32_t missing = AiWaste_GetRefineriesWanted(mined_gold, stored_gold, Cargo_GetGoldConsumptionRate(COMMTWR),
                                                  refineries) -
                      refineries;

    if (missing <= 0) {
        return false;
    }

    bool is_planned = false;

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end && missing > 0; ++it) {
        if ((*it).GetUnitType() == COMMTWR) {
            if (!(*it).IsActivelyBuilding() && (*it).ComparePriority(TASK_PRIORITY_BUILDING_DUMP) > 0) {
                (*it).SetPriority(TASK_PRIORITY_BUILDING_DUMP);
            }

            is_planned = true;
            --missing;
        }
    }

    if (is_planned) {
        return true;
    }

    return CreateBuilding(COMMTWR, this, TASK_PRIORITY_BUILDING_DUMP);
}

void TaskManageBuildings::MakeConnectors(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, Task* task) {
    Point site;

    AILOG(log, "Task Manage Buildings: Make Connectors.");

    if (ulx < 1) {
        ulx = 1;
    }

    if (lrx >= ResourceManager_MapSize.x - 1) {
        lrx = ResourceManager_MapSize.x - 1;
    }

    if (uly < 1) {
        uly = 1;
    }

    if (lry >= ResourceManager_MapSize.y - 1) {
        lry = ResourceManager_MapSize.y - 1;
    }

    for (site.x = ulx; site.x < lrx; ++site.x) {
        for (site.y = uly; site.y < lry; ++site.y) {
            SmartPointer<TaskCreateBuilding> create_building_task(
                new (std::nothrow) TaskCreateBuilding(task, TASK_PRIORITY_BUILDING_CONNECTOR, CNCT_4W, site, this));

            AddCreateOrder(&*create_building_task);
        }
    }
}

int32_t TaskManageBuildings::GetMineCount(bool planned) {
    int32_t mine_count = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == MININGST) {
            ++mine_count;
        }
    }

    if (planned) {
        for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
            /* a mine under construction is already among the stationary units */
            if ((*it).GetUnitType() == MININGST && !(*it).IsActivelyBuilding()) {
                ++mine_count;
            }
        }
    }

    return mine_count;
}

bool TaskManageBuildings::PlanMiningJob() {
    UpdateMiningNeeds();

    const int32_t mine_count = GetMineCount(true);
    const int32_t maximum_mines = AiEconomy_Get(m_team, AI_ECONOMY_MAX_MINES);
    const bool is_short = cargo_demand.raw < 0 || cargo_demand.fuel < 0 || cargo_demand.gold < 0;
    const int32_t mine_goal =
        Opening_GetMineGoal(AiOpening_GetRules(m_team), GameManager_TurnCounter, AiOpening_NeedsCover(m_team));
    const bool is_below_minimum =
        mine_count < AiEconomy_GetMinimumMines(m_team) || mine_count < mine_goal || IsMinesFirst(true) ||
        TaskManager_GetWaitingMineCount(m_team) < Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_RESERVE, 0);

    /* item 271: like a human player, keep building mines while a builder is free and a site is known, a few waiting
     * mines at a time (test switch expand_mines: how many)
     */
    const int32_t expansion_queue = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_EXPAND_MINES, 0);
    const bool is_expansion = !is_short && !is_below_minimum && expansion_queue > 0 &&
                              GetMineCount(true) - GetMineCount(false) < expansion_queue;
    bool is_rich_claim = false;
    if (!is_short && !is_below_minimum && !is_expansion && TaskManageBuildings_IsRichMinesOn(m_team) &&
        GameManager_TurnCounter >= 45 && GetUnitCount(LIGHTPLT, 0) > 0 && GetUnitCount(LANDPLT, 0) > 0 &&
        GetMineCount(true) == GetMineCount(false)) {
        int32_t ground_turrets = 0;
        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            const ResourceID utype = (*it).GetUnitType();
            if (utype == GUNTURRT || utype == ANTIMSSL || utype == ARTYTRRT) {
                ++ground_turrets;
            }
        }
        /* mode 4 looks for enemies around each site instead (IsFavorableMiningSite) */
        is_rich_claim = ground_turrets >= 2 &&
                        (TaskManageBuildings_IsRichSiteChecked(m_team) ||
                         TaskManageBuildings_IsFreeOfEnemies(m_team, building_site));
    }

    if (!is_short && !is_below_minimum && !is_expansion && !is_rich_claim) {
        mining_status = "production covers the needs";

        return false;
    }

    if (maximum_mines > 0 && mine_count >= maximum_mines) {
        mining_status = "maximum mines reached";

        return false;
    }

    SmartList<UnitInfo>::Iterator it;
    uint16_t task_priority;

    for (it = UnitsManager_StationaryUnits.Begin(); it != UnitsManager_StationaryUnits.End(); ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == MININGST) {
            break;
        }
    }

    if (it != UnitsManager_StationaryUnits.End()) {
        task_priority = TASK_PRIORITY_BUILDING_MEDIUM;

    } else {
        task_priority = TASK_PRIORITY_BUILDING_LOW;
    }

    /* a mine beyond the needs comes after the factories and the other buildings (frontier mining tier) */
    if (is_expansion && Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_EXPAND_LOW, 0) != 0) {
        task_priority = TASK_PRIORITY_FRONTIER;
    } else if (is_rich_claim || IsMinesFirst(false)) {
        task_priority = TASK_PRIORITY_BUILDING_LOW;
    }

    mining_for_minimum = is_below_minimum;
    mining_for_expansion = is_expansion;
    mining_for_rich_ground = is_rich_claim;

    const bool is_planned = CreateBuilding(MININGST, this, task_priority);

    mining_for_minimum = false;
    mining_for_expansion = false;
    mining_for_rich_ground = false;

    if (is_planned) {
        mining_status = is_below_minimum ? "mine planned for the minimum"
                                         : (is_expansion ? "mine planned to expand"
                                                         : (is_rich_claim ? "mine planned for rich ground"
                                                                          : "mine planned for the needs"));

        return true;
    }

    mining_status = *create_failure ? create_failure : "no mine planned";

    if (std::string_view(mining_status) == "no known site" && m_team < PLAYER_TEAM_MAX) {
        TaskManageBuildings_NoMineSiteTurn[m_team] = GameManager_TurnCounter;
    }

    return false;
}

bool TaskManageBuildings::CheckNeeds() {
    /* test switch mines_first (item 271): mines below the minimum go before the other building jobs */
    const bool economy_first = AiEconomy_Get(m_team, AI_ECONOMY_FIRST) != 0 || IsMinesFirst(true) ||
                               (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_MINES_FIRST, 0) != 0 &&
                                GetMineCount(true) < AiEconomy_GetMinimumMines(m_team));

    AILOG(log, "Task Manage Buildings: Check Needs.");

    /* the original game looks for mines only once no other building job is left */
    if (economy_first && PlanMiningJob()) {
        TaskManager.AppendReminder(new (std::nothrow) class RemindTurnStart(*this));

        return true;
    }

    if (PlanNextBuildJob()) {
        TaskManager.AppendReminder(new (std::nothrow) class RemindTurnStart(*this));

        if (!economy_first) {
            mining_status = "other building jobs first";
        }

        return true;
    }

    return economy_first ? false : PlanMiningJob();
}

void TaskManageBuildings::LogEconomy(int32_t raw_mining, int32_t fuel_mining, int32_t gold_mining) {
    if (economy_log_turn == GameManager_TurnCounter) {
        return;
    }

    economy_log_turn = GameManager_TurnCounter;

    const int32_t factory_count = GetUnitCount(LIGHTPLT, 0x00) + GetUnitCount(LANDPLT, 0x00) +
                                  GetUnitCount(AIRPLT, 0x00) + GetUnitCount(SHIPYARD, 0x00) +
                                  GetUnitCount(TRAINHAL, 0x00);
    int32_t surveyor_count = 0;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == SURVEYOR) {
            ++surveyor_count;
        }
    }

    if (Autoplay_IsOn()) {
        SDL_Log(
            "AI economy: team %i turn %i: %i mines and %i planned (minimum %i, maximum %i), %i factories, %i "
            "surveyors, mining capacity raw %i fuel %i gold %i, balance raw %i fuel %i gold %i, heavy plant: %s, "
            "mining: %s.",
            m_team + 1, GameManager_TurnCounter, GetMineCount(false), GetMineCount(true) - GetMineCount(false),
            AiEconomy_GetMinimumMines(m_team), AiEconomy_Get(m_team, AI_ECONOMY_MAX_MINES), factory_count,
            surveyor_count, raw_mining, fuel_mining, gold_mining, cargo_demand.raw, cargo_demand.fuel,
            cargo_demand.gold, heavy_plant_status, mining_status);

        return;
    }

    SDL_Log(
        "AI economy: team %i turn %i: %i mines and %i planned (minimum %i, maximum %i), %i factories, %i surveyors, "
        "mining "
        "capacity raw %i fuel %i gold %i, balance raw %i fuel %i gold %i, mining: %s.",
        m_team + 1, GameManager_TurnCounter, GetMineCount(false), GetMineCount(true) - GetMineCount(false),
        AiEconomy_GetMinimumMines(m_team), AiEconomy_Get(m_team, AI_ECONOMY_MAX_MINES), factory_count, surveyor_count,
        raw_mining, fuel_mining, gold_mining, cargo_demand.raw, cargo_demand.fuel, cargo_demand.gold, mining_status);
}

void TaskManageBuildings::ClearAreasNearBuildings(AccessMap& access_map, int32_t area_expanse,
                                                  TaskCreateBuilding* task) {
    Rect bounds;
    Point site;
    int32_t unit_size;

    AILOG(log, "Clear areas near buildings.");

    rect_init(&bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE) {
            Rect limits;

            unit_size = ((*it).flags & BUILDING) ? area_expanse : 1;

            (*it).GetBounds(&limits);

            limits.ulx -= unit_size;
            limits.lrx += unit_size;
            limits.uly -= unit_size;
            limits.lry += unit_size;

            for (site.x = limits.ulx; site.x < limits.lrx; ++site.x) {
                for (site.y = limits.uly; site.y < limits.lry; ++site.y) {
                    if (Access_IsInsideBounds(&bounds, &site)) {
                        access_map(site.x, site.y) = 0;
                    }
                }
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((it->Get()) != task && (*it).HasCommittedToSite()) {
            ResourceID unit_type = (*it).GetUnitType();

            if (unit_type != CNCT_4W && unit_type != WTRPLTFM && unit_type != BRIDGE) {
                Rect limits;

                unit_size = (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) ? area_expanse : 1;

                (*it).GetBounds(&limits);

                limits.ulx -= unit_size;
                limits.lrx += unit_size;
                limits.uly -= unit_size;
                limits.lry += unit_size;

                for (site.x = limits.ulx; site.x < limits.lrx; ++site.x) {
                    for (site.y = limits.uly; site.y < limits.lry; ++site.y) {
                        if (Access_IsInsideBounds(&bounds, &site)) {
                            access_map(site.x, site.y) = 0;
                        }
                    }
                }
            }
        }
    }
}

void TaskManageBuildings::EvaluateDangers(AccessMap& access_map) {
    int16_t** damage_potential_map =
        AiPlayer_Teams[m_team].GetDamagePotentialMap(ENGINEER, CAUTION_LEVEL_AVOID_ALL_DAMAGE);

    if (damage_potential_map) {
        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                if (damage_potential_map[x][y] > 0) {
                    access_map(x, y) = 0;
                }
            }
        }
    }
}

void TaskManageBuildings::MarkDefenseSites(uint16_t** construction_map, AccessMap& access_map, TaskCreateBuilding* task,
                                           int32_t value, ResourceID unit_type) {
    /* mine cover: the squares around a mine want one gun turret more, so a mine gets its turret first */
    const bool is_mine_cover = unit_type == GUNTURRT && AiEconomy_Get(m_team, AI_ECONOMY_MINE_COVER) != 0;

    /* eco-sphere cover: the same for eco-spheres and every turret type the team builds */
    const bool is_ecosphere_cover = AiEconomy_Get(m_team, AI_ECONOMY_ECOSPHERE_COVER) != 0;
    const bool is_hold_rich = TaskManageBuildings_IsRichTurretsOn(m_team);
    const bool is_rich_mine_turret =
        is_hold_rich &&
        (unit_type == GUNTURRT || unit_type == ANTIMSSL ||
         (unit_type == ANTIAIR &&
          AiPlayer_Teams[m_team].GetEnemyModel().GetAllEnemies().ClassShare(AI_ENEMY_CLASS_AIR) >= 0.15f));
    const bool is_any_cover = is_mine_cover || is_ecosphere_cover || is_rich_mine_turret;
    const Point target_location = AiPlayer_Teams[m_team].GetTargetLocation();
    const int32_t map_w = ResourceManager_MapSize.x;
    const int32_t map_h = ResourceManager_MapSize.y;
    const auto is_land_passable = [](int32_t x, int32_t y) {
        return Access_GetModifiedSurfaceType(x, y) == SURFACE_TYPE_LAND;
    };

    /* the chain orders the towers next to its radars itself */
    const bool is_chain = TaskTowerChain_GetMode(m_team) != TOWERCHAIN_MODE_OFF;

    AILOG(log, "Mark defense sites.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if (((*it).flags & BUILDING) ||
            ((*it).GetUnitType() == RADAR && !(is_chain && TaskTowerChain_IsChainTower(*it)))) {
            Rect bounds;
            Point site;
            int32_t accessmap_value;

            (*it).GetBounds(&bounds);

            FillMap(construction_map, bounds.ulx - 2, bounds.uly - 2, bounds.lrx + 2, bounds.lry + 2, 0x01);
            FillMap(construction_map, bounds.ulx - 1, bounds.uly - 1, bounds.lrx + 1, bounds.lry + 1, 0x00);

            bounds.ulx = std::max(bounds.ulx - 2, 0);
            bounds.uly = std::max(bounds.uly - 2, 0);
            bounds.lrx = std::min(bounds.lrx + 2, static_cast<int32_t>(ResourceManager_MapSize.x));
            bounds.lry = std::min(bounds.lry + 2, static_cast<int32_t>(ResourceManager_MapSize.y));

            accessmap_value = ((*it).GetUnitType() == RADAR) ? value + 1 : value;

            if (((is_mine_cover || is_rich_mine_turret) && (*it).GetUnitType() == MININGST) ||
                (is_ecosphere_cover && (*it).GetUnitType() == GREENHSE)) {
                accessmap_value = value + 1;
            }

            for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
                for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                    /* with mine or eco-sphere cover a neighbour of a mine or eco-sphere keeps the higher value, the
                     * original order otherwise
                     */
                    access_map(site.x, site.y) =
                        is_any_cover ? std::max<int32_t>(access_map(site.x, site.y), accessmap_value) : accessmap_value;
                }
            }

            if (is_rich_mine_turret && (*it).GetUnitType() == MININGST && GameManager_TurnCounter >= 30) {
                const int32_t anchor_x = (*it).grid_x;
                const int32_t anchor_y = (*it).grid_y;
                const int32_t scan_ulx = std::max(1, anchor_x - 7);
                const int32_t scan_uly = std::max(1, anchor_y - 7);
                const int32_t scan_lrx = std::min(map_w - 1, anchor_x + 8);
                const int32_t scan_lry = std::min(map_h - 1, anchor_y + 8);

                for (int32_t cx = scan_ulx; cx < scan_lrx; ++cx) {
                    for (int32_t cy = scan_uly; cy < scan_lry; ++cy) {
                        const int32_t cheb = std::max(std::abs(cx - anchor_x), std::abs(cy - anchor_y));
                        if (cheb < 3) {
                            continue;
                        }

                        if (construction_map[cx][cy] == AREA_FREE && is_land_passable(cx, cy) &&
                            AiChokepoint_IsForwardFacing(cx, cy, anchor_x, anchor_y, target_location.x,
                                                         target_location.y) &&
                            AiChokepoint_ScoreCell(cx, cy, target_location.x, target_location.y, map_w, map_h,
                                                   is_land_passable) >= 2) {
                            construction_map[cx][cy] = 0x00;
                            access_map(cx, cy) = std::max<int32_t>(access_map(cx, cy), value + 1);
                        }
                    }
                }
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((it->Get()) != task && (*it).IsActivelyBuilding()) {
            if ((ResourceManager_GetUnit((*it).GetUnitType()).GetFlags() & BUILDING) ||
                ((*it).GetUnitType() == RADAR && !TaskManageBuildings_IsChainOrder(*it))) {
                Rect bounds;
                Point site;
                int32_t accessmap_value;

                (*it).GetBounds(&bounds);

                FillMap(construction_map, bounds.ulx - 1, bounds.uly - 1, bounds.lrx + 1, bounds.lry + 1, 0x00);

                bounds.ulx = std::max(bounds.ulx - 1, 0);
                bounds.uly = std::max(bounds.uly - 1, 0);
                bounds.lrx = std::min(bounds.lrx + 1, static_cast<int32_t>(ResourceManager_MapSize.x));
                bounds.lry = std::min(bounds.lry + 1, static_cast<int32_t>(ResourceManager_MapSize.y));

                accessmap_value = ((*it).GetUnitType() == RADAR) ? value + 1 : value;

                for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
                    for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                        access_map(site.x, site.y) = accessmap_value;
                    }
                }
            }
        }
    }
}

void TaskManageBuildings::ClearDefenseSites(AccessMap& access_map, ResourceID unit_type, TaskCreateBuilding* task,
                                            uint16_t task_priority) {
    Point position;

    AILOG(log, "Clear defended sites for {}.", AiLog_GetUnitName(unit_type));

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == unit_type) {
            int32_t unit_range = (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE);

            position.x = (*it).grid_x;
            position.y = (*it).grid_y;

            ZoneWalker walker(position, unit_range);

            do {
                uint8_t& cell = access_map(walker.GetGridX(), walker.GetGridY());
                if (cell > 0) {
                    --cell;
                }
            } while (walker.FindNext());
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == unit_type && (it->Get()) != task && (*it).ComparePriority(task_priority) <= 0) {
            int32_t unit_range =
                UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues(unit_type)->GetAttribute(ATTRIB_RANGE);

            position = (*it).DeterminePosition();

            ZoneWalker walker(position, unit_range);

            do {
                uint8_t& cell = access_map(walker.GetGridX(), walker.GetGridY());
                if (cell > 0) {
                    --cell;
                }
            } while (walker.FindNext());
        }
    }
}

bool TaskManageBuildings::IsSiteWithinRadarRange(Point site, int32_t unit_range, TaskCreateBuilding* task) {
    Point position;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == RADAR) {
            int32_t distance = (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN) - unit_range;

            position.x = site.x - (*it).grid_x;
            position.y = site.y - (*it).grid_y;

            if (position.x * position.x + position.y * position.y <= distance * distance) {
                return true;
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == RADAR && (it->Get()) != task) {
            int32_t distance =
                UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues(RADAR)->GetAttribute(ATTRIB_SCAN) -
                unit_range;

            position = (*it).DeterminePosition();

            position -= site;

            if (position.x * position.x + position.y * position.y <= distance * distance) {
                return true;
            }
        }
    }

    return false;
}

void TaskManageBuildings::UpdateAccessMap(AccessMap& access_map, TaskCreateBuilding* task) {
    int32_t unit_scan =
        UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues(RADAR)->GetAttribute(ATTRIB_SCAN);

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == RADAR) {
            ZoneWalker walker(Point((*it).grid_x, (*it).grid_y), (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN) / 2);

            do {
                access_map(walker.GetGridX(), walker.GetGridY()) = 0;

            } while (walker.FindNext());
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == RADAR && (it->Get()) != task) {
            ZoneWalker walker((*it).DeterminePosition(), unit_scan / 2);

            do {
                access_map(walker.GetGridX(), walker.GetGridY()) = 0;

            } while (walker.FindNext());
        }
    }
}

/* Radar cover: the buildings that want to be inside the scan of a radar. Turrets and other units with an attack have
 * the radar rule of the original game, connectors, roads, bridges and platforms do not count, a radar sees itself.
 */
static bool TaskManageBuildings_IsRadarCoverType(ResourceID unit_type) {
    return unit_type != RADAR && unit_type != CNCT_4W && unit_type != ROAD && unit_type != WTRPLTFM &&
           unit_type != BRIDGE && unit_type != BLOCK;
}

bool TaskManageBuildings::EvaluateNeedForRadar(AccessMap& access_map, TaskCreateBuilding* task) {
    int32_t unit_scan =
        UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues(RADAR)->GetAttribute(ATTRIB_SCAN);
    bool is_radar_needed = false;
    bool result;
    /* the chain orders its own radars */
    const bool is_chain = TaskTowerChain_GetMode(m_team) != TOWERCHAIN_MODE_OFF;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0 && !(is_chain && TaskTowerChain_IsChainTower(*it))) {
            Point position((*it).grid_x, (*it).grid_y);

            if (!IsSiteWithinRadarRange(position, (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE), task)) {
                ZoneWalker walker(position,
                                  std::max<int32_t>(0, unit_scan - (*it).GetBaseValues()->GetAttribute(ATTRIB_RANGE)));

                is_radar_needed = true;

                do {
                    if (!TaskManageBuildings_IsSiteValuable(*walker.GetCurrentLocation(), m_team) &&
                        Access_GetModifiedSurfaceType(walker.GetGridX(), walker.GetGridY()) != SURFACE_TYPE_AIR) {
                        ++access_map(walker.GetGridX(), walker.GetGridY());
                    }

                } while (walker.FindNext());
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).IsActivelyBuilding() && !TaskManageBuildings_IsChainOrder(*it)) {
            Point position((*it).DeterminePosition());
            SmartPointer<UnitValues> unit_values(
                UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues((*it).GetUnitType()));

            if (unit_values->GetAttribute(ATTRIB_ATTACK) > 0 &&
                !IsSiteWithinRadarRange(position, unit_values->GetAttribute(ATTRIB_RANGE), task)) {
                ZoneWalker walker(position, std::max<int32_t>(0, unit_scan - unit_values->GetAttribute(ATTRIB_RANGE)));

                is_radar_needed = true;

                do {
                    if (!TaskManageBuildings_IsSiteValuable(*walker.GetCurrentLocation(), m_team) &&
                        Access_GetModifiedSurfaceType(walker.GetGridX(), walker.GetGridY()) != SURFACE_TYPE_AIR) {
                        ++access_map(walker.GetGridX(), walker.GetGridY());
                    }

                } while (walker.FindNext());
            }
        }
    }

    if (AiEconomy_Get(m_team, AI_ECONOMY_RADAR_COVER)) {
        /* every other building, built or actively built, inside the scan of a radar, weighted like the turrets */
        const auto mark_uncovered = [&](Point position) {
            if (!IsSiteWithinRadarRange(position, 0, task)) {
                ZoneWalker walker(position, unit_scan);

                is_radar_needed = true;

                do {
                    if (!TaskManageBuildings_IsSiteValuable(*walker.GetCurrentLocation(), m_team) &&
                        Access_GetModifiedSurfaceType(walker.GetGridX(), walker.GetGridY()) != SURFACE_TYPE_AIR) {
                        ++access_map(walker.GetGridX(), walker.GetGridY());
                    }

                } while (walker.FindNext());
            }
        };

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if (((*it).flags & BUILDING) && TaskManageBuildings_IsRadarCoverType((*it).GetUnitType()) &&
                (*it).GetBaseValues()->GetAttribute(ATTRIB_ATTACK) <= 0) {
                mark_uncovered(Point((*it).grid_x, (*it).grid_y));
            }
        }

        for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
            const ResourceID unit_type = (*it).GetUnitType();

            if ((*it).IsActivelyBuilding() && (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) &&
                TaskManageBuildings_IsRadarCoverType(unit_type) &&
                UnitsManager_TeamInfo[m_team].team_units->GetCurrentUnitValues(unit_type)->GetAttribute(
                    ATTRIB_ATTACK) <= 0) {
                mark_uncovered((*it).DeterminePosition());
            }
        }
    }

    if (is_radar_needed) {
        ClearAreasNearBuildings(access_map, 2, task);
        EvaluateDangers(access_map);
        UpdateAccessMap(access_map, task);

        result = true;

    } else {
        result = false;
    }

    return result;
}

bool TaskManageBuildings::MarkBuildings(AccessMap& access_map, Point& site) {
    ResourceID best_unit_type = INVALID_ID;
    int32_t best_complex_size = 0;

    AILOG(log, "Mark Buildings.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() != WTRPLTFM && (*it).GetUnitType() != BRIDGE && (*it).GetUnitType() != CNCT_4W) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            if ((*it).GetUnitType() == MININGST) {
                if (best_unit_type != MININGST) {
                    best_unit_type = INVALID_ID;

                } else {
                    const int32_t complex_size = (*it).GetComplex() ? (*it).GetComplex()->GetBuildings() : 0;

                    if (best_complex_size < complex_size) {
                        best_complex_size = complex_size;
                        best_unit_type = INVALID_ID;
                    }
                }
            }

            if (best_unit_type == INVALID_ID) {
                best_unit_type = (*it).GetUnitType();
                site.x = bounds.ulx;
                site.y = bounds.uly;
            }

            for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                    access_map(x, y) = MARKER_BUILT_SQUARE;
                }
            }
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        ResourceID unit_type = (*it).GetUnitType();

        if (unit_type != WTRPLTFM && unit_type != BRIDGE && unit_type != CNCT_4W && (*it).IsActivelyBuilding()) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            if (unit_type == MININGST && best_unit_type != MININGST) {
                best_unit_type = INVALID_ID;
            }

            if (best_unit_type == INVALID_ID) {
                best_unit_type = unit_type;
                site.x = bounds.ulx;
                site.y = bounds.uly;
            }

            for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
                for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
                    access_map(x, y) = MARKER_CONSTRUCTION_SQUARE;
                }
            }
        }
    }

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == CNCT_4W) {
            access_map((*it).grid_x, (*it).grid_y) = MARKER_BUILT_SQUARE;
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == CNCT_4W) {
            Rect bounds;

            (*it).GetBounds(&bounds);

            access_map(bounds.ulx, bounds.uly) = MARKER_BUILT_SQUARE;
        }
    }

    return best_unit_type != INVALID_ID;
}

void TaskManageBuildings::MarkConnections(AccessMap& access_map, Point site, int32_t value) {
    Point site2;
    Point site3;
    bool flag1;
    bool flag2;
    bool flag3;
    bool flag4;

    do {
        AILOG(log, "Mark Connections from {} at [{},{}].", TaskManageBuildings_ConnectionStrings[value], site.x + 1,
              site.y + 1);

        while (site.x > 0 &&
               (access_map(site.x, site.y) == value || access_map(site.x, site.y) == MARKER_BUILT_SQUARE)) {
            --site.x;
        }

        ++site.x;

        if (site.x >= ResourceManager_MapSize.x ||
            (access_map(site.x, site.y) != value && access_map(site.x, site.y) != MARKER_BUILT_SQUARE)) {
            return;
        }

        flag1 = false;
        flag2 = false;
        flag3 = false;
        flag4 = false;

        while (site.x < ResourceManager_MapSize.x &&
               (access_map(site.x, site.y) == value || access_map(site.x, site.y) == MARKER_BUILT_SQUARE)) {
            if (value == MARKER_BUILT_SQUARE) {
                access_map(site.x, site.y) = MARKER_CONNECTED_SQUARE;

            } else {
                access_map(site.x, site.y) = MARKER_CONNECTED_CONSTRUCTION;
            }

            if (site.y > 0 &&
                (access_map(site.x, site.y - 1) == value || access_map(site.x, site.y - 1) == MARKER_BUILT_SQUARE)) {
                if (flag2) {
                    MarkConnections(access_map, site2, value);

                    flag2 = false;
                    flag1 = false;
                }

                if (!flag1) {
                    site2.x = site.x;
                    site2.y = site.y - 1;

                    flag1 = true;
                }

            } else {
                if (flag1) {
                    flag2 = true;
                }
            }

            if (site.y < ResourceManager_MapSize.y - 1 &&
                (access_map(site.x, site.y + 1) == value || access_map(site.x, site.y + 1) == MARKER_BUILT_SQUARE)) {
                if (flag4) {
                    MarkConnections(access_map, site3, value);

                    flag4 = false;
                    flag3 = false;
                }

                if (!flag3) {
                    site3.x = site.x;
                    site3.y = site.y + 1;

                    flag3 = true;
                }

            } else {
                if (flag3) {
                    flag4 = true;
                }
            }

            ++site.x;
        }

        if (flag1) {
            if (flag3) {
                MarkConnections(access_map, site2, value);

            } else {
                flag3 = true;
                site3 = site2;
            }
        }

        site = site3;

    } while (flag3);
}

void TaskManageBuildings::UpdateConnectors(AccessMap& access_map, int32_t ulx, int32_t uly, int32_t lrx, int32_t lry) {
    for (int32_t x = ulx; x < lrx; ++x) {
        for (int32_t y = uly; y < lry; ++y) {
            access_map(x, y) = MARKER_BUILT_SQUARE;
        }
    }

    MakeConnectors(ulx, uly, lrx, lry, this);
}

int32_t TaskManageBuildings::GetConnectionDistance(AccessMap& access_map, Point& site1, Point site2, uint16_t team_,
                                                   int32_t value) {
    Point site3;
    Point site4;
    Rect bounds;

    rect_init(&bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    do {
        site1 += site2;

        if (!Access_IsInsideBounds(&bounds, &site1)) {
            return 1000;
        }

    } while (access_map(site1.x, site1.y) == value || access_map(site1.x, site1.y) == MARKER_BUILT_SQUARE);

    site3 = site1;

    for (;;) {
        if (access_map(site3.x, site3.y) > MARKER_EMPTY_SQUARE || TaskManageBuildings_IsSiteValuable(site3, team_) ||
            Access_GetModifiedSurfaceType(site3.x, site3.y) == SURFACE_TYPE_AIR) {
            if (access_map(site3.x, site3.y) == MARKER_CONNECTED_SQUARE) {
                return Access_GetApproximateDistance(site3, site1);

            } else if (access_map(site3.x, site3.y) == MARKER_CONNECTED_CONSTRUCTION &&
                       value == MARKER_CONSTRUCTION_SQUARE) {
                return Access_GetApproximateDistance(site3, site1);

            } else {
                return 1000;
            }
        }

        site3 += site2;

        if (!Access_IsInsideBounds(&bounds, &site3)) {
            return 1000;
        }

        site4.x = site3.x + labs(site2.y);
        site4.y = site3.y + labs(site2.x);

        if (Access_IsInsideBounds(&bounds, &site4) &&
            (access_map(site4.x, site4.y) == MARKER_CONNECTED_SQUARE ||
             (access_map(site4.x, site4.y) == MARKER_CONNECTED_CONSTRUCTION && value == MARKER_CONSTRUCTION_SQUARE))) {
            return Access_GetApproximateDistance(site3, site1) + 2;
        }

        site4.x = site3.x - labs(site2.y);
        site4.y = site3.y - labs(site2.x);

        if (Access_IsInsideBounds(&bounds, &site4) &&
            (access_map(site4.x, site4.y) == MARKER_CONNECTED_SQUARE ||
             (access_map(site4.x, site4.y) == MARKER_CONNECTED_CONSTRUCTION && value == MARKER_CONSTRUCTION_SQUARE))) {
            return Access_GetApproximateDistance(site3, site1) + 2;
        }
    }
}

bool TaskManageBuildings::ConnectBuilding(AccessMap& access_map, Point site, int32_t value) {
    Point site1;
    Point site2;
    Point site3;
    Point site4;
    int32_t distance1;
    int32_t distance2;
    int32_t distance3;
    int32_t distance4;
    int32_t minimum_distance;
    bool is_site_found;
    bool result = false;

    AILOG(log, "Connect {} at [{},{}]", TaskManageBuildings_ConnectionStrings[value], site.x + 1, site.y + 1);

    do {
        site1 = site;
        distance1 = GetConnectionDistance(access_map, site1, Point(-1, 0), m_team, value);

        site2 = site;
        distance2 = GetConnectionDistance(access_map, site2, Point(1, 0), m_team, value);

        site3 = site;
        distance3 = GetConnectionDistance(access_map, site3, Point(0, -1), m_team, value);

        site4 = site;
        distance4 = GetConnectionDistance(access_map, site4, Point(0, 1), m_team, value);

        minimum_distance = ResourceManager_MapSize.x;

        if (minimum_distance > distance1) {
            minimum_distance = distance1;
        }

        if (minimum_distance > distance2) {
            minimum_distance = distance2;
        }

        if (minimum_distance > distance3) {
            minimum_distance = distance3;
        }

        if (minimum_distance > distance4) {
            minimum_distance = distance4;
        }

        is_site_found = false;

        if (minimum_distance == 0) {
            MarkConnections(access_map, site, 2);

        } else {
            if (minimum_distance == distance1) {
                site = site1;
                is_site_found = true;

            } else if (minimum_distance == distance2) {
                site = site2;
                is_site_found = true;

            } else if (minimum_distance == distance3) {
                site = site3;
                is_site_found = true;

            } else if (minimum_distance == distance4) {
                site = site4;
                is_site_found = true;
            }

            if (is_site_found) {
                UpdateConnectors(access_map, site.x, site.y, site.x + 1, site.y + 1);

                result = true;
            }
        }

    } while (is_site_found);

    return result;
}

bool TaskManageBuildings::ReconnectBuilding(AccessMap& access_map, Rect* bounds, int32_t value) {
    Point site;
    Rect map_bounds;

    if (value == MARKER_CONSTRUCTION_SQUARE) {
        if (access_map(bounds->ulx, bounds->uly) != MARKER_CONSTRUCTION_SQUARE) {
            return false;
        }

    } else if (access_map(bounds->ulx, bounds->uly) == MARKER_CONNECTED_SQUARE) {
        return false;
    }

    for (site.x = bounds->ulx; site.x < bounds->lrx; ++site.x) {
        for (site.y = bounds->uly; site.y < bounds->lry; ++site.y) {
            if (ConnectBuilding(access_map, site, value)) {
                return true;
            }
        }
    }

    /* the squares next to a building on the map edge lie partly outside the map */
    rect_init(&map_bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    for (site.x = bounds->ulx; site.x < bounds->lrx; ++site.x) {
        site.y = bounds->uly - 1;

        if (Access_IsInsideBounds(&map_bounds, &site) && access_map(site.x, site.y) == MARKER_EMPTY_SQUARE) {
            if (ConnectBuilding(access_map, site, value)) {
                UpdateConnectors(access_map, site.x, site.y, site.x + 1, site.y + 1);

                return true;
            }
        }

        site.y = bounds->lry;

        if (Access_IsInsideBounds(&map_bounds, &site) && access_map(site.x, site.y) == MARKER_EMPTY_SQUARE) {
            if (ConnectBuilding(access_map, site, value)) {
                UpdateConnectors(access_map, site.x, site.y, site.x + 1, site.y + 1);

                return true;
            }
        }
    }

    for (site.y = bounds->uly; site.y < bounds->lry; ++site.y) {
        site.x = bounds->ulx - 1;

        if (Access_IsInsideBounds(&map_bounds, &site) && access_map(site.x, site.y) == MARKER_EMPTY_SQUARE) {
            if (ConnectBuilding(access_map, site, value)) {
                UpdateConnectors(access_map, site.x, site.y, site.x + 1, site.y + 1);

                return true;
            }
        }

        site.x = bounds->lrx;

        if (Access_IsInsideBounds(&map_bounds, &site) && access_map(site.x, site.y) == MARKER_EMPTY_SQUARE) {
            if (ConnectBuilding(access_map, site, value)) {
                UpdateConnectors(access_map, site.x, site.y, site.x + 1, site.y + 1);

                return true;
            }
        }
    }

    return false;
}

bool TaskManageBuildings::FindMarkedSite(AccessMap& access_map, Rect* bounds) {
    Rect limits;
    Point site;

    limits.ulx = std::max(0, bounds->ulx - 1);
    limits.uly = std::max(0, bounds->uly - 1);
    limits.lrx = std::min(ResourceManager_MapSize.x - 1, bounds->lrx + 1);
    limits.lry = std::min(ResourceManager_MapSize.y - 1, bounds->lry + 1);

    for (site.x = limits.ulx; site.x < limits.lrx; ++site.x) {
        for (site.y = bounds->uly; site.y < bounds->lry; ++site.y) {
            if (access_map(site.x, site.y) == MARKER_CONNECTED_SQUARE) {
                return true;
            }
        }
    }

    for (site.x = bounds->ulx; site.x < bounds->lrx; ++site.x) {
        for (site.y = limits.uly; site.y < limits.lry; ++site.y) {
            if (access_map(site.x, site.y) == MARKER_CONNECTED_SQUARE) {
                return true;
            }
        }
    }

    return false;
}

std::string TaskManageBuildings::WriteStatusLog() const { return "Manage buildings."; }

uint8_t TaskManageBuildings::GetType() const { return TaskType_TaskManageBuildings; }

bool TaskManageBuildings::IsNeeded() { return true; }

void TaskManageBuildings::AddUnit(UnitInfo& unit) {
    AILOG(log, "Task Manage Buildings: Add {}.", ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data());

    if (unit.flags & STATIONARY) {
        units.PushBack(unit);

        if (unit.GetOrder() == ORDER_BUILD || unit.GetOrder() == ORDER_HALT_BUILDING) {
            SmartPointer<TaskCreateUnit> create_unit_task(new (std::nothrow) TaskCreateUnit(&unit, this));

            TaskManager.AppendTask(*create_unit_task);
        }

    } else {
        SmartPointer<TaskCreateBuilding> create_building_task(new (std::nothrow) TaskCreateBuilding(&unit, this));

        tasks.PushBack(*create_building_task);

        TaskManager.AppendTask(*create_building_task);
    }
}

/* Artillery: the assistant is added when the value is on and the turret can be built, at the difficulty of the gun
 * turret, at the creation of the manager and at the start of every turn after it (a value changed in the dialog takes
 * effect on the next turn). The assistant orders nothing while the value is off.
 */
void TaskManageBuildings::AddArtilleryAssistant() {
    if (!has_artillery_assistant && AiEconomy_Get(m_team, AI_ECONOMY_ARTILLERY) &&
        AiDifficulty_GetLevel(m_team) >= OPPONENT_TYPE_APPRENTICE && Builder_IsBuildable(m_team, ARTYTRRT)) {
        SmartPointer<TaskDefenseAssistant> task(new (std::nothrow) TaskDefenseAssistant(this, ARTYTRRT));

        has_artillery_assistant = true;

        TaskManager.AppendTask(*task);
    }
}

/* The Creeper pushes a chain of towers toward its enemies, also when the strategy is chosen in a running game; the chain
 * rests while the team plays another one.
 */
void TaskManageBuildings::AddTowerChain() {
    if (!has_tower_chain && TaskTowerChain_GetMode(m_team) != TOWERCHAIN_MODE_OFF) {
        SmartPointer<TaskTowerChain> task(new (std::nothrow) TaskTowerChain(this));

        has_tower_chain = true;

        TaskManager.AppendTask(*task);
    }
}

void TaskManageBuildings::Init() {
    /* a fortress builds all three kinds of turrets at every difficulty, the others only gun turrets below Average */
    const bool is_fortress = AiPlayer_Teams[m_team].GetStrategy() == AI_STRATEGY_FORTRESS;
    const int32_t opponent = AiDifficulty_GetLevel(m_team);

    if (opponent >= OPPONENT_TYPE_AVERAGE || (is_fortress && opponent >= OPPONENT_TYPE_APPRENTICE)) {
        if (Builder_IsBuildable(m_team, ANTIAIR)) {
            SmartPointer<TaskDefenseAssistant> task(new (std::nothrow) TaskDefenseAssistant(this, ANTIAIR));

            TaskManager.AppendTask(*task);
        }
    }

    if (opponent >= OPPONENT_TYPE_APPRENTICE) {
        if (Builder_IsBuildable(m_team, GUNTURRT)) {
            SmartPointer<TaskDefenseAssistant> task(new (std::nothrow) TaskDefenseAssistant(this, GUNTURRT));

            TaskManager.AppendTask(*task);
        }

        AddArtilleryAssistant();
    }

    if (opponent >= OPPONENT_TYPE_AVERAGE || (is_fortress && opponent >= OPPONENT_TYPE_APPRENTICE)) {
        if (Builder_IsBuildable(m_team, ANTIMSSL)) {
            SmartPointer<TaskDefenseAssistant> task(new (std::nothrow) TaskDefenseAssistant(this, ANTIMSSL));

            TaskManager.AppendTask(*task);
        }
    }

    {
        SmartPointer<TaskRadarAssistant> task(new (std::nothrow) TaskRadarAssistant(this));

        TaskManager.AppendTask(*task);
    }

    {
        SmartPointer<TaskPowerAssistant> task(new (std::nothrow) TaskPowerAssistant(this));

        TaskManager.AppendTask(*task);
    }

    if (Builder_IsBuildable(m_team, HABITAT)) {
        SmartPointer<TaskHabitatAssistant> task(new (std::nothrow) TaskHabitatAssistant(this));

        TaskManager.AppendTask(*task);
    }

    {
        SmartPointer<TaskConnectionAssistant> task(new (std::nothrow) TaskConnectionAssistant(this));

        TaskManager.AppendTask(*task);
    }

    AddTowerChain();
}

void TaskManageBuildings::BeginTurn() {
    AILOG(log, "Manage buildings: begin turn.");

    MouseEvent::ProcessInput();
    AddArtilleryAssistant();
    AddTowerChain();
    CheckNeeds();

    if (!IsScheduledForTurnEnd()) {
        TaskManager.AppendReminder(new (std::nothrow) class RemindTurnEnd(*this));
    }
}

void TaskManageBuildings::ChildComplete(Task* task) {
    if (task->GetType() == TaskType_TaskCreateBuilding) {
        AILOG(log, "Manage Buildings: Remove project {}", task->WriteStatusLog());

        tasks.Remove(*dynamic_cast<TaskCreateBuilding*>(task));
    }
}

void TaskManageBuildings::EndTurn() {
    Cargo cargo;
    Cargo capacity;

    int32_t raw_mining_max = 0;
    int32_t fuel_mining_max = 0;
    int32_t gold_mining_max = 0;

    AILOG(log, "Manage buildings: end turn.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == MININGST) {
            raw_mining_max += (*it).raw_mining_max;
            fuel_mining_max += (*it).fuel_mining_max;
            gold_mining_max += (*it).gold_mining_max;
        }

        switch (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType()) {
            case Unit::CargoType::CARGO_TYPE_RAW: {
                cargo.raw += (*it).storage;
                capacity.raw += (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
            } break;

            case Unit::CargoType::CARGO_TYPE_FUEL: {
                cargo.fuel += (*it).storage;
                capacity.fuel += (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
            } break;

            case Unit::CargoType::CARGO_TYPE_GOLD: {
                cargo.gold += (*it).storage;
                capacity.gold += (*it).GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
            } break;
        }
    }

    const auto team_units = UnitsManager_TeamInfo[m_team].team_units;
    const auto adump_capacity = team_units->GetBaseUnitValues(ADUMP)->GetAttribute(ATTRIB_STORAGE);

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == MININGST && (*it).IsActivelyBuilding()) {
            Rect bounds;
            int16_t raw;
            int16_t fuel;
            int16_t gold;

            (*it).GetBounds(&bounds);

            Survey_GetTotalResourcesInArea(bounds.ulx, bounds.uly, 1, &raw, &gold, &fuel, false, m_team);

            raw_mining_max += raw;
            fuel_mining_max += fuel;
            gold_mining_max += gold;

            // do not count the mediocre storage capacity of planned mining stations under a given capacity threshold
            if (capacity.raw < 2 * adump_capacity) {
                continue;
            }
        }

        switch (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType()) {
            case Unit::CargoType::CARGO_TYPE_RAW: {
                capacity.raw += team_units->GetCurrentUnitValues((*it).GetUnitType())->GetAttribute(ATTRIB_STORAGE);
            } break;

            case Unit::CargoType::CARGO_TYPE_FUEL: {
                capacity.fuel += team_units->GetCurrentUnitValues((*it).GetUnitType())->GetAttribute(ATTRIB_STORAGE);
            } break;

            case Unit::CargoType::CARGO_TYPE_GOLD: {
                capacity.gold += team_units->GetCurrentUnitValues((*it).GetUnitType())->GetAttribute(ATTRIB_STORAGE);
            } break;
        }
    }

    const int32_t storage_limit = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_STORAGE_CAP, 500);

    if (raw_mining_max > 0 && ((cargo.raw >= (capacity.raw * 3) / 4) || (capacity.raw < 2 * adump_capacity)) &&
        capacity.raw < storage_limit) {
        CreateBuilding(ADUMP, this, TASK_PRIORITY_BUILDING_DUMP);
    }

    if (fuel_mining_max > 0 && (cargo.fuel >= (capacity.fuel * 3) / 4) && capacity.fuel < storage_limit) {
        CreateBuilding(FDUMP, this, TASK_PRIORITY_BUILDING_DUMP);
    }

    if (gold_mining_max > 0 && (cargo.gold >= (capacity.gold * 3) / 4) && capacity.gold < storage_limit &&
        Builder_IsBuildable(m_team, GOLDSM) &&
        !(capacity.gold > 0 && TaskManageBuildings_GetRefineryMines(m_team) != 0 &&
          PlanRefineries())) {
        CreateBuilding(GOLDSM, this, TASK_PRIORITY_BUILDING_DUMP);
    }

    LogEconomy(raw_mining_max, fuel_mining_max, gold_mining_max);
}

void TaskManageBuildings::RemoveSelf() {
    units.Clear();
    tasks.Clear();

    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskManageBuildings::RemoveUnit(UnitInfo& unit) { units.Remove(unit); }

void TaskManageBuildings::EventUnitDestroyed(UnitInfo& unit) { units.Remove(unit); }

bool TaskManageBuildings::IsAffectedByDestruction(UnitInfo& unit) const { return units.Find(unit) != units.End(); }

/* A team that waits with its factories for mines still needs a light vehicle plant once it has no surveyor left, and
 * a heavy vehicle plant once it has no constructor left, or it could never get more mines.
 */
bool TaskManageBuildings::IsFactoryNeededForMines(ResourceID unit_type) {
    ResourceID needed_unit;

    if (unit_type == LIGHTPLT) {
        needed_unit = SURVEYOR;

    } else if (unit_type == LANDPLT) {
        needed_unit = CONSTRCT;

    } else {
        return false;
    }

    if (GetUnitCount(unit_type, 0x00) > 0) {
        return false;
    }

    /* the first light vehicle plant is always allowed: it makes surveyors and scouts, the heavy plant waits */
    if (unit_type == LIGHTPLT) {
        return true;
    }

    int32_t needed_units{0};

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == needed_unit) {
            ++needed_units;
        }
    }

    /* the heavy plant also comes when more mines wait than there are constructors to build them */
    return needed_units == 0 || (needed_unit == CONSTRCT && TaskManager_GetWaitingMineCount(m_team) > needed_units);
}

bool TaskManageBuildings::CreateBuilding(ResourceID unit_type, Task* task, uint16_t task_priority) {
    Point site;
    bool result;

    AILOG(log, "Manager: Create {}", AiLog_GetUnitName(unit_type));

    create_failure = "";

    const int32_t first_factory = AiEconomy_Get(m_team, AI_ECONOMY_FIRST_FACTORY);

    if (first_factory > 0 && GetMineCount(false) < first_factory &&
        (unit_type == LIGHTPLT || unit_type == LANDPLT || unit_type == AIRPLT || unit_type == SHIPYARD ||
         unit_type == TRAINHAL) &&
        !IsFactoryNeededForMines(unit_type)) {
        AILOG_LOG(log, "Not before {} mines.", first_factory);

        create_failure = "too few mines for a factory";

        if (unit_type == LANDPLT) {
            heavy_plant_status = create_failure;
        }

        return false;
    }

    if (IsMinesFirst(false) && Opening_IsDelayed(unit_type, GetUnitCount(LIGHTPLT, 0))) {
        AILOG_LOG(log, "Constructors are kept for mines.");

        create_failure = "constructors are kept for mines";

        if (unit_type == LANDPLT) {
            heavy_plant_status = create_failure;
        }

        return false;
    }

    if (Builder_IsBuildable(m_team, unit_type)) {
        if (Task_EstimateTurnsTillMissionEnd(m_team) >=
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], unit_type)->GetAttribute(ATTRIB_TURNS)) {
            uint32_t unit_counters[UNIT_END];

            memset(&unit_counters, 0, sizeof(unit_counters));

            /* with builders kept per mine, mines that wait for a constructor do not fill the queue of the others */
            const bool is_mine_queue = AiEconomy_Get(m_team, AI_ECONOMY_BUILDERS) > 0;

            for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
                if (is_mine_queue && (*it).GetUnitType() == MININGST && !(*it).IsActivelyBuilding()) {
                    continue;
                }

                if ((*it).ComparePriority(task_priority + TASK_PRIORITY_OFFSET_CENSUS_SLACK) <= 0) {
                    ++unit_counters[(*it).GetUnitType()];
                }
            }

            const auto builder_type = Builder_GetBuilderType(m_team, unit_type);
            int64_t builder_count = 0;
            int64_t unit_count = 0;

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).team == m_team && (*it).GetUnitType() == builder_type) {
                    ++builder_count;
                }
            }

            for (const auto unit : Builder_GetBuildableUnits(m_team, builder_type)) {
                unit_count += unit_counters[unit];
            }

            /* with builders kept per mine, a mine for the minimum waits for a builder instead of being dropped */
            const bool is_queued_mine =
                unit_type == MININGST &&
                ((mining_for_minimum && AiEconomy_Get(m_team, AI_ECONOMY_BUILDERS) > 0) ||
                 (mining_for_expansion && Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_EXPAND_QUEUE, 0) != 0));

            /* hypothesis switch (autoplay only): the heavy plant for constructors skips the jobs-per-builder test */
            const bool is_plant_first = unit_type == LANDPLT &&
                                        Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_HEAVY_PLANT, 0) != 0 &&
                                        IsFactoryNeededForMines(unit_type);

            /* the race for victory points: the mines that wait for a constructor do not keep these eco-spheres out */
            const bool is_race = unit_type == GREENHSE && task_priority == TASK_PRIORITY_BUILDING_GREENHOUSE_RACE;

            if (builder_count * 2 + 1 > unit_count || is_queued_mine || is_plant_first || is_race) {
                bool is_site_found;

                if (unit_type == RADAR) {
                    is_site_found = FindSiteForRadar(nullptr, site);

                } else if (unit_type == GUNTURRT || unit_type == ANTIMSSL || unit_type == ARTYTRRT ||
                           unit_type == ANTIAIR) {
                    is_site_found = FindDefenseSite(unit_type, nullptr, site, 5, task_priority);

                } else {
                    is_site_found = FindSite(unit_type, nullptr, site, task_priority);
                }

                if (is_site_found) {
                    SmartPointer<TaskCreateBuilding> create_building_task(
                        new (std::nothrow) TaskCreateBuilding(task, task_priority, unit_type, site, this));

                    AddCreateOrder(&*create_building_task);

                    result = true;

                } else {
                    AILOG_LOG(log, "No site found.");

                    create_failure = "no known site";

                    result = false;
                }

            } else {
                create_failure = "every constructor has enough jobs";

                result = false;
            }

        } else {
            AILOG_LOG(log, "Not enough time.");

            create_failure = "too close to the end of the game";

            result = false;
        }

    } else {
        AILOG_LOG(log, "Illegal type.");

        create_failure = "cannot be built";

        result = false;
    }

    if (unit_type == LANDPLT) {
        heavy_plant_status = result ? "planned" : create_failure;
    }

    return result;
}

bool TaskManageBuildings::ReconnectBuildings() {
    bool result;

    if (units.GetCount() > 0 || tasks.GetCount() > 0) {
        const World* world = ResourceManager_GetActiveWorld();
        AccessMap access_map(world);
        Point site;

        if (MarkBuildings(access_map, site)) {
            AILOG(log, "Reconnect buildings.");

            MarkConnections(access_map, site, MARKER_BUILT_SQUARE);

            for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
                ResourceID unit_type = (*it).GetUnitType();

                if ((*it).IsActivelyBuilding() && unit_type != CNCT_4W && unit_type != WTRPLTFM &&
                    unit_type != BRIDGE) {
                    Rect bounds;

                    (*it).GetBounds(&bounds);

                    if (FindMarkedSite(access_map, &bounds)) {
                        for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
                            for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                                if (access_map(site.x, site.y) == MARKER_CONSTRUCTION_SQUARE) {
                                    MarkConnections(access_map, site, MARKER_CONSTRUCTION_SQUARE);
                                }
                            }
                        }
                    }
                }
            }

            result = false;

            for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
                if ((*it).GetUnitType() != CNCT_4W && (*it).GetUnitType() != WTRPLTFM &&
                    (*it).GetUnitType() != BRIDGE && (*it).GetUnitType() != GUNTURRT &&
                    (*it).GetUnitType() != ARTYTRRT && (*it).GetUnitType() != ANTIMSSL &&
                    (*it).GetUnitType() != ANTIAIR && (*it).GetUnitType() != RADAR) {
                    Rect bounds;

                    (*it).GetBounds(&bounds);

                    if (ReconnectBuilding(access_map, &bounds, MARKER_BUILT_SQUARE)) {
                        result = true;
                    }
                }
            }

            for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
                ResourceID unit_type = (*it).GetUnitType();

                if ((*it).IsActivelyBuilding() && unit_type != CNCT_4W && unit_type != WTRPLTFM &&
                    unit_type != BRIDGE && unit_type != GUNTURRT && unit_type != ARTYTRRT && unit_type != ANTIMSSL &&
                    unit_type != ANTIAIR && unit_type != RADAR) {
                    Rect bounds;

                    (*it).GetBounds(&bounds);

                    if (ReconnectBuilding(access_map, &bounds, MARKER_CONSTRUCTION_SQUARE)) {
                        result = true;
                    }
                }
            }

            AILOG_LOG(log, "Finished reconnecting.");

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void TaskManageBuildings::CheckWorkers() {
    int32_t total_consumption = 0;

    AILOG(log, "Task Manage Buildings: Check Workers.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        int32_t consumption_rate = Cargo_GetLifeConsumptionRate((*it).GetUnitType());

        if (consumption_rate > 0) {
            total_consumption += consumption_rate;
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).IsActivelyBuilding()) {
            int32_t consumption_rate = Cargo_GetLifeConsumptionRate((*it).GetUnitType());

            if (consumption_rate > 0) {
                total_consumption += consumption_rate;
            }
        }
    }

    {
        int32_t consumption_rate = -Cargo_GetLifeConsumptionRate(HABITAT);
        int32_t habitat_demand = (total_consumption + consumption_rate - 1) / consumption_rate;

        CreateBuildings(habitat_demand, HABITAT, TASK_PRIORITY_BUILDING_HABITAT);
    }
}

bool TaskManageBuildings::CheckPower() {
    int32_t power_consumption = 0;
    int32_t power_generation = 0;
    int32_t total_power_generation = 0;
    int32_t total_storage = 0;

    AILOG(log, "Task Manage Buildings: Check Power.");

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        int32_t power_consumption_rate = Cargo_GetPowerConsumptionRate((*it).GetUnitType());

        if (power_consumption_rate >= 0) {
            power_consumption += power_consumption_rate;

        } else {
            power_generation -= power_consumption_rate;
        }

        if (ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_AIR) {
            total_storage += (*it).storage;
        }
    }

    int32_t turns_to_build = BuildMenu_GetTurnsToBuild(POWERSTN, m_team);

    total_power_generation = power_generation;

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetUnitType() == POWGEN) {
            ++total_power_generation;
        }

        if ((*it).IsActivelyBuilding() && (*it).GetUnitType() == POWERSTN) {
            int32_t power_consumption_rate = (*it).EstimateBuildTime();

            turns_to_build = std::min(turns_to_build, power_consumption_rate);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).IsActivelyBuilding() && (*it).EstimateBuildTime() < turns_to_build) {
            int32_t power_consumption_rate = Cargo_GetPowerConsumptionRate((*it).GetUnitType());

            if (power_consumption_rate > 0) {
                power_consumption += power_consumption_rate;
            }
        }
    }

    {
        int32_t power_generation_rate1 = -Cargo_GetPowerConsumptionRate(POWERSTN);
        int32_t power_generation_rate2 = -Cargo_GetPowerConsumptionRate(POWGEN);
        int32_t fuel_consumption_rate1 = Cargo_GetFuelConsumptionRate(POWERSTN);
        int32_t fuel_consumption_rate2 = Cargo_GetFuelConsumptionRate(POWGEN);

        if (total_storage < 50) {
            int32_t power_station_demand =
                power_generation_rate1 - ((fuel_consumption_rate1 * power_generation_rate2) / fuel_consumption_rate2);

            power_station_demand = (power_consumption + power_station_demand) / power_generation_rate1;

            if (CreateBuildings(power_station_demand, POWERSTN, TASK_PRIORITY_BUILDING_POWER)) {
                return true;
            }
        }

        if (power_consumption > total_power_generation && CreateBuilding(POWGEN, this, TASK_PRIORITY_BUILDING_POWER)) {
            return true;

        } else {
            return false;
        }
    }
}

bool TaskManageBuildings::FindSiteForRadar(TaskCreateBuilding* task, Point& site) {
    const World* world = ResourceManager_GetActiveWorld();
    AccessMap access_map(world);
    bool is_found;
    bool result;

    if (EvaluateNeedForRadar(access_map, task)) {
        Point location;
        int32_t access_map_value;
        int32_t best_access_map_value{INT32_MAX};
        std::vector<Shop> shops;

        AILOG(log, "Find site for radar.");

        MouseEvent::ProcessInput();

        FindShops(shops, task);

        for (const Shop& shop : shops) {
            const Rect ring = TaskManageBuildings_GetShopRing(shop.bounds);

            for (location.x = ring.ulx; location.x < ring.lrx; ++location.x) {
                for (location.y = ring.uly; location.y < ring.lry; ++location.y) {
                    access_map(location.x, location.y) = 0;
                }
            }
        }

        is_found = false;

        for (location.x = 1; location.x < ResourceManager_MapSize.x - 1; ++location.x) {
            for (location.y = 1; location.y < ResourceManager_MapSize.y - 1; ++location.y) {
                if (access_map(location.x, location.y)) {
                    access_map_value = 255 - access_map(location.x, location.y);

                    access_map_value =
                        (access_map_value << 16) + Access_GetApproximateDistance(location, building_site);

                    if (!is_found || access_map_value < best_access_map_value) {
                        is_found = true;
                        site = location;
                        best_access_map_value = access_map_value;
                    }
                }
            }
        }

        result = is_found;

    } else {
        result = false;
    }

    return result;
}

void TaskManageBuildings::AddCreateOrder(TaskCreateBuilding* task) {
    tasks.PushBack(*task);
    TaskManager.AppendTask(*task);
}

bool TaskManageBuildings::FindDefenseSite(ResourceID unit_type, TaskCreateBuilding* task, Point& site, int32_t value,
                                          uint16_t task_priority) {
    bool result;

    AILOG(log, "Find defense site for {}.", AiLog_GetUnitName(unit_type));

    if (ResourceManager_MapSize.x > 0 && ResourceManager_MapSize.y > 0) {
        uint16_t** construction_map = CreateMap();
        bool is_site_found = false;
        Point location;
        const World* world = ResourceManager_GetActiveWorld();
        AccessMap access_map(world);
        Point target_location = AiPlayer_Teams[m_team].GetTargetLocation();
        int32_t access_map_value;
        int32_t best_access_map_value = 1;
        int32_t distance;
        int32_t minimum_distance{INT32_MAX};

        MouseEvent::ProcessInput();

        MarkDefenseSites(construction_map, access_map, task, value, unit_type);
        ClearBuildingAreas(construction_map, task);
        ClearPlannedBuildings(construction_map, task, unit_type, task_priority);

        /* turrets of other types planned in the same turn have no builder yet and do not count as committed to their
         * site, which gave them all the same square; one of them got built and the others waited there for good
         */
        for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
            const ResourceID type = (*it).GetUnitType();

            if (it->Get() != task && (type == GUNTURRT || type == ANTIMSSL || type == ARTYTRRT || type == ANTIAIR)) {
                const Point position = (*it).DeterminePosition();

                if (position.x >= 0 && position.y >= 0 && position.x < ResourceManager_MapSize.x &&
                    position.y < ResourceManager_MapSize.y) {
                    construction_map[position.x][position.y] = AREA_BUILT_IN;
                }
            }
        }
        MarkShopRings(construction_map, task);
        LimitBlockSize(construction_map, 1);

        MouseEvent::ProcessInput();

        ClearDefenseSites(access_map, unit_type, task, task_priority);

        /* a missile turret counts as gun cover in the original game, a deeper defense wants guns of its own */
        if ((unit_type == GUNTURRT || unit_type == ARTYTRRT) && value <= 1) {
            ClearDefenseSites(access_map, ANTIMSSL, task, task_priority);
        }

        const bool is_chokepoint_turret =
            TaskManageBuildings_IsRichTurretsOn(m_team) && GameManager_TurnCounter >= 30 &&
            (unit_type == GUNTURRT || unit_type == ANTIMSSL || unit_type == ARTYTRRT);
        const int32_t map_w = ResourceManager_MapSize.x;
        const int32_t map_h = ResourceManager_MapSize.y;
        const auto is_land_passable = [](int32_t x, int32_t y) {
            return Access_GetModifiedSurfaceType(x, y) == SURFACE_TYPE_LAND;
        };

        for (location.x = 1; location.x < ResourceManager_MapSize.x - 1; ++location.x) {
            for (location.y = 1; location.y < ResourceManager_MapSize.y - 1; ++location.y) {
                access_map_value = access_map(location.x, location.y);

                if (access_map_value >= 1 && construction_map[location.x][location.y] < AREA_FREE) {
                    int32_t effective_value = access_map_value;

                    if (is_chokepoint_turret &&
                        AiChokepoint_IsForwardFacing(location.x, location.y, building_site.x, building_site.y,
                                                     target_location.x, target_location.y) &&
                        AiChokepoint_ScoreCell(location.x, location.y, target_location.x, target_location.y, map_w,
                                               map_h, is_land_passable) >= 2) {
                        ++effective_value;
                    }

                    if (effective_value >= best_access_map_value) {
                        distance = Access_GetApproximateDistance(location, target_location);

                        if (!is_site_found || effective_value > best_access_map_value || distance < minimum_distance) {
                            if (IsSafeSite(construction_map, location, unit_type)) {
                                is_site_found = true;
                                site = location;
                                minimum_distance = distance;
                                best_access_map_value = effective_value;
                            }
                        }
                    }
                }
            }
        }

        if (is_site_found) {
            Rect bounds;

            rect_init(&bounds, site.x, site.y, site.x + 1, site.y + 1);

            for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
                if ((*it).GetUnitType() == BRIDGE && !(*it).IsActivelyBuilding()) {
                    Point position = (*it).DeterminePosition();

                    if (Access_IsInsideBounds(&bounds, &position)) {
                        (*it).RemoveSelf();
                    }
                }
            }
        }

        DeleteMap(construction_map);

        result = is_site_found;

    } else {
        result = false;
    }

    return result;
}

bool TaskManageBuildings::ChangeSite(TaskCreateBuilding* task, Point& site) {
    ResourceID unit_type = task->GetUnitType();
    bool is_site_found;

    AILOG(log, "Change site for {}", AiLog_GetUnitName(unit_type));

    if (TaskManageBuildings_IsChainOrder(*task)) {
        /* the site is part of the chain, which gives it up itself when nothing comes of it */
        site = task->DeterminePosition();

        is_site_found = true;

    } else if (unit_type == RADAR) {
        is_site_found = FindSiteForRadar(task, site);

    } else if (unit_type == GUNTURRT || unit_type == ANTIMSSL || unit_type == ARTYTRRT || unit_type == ANTIAIR) {
        is_site_found = FindDefenseSite(unit_type, task, site, 5, task->GetPriority());

    } else {
        /* a mine that moves keeps counting for the minimum while the team is below it */
        mining_for_minimum = unit_type == MININGST && GetMineCount(false) < AiEconomy_GetMinimumMines(m_team);

        is_site_found = FindSite(unit_type, task, site, task->GetPriority());

        mining_for_minimum = false;
    }

    if (is_site_found) {
        AILOG_LOG(log, "new site [{},{}].", site.x + 1, site.y + 1);

    } else {
        AILOG_LOG(log, "No site found.");
    }

    return is_site_found;
}
