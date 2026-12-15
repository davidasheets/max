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

#ifndef TASKCLEARZONE_HPP
#define TASKCLEARZONE_HPP

#include <utility>
#include <vector>

#include "pathrequest.hpp"
#include "paths.hpp"
#include "task.hpp"

enum {
    CLEARZONE_STATE_WAITING,
    CLEARZONE_STATE_EXAMINING_ZONES,
    CLEARZONE_STATE_SEARCHING_MAP,
    CLEARZONE_STATE_WAITING_FOR_PATH,
    CLEARZONE_STATE_MOVING_UNIT,
};

class TaskClearZone : public Task {
    uint8_t state;
    SmartArray<Zone> zones;
    ObjectArray<ZoneSquare> zone_squares;
    ObjectArray<Point> points1;
    ObjectArray<Point> points2;
    SmartPointer<UnitInfo> moving_unit;
    uint32_t unit_flags;
    /* units that found no path to a square this turn: not sent to that square again before the next turn (the search
     * chose the same unit and square again at once, the path failed again, and so on all turn) */
    std::vector<std::pair<SmartPointer<UnitInfo>, Point>> failed_moves;
    int32_t failed_moves_turn{-1};

    static void PathFindResultCallback(Task* task, PathRequest* request, Point point, GroundPath* path, uint8_t result);
    static void PathFindCancelCallback(Task* task, PathRequest* request);

    bool ExamineZones();
    void EraseZone(uint32_t index);
    bool IsNewSite(Point site);
    void EvaluateSite(ZoneSquare* zone_square, Point site);
    void SearchMap();

public:
    TaskClearZone(uint16_t team, uint32_t flags);
    ~TaskClearZone();

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    bool IsThinking();
    void Init();
    void BeginTurn();
    void EndTurn();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);

    void AddZone(Zone* zone);

    /* Drops the zone without telling its task, which no longer waits for it.
     */
    void RemoveZone(Zone* zone);
};

/* Item 277: the squares a clear zone task moved a unit off in this turn. The unit's own move does not stop on such a
 * square again in the same turn (it came back, was moved off again, and so on until its movement points ran out).
 * Not saved: a load forgets them, as the turn starts over for the task manager.
 */
void TaskClearZone_RecordCleared(const UnitInfo* unit, Point square);
[[nodiscard]] bool TaskClearZone_WasClearedFrom(const UnitInfo* unit, Point square);
void TaskClearZone_ClearRecords();

#endif /* TASKCLEARZONE_HPP */
