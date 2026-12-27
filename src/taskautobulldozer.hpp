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

#ifndef TASKAUTOBULLDOZER_HPP
#define TASKAUTOBULLDOZER_HPP

#include <string>
#include <vector>

#include "autoreason.hpp"
#include "task.hpp"

/* Auto bulldozers (rule "auto_bulldozers", see AutoBulldozers_IsOn() in repairupgrade.hpp). A bulldozer of a human
 * player with the Auto button on stays where it is until there is debris it can see, drives to the nearest debris
 * that fits into its cargo space (an empty bulldozer also takes debris that does not fit), clears it, and brings the
 * material to the nearest complex that has room for it when it is full or no debris fits any more. Bulldozers of a
 * team do not go for the same debris, each claims the one it drives to.
 *
 * Human units are moved with the move order of the unit like TaskAutoSurvey does, TaskMove and TaskRendezvous are
 * for computer players only.
 */
class TaskAutoBulldozer : public Task {
    SmartPointer<UnitInfo> unit;
    /* the debris the unit has claimed and the square it clears it from */
    SmartPointer<UnitInfo> target;
    Point stand_square;

    /* debris that the unit could not drive to, valid for the turn it was found in */
    std::vector<uint16_t> unreachable;
    int32_t unreachable_turn;
    /* no complex to deliver to (or none reachable) in this turn */
    int32_t blocked_turn;
    /* the last move the unit was ordered to, a move that ends where it began has failed */
    Point last_move_from;
    Point last_move_to;
    int32_t last_move_turn;
    /* nothing to do: look again when this much time has passed or the turn is another */
    int32_t idle_turn;
    uint64_t idle_tick;

    [[nodiscard]] bool IsUnreachable(const UnitInfo* rubble);
    void MarkUnreachable(const UnitInfo* rubble);
    void ReleaseTarget();
    void Stop();
    void SetIdle();

    /* orders the move, false if the unit already tried this move from this square this turn */
    bool OrderMove(Point destination);
    void StartClearing(UnitInfo* rubble);
    bool PickTarget();
    bool Deliver();

public:
    /* item 284, [WHY id]: the state of the task and the jobs it may consider, with the reasons */
    void DebugDescribe(std::vector<std::string>& lines);

    /* item 341: what the unit does or waits for, for the player */
    [[nodiscard]] AutoReasonState GetReasonState();

    explicit TaskAutoBulldozer(UnitInfo* unit);
    ~TaskAutoBulldozer();

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    /* the clearing was given up: the debris is unreachable for this turn and the claim is gone */
    void Abandon();
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the bulldozer no longer has a claim on debris */
void AutoBulldozer_Release(UnitInfo* unit);

/* The auto bulldozer gives up the clearing it is doing (it stands in enemy fire): the debris it clears is marked as
 * unreachable for this turn, its claim is released and its task decides again when the unit waits for orders.
 */
void AutoBulldozer_Abandon(UnitInfo* unit);

/* Auto is off for the bulldozer: the player gave it an order, or the rule is off. Its task and claim are gone. */
void AutoBulldozer_Stop(UnitInfo* unit);

/* new game or load */
void AutoBulldozer_Clear();

/* the units with Auto on as a JSON array of unit ids for save files, ids that are not bulldozers load as none */
[[nodiscard]] std::string AutoBulldozer_SaveState();
bool AutoBulldozer_LoadState(const std::string& text);

#endif /* TASKAUTOBULLDOZER_HPP */
