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

#include <algorithm>
#include <cstring>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "ailog.hpp"
#include "aiopening.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "builder.hpp"
#include "buildmenu.hpp"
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
#include "teamunits.hpp"
#include "ticktimer.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

class TaskManager TaskManager;

/* Every fourth time, a free factory or builder serves the order below the most urgent one that has waited longest.
 */
static constexpr uint8_t TaskManager_RoundRobinTakes{4};

/* The complexes whose raw materials pay for the builds of the factory types: those with a factory of one of the types,
 * or all of the team's while it has none, and their raw materials.
 */
struct TaskManager_Pool {
    std::vector<ResourceID> factory_types;
    bool has_factory;
    std::vector<Complex*> complexes;
    int32_t materials;
};

/* A unit order of the team, the factory types that can start it, the first choice first, and whether the team has one;
 * what it still costs and the complexes that pay for it; whether it is a build or its need still wants it, whether it
 * spends materials from now on, as a build or as an order that a free factory can start, and whether it stays in the
 * list.
 */
struct TaskManager_PlanOrder {
    SmartPointer<TaskCreateUnit> order;
    std::vector<ResourceID> factory_types;
    bool has_factory;
    int32_t cost;
    std::vector<Complex*> complexes;
    bool is_needed;
    bool is_spending;
    bool is_kept;
};

static bool TaskManager_IsReadyToReact(UnitInfo* unit);

TaskManager::TaskManager() : reminder_counter(0) {
    memset(urgent_takes, 0, sizeof(urgent_takes));
    memset(is_production_limited, false, sizeof(is_production_limited));
}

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

/* Whether the team needs one more of the type for the requests of the priority and those ranked before, none while one
 * of the type has no task. A further Constructor is needed while more requests wait for one than are on order. Any
 * other type is ordered one at a time, and only while at least as many requests wait as the team has of it.
 */
bool TaskManager::IsUnitNeeded(ResourceID unit_type, uint16_t team, uint16_t task_priority) {
    int32_t ordered_count = 0;
    bool result;

    AILOG(log, "Task: should build {}?", AiLog_GetUnitName(unit_type));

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
                    typed_tasks[create_type].FindRaw([team, unit_type, task_priority, &ordered_count](Task& task) {
                        if (task.GetTeam() != team) {
                            return false;
                        }

                        TaskCreate* const create_task = dynamic_cast<TaskCreate*>(&task);

                        if (unit_type == CONSTRCT) {
                            if (create_task->GetUnitType() == unit_type) {
                                ++ordered_count;
                            }

                            return false;
                        }

                        return create_task->GetUnitType() == unit_type &&
                               (create_task->IsActivelyBuilding() ||
                                create_task->ComparePriority(task_priority + TASK_PRIORITY_OFFSET_CENSUS_SLACK) <= 0);
                    });

                if (order) {
                    return false;
                }
            }

            if ((unit_type == CONSTRCT ? requested_count > ordered_count : requested_count >= available_count) ||
                (is_builder_short && requested_count > 0)) {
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

/* A computer unit that can act retreats from danger. One that lays or lifts mines switches that off first, so that it
 * lays or lifts none on its way, and is checked again once it can act.
 */
void TaskManager::CheckUnitReaction(UnitInfo& unit) {
    if (unit.hits > 0 && UnitsManager_TeamInfo[unit.team].team_type == TEAM_TYPE_COMPUTER) {
        if (TaskManager_IsReadyToReact(&unit)) {
            AILOG(log, "Reaction check for {} at [{},{}].",
                  ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), unit.grid_x + 1,
                  unit.grid_y + 1);

            unit.ChangeAiStateBits(UnitInfo::AI_STATE_RETREAT_REMINDER, false);

            if (Task_ClearLayingState(unit)) {
                units_awaiting_reaction.PushBack(unit);

            } else if (unit.GetTask()) {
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

    if (IsUnitNeeded(unit_type, team, task->GetPriority()) && IsOrderPaid(unit_type, team, task->GetPriority())) {
        SmartPointer<TaskCreateUnit> create_unit_task(new (std::nothrow) TaskCreateUnit(unit_type, task, site));

        AppendTask(*create_unit_task);
    }
}

static TaskManager_Pool TaskManager_GetPool(std::vector<TaskManager_Pool>& pools, uint16_t team,
                                            const std::vector<ResourceID>& factory_types) {
    TaskManager_Pool result{factory_types, false, {}, 0};
    bool is_found = false;

    for (size_t i = 0; i < pools.size() && !is_found; ++i) {
        if (pools[i].factory_types == factory_types) {
            result = pools[i];
            is_found = true;
        }
    }

    if (!is_found) {
        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == team && (*it).hits > 0 && (*it).GetComplex() &&
                std::find(factory_types.begin(), factory_types.end(), (*it).GetUnitType()) != factory_types.end() &&
                std::find(result.complexes.begin(), result.complexes.end(), (*it).GetComplex()) ==
                    result.complexes.end()) {
                result.complexes.push_back((*it).GetComplex());
            }
        }

        result.has_factory = !result.complexes.empty();

        if (!result.has_factory) {
            auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

            for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
                result.complexes.push_back(it->Get());
            }
        }

        for (Complex* const complex : result.complexes) {
            Cargo materials;
            Cargo capacity;

            complex->GetCargoInfo(materials, capacity);

            result.materials += materials.raw;
        }

        pools.push_back(result);
    }

    return result;
}

/* Whether the task ranks before the other in the list: the more urgent first, then the older.
 */
static bool TaskManager_IsRankedBefore(Task* task, Task* other) {
    bool result;

    if (task->GetPriority() != other->GetPriority()) {
        result = task->GetPriority() < other->GetPriority();

    } else {
        result = task->GetId() < other->GetId();
    }

    return result;
}

/* Whether the lists share a complex or a factory type.
 */
template <typename T>
static bool TaskManager_IsSharing(const std::vector<T>& items, const std::vector<T>& others) {
    bool result = false;

    for (size_t i = 0; i < items.size() && !result; ++i) {
        result = std::find(others.begin(), others.end(), items[i]) != others.end();
    }

    return result;
}

/* The free factories of the team by type, those that await orders and serve no task.
 */
static std::vector<int32_t> TaskManager_CountFreeFactories(uint16_t team) {
    std::vector<int32_t> result(UNIT_END, 0);

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && (*it).hits > 0 && (*it).GetOrder() == ORDER_AWAIT && !(*it).IsDisabled() &&
            !(*it).GetTask()) {
            ++result[(*it).GetUnitType()];
        }
    }

    return result;
}

/* Whether the order spends materials from now on: it has its factory, or a free one can start it, which then is no
 * longer free for the orders ranked after.
 */
static bool TaskManager_TakeFactory(const TaskManager_PlanOrder& order, std::vector<int32_t>& free_factories) {
    bool result = order.order->IsActivelyBuilding() || order.order->GetBuilder();

    for (size_t i = 0; i < order.factory_types.size() && !result; ++i) {
        int32_t& factory_count = free_factories[order.factory_types[i]];

        if (factory_count > 0) {
            --factory_count;
            result = true;
        }
    }

    return result;
}

/* Marks the orders that spend materials from now on. The free factories go to the orders in the rank of the list.
 */
static void TaskManager_MarkSpending(uint16_t team, std::vector<TaskManager_PlanOrder>& orders) {
    std::vector<int32_t> free_factories = TaskManager_CountFreeFactories(team);

    for (size_t i = 0; i < orders.size(); ++i) {
        orders[i].is_spending = orders[i].is_needed && TaskManager_TakeFactory(orders[i], free_factories);
    }
}

/* Whether the order holds its cost against an order that the factory types can start and the complexes pay for: one
 * that spends materials from now on, or one that waits for the same factories. Against other factories an order that
 * waits for a busy one holds nothing, as its materials would lie idle.
 */
static bool TaskManager_IsHolding(const TaskManager_PlanOrder& order, const std::vector<ResourceID>& factory_types,
                                  const std::vector<Complex*>& complexes) {
    return TaskManager_IsSharing(order.complexes, complexes) &&
           (order.is_spending || TaskManager_IsSharing(order.factory_types, factory_types));
}

/* The unit orders of the team in the rank of the list. The factory types of those that wait are up to date after it. */
static std::vector<TaskCreateUnit*> TaskManager_GetRankedOrders(uint16_t team) {
    const auto& tasks = TaskManager.GetTasksOfType(TaskType_TaskCreateUnit);
    std::vector<TaskCreateUnit*> result;

    for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateUnit) {
            TaskCreateUnit* const order = dynamic_cast<TaskCreateUnit*>(it->Get());

            if (order->GetBuilderType() != INVALID_ID) {
                if (!order->IsActivelyBuilding() || !order->GetBuilder()) {
                    order->GetFactoryTypes();
                }

                result.push_back(order);
            }
        }
    }

    std::sort(result.begin(), result.end(), TaskManager_IsRankedBefore);

    return result;
}

/* What the order asks for: a build costs what is left of it at its rate, paid by the complex of its factory, an order
 * that waits the whole price of its type at 1x, paid by the complexes that can start it.
 */
static TaskManager_PlanOrder TaskManager_GetPlanOrder(uint16_t team, TaskCreateUnit* order,
                                                      std::vector<TaskManager_Pool>& pools) {
    const ResourceID builder_type = order->GetBuilderType();
    const bool is_needed = order->IsActivelyBuilding() || order->IsNeeded();
    TaskManager_PlanOrder result{order, {builder_type}, true, 0, {}, is_needed, false, is_needed};
    UnitInfo* const factory = order->GetBuilder();
    int32_t turns;

    if (order->IsActivelyBuilding() && factory) {
        result.cost = BuildMenu_GetBuildCost(factory->GetUnitType(), factory->build_time, factory->GetBuildRate(),
                                             INT16_MAX, &turns);

        if (factory->GetComplex()) {
            result.complexes.push_back(factory->GetComplex());
        }

    } else {
        result.factory_types = order->GetFactoryTypes();

        const TaskManager_Pool pool = TaskManager_GetPool(pools, team, result.factory_types);

        result.has_factory = pool.has_factory;
        result.cost = BuildMenu_GetBuildCost(builder_type, BuildMenu_GetTurnsToBuild(order->GetUnitType(), team), 1,
                                             INT16_MAX, &turns);
        result.complexes = pool.complexes;
    }

    return result;
}

/* The unit orders of the team in the rank of the list and what they ask for. */
static void TaskManager_GetPlanOrders(uint16_t team, std::vector<TaskManager_Pool>& pools,
                                      std::vector<TaskManager_PlanOrder>& orders) {
    for (TaskCreateUnit* const order : TaskManager_GetRankedOrders(team)) {
        orders.push_back(TaskManager_GetPlanOrder(team, order, pools));
    }
}

bool TaskManager::HasFactory(uint16_t team, const std::vector<ResourceID>& factory_types) {
    std::vector<TaskManager_Pool> pools;

    return TaskManager_GetPool(pools, team, factory_types).has_factory;
}

int32_t TaskManager::CountPaidOrders(ResourceID unit_type, uint16_t team, uint16_t priority, bool is_tie_held) {
    return CountPaidOrders(unit_type, {AiPlayer_Teams[team].GetBuilderType(unit_type)}, team, priority, is_tie_held);
}

int32_t TaskManager::CountPaidOrders(ResourceID unit_type, const std::vector<ResourceID>& factory_types, uint16_t team,
                                     uint16_t priority, bool is_tie_held) {
    const ResourceID builder_type = AiPlayer_Teams[team].GetBuilderType(unit_type);
    int32_t result = 0;

    if (builder_type != INVALID_ID) {
        std::vector<TaskManager_Pool> pools;
        const TaskManager_Pool pool = TaskManager_GetPool(pools, team, factory_types);
        int32_t materials = pool.materials;
        int32_t turns;

        const int32_t price = std::max(
            BuildMenu_GetBuildCost(builder_type, BuildMenu_GetTurnsToBuild(unit_type, team), 1, INT16_MAX, &turns), 1);

        const std::vector<TaskCreateUnit*> ranked_orders = TaskManager_GetRankedOrders(team);
        size_t order_count = ranked_orders.size();

        /* every waiting request asks this on every tick of the turn end: the orders behind the last one that ranks
         * before the request do not matter, and none does once the materials left do not pay for one unit
         */
        while (order_count > 0 && ranked_orders[order_count - 1]->ComparePriority(priority) > 0) {
            --order_count;
        }

        if (order_count > 0 && materials >= price) {
            std::vector<int32_t> free_factories = TaskManager_CountFreeFactories(team);

            for (size_t i = 0; i < order_count && materials >= price; ++i) {
                TaskManager_PlanOrder order = TaskManager_GetPlanOrder(team, ranked_orders[i], pools);
                const int16_t rank = order.order->ComparePriority(priority);
                const bool is_ranked_before =
                    rank < 0 || (rank == 0 && (is_tie_held || order.order->IsActivelyBuilding()));

                order.is_spending = order.is_needed && TaskManager_TakeFactory(order, free_factories);

                if (order.is_needed && is_ranked_before &&
                    TaskManager_IsHolding(order, factory_types, pool.complexes)) {
                    materials -= order.cost;
                }
            }
        }

        materials = std::max(materials, 0);
        result = materials / price;

        AILOG(log, "Production plan: {} of {} raw materials pay for {} {} at 0x{:04X}, at {} each{}.", materials,
              pool.materials, result, ResourceManager_GetUnit(unit_type).GetPluralName().data(), priority, price,
              pool.has_factory ? "" : ", no factory of the type");
    }

    return result;
}

/* Whether the team has no factory of the types and an order of it already waits for the first of them.
 */
static bool TaskManager_IsFactoryAwaited(uint16_t team, const std::vector<ResourceID>& factory_types) {
    std::vector<TaskManager_Pool> pools;
    std::vector<TaskManager_PlanOrder> orders;
    bool result = false;

    if (!TaskManager_GetPool(pools, team, factory_types).has_factory) {
        TaskManager_GetPlanOrders(team, pools, orders);

        for (size_t i = 0; i < orders.size() && !result; ++i) {
            result = orders[i].is_needed && !orders[i].has_factory && !orders[i].order->IsActivelyBuilding() &&
                     orders[i].factory_types.front() == factory_types.front();
        }
    }

    return result;
}

bool TaskManager::IsOrderPaid(ResourceID unit_type, uint16_t team, uint16_t priority) {
    return IsOrderPaid(unit_type, {AiPlayer_Teams[team].GetBuilderType(unit_type)}, team, priority);
}

bool TaskManager::IsOrderPaid(ResourceID unit_type, const std::vector<ResourceID>& factory_types, uint16_t team,
                              uint16_t priority) {
    bool result = false;

    if (AiPlayer_Teams[team].GetBuilderType(unit_type) != INVALID_ID) {
        if (CountPaidOrders(unit_type, factory_types, team, priority, true) <= 0) {
            is_production_limited[team] = true;

        } else if (TaskManager_IsFactoryAwaited(team, factory_types)) {
            AILOG(log, "Production plan: an order already waits for the first {}.",
                  ResourceManager_GetUnit(factory_types.front()).GetSingularName().data());

        } else {
            result = true;
        }
    }

    return result;
}

bool TaskManager::IsProductionLimited(uint16_t team) const { return is_production_limited[team]; }

/* The raw materials that the pool holds beyond the reserve for the team's other orders: what the builds under way still
 * cost, what the orders cost that could start now, those with a free factory and the buildings whose builder lacks
 * materials, and for an order that is not urgent also what the urgent ones cost that wait for a factory.
 */
static int32_t TaskManager_GetSpareMaterials(TaskCreate& order, const TaskManager_Pool& pool, bool is_urgent) {
    const uint16_t team = order.GetTeam();
    std::vector<TaskManager_Pool> pools;
    std::vector<TaskManager_PlanOrder> orders;
    int32_t result = pool.materials;
    int32_t turns;

    TaskManager_GetPlanOrders(team, pools, orders);
    TaskManager_MarkSpending(team, orders);

    for (size_t i = 0; i < orders.size(); ++i) {
        TaskCreateUnit& other = *orders[i].order;

        if (&other != &order && orders[i].is_needed && (orders[i].is_spending || (!is_urgent && other.IsUrgent())) &&
            TaskManager_IsSharing(orders[i].complexes, pool.complexes)) {
            result -= orders[i].cost;
        }
    }

    for (auto it = TaskManager.GetTaskList().Begin(), it_end = TaskManager.GetTaskList().End(); it != it_end; ++it) {
        if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateBuilding && it->Get() != &order) {
            TaskCreate* const building = dynamic_cast<TaskCreate*>(it->Get());
            UnitInfo* const builder = building->GetBuilder();

            if (builder && !building->IsActivelyBuilding()) {
                const int32_t cost = BuildMenu_GetBuildCost(builder->GetUnitType(),
                                                            BuildMenu_GetTurnsToBuild(building->GetUnitType(), team), 1,
                                                            INT16_MAX, &turns);

                result -= std::max(cost - builder->storage, 0);
            }
        }
    }

    return result;
}

int32_t TaskManager::GetBuildRate(TaskCreate& order, UnitInfo& builder) {
    const int32_t opponent = AiDifficulty_GetLevel(builder.team);
    const ResourceID builder_type = builder.GetUnitType();
    const bool is_factory = builder.flags & STATIONARY;
    const bool is_urgent = order.IsUrgent();
    const int32_t storage = is_factory ? INT16_MAX : builder.storage;
    const int32_t turns_to_build = BuildMenu_GetTurnsToBuild(order.GetUnitType(), builder.team);
    const int32_t fastest_rate = BuildMenu_GetMaxPossibleBuildRate(builder_type, turns_to_build, storage);
    int32_t result = 1;

    AILOG(log, "Production plan: rate of {}, {}.",
          ResourceManager_GetUnit(order.GetUnitType()).GetSingularName().data(), is_urgent ? "urgent" : "not urgent");

    if (fastest_rate > 1 && opponent >= (is_urgent ? OPPONENT_TYPE_AVERAGE : OPPONENT_TYPE_MASTER)) {
        int32_t materials = storage;

        if (is_factory) {
            Cargo cargo;
            Cargo capacity;

            builder.GetComplex()->GetCargoInfo(cargo, capacity);

            materials = TaskManager_GetSpareMaterials(order, {{builder_type}, true, {builder.GetComplex()}, cargo.raw},
                                                      is_urgent);

        } else if (!is_urgent) {
            std::vector<TaskManager_Pool> pools;

            materials = TaskManager_GetSpareMaterials(order, TaskManager_GetPool(pools, builder.team, {builder_type}),
                                                      is_urgent);
        }

        for (int32_t rate = fastest_rate; rate > 1 && result == 1; rate /= 2) {
            int32_t turns;
            const int32_t cost = BuildMenu_GetBuildCost(builder_type, turns_to_build, rate, storage, &turns);

            AILOG_LOG(log, "{}x costs {} of {} spare raw materials.", rate, cost, materials);

            if (cost <= materials && (is_urgent || rate == fastest_rate)) {
                result = rate;
            }
        }
    }

    AILOG_LOG(log, "Builds at {}x.", result);

    return result;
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

void TaskManager::ReleaseDeferredReminders() {
    for (auto it = deferred_reminders.Begin(), it_end = deferred_reminders.End(); it != it_end; ++it) {
        normal_reminders.PushBack(*it);
    }

    deferred_reminders.Clear();
}

bool TaskManager::ExecuteReminders() {
    bool result;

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

    UpdatePlan(team);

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
}

void TaskManager::EndTurn(uint16_t team) {
    AILOG(log, "Task Manager: end turn.");

#if !defined(NDEBUG)
    Ai_CountEndTurnSweep();
#endif /* !defined(NDEBUG) */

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

    memset(urgent_takes, 0, sizeof(urgent_takes));
    memset(is_production_limited, false, sizeof(is_production_limited));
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

/* Sends a mobile builder that has lost its tasks off the building it finished. The building comes to its manager
 * through its own task, or through a new one that takes both if it has none.
 */
static void TaskManager_SendOffSite(UnitInfo& builder) {
    UnitInfo* const building = builder.GetParent();
    Task* const manager = AiPlayer_Teams[builder.team].FindManager(Point(building->grid_x, building->grid_y));

    if (manager) {
        AILOG(log, "Task manager: send {} {} off its finished {}.",
              ResourceManager_GetUnit(builder.GetUnitType()).GetSingularName().data(), builder.unit_id,
              ResourceManager_GetUnit(building->GetUnitType()).GetSingularName().data());

        if (building->team == builder.team && !building->GetTask()) {
            manager->AddUnit(builder);

        } else {
            SmartPointer<Task> activate_task(new (std::nothrow) TaskActivate(&builder, manager, building));

            TaskManager.AppendTask(*activate_task);
        }
    }
}

void TaskManager::FindTaskForUnit(UnitInfo* unit) {
    if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER) {
        if (!(unit->flags & STATIONARY) || unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO) ||
            unit->GetUnitType() == LIGHTPLT || unit->GetUnitType() == LANDPLT || unit->GetUnitType() == SHIPYARD ||
            unit->GetUnitType() == AIRPLT || unit->GetUnitType() == TRAINHAL) {
            if (!unit->GetTask() && unit->hits > 0) {
                // a disabled unit gets no task: the disable removed its tasks, and the first turn start after the
                // disable offers the unit again
                if (unit->IsDisabled()) {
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

                if (AiLog_IsEnabled()) {
                    char unit_name[300];

                    unit->GetDisplayName(unit_name, sizeof(unit_name));

                    AILOG(log, "Task manager: find a task for {}.", unit_name);
                }

                {
                    /* the container of a unit that waits for its activation gets no task, so the activation can go
                     * on later
                     */
                    auto client{unit->GetParent()};

                    if (client) {
                        auto client_task{client->GetTask()};

                        if (client_task && client_task->GetType() == TaskType_TaskActivate) {
                            auto activate_task{dynamic_cast<TaskActivate*>(client_task)};

                            if (activate_task->GetContainer() == unit) {
                                return;
                            }
                        }
                    }
                }

                // a factory builds again only after its finished unit has left, by the unit's own task or by a new
                // create unit task
                if ((unit->flags & STATIONARY) && unit->IsHoldingFinishedUnit()) {
                    if (!unit->GetParent()->GetTask()) {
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

                // a mobile builder works again only after it has left its finished building
                if (unit->IsHoldingFinishedUnit()) {
                    TaskManager_SendOffSite(*unit);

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

                obtain_units_task = SelectRequest(*unit);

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

/* Whether the request takes the unit: a request of the unit's team that still wants units of its type, or for an order
 * a factory of a type that can start it, whose requester takes the unit now. A request whose parent no longer needs
 * units takes none, it drops itself at its turn end.
 */
static bool TaskManager_IsServed(TaskObtainUnits& request, UnitInfo& unit) {
    return request.GetTeam() == unit.team && request.GetServedType(unit) != INVALID_ID && request.IsNeeded() &&
           request.IsUnitTaken(unit);
}

/* The request that the free unit serves: the most urgent one, for a builder the nearest of the most urgent, for a
 * factory one that asks for its type before one that only takes it. A factory or builder that served three orders by
 * urgency serves the order below that has waited longest instead, if there is one.
 */
SmartPointer<TaskObtainUnits> TaskManager::SelectRequest(UnitInfo& unit) {
    const bool is_producer = !Builder_GetBuildableUnits(unit.team, unit.GetUnitType()).empty();
    const bool is_builder = is_producer && !(unit.flags & STATIONARY);
    SmartPointer<TaskObtainUnits> result;
    uint16_t priority{UINT16_MAX};
    int32_t request_distance{INT32_MAX};
    bool is_result_listed{false};
    /* with the rule of the opening the way to the job counts too, else only the priority */
    const bool is_near_first = is_builder && (AiOpening_GetRules(unit.team) & OPENING_NEAR_JOBS);
    int32_t best_score{INT32_MAX};

    for (auto it = unit_requests.Begin(), it_end = unit_requests.End(); it != it_end; ++it) {
        if (TaskManager_IsServed(*it, unit)) {
            const Point site = (*it).GetSite();
            const int32_t distance = Access_GetApproximateDistance(site.x - unit.grid_x, site.y - unit.grid_y);
            const bool is_listed = (*it).CountInstancesOfUnitType(unit.GetUnitType()) > 0;

            const int32_t score = is_near_first ? TaskManager_GetJobScore(unit, *it) : 0;

            if (!result ||
                (is_near_first ? score < best_score
                               : ((*it).ComparePriority(priority) < 0 ||
                                  ((*it).ComparePriority(priority) == 0 &&
                                   ((is_listed && !is_result_listed) ||
                                    (is_builder && distance < request_distance)))))) {
                result = *it;
                best_score = score;
                priority = result->GetPriority();
                request_distance = distance;
                is_result_listed = is_listed;
            }
        }
    }

    if (result && is_producer) {
        uint8_t& takes = urgent_takes[unit.team][unit.GetUnitType()];

        if (takes + 1 >= TaskManager_RoundRobinTakes) {
            SmartPointer<TaskObtainUnits> oldest;

            for (auto it = unit_requests.Begin(), it_end = unit_requests.End(); it != it_end; ++it) {
                if (TaskManager_IsServed(*it, unit) && (*it).ComparePriority(priority) > 0 &&
                    (!oldest || (*it).GetParent()->GetId() < oldest->GetParent()->GetId())) {
                    oldest = *it;
                }
            }

            if (oldest) {
                AILOG(log, "Task manager: {} serves the order that has waited longest below 0x{:04X}: {} at 0x{:04X}.",
                      ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), priority,
                      Task_GetName(oldest->GetParent()), oldest->GetPriority());

                result = oldest;
                takes = 0;
            }

        } else {
            ++takes;
        }
    }

    return result;
}

/* The list at the turn start: the unit orders that wait and whose need has ended leave, then those that the materials
 * no longer pay for, the least urgent first, and the AI log shows the list.
 */
void TaskManager::UpdatePlan(uint16_t team) {
    std::vector<TaskManager_Pool> pools;
    std::vector<TaskManager_PlanOrder> orders;
    std::vector<ResourceID> awaited_factories;
    std::vector<int32_t> free_factories = TaskManager_CountFreeFactories(team);

    is_production_limited[team] = false;

    TaskManager_GetPlanOrders(team, pools, orders);

    for (size_t i = 0; i < orders.size(); ++i) {
        if (orders[i].is_needed && !orders[i].order->IsActivelyBuilding()) {
            const TaskManager_Pool pool = TaskManager_GetPool(pools, team, orders[i].factory_types);
            int32_t materials = pool.materials;

            for (size_t j = 0; j < i; ++j) {
                if (orders[j].is_kept && TaskManager_IsHolding(orders[j], orders[i].factory_types, pool.complexes)) {
                    materials -= orders[j].cost;
                }
            }

            if (materials < orders[i].cost) {
                orders[i].is_kept = false;
                is_production_limited[team] = true;

            } else if (!pool.has_factory) {
                if (std::find(awaited_factories.begin(), awaited_factories.end(), orders[i].factory_types.front()) !=
                    awaited_factories.end()) {
                    orders[i].is_kept = false;

                } else {
                    awaited_factories.push_back(orders[i].factory_types.front());
                }
            }
        }

        orders[i].is_spending = orders[i].is_kept && TaskManager_TakeFactory(orders[i], free_factories);
    }

    if (AiLog_IsEnabled()) {
        std::vector<TaskCreate*> building_orders;

        AILOG(log, "Production plan: {} unit orders.", orders.size());

        for (size_t i = 0; i < orders.size(); ++i) {
            AILOG_LOG(log, "0x{:04X} {}: {} for {} turns, {} raw materials{}.", orders[i].order->GetPriority(),
                      ResourceManager_GetUnit(orders[i].order->GetUnitType()).GetSingularName().data(),
                      orders[i].order->IsActivelyBuilding() ? "builds" : "waits",
                      GameManager_TurnCounter - orders[i].order->GetOrderTurn(), orders[i].cost,
                      orders[i].is_kept     ? ""
                      : orders[i].is_needed ? ", leaves: the materials do not pay for it"
                                            : ", leaves: its need has ended");
        }

        for (auto it = tasks.Begin(), it_end = tasks.End(); it != it_end; ++it) {
            if ((*it).GetTeam() == team && (*it).GetType() == TaskType_TaskCreateBuilding) {
                building_orders.push_back(dynamic_cast<TaskCreate*>(it->Get()));
            }
        }

        std::sort(building_orders.begin(), building_orders.end(), TaskManager_IsRankedBefore);

        AILOG_LOG(log, "{} building orders.", building_orders.size());

        for (size_t i = 0; i < building_orders.size(); ++i) {
            AILOG_LOG(log, "0x{:04X} {}: {} for {} turns.", building_orders[i]->GetPriority(),
                      ResourceManager_GetUnit(building_orders[i]->GetUnitType()).GetSingularName().data(),
                      building_orders[i]->IsActivelyBuilding() ? "builds" : "waits",
                      GameManager_TurnCounter - building_orders[i]->GetOrderTurn());
        }
    }

    for (size_t i = 0; i < orders.size(); ++i) {
        if (!orders[i].is_kept) {
            SmartList<TaskObtainUnits> requests;

            for (auto it = unit_requests.Begin(), it_end = unit_requests.End(); it != it_end; ++it) {
                if ((*it).GetParent() == orders[i].order.Get()) {
                    requests.PushBack(*it);
                }
            }

            orders[i].order->Abort();

            for (auto it = requests.Begin(), it_end = requests.End(); it != it_end; ++it) {
                (*it).RemoveSelf();
            }
        }
    }
}

void TaskManager::RemoveTask(Task& task) {
    /* the lists may hold the last references to the task, which is still asked for its type after it left them */
    const SmartPointer<Task> task_guard(task);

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
