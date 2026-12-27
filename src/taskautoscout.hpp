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

#ifndef TASKAUTOSCOUT_HPP
#define TASKAUTOSCOUT_HPP

#include <string>
#include <vector>

#include "scoutmap.hpp"
#include "autoreason.hpp"
#include "task.hpp"

/* Auto scouts (item 76, rule "auto_scouting", see AutoScouting_IsOn() in repairupgrade.hpp). A scout, a fast boat or
 * an AWAC of a human player with Auto on keeps driving to the part of the map (or of its work area) that the team has
 * not seen for the longest time, and keeps out of enemy fire.
 *
 * The team keeps a last seen map (scoutmap.hpp): the game turn in which each square was last in the scan range of a
 * unit of the team, taken from the heat map of the team (the complete map, the same that makes squares visible). It is
 * brought up to date at the start of each turn and whenever a scout picks a destination. It is not saved, a loaded game
 * counts every square as never seen.
 *
 * Human units are moved with the move order of the unit like TaskAutoSupply does, TaskMove is for computer players
 * only.
 */
class TaskAutoScout : public Task {
    SmartPointer<UnitInfo> unit;

    /* the last move the unit was ordered to, a move that ends where it began has failed */
    Point last_move_from;
    Point last_move_to;
    int32_t last_move_turn;
    /* nothing to do: look again when this much time has passed or the turn is another */
    int32_t idle_turn;
    uint64_t idle_tick;

    void ReleaseClaim();
    void Stop();
    void SetIdle();

    /* orders the move, false if the unit already tried this move from this square this turn or enemy fire reaches
     * the destination
     */
    bool OrderMove(Point destination);
    bool PickDestination();

public:
    /* item 284, [WHY id]: the state of the task and the jobs it may consider, with the reasons */
    void DebugDescribe(std::vector<std::string>& lines);

    /* item 341: what the unit does or waits for, for the player */
    [[nodiscard]] AutoReasonState GetReasonState();

    explicit TaskAutoScout(UnitInfo* unit);
    ~TaskAutoScout() override;

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the unit types that have the Auto button: SCOUT and AWAC, and the fast boat (the sea unit with the largest scan, 9
 * like the scout)
 */
[[nodiscard]] bool AutoScout_IsScoutType(ResourceID unit_type);

/* the scout no longer has a claim on an area */
void AutoScout_Release(UnitInfo* unit);

/* Auto is off for the scout: the player gave it an order, or the rule is off. Its task and claim are gone. */
void AutoScout_Stop(UnitInfo* unit);

/* makes sure the unit has its task while Auto is on, and none otherwise */
void AutoScout_UpdateTask(UnitInfo* unit);

/* the last seen map of \p team brought up to date: every square in the scan range of a unit of the team now is seen in
 * the current turn
 */
void AutoScout_UpdateSeen(uint16_t team);

/* the last seen maps of all human teams are brought up to date, at the start of a turn */
void AutoScout_UpdateAllSeen();

/* new game or load: no map, no claim */
void AutoScout_Clear();

/* the scouts with Auto on as a JSON object of unit id arrays for save files, ids that are not scouts load as none */
[[nodiscard]] std::string AutoScout_SaveState();
bool AutoScout_LoadState(const std::string& text);

#endif /* TASKAUTOSCOUT_HPP */
