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

#include "tasksurvey.hpp"

#include "access.hpp"
#include "aieconomy.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "resource_manager.hpp"
#include "surveycoordination.hpp"
#include "task_manager.hpp"
#include "taskmanagebuildings.hpp"
#include "taskmove.hpp"
#include "taskobtainunits.hpp"
#include "units_manager.hpp"

void TaskSurvey::MoveFinishedCallback(Task* task, UnitInfo* unit, char result) {
    if (result == TASKMOVE_RESULT_BLOCKED) {
        dynamic_cast<TaskSurvey*>(task)->FindDestination(*unit, 1);

    } else if (result == TASKMOVE_RESULT_SUCCESS) {
        Task_RemindMoveFinished(unit);
    }
}

TaskSurvey::TaskSurvey(uint16_t team_, Point point_)
    : TaskAbstractSearch(team_, nullptr, TASK_PRIORITY_AUTO_SURVEY, point_) {}

TaskSurvey::~TaskSurvey() {}

std::string TaskSurvey::WriteStatusLog() const { return "Survey"; }

uint8_t TaskSurvey::GetType() const { return TaskType_TaskSurvey; }

bool TaskSurvey::Execute(UnitInfo& unit) {
    bool result;

    AILOG(log, "Survey: move finished.");

    if (unit.IsReadyForOrders(this)) {
        if (unit.speed) {
            if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_BUILDER_SAFETY, 0) >= 1 &&
                Task_RetreatIfNecessary(this, &unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE)) {
                return true;
            }

            bool location_found = false;
            Point best_site;
            Point site;
            uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
            int16_t** damage_potential_map = nullptr;
            uint32_t cargo_at_site;
            Rect bounds;
            int32_t distance;
            int32_t minimum_distance{INT32_MAX};
            int32_t best_penalty{0};
            bool nearest_found = false;
            Point nearest_site;
            int32_t nearest_distance{INT32_MAX};

            bounds.ulx = std::max(1, unit.grid_x - 5);
            bounds.lrx = std::min(ResourceManager_MapSize.x - 1, unit.grid_x + 6);
            bounds.uly = std::max(1, unit.grid_y - 5);
            bounds.lry = std::min(ResourceManager_MapSize.y - 1, unit.grid_y + 6);

            damage_potential_map = AiPlayer_Teams[m_team].GetDamagePotentialMap(&unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE);

            for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
                for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                    cargo_at_site = ResourceManager_CargoMap[ResourceManager_MapSize.x * site.y + site.x];

                    if ((cargo_at_site & hash_team_id) && (cargo_at_site & 0x1F)) {
                        distance = Access_GetSquaredDistance(&unit, site);

                        /* with a penalty on the best site so far, a farther site can have less */
                        if (!location_found || distance < minimum_distance || best_penalty > 0) {
                            if (damage_potential_map[site.x][site.y] <= 0) {
                                if (Access_IsAccessible(SURVEYOR, m_team, site.x, site.y,
                                                        AccessModifier_EnemySameClassBlocks)) {
                                    bool unsurveyed_next_to_site = false;

                                    for (int32_t index_x = site.x - 1; index_x <= site.x + 1; ++index_x) {
                                        for (int32_t index_y = site.y - 1; index_y <= site.y + 1; ++index_y) {
                                            cargo_at_site =
                                                ResourceManager_CargoMap[ResourceManager_MapSize.x * index_y + index_x];

                                            if (!(cargo_at_site & hash_team_id) &&
                                                Access_GetSurfaceType(index_x, index_y) != SURFACE_TYPE_AIR) {
                                                unsurveyed_next_to_site = true;
                                            }
                                        }
                                    }

                                    if (unsurveyed_next_to_site) {
                                        if (!nearest_found || distance < nearest_distance) {
                                            nearest_found = true;
                                            nearest_site = site;
                                            nearest_distance = distance;
                                        }

                                        const int32_t penalty = SurveyCoordination_GetPenalty(&unit, site);

                                        if (!location_found || penalty < best_penalty ||
                                            (penalty == best_penalty && distance < minimum_distance)) {
                                            location_found = true;
                                            best_site = site;
                                            minimum_distance = distance;
                                            best_penalty = penalty;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            /* survey first: the ground the base can grow into comes before squares farther out */
            if (AiEconomy_Get(m_team, AI_ECONOMY_SURVEY_FIRST) ||
                Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SURVEY_RING, 0)) {
                Point ring_site;

                if ((!location_found || !IsNearBase(best_site)) &&
                    FindRingSite(unit, damage_potential_map, ring_site)) {
                    location_found = true;
                    best_site = ring_site;
                    nearest_found = false;
                }
            }

            if (location_found) {
                if (SurveyCoordination_IsOn(m_team) && nearest_found && !(nearest_site == best_site)) {
                    AILOG_LOG(log, "Coordination chose [{},{}] (penalty {}) over the nearest [{},{}].", best_site.x + 1,
                              best_site.y + 1, best_penalty, nearest_site.x + 1, nearest_site.y + 1);
                }

                SurveyCoordination_Claim(&unit, best_site);

                SmartPointer<Task> move_task = new (std::nothrow)
                    TaskMove(&unit, this, 0, CAUTION_LEVEL_AVOID_ALL_DAMAGE, best_site, &MoveFinishedCallback);

                TaskManager.AppendTask(*move_task);

            } else {
                FindDestination(unit, 1);
            }

            result = true;

        } else {
            result = false;
        }

    } else {
        AILOG_LOG(log, "Not ready for orders.");

        result = false;
    }

    return result;
}

/* within 14 squares of a building of the team */
bool TaskSurvey::IsNearBase(Point site) const {
    constexpr int32_t reach{14};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && std::abs((*it).grid_x - site.x) <= reach &&
            std::abs((*it).grid_y - site.y) <= reach) {
            return true;
        }
    }

    return false;
}

/* the nearest square near the base that the team has not surveyed, that the surveyor can reach without danger */
bool TaskSurvey::FindRingSite(UnitInfo& unit, int16_t** damage_potential_map, Point& site) const {
    constexpr int32_t reach{14};
    const uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
    Rect bounds{ResourceManager_MapSize.x, ResourceManager_MapSize.y, 0, 0};
    bool is_found = false;
    int32_t best_distance{INT32_MAX};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team) {
            bounds.ulx = std::min<int32_t>(bounds.ulx, (*it).grid_x - reach);
            bounds.uly = std::min<int32_t>(bounds.uly, (*it).grid_y - reach);
            bounds.lrx = std::max<int32_t>(bounds.lrx, (*it).grid_x + reach + 1);
            bounds.lry = std::max<int32_t>(bounds.lry, (*it).grid_y + reach + 1);
        }
    }

    bounds.ulx = std::max(1, bounds.ulx);
    bounds.uly = std::max(1, bounds.uly);
    bounds.lrx = std::min<int32_t>(ResourceManager_MapSize.x - 1, bounds.lrx);
    bounds.lry = std::min<int32_t>(ResourceManager_MapSize.y - 1, bounds.lry);

    for (int32_t x = bounds.ulx; x < bounds.lrx; ++x) {
        for (int32_t y = bounds.uly; y < bounds.lry; ++y) {
            const Point square(x, y);

            if ((ResourceManager_CargoMap[ResourceManager_MapSize.x * y + x] & hash_team_id) ||
                Access_GetSurfaceType(x, y) == SURFACE_TYPE_AIR ||
                (damage_potential_map && damage_potential_map[x][y] > 0)) {
                continue;
            }

            const int32_t distance = Access_GetSquaredDistance(&unit, square);

            if ((!is_found || distance < best_distance) && IsNearBase(square) &&
                Access_IsAccessible(SURVEYOR, m_team, x, y, AccessModifier_EnemySameClassBlocks)) {
                is_found = true;
                best_distance = distance;
                site = square;
            }
        }
    }

    return is_found;
}

bool TaskSurvey::IsVisited(UnitInfo& unit, Point point) {
    return ResourceManager_CargoMap[ResourceManager_MapSize.x * point.y + point.x] &
           UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
}

void TaskSurvey::RemoveUnit(UnitInfo& unit) {
    SurveyCoordination_Release(&unit);

    TaskAbstractSearch::RemoveUnit(unit);
}

int32_t TaskSurvey::GetDesiredUnitCount() const {
    int32_t count = AiEconomy_Get(m_team, AI_ECONOMY_SURVEYORS);
    const int32_t per_mines = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SURVEY_PER_MINES, 0);

    /* item 271: the surveyors grow with the mines, one more while no site for a mine is known */
    if (per_mines > 0) {
        int32_t mines = 0;

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == m_team && (*it).GetUnitType() == MININGST) {
                ++mines;
            }
        }

        count = std::max(count, 1 + mines / per_mines);

        if (TaskManageBuildings_IsShortOfMineSites(m_team)) {
            ++count;
        }
    }

    return count;
}

void TaskSurvey::ObtainUnit() {
    SmartPointer<TaskObtainUnits> obtain_units_task = new (std::nothrow) TaskObtainUnits(this, point);
    obtain_units_task->AddUnit(SURVEYOR);

    /* Keeping more than the original single surveyor needs the factories to be asked until they deliver, and with
     * more weight than the lowest of all, at which the factories rarely get to it.
     */
    if (GetDesiredUnitCount() > 1) {
        obtain_units_task->SetRetry(true);
        obtain_units_task->SetPriorityOverride(TASK_PRIORITY_EXPLORE);
    }

    TaskManager.AppendTask(*obtain_units_task);
}
