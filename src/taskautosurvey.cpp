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

#include <chrono>
#include <format>
#include <map>
#include <optional>

#include "access.hpp"
#include "ailog.hpp"
#include "autounits.hpp"
#include "game_manager.hpp"
#include "repairupgrade.hpp"
#include "surveycoordination.hpp"
#include "surveylanes.hpp"
#include "task_manager.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

/* item 293: the last lane plan of each auto surveyor, by unit id */
static std::map<uint16_t, AutoSurvey_PlanRecord> AutoSurvey_PlanRecords;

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

    lane_active = false;
    lane_driving = false;
    has_previous_lane = false;

    ResetSearchState();

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && UnitsManager_IsMiningStation((*it).GetUnitType())) {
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

void TaskAutoSurvey::SetOut(Point site) {
    last_move_turn = GameManager_TurnCounter;
    last_move_from = Point(unit->grid_x, unit->grid_y);

    UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = site});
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

    SurveyCoordination_Claim(&*unit, destination);

    radius = 0;
    ResetSearchState();

    SetOut(destination);
}

/* orders the move to a square of a lane: the squares were checked for enemy fire when the lane was planned */
void TaskAutoSurvey::OrderMoveTo(Point site) {
    SetOut(site);
}

void TaskAutoSurvey::ReleaseLane() {
    if (lane_active) {
        SurveyCoordination_Release(&*unit);
    }

    lane_active = false;
    lane_driving = false;
}

/* The rule "surveyor_coverage" (item 151): the surveyor drives lanes. Returns true when it ordered a move; false when
 * the planning found no lane worth driving, the surveyor then looks for the nearest unsurveyed square as always.
 *
 * The planning looks at a window of the map around the surveyor: the squares it can reach (the map of the search,
 * which keeps out of enemy fire when the unit does), the squares the team has surveyed, the squares outside of the work
 * area or in enemy fire, and the bands of the lanes of the other surveyors of the team (with the coordination of
 * surveyors on). The lane found is claimed as a whole until the surveyor is done with it or plans another one.
 */
bool TaskAutoSurvey::ExecuteLane(TransporterMap& map) {
    const Point here(unit->grid_x, unit->grid_y);

    if (lane_active) {
        if (!lane_driving && here == lane_start && !(lane_start == lane_end)) {
            lane_driving = true;

            OrderMoveTo(lane_end);

            return true;
        }

        /* the surveyor is at the end of the lane, or the drive was stopped on the way: plan the next lane */
        has_previous_lane = lane_driving && here == lane_end;
        previous_start = lane_start;
        previous_end = lane_end;

        ReleaseLane();

    } else if (has_previous_lane && !(here == previous_end)) {
        has_previous_lane = false;
    }

    constexpr int32_t WINDOW_RADIUS = 44;

    [[maybe_unused]] const auto planning_start = std::chrono::steady_clock::now();

    const Point origin(std::max(0, here.x - WINDOW_RADIUS), std::max(0, here.y - WINDOW_RADIUS));
    const Point limit(std::min<int32_t>(ResourceManager_MapSize.x - 1, here.x + WINDOW_RADIUS),
                      std::min<int32_t>(ResourceManager_MapSize.y - 1, here.y + WINDOW_RADIUS));
    SurveyLaneMap lane_map(limit.x - origin.x + 1, limit.y - origin.y + 1);
    const uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
    const bool avoids_danger = AutoUnits_AvoidsDanger(&*unit);

    for (int32_t y = origin.y; y <= limit.y; ++y) {
        for (int32_t x = origin.x; x <= limit.x; ++x) {
            const Point square(x - origin.x, y - origin.y);
            const bool surveyable = Access_GetModifiedSurfaceType(x, y) != SURFACE_TYPE_AIR;

            if (!surveyable || (ResourceManager_CargoMap[ResourceManager_MapSize.x * y + x] & hash_team_id)) {
                lane_map.Add(square, SurveyLaneMap::SURVEYED);
            }

            if (!AutoUnits_InArea(&*unit, x, y) ||
                (avoids_danger && AutoUnits_IsSquareDangerous(&*unit, Point(x, y)))) {
                lane_map.Add(square, SurveyLaneMap::FORBIDDEN);

            } else if (surveyable && map.Search(Point(x, y))) {
                lane_map.Add(square, SurveyLaneMap::PASSABLE);
            }
        }
    }

    if (SurveyCoordination_IsOn(m_team)) {
        for (const auto& [start, end] : SurveyCoordination_GetOtherLanes(&*unit)) {
            for (const Point& square : SurveyLanes_GetBand(start, end)) {
                lane_map.Add(square.x - origin.x, square.y - origin.y, SurveyLaneMap::CLAIMED);
            }
        }
    }

    const Point local_here(here.x - origin.x, here.y - origin.y);

    /* item 175: expanding-spiral surveyor coverage — anchor lanes to the player's base and grow max lane length as
     * the base expands */
    SurveyLaneOptions options;
    int64_t sum_x = 0;
    int64_t sum_y = 0;
    int32_t building_count = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == m_team && (*it).hits > 0 && !((*it).flags & (GROUND_COVER | CONNECTOR_UNIT))) {
            sum_x += (*it).grid_x;
            sum_y += (*it).grid_y;
            ++building_count;
        }
    }

    const Point base_center =
        building_count > 0 ? Point(static_cast<int32_t>(sum_x / building_count),
                                   static_cast<int32_t>(sum_y / building_count))
                           : here;

    options.max_length = std::clamp(10 + building_count * 2, 10, 40);
    options.use_base_anchor = true;
    options.base_anchor = Point(base_center.x - origin.x, base_center.y - origin.y);

    /* item 258: no strips left between the lanes, and the lanes go round the base ring after ring: the centre of a lane
     * lies at most one square beyond the nearest new square from the base, its band covers that ring; when the
     * surveyor finds nothing to drive there (out of reach, claimed by the other surveyors), it looks one band (3
     * squares) further out, and so on, and at last anywhere in the window
     */
    options.avoid_gaps = true;

    const int32_t frontier = SurveyLanes_GetFrontier(lane_map, options.base_anchor);
    constexpr int32_t ring_steps = 4;

    std::optional<SurveyLane> lane;

    for (int32_t attempt = 0; attempt <= ring_steps && !lane; ++attempt) {
        if (frontier < 0 && attempt > 0) {
            break;
        }

        options.max_base_distance = (frontier >= 0 && attempt < ring_steps) ? frontier + 1 + 3 * attempt : -1;

        if (has_previous_lane) {
            SurveyLane previous;

            previous.start = Point(previous_start.x - origin.x, previous_start.y - origin.y);
            previous.end = Point(previous_end.x - origin.x, previous_end.y - origin.y);
            previous.step = Point(std::clamp<int32_t>(previous.end.x - previous.start.x, -1, 1),
                                  std::clamp<int32_t>(previous.end.y - previous.start.y, -1, 1));

            lane = SurveyLanes_PlanNext(lane_map, local_here, previous, options);

        } else {
            lane = SurveyLanes_Plan(lane_map, local_here, options);
        }
    }

    has_previous_lane = false;

    {
        AutoSurvey_PlanRecord& record = AutoSurvey_PlanRecords[unit->GetId()];

        record.unit_id = unit->GetId();
        record.team = m_team;
        record.turn = GameManager_TurnCounter;
        record.base = base_center;
        record.frontier = frontier;
        record.ring = options.max_base_distance;
        record.has_lane = lane.has_value();

        if (lane) {
            record.lane_start = Point(lane->start.x + origin.x, lane->start.y + origin.y);
            record.lane_end = Point(lane->end.x + origin.x, lane->end.y + origin.y);
            record.new_squares = lane->new_squares;
            record.gap_squares = lane->gap_squares;
            record.approach = lane->approach;
        }
    }

    if (!lane) {
        AILOG(log, "Auto survey: no lane to drive near [{},{}].", here.x + 1, here.y + 1);

        return false;
    }

    lane_start = Point(lane->start.x + origin.x, lane->start.y + origin.y);
    lane_end = Point(lane->end.x + origin.x, lane->end.y + origin.y);
    lane_active = true;
    lane_driving = lane_start == here;

    SurveyCoordination_ClaimLane(&*unit, lane_start, lane_end);

    AILOG(log,
          "Auto survey: lane [{},{}] to [{},{}], {} new squares, {} left beside it, {} to its start, base [{},{}], "
          "ring {}, planned in {:.2f} ms.",
          lane_start.x + 1, lane_start.y + 1, lane_end.x + 1, lane_end.y + 1, lane->new_squares, lane->gap_squares,
          lane->approach, base_center.x + 1, base_center.y + 1, options.max_base_distance,
          std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - planning_start).count());

    OrderMoveTo(lane_driving ? lane_end : lane_start);

    return true;
}

std::string TaskAutoSurvey::WriteStatusLog() const { return std::format("Auto Survey (radius {})", radius); }

std::vector<AutoSurvey_PlanRecord> AutoSurvey_GetPlanRecords() {
    std::vector<AutoSurvey_PlanRecord> records;

    for (const auto& [id, record] : AutoSurvey_PlanRecords) {
        records.push_back(record);
    }

    return records;
}

void AutoSurvey_ClearPlanRecords() { AutoSurvey_PlanRecords.clear(); }

void TaskAutoSurvey::DebugDescribe(std::vector<std::string>& lines) {
    lines.push_back(std::format("radius {}, lane active {}, driving {}, lane [{},{}]-[{},{}]", radius, lane_active,
                                lane_driving, lane_start.x + 1, lane_start.y + 1, lane_end.x + 1, lane_end.y + 1));

    if (!GameManager_IsActiveTurn(m_team)) {
        lines.push_back("waits: not its team's turn");
    }

    if (!AutoUnits_MayPickJob(&*unit)) {
        lines.push_back("waits: moves at the end of the turn (auto move time End of turn)");
    }

    if (unit->speed == 0) {
        lines.push_back("waits: no movement points left");
    }

    const auto it = AutoSurvey_PlanRecords.find(unit->GetId());

    if (it != AutoSurvey_PlanRecords.end()) {
        const AutoSurvey_PlanRecord& record = it->second;

        lines.push_back(std::format("last plan turn {}: base [{},{}], frontier ring {}, ring limit {}", record.turn,
                                    record.base.x + 1, record.base.y + 1, record.frontier, record.ring));
        lines.push_back(record.has_lane
                            ? std::format("  lane [{},{}]-[{},{}], {} new squares, {} left beside it, {} to its start",
                                          record.lane_start.x + 1, record.lane_start.y + 1, record.lane_end.x + 1,
                                          record.lane_end.y + 1, record.new_squares, record.gap_squares,
                                          record.approach)
                            : std::string("  no lane found"));
    }

    const std::string claim = AutoUnits_DescribeClaim(unit->GetId());

    if (!claim.empty()) {
        lines.push_back("claim: " + claim);
    }
}

AutoReasonState TaskAutoSurvey::GetReasonState() {
    AutoReasonState state;

    AutoReason_SetOrders(state, &*unit, nullptr);

    state.has_jobs = false;

    return state;
}

uint8_t TaskAutoSurvey::GetType() const { return TaskType_TaskAutoSurvey; }

void TaskAutoSurvey::Init() { unit->AddTask(this); }

bool TaskAutoSurvey::Execute(UnitInfo& unit_) {
    bool result;

    /* item 284: the log entries of this unit's decisions are kept for [WHY id] */
    AILOG_CAPTURE(unit_.GetId());

    if (unit == unit_ && unit->IsReadyForOrders(this) && GameManager_IsActiveTurn(m_team) && unit->speed > 0) {
        /* a surveyor in enemy fire gets out of it first and looks for a destination from where it stops */
        if (AutoUnits_LeaveDanger(&*unit)) {
            SurveyCoordination_Release(&*unit);
            lane_active = false;
            lane_driving = false;
            radius = 0;
            ResetSearchState();

            return true;
        }

        /* the unit moves at the end of the turn (item 78): it stays where it is until the player ends the turn */
        if (!AutoUnits_MayPickJob(&*unit)) {
            return false;
        }

        /* the team has ended its turn and the move from this square led nowhere: the end of the turn would wait for ever
         * for a surveyor that sets out again and again (item 314), it goes on next turn
         */
        if (UnitsManager_TeamInfo[m_team].finished_turn && last_move_turn == GameManager_TurnCounter &&
            last_move_from == Point(unit->grid_x, unit->grid_y)) {
            return false;
        }

        AILOG(log, "Auto survey: Move {} at [{},{}]",
              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
              unit->grid_y + 1);

        uint32_t hash_team_id = UnitsManager_TeamInfo[m_team].team_units->hash_team_id;
        TransporterMap map(&*unit, 2, AutoUnits_GetCautionLevel(m_team));

        /* the lanes of the rule "surveyor_coverage" (item 151), the search of the rings goes on when it is under way */
        if (radius == 0 && SurveyorCoverage_IsOn() && ExecuteLane(map)) {
            return true;
        }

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
