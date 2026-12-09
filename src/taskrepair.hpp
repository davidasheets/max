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

#ifndef TASKREPAIR_HPP
#define TASKREPAIR_HPP

#include "task.hpp"

class TaskRepair : public Task {
    void ChooseOperator();
    void DoRepairs();
    UnitInfo* SelectRepairShop();
    void RemoveOperator();

    static void RendezvousResultCallback(Task* task, UnitInfo* unit, char result);

    int32_t rendezvous_blocked_turn{-1};

protected:
    ResourceID GetRepairShopType();
    void CreateUnitIfNeeded(ResourceID unit_type);

    SmartPointer<UnitInfo> target_unit;
    SmartPointer<UnitInfo> operator_unit;

    /* the repair unit that could not reach the target this turn: not chosen again until the next turn (the original
     * chose it again at once, made a new meeting task that failed the same way, and so on for the whole turn) */
    SmartPointer<UnitInfo> blocked_operator;
    int32_t blocked_turn{-1};

    /* repair, reload or upgrade orders given in this turn to the repair shop holding the unit: a few at most, an order
     * the shop could not carry out (no material, no gold) was given again in every round of the end of the turn */
    int32_t stored_orders_turn{-1};
    int32_t stored_orders{0};

    /* Give up repairs: the turn of the last check of the stored unit, the turns in a row it did not change (hits,
     * ammunition, upgrade wanted) and what it looked like then; gave_up when the shop was given up */
    int32_t stall_turn{-1};
    int32_t stall_count{0};
    int32_t stall_hits{-1};
    int32_t stall_ammo{-1};
    bool stall_upgrade{false};
    bool gave_up{false};

    bool HasGivenUp();

public:
    TaskRepair(UnitInfo* unit);
    ~TaskRepair();

    bool IsUnitTransferable(UnitInfo& unit);
    std::string WriteStatusLog() const;
    Rect* GetBounds(Rect* bounds);
    uint8_t GetType() const;
    void Init();
    void BeginTurn();
    void EndTurn();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);

    virtual void SelectOperator();
    virtual int32_t GetTurnsToComplete();
    virtual bool IsInPerfectCondition();
    virtual void CreateUnit();
    virtual void IssueOrder();
};

/* true for 10 turns after a repair, reload or upgrade task gave up a unit stored in a shop (Give up repairs), see
 * TaskManager::FindTaskForUnit
 */
bool TaskRepair_IsGivenUp(UnitInfo* unit);

#endif /* TASKREPAIR_HPP */
