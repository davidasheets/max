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

#include "tasktransport.hpp"

#include <format>
#include <unordered_set>
#include <vector>

#include "access.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "game_manager.hpp"
#include "remote.hpp"
#include "task_manager.hpp"
#include "taskdump.hpp"
#include "transportmatch.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

TaskTransport::TaskTransport(TaskMove* task_move_, ResourceID transporter)
    : Task(task_move_->GetTeam(), nullptr, task_move_->GetPriority()) {
    transporter_unit_type = transporter;
    task_move = task_move_;
    waypoint = task_move_->GetTransporterWaypoint();
    is_asking_clients = false;
    move_tasks.PushBack(*task_move_);
    task_move_->GetPassenger()->AddDelayedTask(this);
}

/* units a computer transport let out in this turn: not loaded again before the next turn. A unit let out at a square
 * from which its path still needed the transport boarded again at once and was let out at the same square, every round
 * of the end of the turn, until the round limit ended the turn.
 */
static std::vector<SmartPointer<UnitInfo>> TaskTransport_UnloadedUnits;
static int32_t TaskTransport_UnloadedTurn{-1};

static std::vector<SmartPointer<UnitInfo>> TaskTransport_IdleTransporters;
static int32_t TaskTransport_IdleTurn{-1};

bool TaskTransport_IsIdleThisTurn(const UnitInfo* const transporter) {
    if (TaskTransport_IdleTurn != GameManager_TurnCounter) {
        return false;
    }

    for (const auto& idle : TaskTransport_IdleTransporters) {
        if (idle.Get() == transporter) {
            return true;
        }
    }

    return false;
}

static void TaskTransport_MarkIdle(UnitInfo* const transporter) {
    if (TaskTransport_IdleTurn != GameManager_TurnCounter) {
        TaskTransport_IdleTransporters.clear();
        TaskTransport_IdleTurn = GameManager_TurnCounter;
    }

    TaskTransport_IdleTransporters.emplace_back(transporter);
}

static bool TaskTransport_IsUnloadedThisTurn(const UnitInfo* const unit) {
    if (TaskTransport_UnloadedTurn != GameManager_TurnCounter) {
        return false;
    }

    for (const auto& unloaded : TaskTransport_UnloadedUnits) {
        if (unloaded.Get() == unit) {
            return true;
        }
    }

    return false;
}

static void TaskTransport_MarkUnloaded(UnitInfo* const unit) {
    if (TaskTransport_UnloadedTurn != GameManager_TurnCounter) {
        TaskTransport_UnloadedUnits.clear();
        TaskTransport_UnloadedTurn = GameManager_TurnCounter;
    }

    TaskTransport_UnloadedUnits.emplace_back(unit);
}

TaskTransport::~TaskTransport() {}

void TaskTransport::AddClients(SmartList<TaskMove>* list) {
    if (unit_transporter && unit_transporter->storage) {
        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).GetOrder() == ORDER_IDLE && unit_transporter == (*it).GetParent() && (*it).team == m_team) {
                if (!(*it).GetTask() || (*it).GetTask()->GetType() != TaskType_TaskMove) {
                    TaskMove* task = new (std::nothrow) TaskMove(it->Get(), &TaskTransport_MoveFinishedCallback);

                    TaskManager.AppendTask(*task);
                }

                SDL_assert((*it).GetTask()->GetType() == TaskType_TaskMove);
                SDL_assert(unit_transporter->storage >= 0);

                list->PushBack(*dynamic_cast<TaskMove*>((*it).GetTask()));

                if (list->GetCount() == static_cast<uint32_t>(unit_transporter->storage)) {
                    return;
                }
            }
        }
    }
}

/* The moves that another transport of the team with a live transporter already serves. Item 195: gathered once per
 * search of new clients instead of a walk of all tasks for every unit looked at; nothing in that search changes the
 * clients or transporters of the other transports.
 */
static std::unordered_set<const TaskMove*> TaskTransport_GetClaimedByOthers(const TaskTransport* self) {
    std::unordered_set<const TaskMove*> claimed;
    const uint16_t team = self->GetTeam();

    TaskManager.GetTasksOfType(TaskType_TaskTransport).ForEachRaw([&](Task& task) {
        if (task.GetTeam() != team) {
            return;
        }

        TaskTransport* const other = dynamic_cast<TaskTransport*>(&task);

        if (other && other != self && other->HasActiveTransporter()) {
            other->AddClaimedMoves(claimed);
        }
    });

    return claimed;
}

void TaskTransport::AddClaimedMoves(std::unordered_set<const TaskMove*>& claimed) const {
    for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
        claimed.insert(it->Get());
    }
}

bool TaskTransport::HasActiveTransporter() const { return unit_transporter && unit_transporter->hits > 0; }

bool TaskTransport::CanServeTransporter(UnitInfo* transporter) const {
    if (!transporter || transporter->hits <= 0 || transporter->GetUnitType() != transporter_unit_type ||
        TaskTransport_IsIdleThisTurn(transporter)) {
        return false;
    }

    if (transporter_unit_type == AIRTRANS) {
        return move_tasks.GetCount() > 0;
    }

    if (move_tasks.GetCount() == 0) {
        return false;
    }

    TransporterMap map(transporter, 1,
                       transporter_unit_type == CLNTRANS ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE
                                                         : CAUTION_LEVEL_AVOID_ALL_DAMAGE);

    for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
        UnitInfo* const passenger = (*it).GetPassenger();

        if (passenger && passenger->hits > 0 && passenger->GetOrder() != ORDER_IDLE &&
            (*it).GetTransporterType() != INVALID_ID &&
            TransportMatch_CanCarry(transporter_unit_type, passenger->GetUnitType()) &&
            !TaskTransport_IsUnloadedThisTurn(passenger) && TaskTransport_Search(transporter, passenger, &map)) {
            return true;
        }
    }

    return false;
}

bool TaskTransport::WillTransportNewClient(TaskMove* task) {
    if (!task || !task->GetPassenger()) {
        return false;
    }

    UnitInfo* const passenger = task->GetPassenger();

    if (!TransportMatch_CanCarry(transporter_unit_type, passenger->GetUnitType())) {
        return false;
    }

    if (unit_transporter && unit_transporter->hits <= 0) {
        return false;
    }

    const int32_t max_storage =
        unit_transporter
            ? unit_transporter->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)
            : UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], transporter_unit_type)
                  ->GetAttribute(ATTRIB_STORAGE);
    const int32_t loaded_count = unit_transporter ? unit_transporter->storage : 0;

    if (!TransportMatch_HasCapacity(max_storage, loaded_count, static_cast<int32_t>(move_tasks.GetCount()))) {
        return false;
    }

    if (!unit_transporter) {
        return true;
    }

    if (transporter_unit_type != AIRTRANS) {
        TransporterMap map(&*unit_transporter, 1,
                           transporter_unit_type == CLNTRANS ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE
                                                             : CAUTION_LEVEL_AVOID_ALL_DAMAGE);

        if (!TaskTransport_Search(&*unit_transporter, passenger, &map)) {
            return false;
        }
    }

    if (move_tasks.GetCount() == 0 && unit_transporter->storage == 0) {
        return true;
    }

    const Point position(unit_transporter->grid_x, unit_transporter->grid_y);
    const int32_t distance =
        Access_GetApproximateDistance(unit_transporter->grid_x - passenger->grid_x,
                                      unit_transporter->grid_y - passenger->grid_y);

    for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
        if ((*it).GetPassenger()) {
            UnitInfo* const existing = (*it).GetPassenger();
            const int32_t distance2 =
                Access_GetApproximateDistance(unit_transporter->grid_x - existing->grid_x,
                                              unit_transporter->grid_y - existing->grid_y);

            if (distance2 < distance) {
                return false;
            }
        }
    }

    if (unit_transporter->storage > 0) {
        SmartList<TaskMove> moves;

        AILOG(log, "Task Transport: Will Transport ");

        AddClients(&moves);

        for (auto it = moves.Begin(), it_end = moves.End(); it != it_end; ++it) {
            if ((*it).GetPassenger()) {
                const int32_t distance2 = Access_GetApproximateDistance(position, (*it).GetDestination());

                if (distance2 < distance) {
                    AILOG_LOG(log, "FALSE");

                    return false;
                }
            }
        }

        AILOG_LOG(log, "TRUE");
    }

    return true;
}

bool TaskTransport::ChooseNewTask() {
    int32_t best_score{INT32_MAX};
    bool picked_opportunistic{false};
    bool result;

    AILOG(log, "Transport: Choose New Task.");

    if (unit_transporter) {
        const Point position(unit_transporter->grid_x, unit_transporter->grid_y);
        const int32_t max_storage = unit_transporter->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
        const int32_t loaded_count = unit_transporter->storage;
        const ResourceID t_type = unit_transporter->GetUnitType();

        task_move = nullptr;

        if (loaded_count < max_storage) {
            TransporterMap map(&*unit_transporter, 1,
                               t_type == CLNTRANS ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE
                                                  : CAUTION_LEVEL_AVOID_ALL_DAMAGE);

            if (move_tasks.GetCount()) {
                for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
                    UnitInfo* const passenger = (*it).GetPassenger();

                    if (passenger && passenger->hits > 0 && passenger->GetOrder() != ORDER_IDLE &&
                        (*it).GetTransporterType() != INVALID_ID &&
                        TransportMatch_CanCarry(t_type, passenger->GetUnitType())) {
                        if (!TaskTransport_Search(&*unit_transporter, passenger, &map)) {
                            /* unreachable by this transport (e.g. disconnected ocean): release so another transport can
                             * serve it */
                            RemoveClient(it->Get());
                            continue;
                        }

                        if (!TaskTransport_IsUnloadedThisTurn(passenger) &&
                            (t_type == AIRTRANS || passenger->speed > 0)) {
                            const int32_t sq_dist = Access_GetSquaredDistance(passenger, position);
                            const int32_t score = TransportMatch_Score(false, sq_dist, loaded_count, max_storage);

                            if (!task_move || score < best_score) {
                                best_score = score;
                                task_move = it->Get();
                                picked_opportunistic = false;
                            }
                        }

                    } else {
                        if (passenger) {
                            passenger->RemoveDelayedTask(this);
                        }

                        move_tasks.Remove(*it);
                    }
                }
            }

            if (TransportMatch_HasCapacity(max_storage, loaded_count, static_cast<int32_t>(move_tasks.GetCount()))) {
                std::unordered_set<const TaskMove*> claimed_by_others;
                bool claimed_by_others_ready = false;
                const auto is_claimed_by_other = [&](const TaskMove* move) {
                    if (!claimed_by_others_ready) {
                        claimed_by_others = TaskTransport_GetClaimedByOthers(this);
                        claimed_by_others_ready = true;
                    }

                    return claimed_by_others.contains(move);
                };

                for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == m_team && ((*it).flags & MOBILE_LAND_UNIT) && (*it).GetUnitType() != SURVEYOR &&
                        TransportMatch_CanCarry(t_type, (*it).GetUnitType())) {
                        if ((*it).GetTask() && (*it).GetTask()->GetType() == TaskType_TaskMove &&
                            UnitsManager_IsWaitingPassenger(&*unit_transporter, it->Get()) &&
                            !TaskTransport_IsUnloadedThisTurn(it->Get())) {
                            TaskMove* move = dynamic_cast<TaskMove*>((*it).GetTask());

                            if (TransportMatch_CanPickupNow(t_type, (*it).speed,
                                                            move->GetTransporterType() != INVALID_ID) &&
                                !IsClient(move) && !is_claimed_by_other(move)) {
                                const int32_t sq_dist = Access_GetSquaredDistance(it->Get(), position);
                                const int32_t score = TransportMatch_Score(false, sq_dist, loaded_count, max_storage);

                                if (!task_move || score < best_score) {
                                    if (TaskTransport_Search(&*unit_transporter, it->Get(), &map)) {
                                        task_move = move;
                                        best_score = score;
                                        picked_opportunistic = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        if (loaded_count > 0) {
            SmartList<TaskMove> moves;

            AddClients(&moves);

            for (auto it = moves.Begin(), it_end = moves.End(); it != it_end; ++it) {
                if ((*it).GetPassenger()) {
                    const int32_t sq_dist = Access_GetSquaredDistance(position, (*it).GetDestination());
                    const int32_t score = TransportMatch_Score(true, sq_dist, loaded_count, max_storage);

                    if (!task_move || score < best_score) {
                        best_score = score;
                        task_move = it->Get();
                        picked_opportunistic = false;
                    }

                } else {
                    moves.Remove(*it);
                }
            }
        }

        if (task_move) {
            if (picked_opportunistic && !IsClient(task_move.Get()) && task_move->GetPassenger()) {
                move_tasks.PushBack(*task_move);
                task_move->GetPassenger()->AddDelayedTask(this);
            }

            AILOG_LOG(log, "Transport: moving to drop off {}.",
                      ResourceManager_GetUnit(task_move->GetPassenger()->GetUnitType()).GetSingularName().data());

            result = true;

        } else {
            SmartPointer<Task> task(this);

            TaskTransport_MarkIdle(&*unit_transporter);

            TaskManager.ClearUnitTasksAndRemindAvailable(&*unit_transporter);

            unit_transporter = nullptr;

            if (task_obtain_units) {
                task_obtain_units->RemoveSelf();
                task_obtain_units = nullptr;
            }

            AILOG_LOG(log, "Transport Task Removed.");

            TaskManager.RemoveTask(*this);

            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskTransport::IsClient(TaskMove* move) {
    bool result{false};

    for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
        if (it->Get() == move) {
            result = true;
            break;
        }
    }

    return result;
}

void TaskTransport::AddClient(TaskMove* move) {
    if (IsClient(move)) {
        return;
    }

    AILOG(log, "Transport: Add Client {}.",
          ResourceManager_GetUnit(move->GetPassenger()->GetUnitType()).GetSingularName().data());

    move_tasks.PushBack(*move);
    move->GetPassenger()->AddDelayedTask(this);

    const bool had_active = task_move != nullptr;
    const bool active_loaded =
        had_active && task_move->GetPassenger() && task_move->GetPassenger()->GetOrder() == ORDER_IDLE;

    if (!task_move) {
        task_move = move;
    }

    if (unit_transporter) {
        if (TransportMatch_ShouldInterruptForNewClient(had_active, active_loaded)) {
            Task_RemoveMovementTasks(&*unit_transporter);
            Task_RemindMoveFinished(&*unit_transporter, true);
        }

    } else {
        AILOG_LOG(log, "Waiting for transport.");
    }
}

void TaskTransport::RemoveClient(TaskMove* move) {
    if (move->GetPassenger()) {
        if (move->GetPassenger()->GetOrder() != ORDER_IDLE) {
            move->RemoveTransport();
        }

        move->GetPassenger()->RemoveDelayedTask(this);
    }

    move_tasks.Remove(*move);
}

/* A client whose move ended leaves the transport. A transport left without a transporter and without clients keeps
 * its request for a transporter until its turn start, as a client that leaves often comes back with a new move in
 * the same turn.
 */
void TaskTransport::WithdrawClient(TaskMove* move) {
    if (IsClient(move)) {
        AILOG(log, "Transport: withdraw client {}.",
              ResourceManager_GetUnit(move->GetPassenger()->GetUnitType()).GetSingularName().data());

        if (task_move.Get() == move) {
            waypoint = move->GetTransporterWaypoint();
        }

        RemoveClient(move);

        if (task_move.Get() == move) {
            task_move = nullptr;

            if (unit_transporter) {
                EndTransporterMoves();
                Task_RemindMoveFinished(&*unit_transporter, true);
            }
        }

        if (!unit_transporter && move_tasks.GetCount() == 0) {
            AILOG_LOG(log, "Transport waits for a client until its turn start.");
        }
    }
}

/* Ends the moves that the transport gave its transporter. Task_RemoveMovementTasks() leaves alone the moves of an idle
 * unit, but a transporter that rides in another transporter is idle too, and its move would come back to a transport
 * without a current client.
 */
void TaskTransport::EndTransporterMoves() {
    if (unit_transporter->GetOrder() == ORDER_IDLE) {
        SmartList<Task> moves;

        for (auto it = unit_transporter->GetTasks().Begin(), it_end = unit_transporter->GetTasks().End(); it != it_end;
             ++it) {
            if ((*it).GetType() == TaskType_TaskMove && (*it).GetParent() == this) {
                moves.PushBack(*it);
            }
        }

        for (auto it = moves.Begin(), it_end = moves.End(); it != it_end; ++it) {
            unit_transporter->RemoveTask(it->Get(), false);
            (*it).RemoveUnit(*unit_transporter);
        }

    } else {
        Task_RemoveMovementTasks(&*unit_transporter);
    }
}

void TaskTransport::MoveFinishedCallback1(Task* task, UnitInfo* unit, char result) {
    if (result == TASKMOVE_RESULT_SUCCESS) {
        Task_RemindMoveFinished(unit, unit->speed > 0);

    } else if (result == TASKMOVE_RESULT_BLOCKED) {
        TaskTransport* transport = dynamic_cast<TaskTransport*>(task);

        transport->RemoveClient(transport->task_move.Get());
        transport->ChooseNewTask();
    }
}

void TaskTransport::MoveFinishedCallback2(Task* task, UnitInfo* unit, char result) {
    if (result == TASKMOVE_RESULT_SUCCESS) {
        Task_RemindMoveFinished(unit, unit->speed > 0);

    } else if (result == TASKMOVE_RESULT_BLOCKED) {
        TaskTransport* transport = dynamic_cast<TaskTransport*>(task);

        if (transport->task_move->GetPassenger() && TaskDump_HasFailedThisTurn(&*transport->unit_transporter)) {
            AILOG(log, "Transport: no place to unload was found in this turn, wait.");

        } else if (transport->task_move->GetPassenger()) {
            AILOG(
                log, "Transport: dump client {}.",
                ResourceManager_GetUnit(transport->task_move->GetPassenger()->GetUnitType()).GetSingularName().data());

            SmartPointer<Task> dump =
                new (std::nothrow) TaskDump(transport, &*transport->task_move, &*transport->unit_transporter);

            TaskManager.AppendTask(*dump);

        } else {
            AILOG(log, "Transport: move task without passenger.");

            transport->RemoveClient(transport->task_move.Get());
            transport->ChooseNewTask();
        }
    }
}

bool TaskTransport::IsUnitTransferable(UnitInfo& unit) { return unit_transporter != unit; }

std::string TaskTransport::WriteStatusLog() const {
    std::string result = "Transport units: ";

    if (unit_transporter || !task_obtain_units) {
        if (task_move && task_move->GetPassenger()) {
            if (task_move->GetPassenger()->GetOrder() == ORDER_IDLE) {
                if (unit_transporter && unit_transporter->storage > 0) {
                    char unit_name[40];

                    task_move->GetPassenger()->GetDisplayName(unit_name, sizeof(unit_name));

                    result = std::format("Transport units: drop off {} at [{},{}]", unit_name,
                                         task_move->GetDestination().x + 1, task_move->GetDestination().y + 1);
                }

            } else {
                char unit_name[40];

                task_move->GetPassenger()->GetDisplayName(unit_name, sizeof(unit_name));

                result = std::format("Transport units: pick up {} at [{},{}]", unit_name,
                                     task_move->GetPassenger()->grid_x + 1, task_move->GetPassenger()->grid_y + 1);
            }

        } else {
            result += " doing nothing. ";
        }

    } else {
        result = std::format("Transport units: Waiting for {}.",
                             ResourceManager_GetUnit(transporter_unit_type).GetSingularName().data());
    }

    return result;
}

Rect* TaskTransport::GetBounds(Rect* bounds) {
    if (unit_transporter) {
        bounds->ulx = unit_transporter->grid_x;
        bounds->uly = unit_transporter->grid_y;
        bounds->lrx = bounds->ulx + 1;
        bounds->lry = bounds->uly + 1;

    } else if (task_move) {
        bounds->ulx = task_move->GetTransporterWaypoint().x;
        bounds->uly = task_move->GetTransporterWaypoint().y;
        bounds->lrx = bounds->ulx + 1;
        bounds->lry = bounds->uly + 1;

    } else {
        bounds->ulx = waypoint.x;
        bounds->uly = waypoint.y;
        bounds->lrx = bounds->ulx + 1;
        bounds->lry = bounds->uly + 1;
    }

    return bounds;
}

uint8_t TaskTransport::GetType() const { return TaskType_TaskTransport; }

/* A transport without a transporter needs one, also while it waits for a client to come back.
 */
bool TaskTransport::IsNeeded() { return !unit_transporter; }

/* A transport has no parent, it is as urgent as the units that wait for it. A unit that works for the transport
 * itself, on the way to build the factory of its transporter, adds nothing: asked again, the transport says no.
 */
bool TaskTransport::IsUrgent() {
    bool result = false;

    if (!is_asking_clients) {
        is_asking_clients = true;

        for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end && !result; ++it) {
            result = (*it).IsUrgent();
        }

        is_asking_clients = false;
    }

    return result;
}

void TaskTransport::AddUnit(UnitInfo& unit) {
    AILOG(log, "Transport: Add {}.", ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data());

    if (!unit_transporter && unit.GetUnitType() == transporter_unit_type) {
        unit_transporter = unit;
        unit_transporter->AddTask(this);
        if (ChooseNewTask()) {
            Task_RemindMoveFinished(&unit, true);
        }
    }
}

void TaskTransport::Init() {
    if (unit_transporter) {
        AILOG(log, "Transport: Begin.");

        unit_transporter->AddTask(this);

    } else {
        task_obtain_units = new (std::nothrow) TaskObtainUnits(this, task_move->GetTransporterWaypoint());

        task_obtain_units->AddUnit(transporter_unit_type);

        TaskManager.AppendTask(*task_obtain_units);
    }
}

/* A transport that still has neither a transporter nor clients at its turn start ends together with its request for
 * a transporter.
 */
void TaskTransport::BeginTurn() {
    if (!unit_transporter && move_tasks.GetCount() == 0) {
        AILOG(log, "Transport: no client came back, Transport Task Removed.");

        RemoveSelf();

    } else {
        EndTurn();
    }
}

void TaskTransport::ChildComplete(Task* task) {
    AILOG(log, "Transport: Child Complete: ");

    if (task->GetType() == TaskType_TaskMove) {
        TaskMove* move = dynamic_cast<TaskMove*>(task);

        if (move->GetPassenger()) {
            move->GetPassenger()->RemoveDelayedTask(this);
        }

        move_tasks.Remove(*move);

        if (&*task_move == task) {
            if (unit_transporter) {
                AILOG_LOG(log, "client {}",
                          ResourceManager_GetUnit(task_move->GetPassenger()->GetUnitType()).GetSingularName().data());

                Task_RemoveMovementTasks(&*unit_transporter);
                Task_RemindMoveFinished(&*unit_transporter, true);
            }

            task_move = nullptr;

        } else {
            AILOG_LOG(log, "secondary client.");
        }
    }

    if (&*task_obtain_units == task) {
        AILOG_LOG(log, "obtainer.");

        task_obtain_units = nullptr;
    }
}

void TaskTransport::EndTurn() {
    AILOG(log, "Transport: End Turn.");

    if (unit_transporter && unit_transporter->IsReadyForOrders(this)) {
        Execute(*unit_transporter);
    }
}

// a transporter that arrives starts its work in AddUnit()
bool TaskTransport::IsEndTurnNeeded() { return unit_transporter != nullptr; }

bool TaskTransport::Execute(UnitInfo& unit) {
    bool result;

    if (unit_transporter == &unit && unit.IsReadyForOrders(this)) {
        AILOG(log, "Transport: Move Finished.");

        if (Task_RetreatFromDanger(this, &unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE)) {
            result = true;

        } else if (ChooseNewTask()) {
            int32_t distance = (transporter_unit_type == AIRTRANS) ? 0 : 3;

            if (task_move->GetPassenger()->GetOrder() == ORDER_IDLE) {
                if (unit.storage > 0) {
                    const Point destination = task_move->GetDestination();

                    if (destination.x >= 0 && destination.y >= 0) {
                        if (Access_GetSquaredDistance(unit_transporter.Get(), destination) <= distance) {
                            UnloadUnit(task_move->GetPassenger());

                        } else {
                            SmartPointer<Task> move = new (std::nothrow) TaskMove(
                                &*unit_transporter, this, distance,
                                unit_transporter->GetUnitType() == CLNTRANS ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE
                                                                            : CAUTION_LEVEL_AVOID_ALL_DAMAGE,
                                destination, &MoveFinishedCallback2);

                            TaskManager.AppendTask(*move);
                        }

                        result = true;

                    } else {
                        result = false;
                    }

                } else {
                    result = false;
                }

            } else {
                SmartPointer<UnitInfo> passenger(task_move->GetPassenger());
                Point position = task_move->GetTransporterWaypoint();
                Point line_distance;

                if (UnitsManager_IsWaitingPassenger(&*unit_transporter, &*passenger)) {
                    if (Access_GetApproximateDistance(&*unit_transporter, &*passenger) > distance) {
                        // a passenger without a planned waypoint is met where it stands
                        if (unit_transporter->GetUnitType() == AIRTRANS ||
                            unit_transporter->GetUnitType() == CLNTRANS || position.x < 0 || position.y < 0) {
                            position.x = passenger->grid_x;
                            position.y = passenger->grid_y;
                        }

                        line_distance.x = position.x - unit_transporter->grid_x;
                        line_distance.y = position.y - unit_transporter->grid_y;

                        if (line_distance.x * line_distance.x + line_distance.y * line_distance.y > distance) {
                            SmartPointer<Task> move = new (std::nothrow)
                                TaskMove(&*unit_transporter, this, distance, CAUTION_LEVEL_AVOID_ALL_DAMAGE, position,
                                         &MoveFinishedCallback1);

                            TaskManager.AppendTask(*move);

                            result = true;

                        } else {
                            result = false;
                        }

                    } else {
                        LoadUnit(task_move->GetPassenger());

                        result = true;
                    }

                } else {
                    result = false;
                }
            }

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void TaskTransport::RemoveSelf() {
    for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
        if ((*it).GetPassenger()) {
            (*it).GetPassenger()->RemoveDelayedTask(this);
        }
    }

    move_tasks.Clear();

    if (unit_transporter) {
        TaskManager.ClearUnitTasksAndRemindAvailable(&*unit_transporter);
    }

    if (task_obtain_units) {
        task_obtain_units->RemoveSelf();
    }

    unit_transporter = nullptr;
    task_move = nullptr;
    task_obtain_units = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskTransport::RemoveUnit(UnitInfo& unit) {
    if (unit_transporter == &unit) {
        AILOG(log, "Transport: Remove {}.", ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data());

        for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
            RemoveClient(it->Get());
        }

        move_tasks.Clear();

        TaskManager.RemoveTask(*this);
    }
}

void TaskTransport::EventUnitLoaded(UnitInfo& unit1, UnitInfo& unit2) {
    if (unit_transporter == &unit1) {
        AILOG(log, "Transport: {} Loaded.", ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data());

        for (auto it = move_tasks.Begin(), it_end = move_tasks.End(); it != it_end; ++it) {
            if ((*it).GetPassenger() == &unit2) {
                unit2.RemoveDelayedTask(this);
                move_tasks.Remove(*it);
                break;
            }
        }

        Task_RemindMoveFinished(&unit1, true);
    }
}

void TaskTransport::EventUnitUnloaded(UnitInfo& unit1, UnitInfo& unit2) {
    AILOG(log, "Transport: {} Unloaded.", ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data());

    TaskTransport_EndRide(unit1, unit2);
}

void TaskTransport::EventZoneCleared(Zone* zone, bool status) {
    if (status && unit_transporter && unit_transporter->GetOrder() == ORDER_AWAIT) {
        Task_RemindMoveFinished(&*unit_transporter);
    }
}

bool TaskTransport_Search(UnitInfo* transporter, UnitInfo* client, TransporterMap* map) {
    if (!transporter || !client) {
        return false;
    }

    SmartPointer<TaskMove> move(dynamic_cast<TaskMove*>(client->GetTask()));

    if (!move) {
        return false;
    }

    Point destination = move->GetDestination();
    Point position(client->grid_x, client->grid_y);
    bool result;

    if (destination.x >= 0) {
        if (transporter->GetUnitType() != CLNTRANS ||
            (client->GetUnitType() == INFANTRY || client->GetUnitType() == COMMANDO)) {
            if (position.x != destination.x || position.y != destination.y) {
                if (map->Search(position)) {
                    if (transporter->GetUnitType() == AIRTRANS) {
                        result = map->Search(destination);

                    } else {
                        Rect bounds;
                        Point site;

                        rect_init(&bounds, std::max(0, destination.x - 1), std::max(0, destination.y - 1),
                                  std::min(static_cast<int32_t>(ResourceManager_MapSize.x), destination.x + 2),
                                  std::min(static_cast<int32_t>(ResourceManager_MapSize.y), destination.y + 2));

                        for (site.x = bounds.ulx; site.x < bounds.lrx; ++site.x) {
                            for (site.y = bounds.uly; site.y < bounds.lry; ++site.y) {
                                if (map->Search(site)) {
                                    return true;
                                }
                            }
                        }

                        result = false;
                    }

                } else {
                    result = false;
                }

            } else {
                result = false;
            }

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void TaskTransport_MoveFinishedCallback(Task* task, UnitInfo* unit, char result) {
    if (result == TASKMOVE_RESULT_SUCCESS) {
        Task_RemindMoveFinished(unit, unit->speed > 0 ? true : false);
    }
}

bool TaskTransport_FindPassenger(UnitInfo& transporter, UnitInfo** passenger, Point* destination) {
    int32_t minimum_distance = INT32_MAX;
    bool result = false;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetOrder() == ORDER_IDLE && (*it).GetParent() == &transporter && (*it).team == transporter.team) {
            if (!(*it).GetTask() || (*it).GetTask()->GetType() != TaskType_TaskMove) {
                SmartPointer<Task> move(new (std::nothrow) TaskMove(it->Get(), &TaskTransport_MoveFinishedCallback));

                TaskManager.AppendTask(*move);
            }

            SDL_assert((*it).GetTask()->GetType() == TaskType_TaskMove);

            const Point site = dynamic_cast<TaskMove*>((*it).GetTask())->GetDestination();
            const int32_t distance = Access_GetSquaredDistance(&transporter, site);

            if (site.x >= 0 && distance < minimum_distance) {
                *passenger = it->Get();
                *destination = site;
                minimum_distance = distance;
                result = true;
            }
        }
    }

    return result;
}

void TaskTransport_EndRide(UnitInfo& transporter, UnitInfo& client) {
    if (client.GetTask() && client.GetTask()->GetType() == TaskType_TaskMove) {
        dynamic_cast<TaskMove*>(client.GetTask())->EndRide();
    }

    Task_RemindMoveFinished(&client, true);
    Task_RemindMoveFinished(&transporter);
}

void TaskTransport_FinishTransport(Task* const task, UnitInfo* const transporter, UnitInfo* const client, Point site) {
    if (GameManager_IsActiveTurn(task->GetTeam())) {
        AILOG(log, "TaskAssistMove: Unload {}.",
              ResourceManager_GetUnit(client->GetUnitType()).GetSingularName().data());

        auto unit_in_the_way = Access_GetTeamUnit(site.x, site.y, task->GetTeam(), MOBILE_SEA_UNIT | MOBILE_LAND_UNIT);

        if (unit_in_the_way) {
            SDL_assert(client->GetTask()->GetType() == TaskType_TaskMove);

            TaskMove* const move = dynamic_cast<TaskMove*>(client->GetTask());

            /* a landing zone the clear zone task did not clear within a whole turn holds a unit it cannot move */
            if (move->IsLandingZoneOverdue()) {
                if (move->ChangeDropOff()) {
                    AILOG_LOG(log, "Landing zone [{},{}] not cleared, drop off moved to [{},{}].", site.x + 1,
                              site.y + 1, move->GetDestination().x + 1, move->GetDestination().y + 1);

                    Task_RemindMoveFinished(transporter);

                } else {
                    AILOG_LOG(log, "Landing zone [{},{}] not cleared, no other drop off.", site.x + 1, site.y + 1);
                }

            } else if (Task_IsReadyToTakeOrders(unit_in_the_way)) {
                SmartPointer<Zone> zone = new (std::nothrow) Zone(client, task);

                AILOG_LOG(log, "Must clear landing zone first.");

                zone->Add(&site);

                AiPlayer_Teams[task->GetTeam()].ClearZone(zone.Get());
            }

        } else if (Access_IsAccessible(client->GetUnitType(), task->GetTeam(), site.x, site.y,
                                       AccessModifier_SameClassBlocks)) {
            TaskTransport_MarkUnloaded(client);

            if (transporter->GetUnitType() == AIRTRANS) {
                UnitsManager_SetNewOrder(transporter, ORDER_REQUEST_COMMAND, ORDER_UNLOAD, ORDER_STATE_INIT,
                                         {.parent = client, .move_to = site});

            } else {
                UnitsManager_SetNewOrder(transporter, ORDER_REQUEST_COMMAND, ORDER_ACTIVATE,
                                         ORDER_STATE_EXECUTING_ORDER, {.parent = client, .move_to = site});
            }

        } else {
            SDL_assert(client->GetTask()->GetType() == TaskType_TaskMove);

            dynamic_cast<TaskMove*>(client->GetTask())->SetDestination(Point(-1, -1));
        }
    }
}

bool TaskTransport::LoadUnit(UnitInfo* unit) {
    bool result;

    if (unit_transporter && unit_transporter->IsReadyForOrders(this) && GameManager_IsActiveTurn(m_team)) {
        AILOG(log, "Transport: Load {} on {}.", ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(),
              ResourceManager_GetUnit(unit_transporter->GetUnitType()).GetSingularName().data());

        if (TaskTransport_IsUnloadedThisTurn(unit)) {
            AILOG_LOG(log, "Let out in this turn, not loaded again before the next turn.");

            result = false;

        } else if (UnitsManager_IsWaitingPassenger(&*unit_transporter, unit) && GameManager_IsActiveTurn(m_team)) {
            int32_t distance = Access_GetApproximateDistance(unit, &*unit_transporter);

            if (unit_transporter->GetUnitType() == AIRTRANS && distance > 0) {
                AILOG_LOG(log, "Too far away.");

                result = false;

            } else if ((unit_transporter->GetUnitType() == SEATRANS || unit_transporter->GetUnitType() == CLNTRANS) &&
                       distance > 3) {
                AILOG_LOG(log, "Too far away.");

                result = false;

            } else if (unit_transporter->GetUnitType() == AIRTRANS) {
                SDL_assert(GameManager_IsActiveTurn(m_team));

                UnitsManager_SetNewOrder(&*unit_transporter, ORDER_REQUEST_COMMAND, ORDER_LOAD, ORDER_STATE_INIT,
                                         {.parent = unit});

                result = true;

            } else if (unit->speed) {
                SDL_assert(GameManager_IsActiveTurn(m_team));

                SmartPointer<GroundPath> path =
                    new (std::nothrow) GroundPath(unit_transporter->grid_x, unit_transporter->grid_y);

                path->AddStep(unit_transporter->grid_x - unit->grid_x, unit_transporter->grid_y - unit->grid_y);

                unit->Redraw();

                UnitsManager_SetNewOrder(
                    unit, ORDER_REQUEST_COMMAND, ORDER_MOVE_TO_UNIT, ORDER_STATE_IN_PROGRESS,
                    {.move_to = Point(unit_transporter->grid_x, unit_transporter->grid_y), .path = &*path});

                if (Remote_IsNetworkGame) {
                    Remote_SendNetPacket_38(unit);
                }

                result = true;

            } else {
                result = false;
            }

        } else {
            AILOG_LOG(log, "Unit not ready for orders.");

            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

void TaskTransport::UnloadUnit(UnitInfo* client) {
    TaskTransport_FinishTransport(this, unit_transporter.Get(), client, task_move->GetDestination());
}

ResourceID TaskTransport::GetTransporterType() const { return transporter_unit_type; }
