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

#ifndef TASKAUTOSUPPLY_HPP
#define TASKAUTOSUPPLY_HPP

#include <string>
#include <vector>

#include "autoreason.hpp"
#include "task.hpp"

/* Auto supply trucks (rule "auto_supply", see AutoSupply_IsOn() in repairupgrade.hpp). A supply truck of a human
 * player with Auto on waits until one of the team's builders at work will run short of material for the item it is
 * building (its storage is less than the rest of the item costs), then drives to the builder and transfers material
 * to it, up to the builder's cargo space. Builders at work are claimed, so two supply trucks do not go for the same
 * one. When the truck's own cargo runs out it refills from the nearest complex that has raw material, as the
 * player's fill button does.
 *
 * Human units are moved with the move order of the unit like TaskAutoBulldozer does, TaskMove and TaskRendezvous are
 * for computer players only.
 */
class TaskAutoSupply : public Task {
    SmartPointer<UnitInfo> unit;
    /* the builder the truck has claimed, with the square it delivers from */
    SmartPointer<UnitInfo> target;
    Point stand_square;

    /* builders that the unit could not drive to, valid for the turn they were found in */
    std::vector<uint16_t> unreachable;
    int32_t unreachable_turn;
    /* no complex to refill at (or none reachable) in this turn */
    int32_t blocked_turn;
    /* the last move the unit was ordered to, a move that ends where it began has failed */
    Point last_move_from;
    Point last_move_to;
    int32_t last_move_turn;
    /* nothing to do: look again when this much time has passed or the turn is another */
    int32_t idle_turn;
    uint64_t idle_tick;

    [[nodiscard]] bool IsUnreachable(const UnitInfo* unit2);
    void MarkUnreachable(const UnitInfo* unit2);
    void ReleaseTarget();
    void Stop();
    void SetIdle();

    /* orders the move, false if the unit already tried this move from this square this turn */
    bool OrderMove(Point destination);
    bool OrderJob(UnitInfo& unit2);
    bool PickJob(bool& material_needed);
    bool Refill();

public:
    /* item 284, [WHY id]: the state of the task and the jobs it may consider, with the reasons */
    void DebugDescribe(std::vector<std::string>& lines);

    /* item 341: what the unit does or waits for, for the player */
    [[nodiscard]] AutoReasonState GetReasonState();

    explicit TaskAutoSupply(UnitInfo* unit);
    ~TaskAutoSupply() override;

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the supply truck no longer has a claim on a builder */
void AutoSupply_Release(UnitInfo* unit);

/* the builder the supply truck has claimed (drives to or supplies), nullptr if none; \p claimed_position is where it
 * stood when it was claimed */
UnitInfo* AutoSupply_GetClaimedTarget(const UnitInfo* unit, Point* claimed_position);

/* Auto is off for the supply truck: the player gave it an order, or the rule is off. Its task and claim are gone. */
void AutoSupply_Stop(UnitInfo* unit);

/* makes sure the unit has its task while Auto is on, and none otherwise */
void AutoSupply_UpdateTask(UnitInfo* unit);

/* new game or load */
void AutoSupply_Clear();

/* the trucks with Auto on as a JSON object of unit id arrays for save files, ids that are not supply trucks load as
 * none
 */
[[nodiscard]] std::string AutoSupply_SaveState();
bool AutoSupply_LoadState(const std::string& text);

#endif /* TASKAUTOSUPPLY_HPP */
