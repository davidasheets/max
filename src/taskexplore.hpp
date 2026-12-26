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

#ifndef TASKEXPLORE_HPP
#define TASKEXPLORE_HPP

#include <map>
#include <set>
#include <vector>

#include "taskabstractsearch.hpp"

class TaskExplore : public TaskAbstractSearch {
    bool explore_types[UNIT_END];
    bool obtain_requests[UNIT_END];
    /* item 232: the original search found nothing left to explore, the task now sends its scouts to the squares not
     * seen for the rescout turns (airescout.hpp)
     */
    bool rescouting{false};
    /* the task releases a unit itself (not counted as taken) */
    bool is_releasing{false};
    /* item 232 step 4: the watch posts of the task's units by unit id */
    std::map<uint32_t, Point> watch_posts;
    /* the units whose move to a post failed this turn, they explore instead */
    std::set<uint32_t> watch_blocked;
    /* the units that tried a risky path to their post this turn (risky_path) */
    std::set<uint32_t> watch_risky;
    /* posts units could not reach, by unit type, with the turn (airescout.hpp AIRESCOUT_UNREACHABLE_*) */
    struct UnreachablePost {
        ResourceID unit_type;
        Point post;
        int32_t turn;
    };
    std::vector<UnreachablePost> watch_unreachable;
    Point home;

    /* sends the unit to a watch post, false if it has none (airescout.hpp) */
    bool Watch(UnitInfo& unit);

    static void WatchMoveFinishedCallback(Task* task, UnitInfo* unit, char result);

    /* the start of a turn for re-scouting and for the watch posts */
    void UpdateRescouting();
    bool HasShipyard() const;
    void RequestTypes(uint32_t surfaces);

public:
    TaskExplore(uint16_t team, Point point);
    ~TaskExplore();

    bool IsUnitUsable(UnitInfo& unit);
    bool IsUnitTransferable(UnitInfo& unit);
    [[nodiscard]] int32_t GetDesiredUnitCount() const override;
    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void BeginTurn();
    bool Execute(UnitInfo& unit);
    void OnUnitReleased(UnitInfo& unit);
    void RemoveUnit(UnitInfo& unit);
    void AddUnit(UnitInfo& unit);
    bool IsVisited(UnitInfo& unit, Point point);
    void ObtainUnit();
};

#endif /* TASKEXPLORE_HPP */
