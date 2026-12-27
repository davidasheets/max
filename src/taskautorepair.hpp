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

#ifndef TASKAUTOREPAIR_HPP
#define TASKAUTOREPAIR_HPP

#include <string>
#include <vector>

#include "autoreason.hpp"
#include "task.hpp"

/* Auto repair units (rule "auto_repair", see AutoRepair_IsOn() in repairupgrade.hpp). A repair unit of a human player
 * with one of its Auto buttons on waits until there is work it can see, drives to the nearest own unit that fits the
 * mode (repair: a damaged unit on the ground; upgrade: a unit with upgradeable attributes, only with the rule
 * "repair_upgrades" on; both buttons on: any of the two) and repairs or upgrades it. The two Auto buttons are
 * independent, so the player chooses repair, upgrade or both. Units being worked on are claimed, so two repair units
 * do not go for the same one. When its own cargo runs out the unit refills from the nearest complex that has raw
 * material, as the player's fill button does.
 *
 * Human units are moved with the move order of the unit like TaskAutoBulldozer does, TaskMove and TaskRendezvous are
 * for computer players only.
 */
class TaskAutoRepair : public Task {
    SmartPointer<UnitInfo> unit;
    /* the unit the repair unit has claimed, with the square it works from */
    SmartPointer<UnitInfo> target;
    Point stand_square;
    /* the claimed job: true = repair the target, false = upgrade it */
    bool repair_job;

    /* units that the unit could not drive to, valid for the turn they were found in */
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
    bool OrderJob(UnitInfo& unit2, bool repair);
    bool PickJob(bool& material_needed);
    bool Refill();

public:
    /* item 284, [WHY id]: the state of the task and the jobs it may consider, with the reasons */
    void DebugDescribe(std::vector<std::string>& lines);

    /* item 341: what the unit does or waits for, for the player */
    [[nodiscard]] AutoReasonState GetReasonState();

    explicit TaskAutoRepair(UnitInfo* unit);
    ~TaskAutoRepair() override;

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

/* the repair unit no longer has a claim on a unit */
void AutoRepair_Release(UnitInfo* unit);

/* the unit the repair unit has claimed (drives to or works on), nullptr if none; \p claimed_position is where it stood
 * when it was claimed */
UnitInfo* AutoRepair_GetClaimedTarget(const UnitInfo* unit, Point* claimed_position);

/* Auto is off for the repair unit: the player gave it an order, or the rule is off. Its task and claim are gone. */
void AutoRepair_Stop(UnitInfo* unit);

/* makes sure the unit has its task while one of its Auto modes is on, and none otherwise */
void AutoRepair_UpdateTask(UnitInfo* unit);

/* new game or load */
void AutoRepair_Clear();

/* the units with an Auto mode on as a JSON object of unit id arrays for save files, ids that are not repair units
 * load as none
 */
[[nodiscard]] std::string AutoRepair_SaveState();
bool AutoRepair_LoadState(const std::string& text);

#endif /* TASKAUTOREPAIR_HPP */
