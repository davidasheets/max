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

#include "taskautosurvey.hpp"

#include <format>

#include "access.hpp"
#include "ailog.hpp"
#include "autounits.hpp"
#include "game_manager.hpp"
#include "surveycoordination.hpp"
#include "task_manager.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

TaskAutoSurvey::TaskAutoSurvey(UnitInfo* unit_) : Task(unit_->team, nullptr, TASK_PRIORITY_AUTO_SURVEY) {
    unit = unit_;
    central_site.x = unit_->grid_x;
    central_site.y = unit_->grid_y;
    radius = 0;

    direction = 0;
    direction2 = 0;

    continue_search = false;
    location_found = false;

    current_radius = 0;

    ResetSearchState();

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && (*it).GetUnitType() == MININGST) {
            central_site.x = (*it).grid_x;
            central_site.y = (*it).grid_y;

            break;
        }
    }
}

TaskAutoSurvey::~TaskAutoSurvey() {}

void TaskAutoSurvey::ResetSearchState() {
    best_penalty = 0;
    extra_rings = 0;
    penalty_decided = false;
}

/* orders the move to the destination found and claims it for the coordination of surveyors */
void TaskAutoSurvey::OrderMove() {
    if (SurveyCoordination_IsOn(m_team) && (best_penalty > 0 || penalty_decided)) {
        AILOG(log, "Auto survey: coordination chose [{},{}] (penalty {}).", destination.x + 1, destination.y + 1,
              best_penalty);
    }

    /* a destination found earlier is checked again before the unit sets out (item 58) */
    if (AutoUnits_IsSquareDangerous(&*unit, destination)) {
        AILOG(log, "Auto survey: [{},{}] is skipped, enemy fire reaches it.", destination.x + 1, destination.y + 1);

        location_found = false;
        radius = 0;
        ResetSearchState();

        return;
    }

    unit->move_to_grid_x = destination.x;
    unit->move_to_grid_y = destination.y;

    SurveyCoordination_Claim(&*unit, destination);

    radius = 0;
    ResetSearchState();

    UnitsManager_SetNewOrder(&*unit, ORDER_MOVE, ORDER_STATE_INIT);
}

std::string TaskAutoSurvey::WriteStatusLog() const { return std::format("Auto Survey (radius {})", radius); }

uint8_t TaskAutoSurvey::GetType() const { return TaskType_TaskAutoSurvey; }

void TaskAutoSurvey::Init() { unit->AddTask(this); }

bool TaskAutoSurvey::Execute(UnitInfo& unit_) {
    bool result;

    if (unit == unit_ && unit->IsReadyForOrders(this) && GameManager_IsActiveTurn(m_team) && unit->speed > 0) {
        /* a surveyor in enemy fire gets out of it first and looks for a destination from where it stops */
        if (AutoUnits_LeaveDanger(&*unit)) {
            SurveyCoordination_Release(&*unit);
            radius = 0;
            ResetSearchState();

            return true;
        }

        /* the unit moves at the end of the turn (item 78): it stays where it is until the player ends the turn */
        if (!AutoUnits_MayPickJob(&*unit)) {
            return false;
        }

        AILOG(log, "Auto survey: Move {} at [{},{}]",
              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
              unit->grid_y + 1);

        uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
        TransporterMap map(&*unit, 2, AutoUnits_GetCautionLevel(m_team));

        if (radius) {
            int32_t loop_count = 0;
            Point Point_object1;
            int32_t target_direction =
                UnitsManager_GetTargetAngle(unit->grid_x - central_site.x, unit->grid_y - central_site.y);

            while (TickTimer_HaveTimeToThink() || loop_count < 20) {
                ++loop_count;

                position += DIRECTION_OFFSETS[direction];
                ++current_radius;

                if (current_radius >= radius * 2) {
                    current_radius = 0;
                    direction += 2;

                    if (direction >= 8) {
                        if (location_found && !(best_penalty > 0 && continue_search && extra_rings < 2)) {
                            OrderMove();

                            result = true;

                            return result;

                        } else if (continue_search) {
                            /* with a destination near other surveyors, look at up to 2 more rings for a better one */
                            if (location_found) {
                                ++extra_rings;
                            }

                            direction = 0;
                            continue_search = false;
                            ++radius;
                            --position.x;
                            ++position.y;

                        } else {
                            SurveyCoordination_Release(&*unit);
                            unit->auto_survey = false;
                            unit->RemoveTasks();

                            result = false;

                            return result;
                        }
                    }
                }

                if (position.x >= 0 && position.x < ResourceManager_MapSize.x && position.y >= 0 &&
                    position.y < ResourceManager_MapSize.y) {
                    continue_search = true;

                    if (!(ResourceManager_CargoMap[ResourceManager_MapSize.x * position.y + position.x] &
                          hash_team_id) &&
                        AutoUnits_InArea(&*unit, position.x, position.y)) {
                        int32_t direction_difference =
                            UnitsManager_GetTargetAngle(position.x - unit->grid_x, position.y - unit->grid_y) -
                            target_direction;

                        direction_difference = (direction_difference + 8) & 7;

                        if (direction_difference > 4) {
                            direction_difference = 8 - direction_difference;
                        }

                        /* a destination without penalty is only replaced by a better aimed one, one with a penalty
                         * by any with less, and after the first ring only by one with less
                         */
                        if (!location_found || direction_difference > direction2 || best_penalty > 0) {
                            const int32_t penalty = SurveyCoordination_GetPenalty(&*unit, position);
                            const bool is_better =
                                !location_found || penalty < best_penalty ||
                                (penalty == best_penalty && extra_rings == 0 && direction_difference > direction2);

                            if (is_better && !AutoUnits_IsSquareDangerous(&*unit, position) && map.Search(position)) {
                                Point backup_position;

                                penalty_decided = penalty_decided || (location_found && penalty < best_penalty);
                                location_found = true;
                                destination = position;
                                best_penalty = penalty;
                                direction2 = direction_difference;
                                backup_position = position;

                                direction_difference = UnitsManager_GetTargetAngle(position.x - central_site.x,
                                                                                   position.y - central_site.y);

                                backup_position += DIRECTION_OFFSETS[direction_difference];

                                if (backup_position.x >= 0 && backup_position.x < ResourceManager_MapSize.x &&
                                    backup_position.y >= 0 && backup_position.y < ResourceManager_MapSize.y) {
                                    if (!AutoUnits_IsSquareDangerous(&*unit, backup_position) &&
                                        map.Search(backup_position)) {
                                        destination = backup_position;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            AILOG_LOG(log, "Search paused, {} msecs since frame update", TickTimer_GetElapsedTime());

            result = false;

        } else {
            Rect bounds;
            int32_t distance;
            int32_t minimum_distance{INT32_MAX};

            bounds.ulx = std::max(1, unit->grid_x - 5);
            bounds.lrx = std::min(ResourceManager_MapSize.x - 1, unit->grid_x + 6);
            bounds.uly = std::max(1, unit->grid_y - 5);
            bounds.lry = std::min(ResourceManager_MapSize.y - 1, unit->grid_y + 6);

            location_found = false;
            ResetSearchState();

            bool nearest_found = false;
            Point nearest_site;
            int32_t nearest_distance{INT32_MAX};

            for (position.x = bounds.ulx; position.x < bounds.lrx; ++position.x) {
                for (position.y = bounds.uly; position.y < bounds.lry; ++position.y) {
                    uint32_t cargo_at_site =
                        ResourceManager_CargoMap[ResourceManager_MapSize.x * position.y + position.x];

                    if ((cargo_at_site & hash_team_id) && (cargo_at_site & 0x1F) &&
                        AutoUnits_InArea(&*unit, position.x, position.y)) {
                        distance = Access_GetSquaredDistance(&*unit, position);

                        /* with a penalty on the best site so far, a farther site can have less */
                        if (!location_found || minimum_distance > distance || best_penalty > 0) {
                            bool unsurveyed_next_to_site = false;

                            for (int32_t index_x = position.x - 1; index_x <= position.x + 1; ++index_x) {
                                for (int32_t index_y = position.y - 1; index_y <= position.y + 1; ++index_y) {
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
                                    nearest_site = position;
                                    nearest_distance = distance;
                                }

                                const int32_t penalty = SurveyCoordination_GetPenalty(&*unit, position);

                                if ((!location_found || penalty < best_penalty ||
                                     (penalty == best_penalty && minimum_distance > distance)) &&
                                    !AutoUnits_IsSquareDangerous(&*unit, position) && map.Search(position)) {
                                    location_found = true;
                                    destination = position;
                                    minimum_distance = distance;
                                    best_penalty = penalty;
                                }
                            }
                        }
                    }
                }
            }

            if (location_found) {
                penalty_decided = nearest_found && !(nearest_site == destination);

                OrderMove();

            } else {
                ResetSearchState();
                position.x = unit->grid_x - 1;
                position.y = unit->grid_y + 1;
                radius = 1;
                direction = 0;
                current_radius = 0;
                continue_search = false;
            }

            result = true;
        }

    } else {
        result = false;
    }

    return result;
}

void TaskAutoSurvey::RemoveSelf() {
    if (unit) {
        SurveyCoordination_Release(&*unit);
        unit->RemoveTasks();
    }

    unit = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAutoSurvey::RemoveUnit(UnitInfo& unit_) {
    if (unit == unit_) {
        SurveyCoordination_Release(&*unit);
        unit = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
