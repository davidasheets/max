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

#include "tasksupplybuilders.hpp"

#include <algorithm>
#include <format>

#include "access.hpp"
#include "ai.hpp"
#include "ailog.hpp"
#include "airules.hpp"
#include "autounits.hpp"
#include "complex.hpp"
#include "footprint.hpp"
#include "game_manager.hpp"
#include "order_gate.hpp"
#include "resource_manager.hpp"
#include "supplyrules.hpp"
#include "task_manager.hpp"
#include "taskgetmaterials.hpp"
#include "taskmove.hpp"
#include "taskobtainunits.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

namespace {

/* a truck with less goes to a store first */
constexpr int32_t TaskSupplyBuilders_LoadMin{20};

[[nodiscard]] bool IsBuilderAtWork(UnitInfo& unit, uint16_t team) {
    return unit.team == team && unit.hits > 0 && unit.IsTransferringBuilder() &&
           unit.GetOrderState() == ORDER_STATE_BUILD_IN_PROGRESS && unit.build_time > 0;
}

[[nodiscard]] SupplyBuilder GetSupplyBuilder(UnitInfo& unit) {
    const int32_t rate = std::max(1, unit.GetBuildRate());

    return {unit.storage, unit.GetBuildReserve(), unit.GetBaseValues()->GetAttribute(ATTRIB_STORAGE),
            (unit.build_time + rate - 1) / rate};
}

/* the distance to the nearest complex of the team that holds material */
[[nodiscard]] int32_t GetStoreDistance(UnitInfo& builder) {
    int32_t result = INT32_MAX;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == builder.team && (*it).hits > 0 && (*it).GetComplex() && (*it).GetComplex()->material > 0) {
            result = std::min(result, Access_GetApproximateDistance(it->Get(), &builder));
        }
    }

    return result;
}

}  // namespace

void TaskSupplyBuilders::Update(uint16_t team, SmartPointer<Task>& task) {
    const bool is_on = AiRules_MayUse(AI_RULE_AUTO_TRANSFER, team) || AiRules_MayUse(AI_RULE_AUTO_SUPPLY, team);

    if (is_on && !task) {
        task = new (std::nothrow) TaskSupplyBuilders(team);
        TaskManager.AppendTask(*task);

    } else if (!is_on && task) {
        dynamic_cast<TaskSupplyBuilders*>(task.Get())->ReleaseTrucks();
        task->RemoveSelf();
        task = nullptr;
    }
}

TaskSupplyBuilders::TaskSupplyBuilders(uint16_t team_)
    : Task(team_, nullptr, TASK_PRIORITY_SUPPLY_BUILDERS), wait_for_unit(false) {}

TaskSupplyBuilders::~TaskSupplyBuilders() {}

bool TaskSupplyBuilders::IsUnitUsable(UnitInfo& unit) { return unit.GetUnitType() == SPLYTRCK && IsNeeded(); }

std::string TaskSupplyBuilders::WriteStatusLog() const {
    return std::format("Supply builders with {} trucks.", trucks.GetCount());
}

uint8_t TaskSupplyBuilders::GetType() const { return TaskType_TaskSupplyBuilders; }

bool TaskSupplyBuilders::IsNeeded() { return static_cast<int32_t>(trucks.GetCount()) < GetWantedTrucks(); }

int32_t TaskSupplyBuilders::GetWantedTrucks() const {
    if (!AiRules_MayUse(AI_RULE_AUTO_SUPPLY, m_team)) {
        return 0;
    }

    int32_t builders{0};

    UnitsManager_MobileLandSeaUnits.ForEachRaw([this, &builders](const UnitInfo& unit) {
        if (unit.team == m_team && (unit.GetUnitType() == CONSTRCT || unit.GetUnitType() == ENGINEER)) {
            ++builders;
        }
    });

    return SupplyRules_GetWantedTrucks(builders);
}

void TaskSupplyBuilders::AddUnit(UnitInfo& unit) {
    AILOG(log, "Supply builders: add {}.", AiLog_GetUnitName(unit.GetUnitType()));

    trucks.PushBack(unit);
    unit.AddTask(this);
    Task_RemindMoveFinished(&unit);
}

void TaskSupplyBuilders::BeginTurn() {
    refused.clear();

    FillFromStores();

    if (AiRules_MayUse(AI_RULE_AUTO_SUPPLY, m_team)) {
        RequestTruck();

    } else {
        ReleaseTrucks();
    }

    RemindTurnEnd();
}

void TaskSupplyBuilders::ChildComplete(Task* task) {
    if (task->GetType() == TaskType_TaskObtainUnits) {
        wait_for_unit = false;
    }
}

void TaskSupplyBuilders::EndTurn() {
    FillFromStores();

    for (auto it = trucks.Begin(), it_end = trucks.End(); it != it_end; ++it) {
        if (Execute(*it)) {
            break;
        }
    }
}

/* Every builder in the last turns of its item takes material from the complex it works next to. A store gives to one
 * builder at a time, the others ask again the next time the task runs.
 */
void TaskSupplyBuilders::FillFromStores() {
    if (!AiRules_MayUse(AI_RULE_AUTO_TRANSFER, m_team) || GameManager_PlayMode == PLAY_MODE_UNKNOWN ||
        !GameManager_IsActiveTurn(m_team) || TaskManager_NeedToReserveRawMaterials(m_team)) {
        return;
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo& builder = *it;

        if (!IsBuilderAtWork(builder, m_team) || refused.contains({0, builder.GetId()}) ||
            TaskManager_IsRawReservedForMines(m_team, builder.GetUnitType())) {
            continue;
        }

        const SupplyBuilder data = GetSupplyBuilder(builder);

        /* the search for the store is the expensive part, a rich store shows whether it is worth it */
        if (SupplyRules_GetFillAmount(data, INT16_MAX, true) == 0) {
            continue;
        }

        int32_t available;
        UnitInfo* const store = GameManager_GetFillEmptyStorage(&builder, true, available);

        if (!store || !store->GetComplex() || store->GetOrder() == ORDER_TRANSFER) {
            continue;
        }

        Cargo materials;
        Cargo capacity;

        store->GetComplex()->GetCargoInfo(materials, capacity);

        const int32_t amount = SupplyRules_GetFillAmount(data, materials.raw, materials.raw == capacity.raw);

        if (amount <= 0) {
            continue;
        }

        /* once in a turn, whatever comes of it */
        refused.insert({0, builder.GetId()});

        if (OrderGate_AdmitRequest(store, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT) &&
            UnitsManager_IsValidPartner(store, &builder, ORDER_TRANSFER)) {
            AILOG(log, "Supply builders: {} at [{},{}] takes {} material at work.",
                  AiLog_GetUnitName(builder.GetUnitType()), builder.grid_x + 1, builder.grid_y + 1, amount);

            store->transfer_cargo = amount;

            UnitsManager_SetNewOrder(store, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT,
                                     {.parent = &builder});
        }
    }
}

void TaskSupplyBuilders::RequestTruck() {
    if (wait_for_unit || !IsNeeded() || TaskManager_NeedToReserveRawMaterials(m_team)) {
        return;
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if (IsBuilderAtWork(*it, m_team)) {
            SmartPointer<TaskObtainUnits> obtain_task(new (std::nothrow)
                                                          TaskObtainUnits(this, Point((*it).grid_x, (*it).grid_y)));

            obtain_task->AddUnit(SPLYTRCK);
            wait_for_unit = true;

            TaskManager.AppendTask(*obtain_task);

            return;
        }
    }
}

void TaskSupplyBuilders::ReleaseTrucks() {
    while (trucks.GetCount() > 0) {
        SmartPointer<UnitInfo> truck(trucks[0]);

        trucks.Remove(*truck);
        TaskManager.ClearUnitTasksAndRemindAvailable(truck.Get());
    }

    claims.clear();

    /* a request for one more truck */
    if (wait_for_unit) {
        for (auto it = TaskManager.GetTasksOfType(TaskType_TaskObtainUnits).Begin(),
                  it_end = TaskManager.GetTasksOfType(TaskType_TaskObtainUnits).End();
             it != it_end; ++it) {
            if ((*it).GetParent() == this) {
                (*it).RemoveSelf();

                break;
            }
        }

        wait_for_unit = false;
    }
}

bool TaskSupplyBuilders::IsClaimed(const UnitInfo& builder, const UnitInfo& truck) const {
    return std::any_of(claims.begin(), claims.end(), [&builder, &truck](const auto& claim) {
        return claim.second == builder.GetId() && claim.first != truck.GetId();
    });
}

void TaskSupplyBuilders::SetClaim(const UnitInfo& truck, const UnitInfo* builder) {
    std::erase_if(claims, [&truck](const auto& claim) { return claim.first == truck.GetId(); });

    if (builder) {
        claims.insert({truck.GetId(), builder->GetId()});
    }
}

UnitInfo* TaskSupplyBuilders::FindBuilder(UnitInfo& truck) {
    const int32_t speed = std::max(1, truck.GetBaseValues()->GetAttribute(ATTRIB_SPEED));
    UnitInfo* result = nullptr;
    int32_t best_gain{INT32_MIN};

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo& builder = *it;

        if (!IsBuilderAtWork(builder, m_team) || refused.contains({truck.GetId(), builder.GetId()}) ||
            IsClaimed(builder, truck)) {
            continue;
        }

        const int32_t distance = Access_GetApproximateDistance(&truck, &builder);

        if (!SupplyRules_NeedsTruck(GetSupplyBuilder(builder), distance / 2 / speed)) {
            continue;
        }

        const int32_t store_distance = GetStoreDistance(builder);

        /* next to a building of the complex the store is at hand (approximate distances are doubled, and both can take
         * 2x2 squares)
         */
        if (store_distance <= 2 * 3) {
            continue;
        }

        if (Ai_IsDangerousLocation(&truck, Point(builder.grid_x, builder.grid_y), CAUTION_LEVEL_AVOID_ALL_DAMAGE)) {
            continue;
        }

        const int32_t gain = std::min(store_distance, 1000) - distance;

        if (!result || gain > best_gain) {
            result = &builder;
            best_gain = gain;
        }
    }

    return result;
}

bool TaskSupplyBuilders::Deliver(UnitInfo& truck, UnitInfo& builder) {
    const int32_t room = builder.GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - builder.storage;
    const int32_t amount = std::min<int32_t>(truck.storage, room);

    /* one delivery to a builder in a turn, whatever comes of it */
    refused.insert({truck.GetId(), builder.GetId()});
    SetClaim(truck, nullptr);

    if (amount <= 0 || !OrderGate_AdmitRequest(&truck, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT) ||
        !UnitsManager_IsValidPartner(&truck, &builder, ORDER_TRANSFER)) {
        return false;
    }

    AILOG(log, "Supply builders: give {} material to {} at [{},{}].", amount, AiLog_GetUnitName(builder.GetUnitType()),
          builder.grid_x + 1, builder.grid_y + 1);

    truck.transfer_cargo = amount;

    UnitsManager_SetNewOrder(&truck, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT, {.parent = &builder});

    return true;
}

bool TaskSupplyBuilders::DriveTo(UnitInfo& truck, UnitInfo& builder) {
    const Footprint footprint = Access_GetUnitFootprint(&builder);
    TransporterMap map(&truck, 2, CAUTION_LEVEL_AVOID_ALL_DAMAGE);
    bool is_found{false};
    bool is_best_in_the_way{false};
    int32_t best_distance{0};
    Point best;

    for (int32_t x = footprint.ulx - 1; x <= footprint.ulx + footprint.size; ++x) {
        for (int32_t y = footprint.uly - 1; y <= footprint.uly + footprint.size; ++y) {
            if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                Footprint_Contains(footprint, x, y)) {
                continue;
            }

            const Point square(x, y);
            const int32_t distance = Access_GetSquaredDistance(&truck, square);
            const bool is_in_the_way = AutoUnits_IsBuilderPlannedSquare(&builder, square);

            if (is_found && (is_in_the_way > is_best_in_the_way ||
                             (is_in_the_way == is_best_in_the_way && distance >= best_distance))) {
                continue;
            }

            if (Access_IsAccessible(SPLYTRCK, m_team, x, y, AccessModifier_SameClassBlocks) && map.Search(square)) {
                is_found = true;
                is_best_in_the_way = is_in_the_way;
                best_distance = distance;
                best = square;
            }
        }
    }

    if (!is_found) {
        refused.insert({truck.GetId(), builder.GetId()});

        return false;
    }

    AILOG(log, "Supply builders: drive to {} at [{},{}].", AiLog_GetUnitName(builder.GetUnitType()),
          builder.grid_x + 1, builder.grid_y + 1);

    SetClaim(truck, &builder);

    SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(&truck, this, 0, CAUTION_LEVEL_AVOID_ALL_DAMAGE,
                                                                 best, &MoveFinishedCallback));

    TaskManager.AppendTask(*move_task);

    return true;
}

void TaskSupplyBuilders::MoveFinishedCallback(Task* task, UnitInfo* unit, char result) {
    TaskSupplyBuilders* const supply_task = dynamic_cast<TaskSupplyBuilders*>(task);

    if (result == TASKMOVE_RESULT_BLOCKED || result == TASKMOVE_RESULT_CANCELLED) {
        for (const auto& [truck_id, builder_id] : supply_task->claims) {
            if (truck_id == unit->GetId()) {
                supply_task->refused.insert({truck_id, builder_id});
            }
        }

        supply_task->SetClaim(*unit, nullptr);
    }

    Task_RemindMoveFinished(unit);
}

bool TaskSupplyBuilders::Execute(UnitInfo& unit) {
    if (GameManager_PlayMode == PLAY_MODE_UNKNOWN || !GameManager_IsActiveTurn(m_team) ||
        !unit.IsReadyForOrders(this) || !AiRules_MayUse(AI_RULE_AUTO_SUPPLY, m_team)) {
        return false;
    }

    if (Task_RetreatFromDanger(this, &unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE)) {
        SetClaim(unit, nullptr);

        return true;
    }

    if (unit.storage < TaskSupplyBuilders_LoadMin) {
        SetClaim(unit, nullptr);

        if (unit.speed <= 0 || TaskManager_NeedToReserveRawMaterials(m_team)) {
            return false;
        }

        SmartPointer<Task> materials_task(new (std::nothrow)
                                              TaskGetMaterials(this, &unit, TaskSupplyBuilders_LoadMin));

        TaskManager.AppendTask(*materials_task);

        return true;
    }

    while (UnitInfo* const builder = FindBuilder(unit)) {
        if (Task_IsAdjacent(builder, &unit)) {
            if (Deliver(unit, *builder)) {
                return true;
            }

        } else if (unit.speed <= 0) {
            /* it goes on in the next turn */
            SetClaim(unit, builder);

            return false;

        } else if (DriveTo(unit, *builder)) {
            return true;
        }
    }

    SetClaim(unit, nullptr);

    return false;
}

void TaskSupplyBuilders::RemoveSelf() {
    for (auto it = trucks.Begin(), it_end = trucks.End(); it != it_end; ++it) {
        (*it).RemoveTask(this);
    }

    trucks.Clear();
    claims.clear();
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskSupplyBuilders::RemoveUnit(UnitInfo& unit) {
    SetClaim(unit, nullptr);
    trucks.Remove(unit);
}
