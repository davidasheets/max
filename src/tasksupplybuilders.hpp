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

#ifndef TASKSUPPLYBUILDERS_HPP
#define TASKSUPPLYBUILDERS_HPP

#include <set>
#include <utility>

#include "task.hpp"

/* Supplies the builders of a computer player with material while they work (item 366), so that they do not have to go
 * for it between two items. Two rules of the player decide what it does, see airules.hpp:
 * - auto_transfer: a store fills the builders that work next to its complex in the last turns of their item.
 * - auto_supply: supply trucks drive to builders that work away from every store.
 * The team has the task only while one of them is on: a task that does nothing changes the order of the others too.
 */
class TaskSupplyBuilders : public Task {
    SmartList<UnitInfo> trucks;
    bool wait_for_unit;
    /* the pairs of truck and builder that led to nothing in this turn */
    std::set<std::pair<uint16_t, uint16_t>> refused;
    /* the builder each truck works for */
    std::set<std::pair<uint16_t, uint16_t>> claims;

    static void MoveFinishedCallback(Task* task, UnitInfo* unit, char result);

    void FillFromStores();
    void RequestTruck();
    void ReleaseTrucks();
    [[nodiscard]] int32_t GetWantedTrucks() const;
    [[nodiscard]] bool IsClaimed(const UnitInfo& builder, const UnitInfo& truck) const;
    void SetClaim(const UnitInfo& truck, const UnitInfo* builder);
    /* the builder that saves most by a delivery of the truck, nullptr if there is none */
    UnitInfo* FindBuilder(UnitInfo& truck);
    bool Deliver(UnitInfo& truck, UnitInfo& builder);
    bool DriveTo(UnitInfo& truck, UnitInfo& builder);

public:
    /* the turn of a computer team begins: \p task is made or ended as the rules want it */
    static void Update(uint16_t team, SmartPointer<Task>& task);

    TaskSupplyBuilders(uint16_t team);
    ~TaskSupplyBuilders();

    bool IsUnitUsable(UnitInfo& unit);
    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    bool IsNeeded();
    void AddUnit(UnitInfo& unit);
    void BeginTurn();
    void ChildComplete(Task* task);
    void EndTurn();
    bool Execute(UnitInfo& unit);
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

#endif /* TASKSUPPLYBUILDERS_HPP */
