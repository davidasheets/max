/* Copyright (c) 2021 M.A.X. Port Team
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

#include "task_manager.hpp"

#include "access.hpp"
#include "ai.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "ailog.hpp"
#include "aiopening.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "builder.hpp"
#include "cargo.hpp"
#include "game_manager.hpp"
#include "missionmanager.hpp"
#include "reminders.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "taskactivate.hpp"
#include "taskcreateunit.hpp"
#include "taskfrontalattack.hpp"
#include "taskkillunit.hpp"
#include "taskmanagebuildings.hpp"
#include "taskraid.hpp"
#include "taskreload.hpp"
#include "taskrepair.hpp"
#include "tasktransport.hpp"
#include "taskupgrade.hpp"
#include "ticktimer.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

class TaskManager TaskManager;

static bool TaskManager_IsReadyToReact(UnitInfo* unit);

TaskManager::TaskManager() : reminder_counter(0) {}

TaskManager::~TaskManager() {}

/* true when \p unit_type is a builder and the team keeps builders per mine and has fewer (counting those in
 * production) than its mines ask for
 */
/* planned mines that no constructor works on yet */
int32_t TaskManager_GetWaitingMineCount(uint16_t team) {
    int32_t count{0};

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).End();
         it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateBuilding) {
            TaskCreate* task = dynamic_cast<TaskCreate*>(it->Get());

            if (task->GetUnitType() == MININGST && !task->IsActivelyBuilding()) {
                ++count;
            }
        }
    }

    return count;
}

/* mines that a constructor is building at this moment */
int32_t TaskManager_GetBuildingMineCount(uint16_t team) {
    int32_t count{0};

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateBuilding).End();
         it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateBuilding) {
            TaskCreate* task = dynamic_cast<TaskCreate*>(it->Get());

            if (task->GetUnitType() == MININGST && task->IsActivelyBuilding()) {
                ++count;
            }
        }
    }

    return count;
}

bool TaskManager_IsRawReservedForMines(uint16_t team, ResourceID unit_type) {
    if (!AiEconomy_Get(team, AI_ECONOMY_MATERIAL_PRIORITY) || unit_type == MININGST || unit_type == CONSTRCT ||
        Cargo_GetRawConsumptionRate(unit_type, 1) <= 0 || TaskManager_GetWaitingMineCount(team) == 0) {
        return false;
    }

    int32_t stored_raw{0};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team &&
            ResourceManager_GetUnit((*it).GetUnitType()).GetCargoType() == Unit::CargoType::CARGO_TYPE_RAW) {
            stored_raw += (*it).storage;
        }
    }

    /* the material a constructor takes along for the next mine */
    return stored_raw < 24;
}

/* constructors of a team and those its factories are making */
/* the units of \p unit_type of the team and its orders for them */
static int32_t TaskManager_CountUnitsAndOrders(uint16_t team, ResourceID unit_type) {
    int32_t count{0};

    UnitsManager_MobileLandSeaUnits.ForEachRaw([&count, team, unit_type](const UnitInfo& unit) {
        if (unit.team == team && unit.GetUnitType() == unit_type) {
            ++count;
        }
    });

    TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).ForEachRaw([&count, team, unit_type](Task& task) {
        if (task.GetTeam() == team && task.GetType() == TaskType_TaskCreateUnit &&
            dynamic_cast<TaskCreate*>(&task)->GetUnitType() == unit_type) {
            ++count;
        }
    });

    return count;
}

static int32_t TaskManager_GetJobScore(const UnitInfo& unit, TaskObtainUnits& request) {
    const Point site = request.GetPoint();

    return Opening_GetJobScore(request.GetPriority(),
                               Access_GetApproximateDistance(site, Point(unit.grid_x, unit.grid_y)) / 2);
}

static int32_t TaskManager_CountConstructors(uint16_t team) { return TaskManager_CountUnitsAndOrders(team, CONSTRCT); }

static bool TaskManager_IsBuilderShort(ResourceID unit_type, uint16_t team) {
    const int32_t mines_per_builder = AiEconomy_Get(team, AI_ECONOMY_BUILDERS);

    /* item 225: a team of level Average and up keeps 3 constructors and one more every 10 turns (test switch
     * builder_turns, 0 is the earlier rule), like a human player who grows the economy with builders; the jobs that
     * wait for one order several at once
     */
    const int32_t normal_turns = AiDifficulty_GetLevel(team) >= OPPONENT_TYPE_AVERAGE
                                     ? Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_BUILDER_TURNS, 10)
                                     : 0;
    const int32_t builder_turns =
        Opening_GetBuilderTurns(AiOpening_GetRules(team), normal_turns, AiOpening_NeedsCover(team));

    if (unit_type == CONSTRCT && builder_turns > 0 &&
        TaskManager_CountConstructors(team) < 3 + std::max(0, GameManager_TurnCounter) / builder_turns) {
        return true;
    }

    /* item 298 (AiEconomy_GetSurplusTurns(), Builder only): while material would pile up within that many
     * turns, jobs that wait for a constructor or an engineer order several at once, up to 6 of the type plus one per 2
     * mines
     */
    if ((unit_type == CONSTRCT || unit_type == ENGINEER) && AiDifficulty_GetLevel(team) >= OPPONENT_TYPE_AVERAGE) {
        if (const int32_t surplus_turns = AiEconomy_GetSurplusTurns(team); surplus_turns > 0) {
            int32_t mines{0};

            UnitsManager_StationaryUnits.ForEachRaw([&mines, team](const UnitInfo& unit) {
                if (unit.team == team && unit.GetUnitType() == MININGST) {
                    ++mines;
                }
            });

            /* the coming material is asked last, it takes the longest to find out */
            if (TaskManager_CountUnitsAndOrders(team, unit_type) < 6 + mines / 2 &&
                AiEconomy_GetComingRaw(team, surplus_turns) > 150) {
                return true;
            }
        }
    }

    if ((unit_type != CONSTRCT && unit_type != ENGINEER) || mines_per_builder <= 0) {
        return false;
    }

    /* mines that wait for a constructor ask for another one, up to 6 */
    if (unit_type == CONSTRCT) {
        const int32_t waiting_mines = TaskManager_GetWaitingMineCount(team);
        int32_t constructors{0};

        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            if ((*it).team == team && (*it).GetUnitType() == CONSTRCT) {
                ++constructors;
            }
        }

        for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).Begin(),
                  it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).End();
             it != it_end; ++it) {
            if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateUnit &&
                dynamic_cast<TaskCreate*>(it->Get())->GetUnitType() == CONSTRCT) {
                ++constructors;
            }
        }

        if (constructors < waiting_mines &&
            constructors < Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_CONSTRUCTOR_CAP, 6)) {
            return true;
        }
    }

    int32_t mines{0};
    int32_t builders{0};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && (*it).GetUnitType() == MININGST) {
            ++mines;
        }
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).team == team && ((*it).GetUnitType() == CONSTRCT || (*it).GetUnitType() == ENGINEER)) {
            ++builders;
        }
    }

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).End();
         it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateUnit) {
            const ResourceID type = dynamic_cast<TaskCreate*>(it->Get())->GetUnitType();

            if (type == CONSTRCT || type == ENGINEER) {
                ++builders;
            }
        }
    }

    return builders < mines / mines_per_builder + 2;
}

/* the task types with a list of their own in the task manager (item 195) */
static bool TaskManager_IsTypedTask(uint8_t type) {
    return type == TaskType_TaskMove || type == TaskType_TaskTransport || type == TaskType_TaskCreateUnit ||
           type == TaskType_TaskCreateBuilding || type == TaskType_TaskAttack || type == TaskType_TaskObtainUnits ||
           type == TaskType_TaskKillUnit || type == TaskType_TaskFrontalAttack || type == TaskType_TaskManageBuildings;
}

static bool TaskManager_IsCombatType(ResourceID unit_type) {
    const auto& unit = ResourceManager_GetUnit(unit_type);

    return !(unit.GetFlags() & STATIONARY) && unit_type != CONSTRCT && unit_type != ENGINEER &&
           UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[PLAYER_TEAM_RED], unit_type)
                   ->GetAttribute(ATTRIB_ATTACK) > 0;
}

bool TaskManager_IsCombatUnitCapped(ResourceID unit_type, uint16_t team, Task* requester) {
    if (AiFortress_IsUnitCapped(team, unit_type)) {
        return true;
    }

    const int32_t until_turn = Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_EARLY_UNITS, 0);

    if (until_turn <= 0 || GameManager_TurnCounter >= until_turn || !TaskManager_IsCombatType(unit_type)) {
        return false;
    }

    if (requester) {
        const uint8_t root_type = Task_GetRoot(requester)->GetType();

        if (root_type == TaskType_TaskDefenseReserve || root_type == TaskType_TaskDefenseAssistant) {
            return false;
        }
    }

    int32_t buildings{0};
    int32_t combat_units{0};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team) {
            const ResourceID type = (*it).GetUnitType();

            if (type != ROAD && type != CNCT_4W && type != BRIDGE && type != WTRPLTFM && type != LRGSLAB &&
                type != SMLSLAB && type != LANDPAD && type != LANDMINE && type != SEAMINE) {
                ++buildings;
            }
        }
    }

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == team && TaskManager_IsCombatType((*it).GetUnitType())) {
                ++combat_units;
            }
        }
    }

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit).End();
         it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateUnit &&
            TaskManager_IsCombatType(dynamic_cast<TaskCreate*>(it->Get())->GetUnitType())) {
            ++combat_units;
        }
    }

    return combat_units >= 4 + buildings / 8;
}

bool TaskManager::IsUnitNeeded(ResourceID unit_type, uint16_t team, uint16_t task_priority) {
    bool result;

    AILOG(log, "Task: should build {}?", ResourceManager_GetUnit(unit_type).GetSingularName().data());

    int32_t available_count = 0;
    int32_t requested_count = 0;
    int32_t turns_till_mission_end = Task_EstimateTurnsTillMissionEnd(team);
    SmartList<UnitInfo>* unit_list;

    if (turns_till_mission_end >=
        UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[team], unit_type)->GetAttribute(ATTRIB_TURNS) + 5) {
        if (unit_type != CONSTRCT || turns_till_mission_end >= 25) {
            if (ResourceManager_GetUnit(unit_type).GetFlags() & STATIONARY) {
                unit_list = &UnitsManager_StationaryUnits;

            } else {
                unit_list = &UnitsManager_MobileLandSeaUnits;
            }

            // item 195: the counts only read the lists, so they are walked without reference counts
            const bool has_idle_unit = unit_list->FindRaw([&available_count, team, unit_type](UnitInfo& unit) {
                if (unit.team == team && unit.GetUnitType() == unit_type) {
                    ++available_count;

                    /* idle_ok (autoplay): an idle constructor does not stop an order while mines wait */
                    if (!unit.GetTask() &&
                        !(unit_type == CONSTRCT && Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_IDLE_OK, 0) &&
                          TaskManager_GetWaitingMineCount(team) > 0)) {
                        return true;
                    }
                }

                return false;
            });

            if (has_idle_unit) {
                return false;
            }

            unit_requests.ForEachRaw([&requested_count, team, unit_type, task_priority](TaskObtainUnits& request) {
                if (request.GetTeam() == team && request.CountInstancesOfUnitType(unit_type) &&
                    request.ComparePriority(task_priority + TASK_PRIORITY_OFFSET_CENSUS_SLACK) <= 0) {
                    requested_count += request.CountInstancesOfUnitType(unit_type);
                }
            });

            /* a team that keeps builders per mine orders several at once while it has too few */
            const bool is_builder_short = TaskManager_IsBuilderShort(unit_type, team);

            // an order of the type that is under way or as urgent: the two lists of orders hold the same tasks as
            // the task list, and the check only reads them
            for (const uint8_t create_type : {TaskType_TaskCreateBuilding, TaskType_TaskCreateUnit}) {
                if (is_builder_short) {
                    break;
                }

                const Task* const order =
                    typed_tasks[create_type].FindRaw([team, unit_type, task_priority](Task& task) {
                        if (task.GetTeam() != team) {
                            return false;
                        }

                        TaskCreate* const create_task = dynamic_cast<TaskCreate*>(&task);

                        return create_task->GetUnitType() == unit_type &&
                               (create_task->IsActivelyBuilding() ||
                                create_task->ComparePriority(task_priority + TASK_PRIORITY_OFFSET_CENSUS_SLACK) <= 0);
                    });

                if (order) {
                    return false;
                }
            }

            if (requested_count >= available_count || (is_builder_short && requested_count > 0)) {
                if (available_count <= 0) {
                    result = true;

                } else if (TaskManager_NeedToReserveRawMaterials(team)) {
                    AILOG_LOG(log, "No, existing {} have a materials shortage",
                              ResourceManager_GetUnit(unit_type).GetPluralName().data());

                    result = false;

                } else {
                    result = true;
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

bool TaskManager::AreTasksThinking(uint16_t team) {
    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).IsThinking()) {
            AILOG(log, "Task thinking: {}", (*it).WriteStatusLog());

            return true;
        }
    }

    return false;
}

void TaskManager::CheckComputerReactions() {
    if (GameManager_PlayMode != PLAY_MODE_UNKNOWN) {
        if (GameManager_PlayMode != PLAY_MODE_TURN_BASED ||
            UnitsManager_TeamInfo[GameManager_ActiveTurnTeam].team_type == TEAM_TYPE_COMPUTER) {
            AILOG(log, "Checking computer reactions");

            for (auto it = reaction_tasks.Begin(), it_end = reaction_tasks.End(); it != it_end; ++it) {
                if (GameManager_IsActiveTurn((*it).GetTeam())) {
                    if ((*it).CheckReactions()) {
                        return;
                    }
                }
            }

            if (Ai_GetReactionState() == AI_REACTION_STATE_IDLE) {
                // a waiting check goes back to the reminders once its unit can act or is no longer ours to check
                for (auto it = units_awaiting_reaction.Begin(), it_end = units_awaiting_reaction.End(); it != it_end;
                     ++it) {
                    if ((*it).hits == 0 || UnitsManager_TeamInfo[(*it).team].team_type != TEAM_TYPE_COMPUTER ||
                        TaskManager_IsReadyToReact(it->Get())) {
                        AppendReminder(new (std::nothrow) RemindRetreat(*it), true);

                        units_awaiting_reaction.Remove(*it);
                    }
                }
            }
        }
    }
}

void TaskManager::CheckUnitReaction(UnitInfo& unit) {
    if (unit.hits > 0 && UnitsManager_TeamInfo[unit.team].team_type == TEAM_TYPE_COMPUTER) {
        if (TaskManager_IsReadyToReact(&unit)) {
            AILOG(log, "Reaction check for {} at [{},{}].",
                  ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), unit.grid_x + 1,
                  unit.grid_y + 1);

            unit.ChangeAiStateBits(UnitInfo::AI_STATE_RETREAT_REMINDER, false);

            if (unit.GetTask()) {
                Task_RetreatFromDanger(unit.GetTask(), &unit, Ai_DetermineCautionLevel(&unit));

            } else {
                Task_RetreatIfNecessary(nullptr, &unit, Ai_DetermineCautionLevel(&unit));
            }

        } else {
            units_awaiting_reaction.PushBack(unit);
        }

    } else {
        unit.ChangeAiStateBits(UnitInfo::AI_STATE_RETREAT_REMINDER, false);
    }
}

static bool TaskManager_IsReadyToReact(UnitInfo* unit) {
    return GameManager_IsActiveTurn(unit->team) && unit->speed > 0 && Task_IsReadyToTakeOrders(unit);
}

void TaskManager::CollectPotentialAttackTargets(UnitInfo* unit) {
    if (unit->ammo) {
        int32_t range = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

        range = range * range;

        if (Access_GetValidAttackTargetTypes(unit->GetUnitType()) & MOBILE_LAND_UNIT) {
            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).team != unit->team && (*it).IsVisibleToTeam(unit->team) &&
                    UnitsManager_TeamInfo[(*it).team].team_type == TEAM_TYPE_COMPUTER &&
                    Access_GetSquaredDistance(it->Get(), unit) <= range) {
                    EnqueueUnitForReactionCheck(*it);
                }
            }
        }

        if (Access_GetValidAttackTargetTypes(unit->GetUnitType()) & MOBILE_AIR_UNIT) {
            for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End();
                 it != it_end; ++it) {
                if ((*it).team != unit->team && (*it).IsVisibleToTeam(unit->team) &&
                    UnitsManager_TeamInfo[(*it).team].team_type == TEAM_TYPE_COMPUTER &&
                    Access_GetSquaredDistance(it->Get(), unit) <= range) {
                    EnqueueUnitForReactionCheck(*it);
                }
            }
        }
    }
}

void TaskManager::EnqueueUnitForReactionCheck(UnitInfo& unit) {
    // one check pending per unit at most, and none for a unit that can never move
    if (!(unit.GetAiStateBits() & UnitInfo::AI_STATE_RETREAT_REMINDER) &&
        unit.GetBaseValues()->GetAttribute(ATTRIB_SPEED) > 0) {
        AppendReminder(new (std::nothrow) RemindRetreat(unit), true);
    }
}

void TaskManager::CreateBuilding(ResourceID unit_type, uint16_t team, Point site, Task* task) {
    if (IsUnitNeeded(unit_type, team, task->GetPriority())) {
        AiPlayer_Teams[team].CreateBuilding(unit_type, site, task);
    }
}

void TaskManager::CreateUnit(ResourceID unit_type, uint16_t team, Point site, Task* task) {
    if (TaskManager_IsCombatUnitCapped(unit_type, team, task)) {
        return;
    }

    if (IsUnitNeeded(unit_type, team, task->GetPriority())) {
        SmartPointer<TaskCreateUnit> create_unit_task(new (std::nothrow) TaskCreateUnit(unit_type, task, site));

        AppendTask(*create_unit_task);
    }
}

void TaskManager::AppendTask(Task& task) {
    AILOG(log, "Task Manager: append task '{}'.", Task_GetName(&task));

    tasks.PushBack(task);

    /* a task is appended once, RemoveTask() knows one place of it */
    SDL_assert(!task_places.contains(&task));

    TaskPlace& place = task_places[&task];

    place.in_tasks = --tasks.End();

    if (TaskManager_IsTypedTask(task.GetType())) {
        typed_tasks[task.GetType()].PushBack(task);
        place.in_typed_tasks = --typed_tasks[task.GetType()].End();
    }

    if (task.HasReactions()) {
        /* appended at the end like in `tasks`, so both lists keep the same order */
        reaction_tasks.PushBack(task);
    }

    if (task.GetType() == TaskType_TaskObtainUnits) {
        unit_requests.PushBack(*dynamic_cast<TaskObtainUnits*>(&task));
    }

    task.Init();
}

void TaskManager::AppendReminder(Reminder* reminder, bool priority) {
    if (priority) {
        priority_reminders.PushBack(*reminder);

    } else {
        normal_reminders.PushBack(*reminder);
    }
}

void TaskManager::AppendDeferredReminder(Reminder* reminder) { deferred_reminders.PushBack(*reminder); }

bool TaskManager::ExecuteReminders() {
    bool result;

    // units move only between the calls, so a reminder that waits for them runs once per call
    for (auto it = deferred_reminders.Begin(), it_end = deferred_reminders.End(); it != it_end; ++it) {
        normal_reminders.PushBack(*it);
    }

    deferred_reminders.Clear();

    if (normal_reminders.GetCount() + priority_reminders.GetCount() > 0) {
        AILOG(log, "Execute reminders");

        if (TickTimer_HaveTimeToThink()) {
            SmartPointer<Reminder> reminder;
            /* only for the AI log, which release builds leave out */
            [[maybe_unused]] int32_t reminders_executed = 0;

            while (normal_reminders.GetCount() + priority_reminders.GetCount() > 0) {
                if (normal_reminders.GetCount() == 0) {
                    reminder_counter = 0;
                }

                if (reminder_counter >= 2 || priority_reminders.GetCount() == 0) {
                    reminder = normal_reminders[0];

                    normal_reminders.Remove(*reminder);

                    reminder_counter = 0;

                } else {
                    reminder = priority_reminders[0];

                    priority_reminders.Remove(*reminder);

                    ++reminder_counter;
                }

                ++reminders_executed;

                reminder->Execute();

                if (!TickTimer_HaveTimeToThink()) {
                    AILOG_LOG(log, "{} reminders executed", reminders_executed);
                    break;
                }
            }

        } else {
            AILOG_LOG(log, "No reminders executed, {} msecs since frame update", TickTimer_GetElapsedTime());
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

void TaskManager::BeginTurn(uint16_t team) {
    AILOG(log, "Task Manager: begin turn.");

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() != TaskType_TaskTransport) {
            (*it).SetProcessingNeeded(true);
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() != TaskType_TaskTransport) {
            (*it).RemindTurnStart();
        }
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskTransport) {
            (*it).RemindTurnStart();
        }
    }

#if !defined(NDEBUG)
    if (AiLog_IsEnabled()) {
        uint16_t reminders[REMINDER_TYPE_COUNT];

        memset(reminders, 0, sizeof(reminders));

        for (auto it = normal_reminders.Begin(), it_end = normal_reminders.End(); it != it_end; ++it) {
            ++reminders[(*it).GetType()];
        }

        AILOG_LOG(log, "Turn start reminders: {}", reminders[REMINDER_TYPE_TURN_START]);
        AILOG_LOG(log, "Turn end reminders: {}", reminders[REMINDER_TYPE_TURN_END]);
        AILOG_LOG(log, "Available reminders: {}", reminders[REMINDER_TYPE_AVAILABLE]);
        AILOG_LOG(log, "Move reminders: {}", reminders[REMINDER_TYPE_MOVE]);
        AILOG_LOG(log, "Attack reminders: {}", reminders[REMINDER_TYPE_ATTACK]);
    }
#endif /* !defined(NDEBUG) */
}

void TaskManager::EndTurn(uint16_t team) {
    AILOG(log, "Task Manager: end turn.");

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).IsEndTurnNeeded()) {
            (*it).RemindTurnEnd();
        }
    }
}

void TaskManager::MarkTasksForProcessing(uint16_t team) {
    AILOG(log, "Task Manager: request task processing.");

    tasks.ForEachRaw([team](Task& task) {
        if (task.GetTeam() == team) {
            task.SetProcessingNeeded(true);
        }
    });
}

void TaskManager::Clear() {
    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        (*it).RemoveSelf();
    }

    task_places.clear();
    tasks.Clear();
    reaction_tasks.Clear();

    for (auto& list : typed_tasks) {
        list.Clear();
    }

    unit_requests.Clear();
    normal_reminders.Clear();
    priority_reminders.Clear();
    deferred_reminders.Clear();
    units_awaiting_reaction.Clear();
    task_offers.clear();
    task_offers_turn = -1;

    reminder_counter = 0;
}

void TaskManager::ClearUnitTasksAndRemindAvailable(UnitInfo* unit, bool priority) {
    SmartPointer<UnitInfo> backup(unit);
    char unit_name[200];

    unit->GetDisplayName(unit_name, sizeof(unit_name));

    AILOG(log, "Task manager: make {} at [{},{}] available.", unit_name, unit->grid_x + 1, unit->grid_y + 1);

    unit->RemoveTasks();
    unit->ChangeAiStateBits(UnitInfo::AI_STATE_MOVE_FINISHED_REMINDER, false);

    if (unit->hits > 0 && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER) {
        Reminder* reminder = new (std::nothrow) class RemindAvailable(*unit);

        AppendReminder(reminder, priority);
    }
}

static constexpr uint32_t TASK_OFFERS_PER_TURN = 200;
/* Whether the factory holds the unit it finished, which leaves before the factory builds again.
 */
static bool TaskManager_IsHoldingFinishedUnit(UnitInfo* factory) {
    const UnitInfo* const unit = factory->GetParent();

    return unit && unit->GetParent() == factory && unit->GetOrder() == ORDER_IDLE &&
           unit->GetOrderState() == ORDER_STATE_STORE;
}

void TaskManager::FindTaskForUnit(UnitInfo* unit) {
    if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER) {
        if (!(unit->flags & STATIONARY) || unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO) ||
            unit->GetUnitType() == LIGHTPLT || unit->GetUnitType() == LANDPLT || unit->GetUnitType() == SHIPYARD ||
            unit->GetUnitType() == AIRPLT || unit->GetUnitType() == TRAINHAL) {
            if (!unit->GetTask() && unit->hits > 0) {
                // a disabled unit gets no task: the disable removed its tasks, and the first turn start after the
                // disable offers the unit again
                if (unit->GetOrder() == ORDER_DISABLE ||
                    (unit->GetOrder() == ORDER_IDLE && unit->GetPriorOrder() == ORDER_DISABLE)) {
                    return;
                }

                /* a unit offered more often than any task needs in one turn is left alone until the next turn: a task
                 * that takes it and gives it back at once (the cause is fixed where found) must not hold up the turn
                 */
                if (task_offers_turn != GameManager_TurnCounter) {
                    task_offers.clear();
                    task_offers_turn = GameManager_TurnCounter;
                }

                if (++task_offers[unit] > TASK_OFFERS_PER_TURN) {
                    if (task_offers[unit] == TASK_OFFERS_PER_TURN + 1) {
                        char unit_name[300];

                        unit->GetDisplayName(unit_name, sizeof(unit_name));

                        SDL_Log(
                            "TaskManager: %s of team %i was offered to the tasks %u times in turn %i and gets no new "
                            "task until the next turn.",
                            unit_name, unit->team + 1, TASK_OFFERS_PER_TURN, GameManager_TurnCounter);

                        Ai_CountOfferLimit(unit->team);
                    }

                    return;
                }

                SmartPointer<TaskObtainUnits> obtain_units_task;
                uint16_t task_priority{UINT16_MAX};

#if !defined(NDEBUG)
                if (AiLog_IsEnabled()) {
                    char unit_name[300];

                    unit->GetDisplayName(unit_name, sizeof(unit_name));

                    AILOG(log, "Task manager: find a task for {}.", unit_name);
                }
#endif /* !defined(NDEBUG) */

                {
                    /* in case a builder unit is blocked from activating another unit is disabled
                     * make sure to restore operating states in a way to be able to continue the
                     * requested activation later
                     */
                    auto client{unit->GetParent()};

                    if (client) {
                        auto client_task{client->GetTask()};

                        if (client_task && client_task->GetType() == TaskType_TaskActivate) {
                            auto activate_task{dynamic_cast<TaskActivate*>(client_task)};

                            if (activate_task->GetContainer() == unit) {
                                if (unit->GetOrder() == ORDER_HALT_BUILDING_2) {
                                    UnitsManager_SetNewOrder(unit, ORDER_BUILD, ORDER_STATE_UNIT_READY);
                                }

                                return;
                            }
                        }
                    }
                }

                if (TaskManager_IsHoldingFinishedUnit(unit)) {
                    if (unit->GetOrder() == ORDER_HALT_BUILDING_2) {
                        UnitsManager_SetNewOrder(unit, ORDER_BUILD, ORDER_STATE_UNIT_READY);
                    }

                    if (!unit->GetParent()->GetTask() && unit->GetOrderState() == ORDER_STATE_UNIT_READY) {
                        Task* const manager = AiPlayer_Teams[unit->team].FindManager(Point(unit->grid_x, unit->grid_y));

                        if (manager) {
                            AILOG(log, "Task manager: release the finished {} through a new create unit task.",
                                  ResourceManager_GetUnit(unit->GetParent()->GetUnitType()).GetSingularName().data());

                            SmartPointer<TaskCreateUnit> create_unit_task(new (std::nothrow)
                                                                              TaskCreateUnit(unit, manager));

                            AppendTask(*create_unit_task);
                        }
                    }

                    return;
                }

                {
                    /* in case a taskless payload unit is waiting to be activated by a container unit
                     * do not assign it any tasks to be able to continue the requested activation later
                     */
                    if (unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE) {
                        auto container{unit->GetParent()};

                        if (container && container->GetParent() == unit) {
                            Rect bounds;
                            auto position{Point(unit->grid_x, unit->grid_y)};

                            container->GetBounds(&bounds);

                            if (Access_IsInsideBounds(&bounds, &position)) {
                                return;
                            }
                        }
                    }
                }

                if (AiDifficulty_GetLevel(unit->team) >= OPPONENT_TYPE_APPRENTICE) {
                    if (unit->GetBaseValues()->GetAttribute(ATTRIB_HITS) != unit->hits ||
                        (unit->GetOrderState() == ORDER_STATE_STORE &&
                         unit->GetParent()->GetOrderState() != ORDER_STATE_UNIT_READY)) {
                        if (!(unit->flags & STATIONARY) && !TaskRepair_IsGivenUp(unit)) {
                            SmartPointer<Task> repair_task(new (std::nothrow) TaskRepair(unit));

                            AppendTask(*repair_task);

                            return;
                        }
                    }
                }

                if (AiDifficulty_GetLevel(unit->team) >= OPPONENT_TYPE_EXPERT) {
                    if (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) {
                        if (!(unit->flags & REGENERATING_UNIT) && !TaskRepair_IsGivenUp(unit)) {
                            if (AiPlayer_Teams[unit->team].ShouldUpgradeUnit(unit)) {
                                SmartPointer<Task> upgrade_task(new (std::nothrow) TaskUpgrade(unit));

                                AppendTask(*upgrade_task);

                                return;
                            }
                        }
                    }
                }

                if (unit->ammo < unit->GetBaseValues()->GetAttribute(ATTRIB_ROUNDS) && !TaskRepair_IsGivenUp(unit)) {
                    SmartPointer<Task> reload_task(new (std::nothrow) TaskReload(unit));

                    AppendTask(*reload_task);

                    return;
                }

                if (unit->flags & (MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT)) {
                    /* an exchange changes the task list, and only an exchange ends the walk */
                    if (tasks.AnyRaw([unit](Task& task) {
                            if (task.GetTeam() != unit->team) {
                                return false;
                            }

                            const SmartPointer<Task> backup(task);  // the exchange may end the task

                            return task.ExchangeOperator(*unit);
                        })) {
                        return;
                    }
                }

                /* with the rule of the opening the way to the job counts too, else only the priority */
                const bool is_near_first = (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) &&
                                           (AiOpening_GetRules(unit->team) & OPENING_NEAR_JOBS);
                int32_t best_score{INT32_MAX};

                unit_requests.ForEachRaw([unit, &obtain_units_task, &task_priority, is_near_first,
                                          &best_score](TaskObtainUnits& request) {
                    if (request.GetTeam() == unit->team) {
                        const int32_t score = is_near_first ? TaskManager_GetJobScore(*unit, request) : 0;
                        const bool is_better =
                            is_near_first ? score < best_score : request.ComparePriority(task_priority) < 0;

                        /* a request whose parent no longer needs units takes none, it drops itself at its turn end */
                        if ((!obtain_units_task || is_better) &&
                            request.CountInstancesOfUnitType(unit->GetUnitType()) && request.IsNeeded() &&
                            !(request.GetParent() && request.GetParent()->GetType() == TaskType_TaskTransport &&
                              !dynamic_cast<TaskTransport*>(request.GetParent())->CanServeTransporter(unit))) {
                            obtain_units_task = request;
                            task_priority = obtain_units_task->GetPriority();
                            best_score = score;
                        }
                    }
                });

                if (obtain_units_task) {
                    obtain_units_task->AddUnit(*unit);

                    return;
                }

                if (unit->GetUnitType() == LIGHTPLT || unit->GetUnitType() == LANDPLT ||
                    unit->GetUnitType() == SHIPYARD || unit->GetUnitType() == AIRPLT ||
                    unit->GetUnitType() == TRAINHAL || unit->GetUnitType() == CONSTRCT ||
                    unit->GetUnitType() == ENGINEER) {
                    for (auto it = unit_requests.Begin(), it_end = unit_requests.End(); it != it_end; ++it) {
                        if ((*it).GetTeam() == unit->team) {
                            (*it).Init();
                        }
                    }
                }

                SmartPointer<Task> best_task;
                int32_t minimum_distance{INT32_MAX};

                tasks.ForEachRaw([unit, &best_task, &minimum_distance](Task& task) {
                    if (task.GetTeam() == unit->team && task.IsUnitUsable(*unit)) {
                        Rect bounds;

                        task.GetBounds(&bounds);

                        const int32_t distance = (unit->grid_x - bounds.ulx) * (unit->grid_x - bounds.ulx) +
                                                 (unit->grid_y - bounds.uly) * (unit->grid_y - bounds.uly);

                        if (!best_task || distance < minimum_distance) {
                            best_task = task;
                            minimum_distance = distance;
                        }
                    }
                });

                if (best_task) {
                    best_task->AddUnit(*unit);
                }
            }
        }

    } else {
        unit->RemoveTasks();
    }
}

void TaskManager::RemoveTask(Task& task) {
    if (task.GetType() == TaskType_TaskObtainUnits) {
        unit_requests.Remove(*dynamic_cast<TaskObtainUnits*>(&task));
    }

    AILOG(log, "Task Manager: remove task '{}'.", Task_GetName(&task));

    /* the task list holds every task of every team, so the place of a task in it is remembered, not searched */
    if (const auto it = task_places.find(&task); it != task_places.end()) {
        tasks.RemoveAt(it->second.in_tasks);

        if (TaskManager_IsTypedTask(task.GetType())) {
            typed_tasks[task.GetType()].RemoveAt(it->second.in_typed_tasks);
        }

        task_places.erase(it);
    }

    if (task.HasReactions()) {
        reaction_tasks.RemoveFromEnd(task);
    }
}

void TaskManager::RemoveDestroyedUnit(UnitInfo* unit) {
    /* item 195: only kill unit tasks, frontal attacks and building managers do something on this event (the others have
     * the empty handler of Task); when none of them has to do anything for this unit, the walk of every task of every
     * team would change nothing
     */
    const bool is_affecting = typed_tasks[TaskType_TaskKillUnit].FindRaw([unit](Task& task) {
        const SpottedUnit* const target = dynamic_cast<TaskKillUnit&>(task).GetSpottedUnit();

        return target && target->GetUnit() == unit;
    }) || typed_tasks[TaskType_TaskFrontalAttack].FindRaw([unit](Task& task) {
        return dynamic_cast<TaskFrontalAttack&>(task).IsAffectedByDestruction(*unit);
    }) || typed_tasks[TaskType_TaskManageBuildings].FindRaw([unit](Task& task) {
        return dynamic_cast<TaskManageBuildings&>(task).IsAffectedByDestruction(*unit);
    });

    if (!is_affecting) {
        return;
    }

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        (*it).EventUnitDestroyed(*unit);
    }
}

void TaskManager::AddSpottedUnit(UnitInfo* unit) {
    /* no task does anything on this event (Task and TaskKillUnit have empty handlers), walking every task of every team
     * for each sighting cost about 2% of a long game; the event is kept for a task that will need it
     */
    (void)unit;
}

uint32_t TaskManager::GetRemindersCount() const {
    return normal_reminders.GetCount() + priority_reminders.GetCount() + deferred_reminders.GetCount();
}

SmartList<Task>& TaskManager::GetTaskList() { return tasks; }

const SmartList<Task>& TaskManager::GetTasksOfType(uint8_t type) const {
    SDL_assert(TaskManager_IsTypedTask(type));

    return typed_tasks[type];
}
