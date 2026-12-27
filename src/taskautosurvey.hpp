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

#ifndef TASKAUTOSURVEY_HPP
#define TASKAUTOSURVEY_HPP

#include <string>
#include <vector>

#include "autoreason.hpp"
#include "task.hpp"

class TransporterMap;

/* Item 293, [LANES]: the last lane plan of an auto surveyor (not saved). */
struct AutoSurvey_PlanRecord {
    uint16_t unit_id{0};
    uint16_t team{0};
    int32_t turn{-1};
    Point base;
    /* the frontier ring, -1 if no new square near the base was seen, and the ring limit the lane was found with, -1
     * for none
     */
    int32_t frontier{-1};
    int32_t ring{-1};
    bool has_lane{false};
    Point lane_start;
    Point lane_end;
    int32_t new_squares{0};
    int32_t gap_squares{0};
    int32_t approach{0};
};

[[nodiscard]] std::vector<AutoSurvey_PlanRecord> AutoSurvey_GetPlanRecords();
void AutoSurvey_ClearPlanRecords();

class TaskAutoSurvey : public Task {
    Point central_site;
    SmartPointer<UnitInfo> unit;
    uint16_t radius;
    uint16_t direction;
    Point position;
    Point destination;
    uint16_t direction2;
    bool continue_search;
    bool location_found;
    uint16_t current_radius;

    /* the penalty of the destination found so far, see surveycoordination.hpp */
    int32_t best_penalty;
    /* rings searched beyond the first one with a destination, for a destination with no penalty */
    uint16_t extra_rings;
    /* the penalty chose the destination found so far over a nearer or better aimed one */
    bool penalty_decided;

    /* the lane of the rule "surveyor_coverage" (item 151, surveylanes.hpp): the surveyor drives to its start first when
     * it is not there, then along the lane to its end
     */
    bool lane_active;
    bool lane_driving;
    Point lane_start;
    Point lane_end;
    /* the lane the surveyor has just driven to its end: the next lane is the one beside it */
    bool has_previous_lane;
    Point previous_start;
    Point previous_end;

    /* the turn and the square of the last move ordered */
    int32_t last_move_turn{-1};
    Point last_move_from;

    void ResetSearchState();
    void SetOut(Point site);
    void OrderMove();
    void OrderMoveTo(Point site);
    void ReleaseLane();
    bool ExecuteLane(TransporterMap& map);

public:
    /* item 284, [WHY id]: the state of the task and the jobs it may consider, with the reasons */
    void DebugDescribe(std::vector<std::string>& lines);

    /* item 341: what the unit does or waits for, for the player */
    [[nodiscard]] AutoReasonState GetReasonState();

    TaskAutoSurvey(UnitInfo* unit);
    ~TaskAutoSurvey();

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

#endif /* TASKAUTOSURVEY_HPP */
