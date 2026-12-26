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

#include "taskattack.hpp"

#include <format>

#include "access.hpp"
#include "accessmap.hpp"
#include "ai.hpp"
#include "aiattack.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aiexchange.hpp"
#include "aifortress.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "attack_census.hpp"
#include "autoplay.hpp"
#include "continent.hpp"
#include "game_manager.hpp"
#include "randomizer.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task_manager.hpp"
#include "taskraid.hpp"
#include "taskrepair.hpp"
#include "tasktransport.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "world.hpp"

static inline uint32_t GetHeatMapValue(UnitInfo* unit, HeatMap* heat_map, int32_t x, int32_t y) {
    if (!heat_map) {
        return 0;
    }

    if (unit->GetUnitType() == COMMANDO) {
        return heat_map->GetStealthLand(x, y);

    } else if (UnitsManager_IsUnitUnderWater(unit)) {
        return heat_map->GetStealthSea(x, y);

    } else {
        return heat_map->GetComplete(x, y);
    }
}

/* A recon unit or leader below half of its hits is sent to repair by TaskAttack::Execute, so it must not be picked as
 * recon unit in the first place (that took it out of its repair task again and again within one turn).
 */
static inline bool IsTooDamagedForLeadRole(UnitInfo& unit) {
    return unit.hits < unit.GetBaseValues()->GetAttribute(ATTRIB_HITS) / 2;
}

TaskAttack::TaskAttack(SpottedUnit* spotted_unit, uint16_t task_priority)
    : Task(spotted_unit->GetTeam(), nullptr, task_priority) {
    op_state = ATTACK_STATE_INIT;
    attack_zone_reached = false;
    target_team = spotted_unit->GetUnitTeam();
    access_flags = 0;

    TaskKillUnit* task = new (std::nothrow) TaskKillUnit(this, spotted_unit, task_priority);

    primary_targets.PushBack(*task);
    secondary_targets.PushBack(*task);
}

TaskAttack::~TaskAttack() {}

bool TaskAttack::IsUnitUsable(UnitInfo& unit) {
    return !recon_unit && !IsReleasedThisTurn(&unit) && IsReconUnitUsable(&unit);
}

void TaskAttack::ReleaseThisTurn(UnitInfo* unit) {
    if (released_turn != GameManager_TurnCounter) {
        released_units.clear();
        released_turn = GameManager_TurnCounter;
    }

    released_units.emplace_back(unit);
}

bool TaskAttack::IsReleasedThisTurn(UnitInfo* unit) const {
    if (released_turn != GameManager_TurnCounter) {
        return false;
    }

    for (const auto& released : released_units) {
        if (released == unit) {
            return true;
        }
    }

    return false;
}

int32_t TaskAttack::GetCautionLevel(UnitInfo& unit) {
    int32_t result;

    if (unit.GetBaseValues()->GetAttribute(ATTRIB_MOVE_AND_FIRE) &&
        AiDifficulty_GetLevel(unit.team) >= OPPONENT_TYPE_AVERAGE) {
        if (unit.shots > 0) {
            result = CAUTION_LEVEL_AVOID_REACTION_FIRE;

        } else {
            result = CAUTION_LEVEL_AVOID_ALL_DAMAGE;
        }

    } else {
        if (unit.ammo > 0 || op_state >= ATTACK_STATE_BOLD_SEARCH) {
            result = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;

        } else {
            result = CAUTION_LEVEL_AVOID_ALL_DAMAGE;
        }
    }

    return result;
}

uint16_t TaskAttack::GetPriority() const {
    uint16_t result;

    if (secondary_targets.GetCount()) {
        result = secondary_targets[0].GetPriority();

    } else {
        result = m_base_priority + TASK_PRIORITY_TOLERANCE;
    }

    return result;
}

std::string TaskAttack::WriteStatusLog() const {
    TaskKillUnit* task = kill_unit_task.Get();

    if (task && !task->GetSpottedUnit()) {
        task = nullptr;
    }

    if (!task && secondary_targets.GetCount() > 0) {
        task = &secondary_targets[0];
    }

    if (task && !task->GetSpottedUnit()) {
        task = nullptr;
    }

    if (task) {
        Point position;
        const char* status = " ";

        switch (op_state) {
            case ATTACK_STATE_INIT: {
                status = "Init. attack on ";
            } break;

            case ATTACK_STATE_WAIT: {
                status = "Wait to attack ";
            } break;

            case ATTACK_STATE_GATHER_FORCES: {
                status = "Gather attack on ";
            } break;

            case ATTACK_STATE_ADVANCE: {
                status = "Adv. on ";
            } break;

            case ATTACK_STATE_ADVANCE_USING_TRANSPORT: {
                status = "Adv. w/trans. on ";
            } break;

            case ATTACK_STATE_NORMAL_SEARCH: {
                status = "Search for ";
            } break;

            case ATTACK_STATE_BOLD_SEARCH: {
                status = "Bold search for ";
            } break;

            case ATTACK_STATE_ATTACK: {
                status = "Attack ";
            } break;

            default: {
                SDL_assert(0);
            }
        }

        position = task->DeterminePosition();

        std::string result =
            std::format("{} {} at [{},{}]", status,
                        ResourceManager_GetUnit(task->GetSpottedUnit()->GetUnitType()).GetSingularName().data(),
                        position.x + 1, position.y + 1);

        if (leader) {
            result += std::format(", leader {} {} at [{},{}]",
                                  ResourceManager_GetUnit(leader->GetUnitType()).GetSingularName().data(),
                                  leader->unit_id, leader->grid_x + 1, leader->grid_y + 1);
        }

        return result;

    } else {
        return "Completed attack task.";
    }
}

std::string TaskAttack::GetCensus() {
    static const char* const state_names[] = {"init",      "wait",   "gather",      "advance",
                                              "transport", "search", "bold_search", "attack"};
    std::vector<UnitInfo*> escorts;
    int32_t unit_count = 0;
    int32_t unit_value = 0;
    int32_t escort_value = 0;
    int32_t projected_damage = 0;
    int32_t required_damage = 0;
    int32_t target_fire = 0;
    std::string target_name("none");

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            ++unit_count;
            unit_value += (*it2).GetNormalRateBuildCost();
        }

        (*it).GetEscorts(escorts);
        projected_damage += (*it).GetProjectedDamage();
        required_damage += (*it).GetRequiredDamage();
    }

    for (UnitInfo* escort : escorts) {
        escort_value += escort->GetNormalRateBuildCost();
    }

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        SpottedUnit* const target = kill_unit_task->GetSpottedUnit();
        const Point position = target->GetLastPosition();

        /* not GetDefendersFire, whose stored answer of the turn would change what the attack decides later */
        target_fire = CountDefendersFire(*target);
        target_name = std::format("{} of team {} at [{},{}]",
                                  ResourceManager_GetUnit(target->GetUnitType()).GetSingularName().data(),
                                  target->GetUnitTeam(), position.x + 1, position.y + 1);
    }

    return std::format(
        "priority=0x{:04X} state={} primary_targets={} kill_tasks={} units={} value={} escorts={} escort_value={} "
        "projected={} required={} fire={} recon={} target={}",
        GetPriority(), op_state <= ATTACK_STATE_ATTACK ? state_names[op_state] : "unknown", primary_targets.GetCount(),
        secondary_targets.GetCount(), unit_count, unit_value, escorts.size(), escort_value, projected_damage,
        required_damage, target_fire, recon_unit ? "yes" : "no", target_name);
}

Rect* TaskAttack::GetBounds(Rect* bounds) {
    if (kill_unit_task) {
        kill_unit_task->GetBounds(bounds);

    } else {
        Task::GetBounds(bounds);
    }

    return bounds;
}

uint8_t TaskAttack::GetType() const { return TaskType_TaskAttack; }

bool TaskAttack::IsNeeded() { return primary_targets.GetCount() > 0; }

void TaskAttack::AddUnit(UnitInfo& unit) {
    if (PruneDeadTargets()) {
        TaskManager.ClearUnitTasksAndRemindAvailable(&unit);

        return;
    }

    auto unit_type{unit.GetUnitType()};
    int32_t unit_index = managed_unit_types->Find(&unit_type);

    if (unit_index >= 0) {
        managed_unit_types.Remove(unit_index);
    }

    if (!recon_unit && !IsReleasedThisTurn(&unit) && IsReconUnitUsable(&unit)) {
        AILOG(log, "Task Attack: add spotter.");

        recon_unit = unit;
        unit.AddTask(this);

        if (!IsScheduledForTurnStart()) {
            TaskManager.AppendReminder(new (std::nothrow) class RemindTurnStart(*this));
        }

        Task_RemindMoveFinished(&unit, true);

        recon_unit->attack_site.x = 0;
        recon_unit->attack_site.y = 0;

    } else {
        TaskManager.ClearUnitTasksAndRemindAvailable(&unit);
    }
}

void TaskAttack::Init() {
    access_flags = MOBILE_AIR_UNIT | MOBILE_SEA_UNIT | MOBILE_LAND_UNIT;

    Autoplay_RecordAttack(m_team, AUTOPLAY_ATTACK_STARTED);

    TaskManager.AppendTask(primary_targets[0]);

    primary_targets[0].GetSpottedUnit()->SetTask(this);

    RemindTurnStart(true);
}

static bool TaskAttack_IsTurretUnit(ResourceID unit_type) {
    return unit_type == GUNTURRT || unit_type == ANTIMSSL || unit_type == ARTYTRRT || unit_type == ANTIAIR;
}

bool TaskAttack::IsSiegeAttack() {
    if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SIEGE_TURRETS, 0) == 0) {
        return false;
    }

    SpottedUnit* const target = kill_unit_task ? kill_unit_task->GetSpottedUnit() : nullptr;
    if (!target) {
        return false;
    }

    if (TaskAttack_IsTurretUnit(target->GetUnitType())) {
        return true;
    }

    const Point pos = target->GetLastPosition();
    const AiTurretCluster cluster =
        AiPlayer_Teams[m_team].GetEnemyModel().AnalyzeTurretCluster(pos.x, pos.y, 8, pos.x, pos.y);
    return cluster.turret_count >= 2;
}

/* local_force (items 223, 270, 303): the group outweighs the known defense around its target.
 * Mode 1 compares material with a fixed 125% margin; mode 2 uses discrete attrition exchange E >= 1.2 scaled by local
 * intel confidence (requiring >= 3 armed units and local confidence >= 0.3).
 */
bool TaskAttack::HasActualLocalSuperiority() {
    if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
        return false;
    }

    const int32_t mode = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_LOCAL_FORCE, 0);
    const Point pos = kill_unit_task->GetSpottedUnit()->GetLastPosition();
    const AiEnemyModel& model = AiPlayer_Teams[m_team].GetEnemyModel();

    if (mode >= 2) {
        const std::vector<AiForceEntry> defense = model.GetDefenseNear(pos.x, pos.y, 10);
        const float local_c = model.GetLocalIntelConfidence(pos.x, pos.y, 10);
        if (defense.empty() || local_c < 0.3f) {
            return false;
        }
        int32_t armed_count = 0;
        bool has_spotter = false;
        const std::vector<AiForceEntry> group = GetGroupForce(&armed_count, &has_spotter);
        if (armed_count < 3) {
            return false;
        }
        return AiExchange_Value(group, defense, has_spotter) >= AiExchange_RequiredCommitExchange(1.2f, local_c);
    }

    const AiLocalDefense local_def = model.EvaluateLocalDefense(pos.x, pos.y, 10);
    if (local_def.material_cost <= 0) {
        return false;
    }

    return GetUnitValue() * 100 >= local_def.material_cost * 125;
}

bool TaskAttack::HasLocalForceSuperiority() {
    if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
        return true;
    }

    if (gather_waived || (gather_start_turn >= 0 && GameManager_TurnCounter - gather_start_turn >= 3)) {
        return true;
    }

    const int32_t mode = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_LOCAL_FORCE, 0);
    SpottedUnit* const target = kill_unit_task->GetSpottedUnit();
    const Point pos = target->GetLastPosition();
    const AiEnemyModel& model = AiPlayer_Teams[m_team].GetEnemyModel();

    if (mode >= 2) {
        const AiLocalDefense local_def = model.EvaluateLocalDefense(pos.x, pos.y, 10);
        if (local_def.turret_count < 2) {
            return true;
        }

        const float local_c = model.GetLocalIntelConfidence(pos.x, pos.y, 10);
        const bool is_stale =
            !target->IsVisible() && (GameManager_TurnCounter - target->GetLastSeenTurn() > 8) && local_c < 0.45f;
        if (is_stale) {
            if (!recon_unit) {
                (void)(FindReconUnit(AWAC, 1) || FindReconUnit(SCANNER, 1) || FindReconUnit(SCOUT, 1));
            }
            if (recon_unit && (recon_hold_start_turn < 0 || GameManager_TurnCounter - recon_hold_start_turn < 2)) {
                if (recon_hold_start_turn < 0) {
                    recon_hold_start_turn = GameManager_TurnCounter;
                }
                return false;
            }
        }

        const std::vector<AiForceEntry> defense = model.GetDefenseNear(pos.x, pos.y, 10);
        if (defense.empty()) {
            return true;
        }

        int32_t armed_count = 0;
        bool has_spotter = false;
        const std::vector<AiForceEntry> group = GetGroupForce(&armed_count, &has_spotter);
        return AiExchange_Value(group, defense, has_spotter) >=
               AiExchange_RequiredCommitExchange(1.2f, std::max(0.3f, local_c));
    }

    const AiLocalDefense local_def = model.EvaluateLocalDefense(pos.x, pos.y, 10);
    if (local_def.turret_count < 2) {
        return true;
    }

    return GetUnitValue() * 100 >= local_def.material_cost * 125;
}

void TaskAttack::BeginTurn() {
    if (PruneDeadTargets()) {
        return;
    }

    if (op_state == ATTACK_STATE_INIT || !Randomizer_Generate(21)) {
        if (EvaluateLandAttack()) {
            access_flags = MOBILE_AIR_UNIT | MOBILE_LAND_UNIT;

        } else {
            access_flags = MOBILE_AIR_UNIT | MOBILE_SEA_UNIT;
        }

        if (secondary_targets.GetCount() == 0 && primary_targets.GetCount() == 0) {
            return;
        }
    }

    AssessEnemyUnits();

    attack_zone_reached = false;

    if (secondary_targets.GetCount()) {
        ChooseFirstTarget();
        UpdateReconUnit();
        EvaluateAttackReadiness();

        if (!support_attack_task &&
            (secondary_targets.GetCount() > 5 || (IsSiegeAttack() && secondary_targets.GetCount() >= 2))) {
            support_attack_task = new (std::nothrow) TaskSupportAttack(this);

            TaskManager.AppendTask(*support_attack_task);
        }
    }
}

void TaskAttack::ChildComplete(Task* task) {
    if (task->GetType() == TaskType_TaskKillUnit) {
        AILOG(log, "Task Attack: kill unit task is complete.");

        primary_targets.Remove(*dynamic_cast<TaskKillUnit*>(task));
        ATTACK_CENSUS_COUNT_KILL_TASK_END(m_team);
        secondary_targets.Remove(*dynamic_cast<TaskKillUnit*>(task));

        if (kill_unit_task == dynamic_cast<TaskKillUnit*>(task)) {
            kill_unit_task = nullptr;
        }

        if (secondary_targets.GetCount() > 0) {
            if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
                ChooseFirstTarget();
            }

        } else {
            Finish();
        }
    }
}

// a unit can strike a target this turn if it may attack it and fires at it now or from a site it reaches this turn
static bool TaskAttack_CanStrikeThisTurn(UnitInfo* unit, const SpottedUnit& target, int32_t caution_level) {
    const Point position = target.GetLastPosition();
    bool result = false;

    if (unit->hits > 0 && unit->shots > 0 && AiAttack_IsValidAttackTarget(unit, target)) {
        if (AiAttack_CanAttack(unit, target)) {
            result = true;

        } else if (unit->speed > 0) {
            const int32_t range = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE);
            const int32_t reach = range + unit->speed;

            if (Access_GetSquaredDistance(unit, position) <= reach * reach) {
                Point site;
                int32_t projected_damage;

                result = AiAttack_ChooseSiteForAttacker(unit, position, &site, &projected_damage, caution_level, range,
                                                        true);
            }
        }
    }

    return result;
}

void TaskAttack::HandOverUnit(UnitInfo& unit, TaskKillUnit& task) {
    AILOG(log, "{} at [{},{}] takes on {} at [{},{}].",
          ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), unit.grid_x + 1, unit.grid_y + 1,
          ResourceManager_GetUnit(task.GetSpottedUnit()->GetUnitType()).GetSingularName().data(),
          task.GetSpottedUnit()->GetLastPositionX() + 1, task.GetSpottedUnit()->GetLastPositionY() + 1);

    TaskManager.ClearUnitTasksAndRemindAvailable(&unit);
    task.AddUnit(unit);
    Task_RemindMoveFinished(&unit, true);
}

void TaskAttack::AddTargetsWithinReach(SmartList<UnitInfo>& units) {
    AILOG(log, "Task Attack: look for targets within reach.");

    for (auto it = AiPlayer_Teams[m_team].GetSpottedUnits().Begin(),
              it_end = AiPlayer_Teams[m_team].GetSpottedUnits().End();
         it != it_end && units.GetCount() > 0; ++it) {
        if ((*it).GetHits() > 0 && (!(*it).GetTask() || (*it).GetTask() == this) &&
            AiPlayer_Teams[m_team].IsEnemyTeam((*it).GetUnitTeam()) &&
            (((*it).GetUnitFlags() & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) ||
             (*it).GetValues()->GetAttribute(ATTRIB_ATTACK) > 0)) {
            SmartList<UnitInfo> strikers;
            int32_t projected_damage = 0;

            for (auto it2 = units.Begin(), it2_end = units.End(); it2 != it2_end; ++it2) {
                if (TaskAttack_CanStrikeThisTurn(it2->Get(), *it, GetCautionLevel(*it2))) {
                    strikers.PushBack(*it2);
                    projected_damage += TaskKillUnit::GetProjectedDamage(it2->Get(), *it);
                }
            }

            if (strikers.GetCount() > 0) {
                SmartPointer<TaskKillUnit> kill_task(new (std::nothrow) TaskKillUnit(this, it->Get(), m_base_priority));

                // the units on site alone must be able to destroy the target
                if (projected_damage >= kill_task->GetRequiredDamage()) {
                    AILOG_LOG(log, "Add {} at [{},{}].",
                              ResourceManager_GetUnit((*it).GetUnitType()).GetSingularName().data(),
                              (*it).GetLastPositionX() + 1, (*it).GetLastPositionY() + 1);

                    kill_task->HoldRecruitsThisTurn();
                    (*it).SetTask(this);
                    secondary_targets.PushBack(*kill_task);
                    TaskManager.AppendTask(*kill_task);

                    for (auto it2 = strikers.Begin(), it2_end = strikers.End(); it2 != it2_end; ++it2) {
                        HandOverUnit(*it2, *kill_task);
                        units.Remove(*it2);
                    }
                }
            }
        }
    }
}

void TaskAttack::PressOn(TaskKillUnit& task) {
    SmartList<UnitInfo> units;

    for (auto it = task.GetUnits().Begin(), it_end = task.GetUnits().End(); it != it_end; ++it) {
        if ((*it).hits > 0 && (*it).shots > 0) {
            units.PushBack(*it);
        }
    }

    if (units.GetCount() > 0) {
        SmartList<UnitInfo> remaining;

        AILOG(log, "Task Attack: press on after a kill.");

        // the attack's own targets come first
        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            bool is_handed_over = false;

            for (auto it2 = secondary_targets.Begin(), it2_end = secondary_targets.End(); it2 != it2_end; ++it2) {
                SpottedUnit* target = (*it2).GetSpottedUnit();

                if (it2->Get() != &task && target &&
                    TaskAttack_CanStrikeThisTurn(it->Get(), *target, GetCautionLevel(*it))) {
                    HandOverUnit(*it, *it2);
                    is_handed_over = true;
                    break;
                }
            }

            if (!is_handed_over) {
                remaining.PushBack(*it);
            }
        }

        // the others take on enemies within reach that they can destroy this turn
        if (remaining.GetCount() > 0) {
            AddTargetsWithinReach(remaining);
        }
    }
}

void TaskAttack::EndTurn() {
    if (PruneDeadTargets()) {
        return;
    }

    EvaluateAttackReadiness();

    if (recon_unit && recon_unit->speed > 0) {
        Task_RemindMoveFinished(&*recon_unit, true);
    }

    if (support_attack_task) {
        for (auto it = support_attack_task->GetUnits().Begin(), it_end = support_attack_task->GetUnits().End();
             it != it_end; ++it) {
            if ((*it).speed > 0 && Task_IsReadyToTakeOrders(it->Get()) && (*it).GetTask() == this) {
                Task_RemindMoveFinished(it->Get(), true);
            }
        }
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            if ((*it2).speed > 0 && Task_IsReadyToTakeOrders(it2->Get()) && (*it2).GetTask() == this) {
                Task_RemindMoveFinished(it2->Get(), true);
            }
        }
    }
}

bool TaskAttack::ExchangeOperator(UnitInfo& unit) {
    bool result;

    if (recon_unit && kill_unit_task && exchange_turn != GameManager_TurnCounter && !IsReleasedThisTurn(&unit)) {
        Point position = kill_unit_task->DeterminePosition();

        if (Access_GetSquaredDistance(&unit, position) < Access_GetSquaredDistance(&*recon_unit, position) &&
            IsReconUnitUsable(&unit)) {
            SmartPointer<UnitInfo> copy(recon_unit);

            if (leader == recon_unit) {
                leader->RemoveDelayedTask(this);
                leader = unit;
                leader->AddDelayedTask(this);
            }

            recon_unit = unit;

            unit.AddTask(this);

            unit.attack_site.x = 0;
            unit.attack_site.y = 0;

            Task_RemindMoveFinished(&unit);

            exchange_turn = GameManager_TurnCounter;
            ReleaseThisTurn(&*copy);

            TaskManager.ClearUnitTasksAndRemindAvailable(&*copy);

            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::Execute(UnitInfo& unit) {
    bool result;

    PruneDeadTargets();

    if (secondary_targets.GetCount() > 0) {
        if (unit.speed > 0 && unit.IsReadyForOrders(this)) {
            AILOG(log, "Task Attack: move finished.");

            if (Task_IsRepairDue(&unit, leader == unit || recon_unit == unit)) {
                unit.RemoveTasks();

                SmartPointer<Task> repair_task(new (std::nothrow) TaskRepair(&unit));

                TaskManager.AppendTask(*repair_task);

                result = true;

            } else {
                result = MoveCombatUnit(this, &unit);
            }

        } else {
            result = false;
        }

    } else {
        RemoveUnit(unit);
        unit.RemoveTask(this);

        result = false;
    }

    return result;
}

void TaskAttack::RecordReach() {
    if (!reach_recorded) {
        reach_recorded = true;

        Autoplay_RecordAttack(m_team, AUTOPLAY_ATTACK_REACHED);
    }
}

void TaskAttack::RecordEnd(int32_t event) {
    if (!end_recorded) {
        end_recorded = true;

        Autoplay_RecordAttack(m_team, event);
    }
}

void TaskAttack::RemoveSelf() {
    RecordEnd(AUTOPLAY_ATTACK_DROPPED);

    if (support_attack_task) {
        support_attack_task->RemoveSelf();
    }

    if (leader) {
        leader->RemoveDelayedTask(this);
        TaskManager.ClearUnitTasksAndRemindAvailable(&*leader);
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit()) {
            (*it).GetSpottedUnit()->SetTask(nullptr);
        }

        (*it).RemoveSelf();
    }

    primary_targets.Clear();
    secondary_targets.Clear();
    kill_unit_task = nullptr;
    m_parent = nullptr;
    support_attack_task = nullptr;
    leader = nullptr;
    leader_task = nullptr;
    recon_unit = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAttack::RemoveUnit(UnitInfo& unit) {
    if (recon_unit == unit) {
        recon_unit = nullptr;
    }

    if (leader == unit) {
        leader->RemoveDelayedTask(this);
        leader = nullptr;
        leader_task = nullptr;
    }

    if (!IsScheduledForTurnStart()) {
        TaskManager.AppendReminder(new (std::nothrow) class RemindTurnStart(*this));
    }
}

uint32_t TaskAttack::GetAccessFlags() const { return access_flags; }

int32_t TaskAttack::GetHighestScan() {
    int32_t unit_scan = 0;

    if (recon_unit) {
        unit_scan = recon_unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            int32_t scan = (*it2).GetBaseValues()->GetAttribute(ATTRIB_SCAN);

            if (scan > unit_scan) {
                unit_scan = scan;
            }
        }
    }

    return unit_scan;
}

bool TaskAttack::MoveCombatUnit(Task* task, UnitInfo* unit) {
    int32_t caution_level;
    bool result;

    AILOG(log, "Task Attack: move combat unit.");

    if (op_state > ATTACK_STATE_GATHER_FORCES) {
        caution_level = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;

    } else {
        caution_level = CAUTION_LEVEL_AVOID_ALL_DAMAGE;
    }

    if (Task_RetreatFromDanger(task, unit, caution_level)) {
        AILOG_LOG(log, "{} at [{},{}] retreats from danger.",
                  ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
                  unit->grid_y + 1);

        result = true;

    } else if (secondary_targets.GetCount() == 0) {
        result = false;

    } else {
        /* Attack gathering: a unit that is already in assault range holds until the share of units is near the leader,
         * it gets no new move order (the leader is not held, the others gather on it) */
        if (op_state >= ATTACK_STATE_GATHER_FORCES && op_state < ATTACK_STATE_NORMAL_SEARCH && leader != unit &&
            AiEconomy_Get(m_team, AI_ECONOMY_ATTACK_GATHER) > 0 && IsUnitInAssaultRange(unit) &&
            !IsGatherShareReached()) {
            AILOG_LOG(log, "Attack gathering: {} at [{},{}] in assault range holds.",
                      ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
                      unit->grid_y + 1);

            unit->attack_site.x = unit->grid_x;
            unit->attack_site.y = unit->grid_y;

            return false;
        }

        if (op_state >= ATTACK_STATE_ATTACK && unit->ammo > 0) {
            if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
                Point site;
                Point position = kill_unit_task->DeterminePosition();
                const int32_t siege_mode = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SIEGE_TURRETS, 0);
                const int32_t base_range = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE);
                int32_t unit_range = base_range + unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED);
                int32_t projected_damage;

                if (siege_mode >= 2 && IsSiegeAttack()) {
                    const AiTurretCluster cluster = AiPlayer_Teams[m_team].GetEnemyModel().AnalyzeTurretCluster(
                        position.x, position.y, 8, position.x, position.y);
                    const bool is_air = (unit->flags & MOBILE_AIR_UNIT) != 0;
                    const int32_t threat_range = is_air ? cluster.max_air_range : cluster.max_ground_range;

                    if (threat_range > 0 && base_range <= threat_range && !HasActualLocalSuperiority()) {
                        unit->attack_site = Point(unit->grid_x, unit->grid_y);
                        return false;
                    }

                    if (threat_range > 0 && base_range > threat_range) {
                        if (AiAttack_ChooseSiteForAttacker(unit, position, &site, &projected_damage,
                                                           CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE, base_range, false,
                                                           true)) {
                            unit->attack_site = site;
                            if (unit->grid_x == unit->attack_site.x && unit->grid_y == unit->attack_site.y) {
                                return false;
                            }
                            if (projected_damage < unit->hits) {
                                SmartPointer<TaskMove> move_task(
                                    new (std::nothrow) TaskMove(unit, task, 0, CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE,
                                                                site, &TaskTransport_MoveFinishedCallback));
                                TaskManager.AppendTask(*move_task);
                                return true;
                            }
                        }
                        // No safe standoff firing square outside known turret reach: hold instead of diving in.
                        unit->attack_site = Point(unit->grid_x, unit->grid_y);
                        return false;
                    }
                }

                if (Access_GetSquaredDistance(unit, position) <= unit_range * unit_range) {
                    unit_range = base_range;
                }

                if (AiAttack_ChooseSiteForAttacker(unit, position, &site, &projected_damage,
                                                   CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE, unit_range)) {
                    unit->attack_site = site;

                    if (unit->grid_x == unit->attack_site.x && unit->grid_y == unit->attack_site.y) {
                        return false;
                    }

                    if (projected_damage < unit->hits * GetFireShare(unit)) {
                        SmartPointer<TaskMove> move_task(
                            new (std::nothrow) TaskMove(unit, task, 0,
                                                        projected_damage < unit->hits
                                                            ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE
                                                            : CAUTION_LEVEL_NONE,
                                                        site,
                                                        &TaskTransport_MoveFinishedCallback));

                        TaskManager.AppendTask(*move_task);

                        return true;
                    }

                    AILOG_LOG(log, "Attack square found, but it's too dangerous.");

                } else {
                    // the unit waits with the group like a unit whose square is too dangerous; given away, it would be
                    // taken back at once by its kill task, which still needs it
                    AILOG_LOG(log, "Attack with {} impossible, no free square in range.",
                              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());
                }

            } else {
                return false;
            }
        }

        if (DetermineLeader()) {
            if (leader != unit) {
                if (Task_IsReadyToTakeOrders(&*leader)) {
                    if (unit->grid_x == unit->attack_site.x && unit->grid_y == unit->attack_site.y) {
                        result = false;

                    } else {
                        AILOG_LOG(log, "Grouping unit with {} at [{},{}]",
                                  ResourceManager_GetUnit(leader->GetUnitType()).GetSingularName().data(),
                                  leader->grid_x + 1, leader->grid_y + 1);

                        if (Access_GetApproximateDistance(&*leader, unit) / 2 >
                            unit->GetBaseValues()->GetAttribute(ATTRIB_SPEED)) {
                            if (MoveUnit(task, unit, GetLeaderDestination(), caution_level)) {
                                result = true;

                            } else {
                                EvaluateAttackReadiness();

                                result = false;
                            }

                        } else {
                            FindNewSiteForUnit(unit);

                            if (unit->grid_x == unit->attack_site.x && unit->grid_y == unit->attack_site.y) {
                                EvaluateAttackReadiness();

                                result = false;

                            } else {
                                SmartPointer<TaskMove> move_task(
                                    new (std::nothrow) TaskMove(unit, task, 0, caution_level, unit->attack_site,
                                                                &TaskTransport_MoveFinishedCallback));

                                move_task->SetFinishOnArrival(true);

                                TaskManager.AppendTask(*move_task);

                                result = true;
                            }
                        }
                    }

                } else {
                    result = false;
                }

            } else {
                result = PlanMoveForReconUnit();
            }

        } else {
            result = false;
        }
    }

    return result;
}

bool TaskAttack::IsDestinationReached(UnitInfo* unit) {
    return unit->grid_x == unit->attack_site.x && unit->grid_y == unit->attack_site.y;
}

UnitInfo* TaskAttack::DetermineLeader() {
    UnitInfo* result;

    if (leader && IsViableLeader(&*leader)) {
        result = &*leader;

    } else {
        Point position;
        SmartPointer<UnitInfo> candidate(leader);
        int32_t distance;
        int32_t minimum_distance{INT32_MAX};

        attack_zone_reached = false;

        if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
            position = kill_unit_task->DeterminePosition();

        } else {
            position.x = 0;
            position.y = 0;
        }

        leader = recon_unit;
        leader_task = this;

        if (recon_unit) {
            minimum_distance = Access_GetSquaredDistance(&*recon_unit, position);
        }

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                if (IsViableLeader(it2->Get())) {
                    distance = Access_GetSquaredDistance(it2->Get(), position);

                    if (!recon_unit || distance < minimum_distance) {
                        leader = it2->Get();
                        leader_task = it->Get();
                        minimum_distance = distance;
                    }
                }
            }
        }

        if (!leader) {
            for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                    distance = Access_GetSquaredDistance(it2->Get(), position);

                    if (!leader || distance < minimum_distance) {
                        leader = it2->Get();
                        leader_task = it->Get();
                        minimum_distance = distance;
                    }
                }
            }
        }

        if (candidate) {
            candidate->RemoveDelayedTask(this);
        }

        if (leader) {
            leader->AddDelayedTask(this);
        }

        result = &*leader;
    }

    return result;
}

bool TaskAttack::EvaluateLandAttack() {
    SpottedUnit* target = nullptr;
    bool result;

    AILOG(log, "Task Attack: Deciding if land attack is possible.");

    for (uint32_t i = 0; !target && i < primary_targets.GetCount(); ++i) {
        target = primary_targets[i].GetSpottedUnit();
    }

    if (target) {
        WeightTable weight_table;
        bool sea_unit_present = false;
        uint16_t task_priority = GetPriority();

        weight_table = AiPlayer_Teams[m_team].GetExtendedWeightTable(*target, 0x03);

        for (uint32_t i = 0; i < weight_table.GetCount(); ++i) {
            if (weight_table[i].weight > 0 &&
                !(ResourceManager_GetUnit(weight_table[i].unit_type).GetFlags() & MOBILE_LAND_UNIT) &&
                (ResourceManager_GetUnit(weight_table[i].unit_type).GetFlags() & MOBILE_SEA_UNIT)) {
                sea_unit_present = true;
            }
        }

        if (sea_unit_present) {
            auto world = ResourceManager_GetActiveWorld();
            AccessMap access_map(world);
            bool stationary_unit_present = false;
            Point position;
            Rect bounds;
            int32_t worth_of_land_units;
            int32_t worth_of_sea_units;

            rect_init(&bounds, 0, 0, 0, 0);

            for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
                for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
                    if (world->GetSurfaceType(x, y) == SURFACE_TYPE_LAND) {
                        access_map(x, y) = 2;
                    }
                }
            }

            for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
                 it != it_end; ++it) {
                if ((*it).GetUnitType() == BRIDGE && (*it).IsVisibleToTeam(m_team)) {
                    access_map((*it).grid_x, (*it).grid_y) = 2;
                }
            }

            for (auto it = primary_targets.Begin(), it_end = primary_targets.End(); it != it_end; ++it) {
                SpottedUnit* spotted_unit = (*it).GetSpottedUnit();

                if (spotted_unit) {
                    position = spotted_unit->GetLastPosition();

                    if (access_map(position.x, position.y) == 2) {
                        SmartPointer<Continent> continent(new (std::nothrow)
                                                              Continent(access_map.GetMap(), 3, position, 0));
                        continent->GetBounds(bounds);
                    }
                }
            }

            worth_of_land_units = 0;
            worth_of_sea_units = 0;

            weight_table = AiPlayer_Teams[m_team].GetExtendedWeightTable(*target, 0x01);

            for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
                 it != it_end; ++it) {
                if ((*it).ammo > 0 && (*it).ammo >= (*it).GetBaseValues()->GetAttribute(ATTRIB_ROUNDS) &&
                    !((*it).flags & MOBILE_AIR_UNIT) &&
                    (((*it).flags & MOBILE_SEA_UNIT) || access_map((*it).grid_x, (*it).grid_y) == 3) &&
                    Task_IsRecruitable(it->Get(), m_team, task_priority) &&
                    weight_table.GetWeight((*it).GetUnitType())) {
                    if ((*it).flags & MOBILE_SEA_UNIT) {
                        worth_of_sea_units += (*it).GetBaseValues()->GetAttribute(ATTRIB_TURNS);

                    } else {
                        worth_of_land_units += (*it).GetBaseValues()->GetAttribute(ATTRIB_TURNS);
                    }
                }
            }

            AILOG_LOG(log, "Land unit value: {}, sea unit value {}", worth_of_land_units, worth_of_sea_units);

            if (worth_of_sea_units > 0 || worth_of_land_units > 0) {
                result = worth_of_land_units > worth_of_sea_units;

            } else {
                for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team == m_team && (*it).GetUnitType() == LANDPLT) {
                        stationary_unit_present = true;

                        if (access_map((*it).grid_x, (*it).grid_y) == 3) {
                            return true;
                        }
                    }
                }

                if (!stationary_unit_present) {
                    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                         it != it_end; ++it) {
                        if ((*it).team == m_team && access_map((*it).grid_x, (*it).grid_y) == 3) {
                            return true;
                        }
                    }
                }

                result = false;
            }

        } else {
            AILOG_LOG(log, "Must attack via land, targets are not near water");

            result = true;
        }

    } else {
        result = true;
    }

    return result;
}

void TaskAttack::Finish() {
    AILOG(log, "Task Attack: finish.");

    RecordEnd(AUTOPLAY_ATTACK_WON);

    if (support_attack_task) {
        support_attack_task->RemoveSelf();
        support_attack_task = nullptr;
    }

    // the leader would otherwise keep scheduling turn ends for the finished attack
    if (leader) {
        leader->RemoveDelayedTask(this);
        leader = nullptr;
    }

    if (recon_unit) {
        TaskManager.ClearUnitTasksAndRemindAvailable(&*recon_unit);
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit()) {
            (*it).GetSpottedUnit()->SetTask(nullptr);
        }

        (*it).RemoveSelf();
    }

    primary_targets.Clear();
    secondary_targets.Clear();

    /* after a merge the kill task belongs to the attack that took the targets over */
    kill_unit_task = nullptr;

    TaskManager.RemoveTask(*this);
}

/* A kill task whose target is gone (RemoveSelf of the kill task) only tells its own parent. An attack that took the
 * task over or still lists it as primary target would keep it. Returns true when the attack was finished here. */
bool TaskAttack::PruneDeadTargets() {
    bool is_removed = false;

    for (;;) {
        SmartPointer<TaskKillUnit> dead_task;

        for (auto it = primary_targets.Begin(), it_end = primary_targets.End(); !dead_task && it != it_end; ++it) {
            if (!(*it).GetSpottedUnit()) {
                dead_task = it->Get();
            }
        }

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); !dead_task && it != it_end; ++it) {
            if (!(*it).GetSpottedUnit()) {
                dead_task = it->Get();
            }
        }

        if (!dead_task) {
            break;
        }

        AILOG(log, "Task Attack: drop dead kill unit task.");

        primary_targets.Remove(*dead_task);
        secondary_targets.Remove(*dead_task);

        if (kill_unit_task == dead_task) {
            kill_unit_task = nullptr;
        }

        is_removed = true;
    }

    if (is_removed) {
        if (secondary_targets.GetCount() > 0) {
            if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
                ChooseFirstTarget();
            }

        } else {
            Finish();

            return true;
        }
    }

    return false;
}

bool TaskAttack::RequestReconUnit(ResourceID unit_type, int32_t safe_distance) {
    bool result;

    if (UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], unit_type)->GetAttribute(ATTRIB_SCAN) >=
        safe_distance) {
        if (recon_unit) {
            if (recon_unit->GetUnitType() == unit_type) {
                return true;
            }

            TaskManager.ClearUnitTasksAndRemindAvailable(&*recon_unit);

            recon_unit = nullptr;
        }

        if (managed_unit_types->Find(&unit_type) >= 0) {
            result = true;

        } else {
            SmartPointer<TaskObtainUnits> obtain_units_task(new (std::nothrow)
                                                                TaskObtainUnits(this, DeterminePosition()));

            obtain_units_task->AddUnit(unit_type);

            managed_unit_types.PushBack(&unit_type);

            TaskManager.AppendTask(*obtain_units_task);

            result = true;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::FindReconUnit(ResourceID unit_type, int32_t safe_distance) {
    bool result;

    if (UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], unit_type)->GetAttribute(ATTRIB_SCAN) >=
        safe_distance) {
        SmartList<UnitInfo>* units{nullptr};
        UnitInfo* new_recon_unit{nullptr};
        uint16_t task_priority = GetPriority();

        if (ResourceManager_GetUnit(unit_type).GetFlags() & MOBILE_AIR_UNIT) {
            units = &UnitsManager_MobileAirUnits;

        } else {
            units = &UnitsManager_MobileLandSeaUnits;
        }

        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            // a damaged recon unit is not taken back from its repair task, Execute() would send it there again
            if ((*it).GetUnitType() == unit_type && (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN) >= safe_distance &&
                !Task_IsRepairDue(it->Get(), true) && Task_IsRecruitable(it->Get(), m_team, task_priority)) {
                if (!new_recon_unit || (new_recon_unit->GetTask() && !(*it).GetTask())) {
                    new_recon_unit = it->Get();
                }
            }
        }

        if (new_recon_unit) {
            if (recon_unit) {
                TaskManager.ClearUnitTasksAndRemindAvailable(&*recon_unit);
            }

            new_recon_unit->RemoveTasks();
            new_recon_unit->AddTask(this);
            recon_unit = new_recon_unit;

            recon_unit->attack_site.x = 0;
            recon_unit->attack_site.y = 0;

            result = true;

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::IsReconUnitUsable(UnitInfo* unit) {
    bool result;

    if ((unit->GetUnitType() == AWAC || unit->GetUnitType() == SCOUT || unit->GetUnitType() == SCANNER ||
         unit->GetUnitType() == FASTBOAT) &&
        !Task_IsRepairDue(unit, true)) {
        int32_t safe_distance_ground;
        int32_t safe_distance_air;

        GetSafeDistances(&safe_distance_air, &safe_distance_ground);

        if (unit->GetUnitType() == AWAC) {
            result = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN) >= safe_distance_air;

        } else {
            result = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN) >= safe_distance_ground;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::IsWithinAttackRange(SpottedUnit* target, Point position) {
    bool result;

    if (target && target->GetAmmo() > 0) {
        int32_t distance = target->GetAttackRange() - 3;

        distance = distance * distance;

        result = Access_GetSquaredDistance(target->GetLastPosition(), position) <= distance;

    } else {
        result = false;
    }

    return result;
}

void TaskAttack::GetSafeDistances(int32_t* safe_distance_air, int32_t* safe_distance_ground) {
    *safe_distance_air = 0;
    *safe_distance_ground = 0;

    /* the target of the kill task can be gone already (forgotten) while the task waits to be ended */
    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        const Point target_position = kill_unit_task->GetSpottedUnit()->GetLastPosition();
        int32_t safe_air_distance;
        int32_t safe_ground_distance;

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            SpottedUnit* target = (*it).GetSpottedUnit();

            if (target) {
                UnitValues* unit_values = target->GetValues();

                if (unit_values->GetAttribute(ATTRIB_ATTACK) > 0) {
                    if (it->Get() == &*kill_unit_task || IsWithinAttackRange(target, target_position)) {
                        if (Access_IsValidAttackTargetType(target->GetUnitType(), AWAC)) {
                            *safe_distance_air =
                                std::max(*safe_distance_air, unit_values->GetAttribute(ATTRIB_RANGE) + 1);

                        } else {
                            *safe_distance_ground =
                                std::max(*safe_distance_ground, unit_values->GetAttribute(ATTRIB_RANGE) + 1);
                        }
                    }
                }
            }
        }

        safe_air_distance =
            *safe_distance_air -
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], AWAC)->GetAttribute(ATTRIB_SCAN);

        if (access_flags & MOBILE_LAND_UNIT) {
            safe_ground_distance =
                *safe_distance_ground -
                UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], SCANNER)->GetAttribute(ATTRIB_SCAN);

        } else {
            safe_ground_distance =
                *safe_distance_ground -
                UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[m_team], FASTBOAT)->GetAttribute(ATTRIB_SCAN);
        }

        if (safe_air_distance > 0 && safe_ground_distance > 0) {
            int32_t safe_distane = std::min(safe_air_distance, safe_ground_distance);

            *safe_distance_air -= safe_distane;
            *safe_distance_ground -= safe_distane;
        }

        if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SIEGE_TURRETS, 0) == 1 && IsSiegeAttack()) {
            const AiTurretCluster cluster = AiPlayer_Teams[m_team].GetEnemyModel().AnalyzeTurretCluster(
                target_position.x, target_position.y, 8, target_position.x, target_position.y);
            if (cluster.max_air_range > 0) {
                *safe_distance_air = std::max(*safe_distance_air, cluster.max_air_range + 1);
            }
            if (cluster.max_ground_range > 0) {
                *safe_distance_ground = std::max(*safe_distance_ground, cluster.max_ground_range + 1);
            }
        }
    }
}

void TaskAttack::UpdateReconUnit() {
    if (kill_unit_task) {
        int32_t safe_air_distance;
        int32_t safe_ground_distance;

        AILOG(log, "Task Attack: Update recon distances.");

        GetSafeDistances(&safe_air_distance, &safe_ground_distance);

        if (recon_unit) {
            if (recon_unit->GetUnitType() == AWAC) {
                if (recon_unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN) >= safe_air_distance) {
                    return;
                }

            } else {
                if (recon_unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN) >= safe_ground_distance) {
                    return;
                }
            }
        }

        AILOG_LOG(log, "Choose proper spotting unit.");

        if (access_flags & MOBILE_SEA_UNIT) {
            if (!FindReconUnit(FASTBOAT, safe_ground_distance) && !FindReconUnit(AWAC, safe_air_distance)) {
                RequestReconUnit(FASTBOAT, safe_ground_distance);
                RequestReconUnit(AWAC, safe_air_distance);
            }

        } else if (access_flags & MOBILE_LAND_UNIT) {
            if (IsSiegeAttack()) {
                if (!FindReconUnit(SCANNER, safe_ground_distance) && !FindReconUnit(SCOUT, safe_ground_distance) &&
                    !FindReconUnit(AWAC, safe_air_distance) && !RequestReconUnit(SCANNER, safe_ground_distance)) {
                    RequestReconUnit(SCOUT, safe_ground_distance);
                    RequestReconUnit(AWAC, safe_air_distance);
                }
            } else if (!FindReconUnit(SCOUT, safe_ground_distance) && !FindReconUnit(SCANNER, safe_ground_distance) &&
                       !FindReconUnit(AWAC, safe_air_distance) && !RequestReconUnit(SCOUT, safe_ground_distance)) {
                RequestReconUnit(SCANNER, safe_ground_distance);
                RequestReconUnit(AWAC, safe_air_distance);
            }

        } else {
            if (!FindReconUnit(AWAC, safe_air_distance)) {
                RequestReconUnit(AWAC, 0);
            }
        }
    }
}

/* The group decides as one (test switch group_decision, or risk_budget while the team takes risks) */
bool TaskAttack::IsGroupDeciding() const {
    return Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_GROUP_DECISION, 0) != 0 || AiFortress_IsRiskActive(m_team);
}

/* the armed units of the attack with ammunition within \p distance of the site */
std::vector<AiForceEntry> TaskAttack::GetForceNear(Point site, int32_t distance, int32_t* armed_count) {
    std::vector<AiForceEntry> result;

    *armed_count = 0;

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            if ((*it2).hits > 0 && (*it2).ammo > 0 &&
                Access_GetSquaredDistance(it2->Get(), site) <= distance * distance) {
                const AiUnitCombatStats stats = AiPlayer_FillUnitCombatStats(it2->Get());

                if (stats.attack > 0 && stats.shots > 0) {
                    AiEnemyModel_MergeForceEntry(result, stats, 1.0f);
                    ++*armed_count;
                }
            }
        }
    }

    return result;
}

/* the exchange of the force against the known defense around the target, and what the group asks for */
float TaskAttack::GetTargetExchange(const std::vector<AiForceEntry>& force, const SpottedUnit& target, float* required,
                                    bool is_risk, bool is_going) const {
    static constexpr int32_t defense_distance{8};
    const AiEnemyModel& model = AiPlayer_Teams[m_team].GetEnemyModel();
    const Point position = target.GetLastPosition();

    *required = AiFortress_GetRequiredExchange(
        model.GetLocalIntelConfidence(position.x, position.y, defense_distance), is_risk, is_going);

    return AiExchange_Value(force, model.GetDefenseNear(position.x, position.y, defense_distance));
}

/* Goes in or waits, once a turn and target. The group are the units within 12 squares of the leader; it goes in when
 * it is at least 3 armed units, half of those the attack has, and the exchange is good enough. A group that went in
 * goes on until the exchange is clearly worse.
 */
void TaskAttack::DecideGroup() {
    static constexpr int32_t group_distance{12};

    SpottedUnit* const target = kill_unit_task ? kill_unit_task->GetSpottedUnit() : nullptr;

    if (!target || !leader || !IsGroupDeciding()) {
        is_decision_go = false;
        is_committed = false;
        decision_turn = -1;

        return;
    }

    if (decision_turn == GameManager_TurnCounter && decision_target == target->GetUnitId()) {
        return;
    }

    const bool is_going = is_committed && decision_target == target->GetUnitId();
    const bool is_risk = AiFortress_IsRiskActive(m_team);
    int32_t armed_near = 0;
    int32_t armed_all = 0;
    float required = 0.0f;

    decision_turn = GameManager_TurnCounter;
    decision_target = target->GetUnitId();
    is_decision_go = false;

    const std::vector<AiForceEntry> force =
        GetForceNear(Point(leader->grid_x, leader->grid_y), group_distance, &armed_near);

    (void)GetForceNear(Point(leader->grid_x, leader->grid_y), ResourceManager_MapSize.x + ResourceManager_MapSize.y,
                       &armed_all);

    if (armed_near >= 3) {
        const float exchange = GetTargetExchange(force, *target, &required, false, is_going);

        if (exchange >= required) {
            /* without the switch of the group decision only the risks of the budget are taken here */
            is_decision_go = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_GROUP_DECISION, 0) != 0 || is_risk;

        } else if (is_risk) {
            (void)GetTargetExchange(force, *target, &required, true, is_going);

            if (exchange >= required) {
                if (risk_turn != GameManager_TurnCounter) {
                    risk_turn = GameManager_TurnCounter;
                    is_risk_taken = AiFortress_TakeRisk(m_team, GetUnitValue());
                }

                is_decision_go = is_risk_taken;
            }
        }

        AILOG(log, "Group decision of {} units: exchange {:.2f}, needed {:.2f}, {}.", armed_near, exchange, required,
              is_decision_go ? "go" : "wait");

        Autoplay_RecordFortress(m_team, is_decision_go ? AUTOPLAY_FORTRESS_GROUP_GO : AUTOPLAY_FORTRESS_GROUP_WAIT);
    }

    is_committed = is_decision_go && armed_near * 2 >= armed_all;
}

bool TaskAttack::IsUnitCommitted(UnitInfo* unit) {
    static constexpr int32_t group_distance{12};

    if (!IsGroupDeciding()) {
        return false;
    }

    DecideGroup();

    return is_committed && leader && unit->ammo > 0 &&
           unit->hits * 3 >= unit->GetBaseValues()->GetAttribute(ATTRIB_HITS) &&
           Access_GetSquaredDistance(unit, Point(leader->grid_x, leader->grid_y)) <= group_distance * group_distance;
}

/* The damage of a square counts the fire of every enemy on one unit: the units of a group that goes in share it. 1 for
 * a unit on its own.
 */
int32_t TaskAttack::GetFireShare(UnitInfo* unit) {
    static constexpr int32_t share_distance{8};
    static constexpr int32_t share_max{8};
    int32_t result = 1;

    if (IsUnitCommitted(unit)) {
        (void)GetForceNear(Point(unit->grid_x, unit->grid_y), share_distance, &result);
    }

    return std::clamp(result, 1, share_max);
}

/* With the group decision a leader that found no safe square nearer to the target, but does not reach it from where it
 * is, stands in front of the defense: that is no reached attack zone.
 */
bool TaskAttack::IsLeaderStuck(UnitInfo* unit) {
    if (!IsGroupDeciding() || !kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
        return false;
    }

    const int32_t reach = 1 + std::max(unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE),
                                       unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN));

    return Access_GetSquaredDistance(unit, kill_unit_task->GetSpottedUnit()->GetLastPosition()) > reach * reach;
}

/* The group keeps its target for the turn. At the first choice of a turn it keeps the last target while the exchange
 * there is good, else it takes the one with the best exchange among its targets. Returns false when the switch is off:
 * the target is chosen as before.
 */
bool TaskAttack::ChooseGroupTarget(TaskKillUnit* previous) {
    if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_GROUP_DECISION, 0) == 0) {
        return false;
    }

    SmartPointer<TaskKillUnit> best;

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        if (it->Get() == previous && (*it).GetSpottedUnit()) {
            best = previous;
        }
    }

    if ((!best || target_turn != GameManager_TurnCounter) && leader) {
        int32_t armed_count = 0;
        const std::vector<AiForceEntry> force = GetForceNear(Point(leader->grid_x, leader->grid_y), 12, &armed_count);
        float best_rating = 0.0f;
        float required = 1.0f;

        target_turn = GameManager_TurnCounter;

        if (armed_count >= 3) {
            if (best) {
                best_rating = GetTargetExchange(force, *best->GetSpottedUnit(), &required, false, is_committed);
                best_rating /= required;
            }

            if (best_rating < 1.0f) {
                for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                    if (it->Get() == previous || !(*it).GetSpottedUnit()) {
                        continue;
                    }

                    float rating = GetTargetExchange(force, *(*it).GetSpottedUnit(), &required, false, false);

                    rating /= required;

                    /* a change of the target has to be worth the way */
                    if (!best || rating > best_rating * 1.25f) {
                        best = it->Get();
                        best_rating = rating;
                    }
                }
            }
        }
    }

    if (!best) {
        best = secondary_targets[0];
    }

    if (secondary_targets[0].GetId() != best->GetId()) {
        secondary_targets.Remove(*best);
        secondary_targets.PushFront(*best);
    }

    kill_unit_task = best;

    if (best.Get() != previous) {
        recon_hold_start_turn = -1;
        attack_zone_reached = false;

        if (previous) {
            Autoplay_RecordFortress(m_team, AUTOPLAY_FORTRESS_TARGET_CHANGE);
        }
    }

    return true;
}

void TaskAttack::ChooseFirstTarget() {
    AILOG(log, "Task Attack: Deciding which target to attack first.");
    TaskKillUnit* const prev_kill = kill_unit_task.Get();

    if (secondary_targets.GetCount() > 0) {
        kill_unit_task = secondary_targets[0];

        if (ChooseGroupTarget(prev_kill)) {
            return;
        }

        if (IsSiegeAttack() && secondary_targets.GetCount() > 1 && kill_unit_task && kill_unit_task->GetSpottedUnit()) {
            const Point approach_pos = leader ? Point(leader->grid_x, leader->grid_y) : DeterminePosition();
            const Point primary_pos =
                (primary_targets.GetCount() > 0 && primary_targets[0].GetSpottedUnit())
                    ? primary_targets[0].GetSpottedUnit()->GetLastPosition()
                    : kill_unit_task->GetSpottedUnit()->GetLastPosition();
            const AiTurretCluster cluster = AiPlayer_Teams[m_team].GetEnemyModel().AnalyzeTurretCluster(
                primary_pos.x, primary_pos.y, 8, approach_pos.x, approach_pos.y);

            bool has_air_units = false;
            for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end && !has_air_units;
                 ++it) {
                for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                    if ((*it2).flags & MOBILE_AIR_UNIT) {
                        has_air_units = true;
                        break;
                    }
                }
            }

            const uint32_t preferred_id = (has_air_units && cluster.nearest_aa_turret_id != 0)
                                              ? cluster.nearest_aa_turret_id
                                              : (cluster.nearest_outer_turret_id != 0 ? cluster.nearest_outer_turret_id
                                                                                      : cluster.nearest_aa_turret_id);
            if (preferred_id != 0) {
                for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                    SmartPointer<TaskKillUnit> cand(it->Get());
                    if (cand->GetSpottedUnit() && cand->GetSpottedUnit()->GetUnitId() == preferred_id &&
                        !cand->IsPutBackThisTurn()) {
                        if (cand.Get() != kill_unit_task.Get()) {
                            secondary_targets.Remove(*cand);
                            secondary_targets.PushFront(*cand);
                            kill_unit_task = secondary_targets[0];
                            attack_zone_reached = false;
                        }
                        break;
                    }
                }
            }
        }

        if (attack_zone_reached && leader && !kill_unit_task->IsPutBackThisTurn()) {
            if (leader->speed == leader->GetBaseValues()->GetAttribute(ATTRIB_SPEED)) {
                TaskKillUnit* task = &*kill_unit_task;
                task->MarkPutBack();
                secondary_targets.Remove(*kill_unit_task);
                secondary_targets.PushBack(*kill_unit_task);
                kill_unit_task = secondary_targets[0];

                if (kill_unit_task != task) {
                    attack_zone_reached = false;
                }
            }
        }
    }

    if (kill_unit_task.Get() != prev_kill) {
        recon_hold_start_turn = -1;

        if (prev_kill) {
            Autoplay_RecordFortress(m_team, AUTOPLAY_FORTRESS_TARGET_CHANGE);
        }
    }

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        AILOG_LOG(log, "Chose to attack {}",
                  ResourceManager_GetUnit(kill_unit_task->GetSpottedUnit()->GetUnitType()).GetSingularName().data());
    } else {
        AILOG_LOG(log, "No target chosen.");
    }
}

void TaskAttack::CopyTargets(TaskAttack* other) {
    for (auto it = other->primary_targets.Begin(), it_end = other->primary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit()) {
            (*it).SetParent(this);
            primary_targets.PushBack(*it);
        }
    }

    for (auto it = other->secondary_targets.Begin(), it_end = other->secondary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit()) {
            (*it).SetParent(this);
            (*it).GetSpottedUnit()->SetTask(this);
            secondary_targets.PushBack(*it);
        }
    }
}

bool TaskAttack::IsTargetGroupInSight() {
    bool result;

    if (secondary_targets.GetCount() > 0 && secondary_targets[0].GetSpottedUnit()) {
        uint16_t unit_team = secondary_targets[0].GetSpottedUnit()->GetUnitTeam();

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                if ((*it2).IsVisibleToTeam(unit_team)) {
                    return true;
                }
            }
        }

        result = false;

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::IsThereTimeToPrepare() {
    bool result;

    if (op_state <= ATTACK_STATE_GATHER_FORCES) {
        if (IsTargetGroupInSight()) {
            if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
                result = !kill_unit_task->GetSpottedUnit()->IsVisible();

            } else {
                result = false;
            }

        } else {
            result = true;
        }

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::MoveUnit(Task* task, UnitInfo* unit, Point site, int32_t caution_level) {
    Point target_position(unit->grid_x, unit->grid_y);
    Point position;
    auto info_map = AiPlayer_Teams[m_team].GetInfoMap();
    int16_t** damage_potential_map = AiPlayer_Teams[m_team].GetDamagePotentialMap(unit, caution_level);
    Rect bounds;
    ResourceID transporter = INVALID_ID;
    bool result;

    rect_init(&bounds, 0, 0, ResourceManager_MapSize.x, ResourceManager_MapSize.y);

    if (Task_GetReadyUnitsCount(m_team, AIRTRANS) > 0) {
        transporter = AIRTRANS;

    } else if (Task_GetReadyUnitsCount(m_team, SEATRANS) > 0) {
        transporter = SEATRANS;

    } else if ((unit->GetUnitType() == COMMANDO || unit->GetUnitType() == INFANTRY) &&
               (Task_GetReadyUnitsCount(m_team, CLNTRANS) > 0)) {
        transporter = CLNTRANS;

    } else if (Task_GetReadyUnitsCount(m_team, AIRPLT) > 0) {
        transporter = AIRTRANS;

    } else if ((Task_GetReadyUnitsCount(m_team, SHIPYARD) > 0) || (unit == leader)) {
        transporter = SEATRANS;
    }

    AILOG(log, "Task Attack: Move {} at [{},{}] near [{},{}].",
          ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), target_position.x + 1,
          target_position.y + 1, site.x + 1, site.y + 1);

    TransporterMap map(unit, 0x01, caution_level, transporter);
    bool is_there_time_to_prepare = IsThereTimeToPrepare();

    if (damage_potential_map) {
        if (secondary_targets.GetCount() > 0) {
            if (!Task_RetreatFromDanger(this, unit, caution_level)) {
                if (secondary_targets[0].GetSpottedUnit()) {
                    uint16_t unit_team = secondary_targets[0].GetSpottedUnit()->GetUnitTeam();
                    HeatMap* heat_map = UnitsManager_TeamInfo[unit_team].heat_map.get();
                    int32_t minimum_distance;
                    int32_t unit_hits;
                    int32_t distance;

                    minimum_distance = Access_GetApproximateDistance(target_position, site) / 2;

                    unit_hits = unit->hits * GetFireShare(unit);

                    if (caution_level == CAUTION_LEVEL_AVOID_ALL_DAMAGE && !IsUnitCommitted(unit)) {
                        unit_hits = 1;
                    }

                    for (int32_t i = 1; i < minimum_distance; ++i) {
                        position.x = site.x - i;
                        position.y = site.y + i;

                        for (int32_t direction = 0; direction < 8; direction += 2) {
                            for (int32_t range = 0; range < i * 2; ++range) {
                                position += DIRECTION_OFFSETS[direction];

                                if (Access_IsInsideBounds(&bounds, &position) &&
                                    damage_potential_map[position.x][position.y] < unit_hits &&
                                    (!is_there_time_to_prepare ||
                                     GetHeatMapValue(unit, heat_map, position.x, position.y) == 0)) {
                                    distance = (Access_GetApproximateDistance(position, site) / 2) +
                                               (Access_GetApproximateDistance(unit->grid_x - position.x,
                                                                              unit->grid_y - position.y) /
                                                4);

                                    if (distance < minimum_distance &&
                                        !(info_map[position.x][position.y] & INFO_MAP_CLEAR_OUT_ZONE) &&
                                        map.Search(position)) {
                                        if ((!(access_flags & MOBILE_LAND_UNIT) ||
                                             Access_GetModifiedSurfaceType(position.x, position.y) !=
                                                 SURFACE_TYPE_WATER) &&
                                            Access_IsAccessible(unit->GetUnitType(), m_team, position.x, position.y,
                                                                AccessModifier_SameClassBlocks)) {
                                            target_position = position;
                                            minimum_distance = distance;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    unit->attack_site = target_position;

                    if (unit->grid_x == target_position.x && unit->grid_y == target_position.y) {
                        AILOG_LOG(log, "No square nearer to [{},{}] is safe enough, {} stays.", site.x + 1, site.y + 1,
                                  leader == unit ? "the leader" : "the unit");

                        if (leader == unit) {
                            if (op_state == ATTACK_STATE_NORMAL_SEARCH) {
                                op_state = ATTACK_STATE_BOLD_SEARCH;

                                MoveUnits();

                            } else {
                                attack_zone_reached = true;

                                if (!IsLeaderStuck(unit)) {
                                    RecordReach();
                                }

                                EvaluateAttackReadiness();
                                ChooseFirstTarget();
                            }
                        }

                        result = false;

                    } else {
                        if (unit->ammo > 0) {
                            caution_level = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;
                        }

                        if (IsUnitCommitted(unit) &&
                            damage_potential_map[target_position.x][target_position.y] >= unit->hits) {
                            caution_level = CAUTION_LEVEL_NONE;
                        }

                        if (op_state < ATTACK_STATE_NORMAL_SEARCH && leader == unit) {
                            for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end;
                                 ++it) {
                                for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End();
                                     it2 != it2_end; ++it2) {
                                    (*it2).attack_site.x = 0;
                                    (*it2).attack_site.y = 0;
                                }
                            }
                        }

                        SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(
                            unit, task, 0, caution_level, target_position, &TaskTransport_MoveFinishedCallback));

                        move_task->SetFinishOnArrival(true);

                        TaskManager.AppendTask(*move_task);

                        result = true;
                    }

                } else {
                    result = false;
                }

            } else {
                result = true;
            }

        } else {
            result = false;
        }

    } else {
        result = false;
    }

    return result;
}

Point TaskAttack::FindClosestDirectRoute(UnitInfo* unit, int32_t caution_level) {
    if (!kill_unit_task || !kill_unit_task->GetSpottedUnit() || secondary_targets.GetCount() == 0 ||
        !secondary_targets[0].GetSpottedUnit()) {
        return Point(unit->grid_x, unit->grid_y);
    }

    Point target_position(kill_unit_task->DeterminePosition());
    Point unit_position(unit->grid_x, unit->grid_y);
    Point best_site(unit_position);
    Point site;
    const World* world = ResourceManager_GetActiveWorld();
    AccessMap map(world);
    bool is_there_time_to_prepare = IsThereTimeToPrepare();
    int32_t surface_type;
    uint16_t unit_team = secondary_targets[0].GetSpottedUnit()->GetUnitTeam();
    HeatMap* heat_map = UnitsManager_TeamInfo[unit_team].heat_map.get();
    Rect bounds;
    int32_t distance;
    int32_t minimum_distance;

    AILOG(log, "Find destination that does not require transport.");

    if (unit->flags & MOBILE_LAND_UNIT) {
        surface_type = SURFACE_TYPE_LAND;

    } else {
        surface_type = SURFACE_TYPE_WATER;
    }

    for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
        for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
            if (world->GetSurfaceType(site.x, site.y) == surface_type) {
                if (!is_there_time_to_prepare || GetHeatMapValue(unit, heat_map, site.x, site.y) == 0) {
                    map(site.x, site.y) = 2;
                }
            }
        }
    }

    if ((unit->flags & MOBILE_LAND_UNIT) && (unit->flags & MOBILE_SEA_UNIT)) {
        for (site.x = 0; site.x < ResourceManager_MapSize.x; ++site.x) {
            for (site.y = 0; site.y < ResourceManager_MapSize.y; ++site.y) {
                if (world->GetSurfaceType(site.x, site.y) == SURFACE_TYPE_WATER) {
                    if (!is_there_time_to_prepare || GetHeatMapValue(unit, heat_map, site.x, site.y) == 0) {
                        map(site.x, site.y) = 2;
                    }
                }
            }
        }
    }

    const bool is_committed_unit = IsUnitCommitted(unit);

    /* a group that goes in moves up to its own range, where its units share the fire */
    map.GetMap().ApplyCautionLevel(unit, is_committed_unit ? CAUTION_LEVEL_NONE : caution_level);

    SmartPointer<Continent> continent(new (std::nothrow) Continent(map.GetMap(), 0x03, best_site, 0));

    rect_init(&bounds, 0, 0, 0, 0);

    continent->GetBounds(bounds);

    minimum_distance = Access_GetApproximateDistance(best_site, target_position) / 2;

    const int32_t first_distance =
        is_committed_unit ? std::max<int32_t>(1, std::min(unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE),
                                                          unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN)) -
                                                     1)
                          : 1;

    for (int32_t i = first_distance; i < minimum_distance; ++i) {
        site.x = target_position.x - i;
        site.y = target_position.y + i;

        for (int32_t direction = 0; direction < 8; direction += 2) {
            for (int32_t range = 0; range < i * 2; ++range) {
                site += DIRECTION_OFFSETS[direction];

                if (Access_IsInsideBounds(&bounds, &site) && map(site.x, site.y) == 3) {
                    distance = (Access_GetApproximateDistance(site, target_position) / 2) +
                               (Access_GetApproximateDistance(site, unit_position) / 6);

                    if (distance < minimum_distance &&
                        (!access_flags || Access_GetModifiedSurfaceType(site.x, site.y) != SURFACE_TYPE_WATER) &&
                        Access_IsAccessible(unit->GetUnitType(), m_team, site.x, site.y,
                                            AccessModifier_SameClassBlocks)) {
                        best_site = site;
                        minimum_distance = distance;
                    }
                }
            }
        }
    }

    AILOG_LOG(log, "Nearest location is [{},{}], distance {}.", best_site.x + 1, best_site.y + 1, minimum_distance);

    unit->attack_site = best_site;

    return best_site;
}

bool TaskAttack::MoveReconUnit(int32_t caution_level) {
    if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
        return false;
    }

    Point position = kill_unit_task->DeterminePosition();
    Point site;
    bool is_visible_to_team = kill_unit_task->GetSpottedUnit()->IsVisible();
    bool result;

    AILOG(log, "Move recon unit.");

    if (op_state >= ATTACK_STATE_ADVANCE) {
        caution_level = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;
    }

    if (!leader->ammo && !is_visible_to_team && op_state < ATTACK_STATE_BOLD_SEARCH) {
        caution_level = CAUTION_LEVEL_AVOID_ALL_DAMAGE;
    }

    if (op_state == ATTACK_STATE_WAIT) {
        caution_level = CAUTION_LEVEL_AVOID_ALL_DAMAGE;
    }

    if (!attack_zone_reached) {
        if ((leader->flags & MOBILE_AIR_UNIT) || op_state >= ATTACK_STATE_ADVANCE_USING_TRANSPORT ||
            op_state == ATTACK_STATE_WAIT) {
            result = MoveUnit(this, &*leader, position, caution_level);

        } else {
            site = FindClosestDirectRoute(&*leader, caution_level);

            if (leader->grid_x == site.x && leader->grid_y == site.y) {
                attack_zone_reached = true;

                if (!IsLeaderStuck(&*leader)) {
                    RecordReach();
                }

                EvaluateAttackReadiness();
                ChooseFirstTarget();

                result = false;

            } else {
                if (op_state < ATTACK_STATE_NORMAL_SEARCH) {
                    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end;
                             ++it2) {
                            (*it2).attack_site.x = 0;
                            (*it2).attack_site.y = 0;
                        }
                    }
                }

                leader->attack_site = site;

                if (IsUnitCommitted(&*leader)) {
                    caution_level = CAUTION_LEVEL_NONE;
                }

                SmartPointer<TaskMove> move_task(new (std::nothrow) TaskMove(&*leader, this, 0, caution_level, site,
                                                                             &TaskTransport_MoveFinishedCallback));

                move_task->SetFinishOnArrival(true);

                TaskManager.AppendTask(*move_task);

                result = true;
            }
        }

    } else {
        AILOG_LOG(log, "Previous destination was at leader's location.");

        result = false;
    }

    return result;
}

/* the AI economy value Attack margin as a percent, 100 when it is Off */
int32_t TaskAttack::GetAttackMargin() const {
    const int32_t margin = AiEconomy_Get(m_team, AI_ECONOMY_ATTACK_MARGIN);

    return margin > 100 ? margin : 100;
}

/* whether \p unit is within its attack range of the place the attack's target was last seen */
bool TaskAttack::IsUnitInAssaultRange(UnitInfo* unit) {
    if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
        return false;
    }

    const int32_t unit_range = unit->GetAttackRange();

    return Access_GetSquaredDistance(unit, kill_unit_task->GetSpottedUnit()->GetLastPosition()) <=
           unit_range * unit_range;
}

/* The AI economy value Attack gathering: whether the share of the mobile units of the attack's kill tasks that are
 * within 8 squares of the leader is reached (always when the value is Off). An attack that has been gathering for 5
 * turns since it entered GATHER_FORCES goes on without it for the rest of the attack.
 */
bool TaskAttack::IsGatherShareReached() {
    const int32_t share = AiEconomy_Get(m_team, AI_ECONOMY_ATTACK_GATHER);
    const bool local_force = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_LOCAL_FORCE, 0) != 0;
    const bool siege_v2 = Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_SIEGE_TURRETS, 0) >= 2 && IsSiegeAttack();

    if ((share <= 0 && !local_force && !siege_v2) || gather_waived || op_state < ATTACK_STATE_GATHER_FORCES ||
        !DetermineLeader()) {
        return true;
    }

    bool share_ok = share <= 0;
    int32_t total = 0;
    int32_t near_leader = 0;

    if (!share_ok) {
        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                if ((*it2).flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) {
                    ++total;

                    if (it2->Get() == &*leader || Access_GetApproximateDistance(it2->Get(), &*leader) / 2 <= 8) {
                        ++near_leader;
                    }
                }
            }
        }

        share_ok = near_leader * 100 >= total * share;
    }

    bool force_ok = !local_force || HasLocalForceSuperiority();

    if (force_ok && siege_v2 && kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        const Point pos = kill_unit_task->GetSpottedUnit()->GetLastPosition();
        const AiEnemyModel& model = AiPlayer_Teams[m_team].GetEnemyModel();
        const AiTurretCluster cluster = model.AnalyzeTurretCluster(pos.x, pos.y, 8, pos.x, pos.y);
        int32_t armed_count = 0;
        bool has_spotter = false;
        const std::vector<AiForceEntry> group = GetGroupForce(&armed_count, &has_spotter);
        bool has_outranger = false;

        for (const AiForceEntry& e : group) {
            const bool is_air = (ResourceManager_GetUnit(e.stats.unit_type).GetFlags() & MOBILE_AIR_UNIT) != 0;
            const int32_t threat_r = is_air ? cluster.max_air_range : cluster.max_ground_range;
            if (e.stats.range > threat_r) {
                has_outranger = true;
                break;
            }
        }

        if (!has_outranger) {
            const std::vector<AiForceEntry> defense = model.GetDefenseNear(pos.x, pos.y, 10);
            AiExchangeParams no_standoff;
            no_standoff.stand_off_leak = 1.0f;
            const bool wins_head_on =
                defense.empty() || AiExchange_Value(group, defense, has_spotter, no_standoff) >= 1.0f;

            if (!wins_head_on) {
                // Only hold when the team owns a factory able to build an outranging siege unit (avoids deadlock).
                bool has_siege_factory = false;
                TeamUnits* const team_units = UnitsManager_TeamInfo[m_team].team_units;
                SmartPointer<UnitValues> arty_vals = team_units->GetCurrentUnitValues(ARTILLRY);
                SmartPointer<UnitValues> mssl_vals = team_units->GetCurrentUnitValues(MISSLLCH);
                const bool land_can_outrange =
                    (arty_vals && arty_vals->GetAttribute(ATTRIB_RANGE) > cluster.max_ground_range) ||
                    (mssl_vals && mssl_vals->GetAttribute(ATTRIB_RANGE) > cluster.max_ground_range);

                for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
                     it != it_end; ++it) {
                    if ((*it).team != m_team) {
                        continue;
                    }
                    const ResourceID utype = (*it).GetUnitType();
                    if ((utype == LANDPLT && land_can_outrange) ||
                        (utype == AIRPLT && cluster.aa_turret_count == 0)) {
                        has_siege_factory = true;
                        break;
                    }
                }

                if (has_siege_factory) {
                    force_ok = false;
                }
            }
        }
    }

    if (share_ok && force_ok) {
        return true;
    }

    const int32_t timeout = 5;
    if (GameManager_TurnCounter - gather_start_turn >= timeout) {
        AILOG(log, "Attack gathering: only {} of {} units near the leader after {} turns, going on without it.",
              near_leader, total, timeout);

        gather_waived = true;

        return true;
    }

    return false;
}

bool TaskAttack::IsAttackUnderControl() {
    int32_t projected_damage = 0;
    int32_t required_damage = 0;
    Point unit_location;
    bool result;

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        unit_location = kill_unit_task->GetSpottedUnit()->GetLastPosition();

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            if ((it->Get()) == &*kill_unit_task || IsWithinAttackRange((*it).GetSpottedUnit(), unit_location)) {
                required_damage += (*it).GetRequiredDamage();
            }

            projected_damage += (*it).GetTotalProjectedDamage();
        }

        if (projected_damage >= required_damage) {
            if (!kill_unit_task->GetSpottedUnit()->IsVisible()) {
                if (recon_unit && recon_unit->grid_x == recon_unit->attack_site.x &&
                    recon_unit->grid_y == recon_unit->attack_site.y) {
                    result = true;

                } else {
                    int32_t max_unit_worth = 0;
                    int32_t max_unit_scan = 0;
                    int32_t unit_worth;
                    int32_t unit_scan;

                    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end;
                             ++it2) {
                            unit_worth = AiAttack_GetTargetValue(it2->Get());
                            unit_scan = (*it2).GetBaseValues()->GetAttribute(ATTRIB_SCAN);
                            max_unit_worth = std::max(max_unit_worth, unit_worth);
                            max_unit_scan = std::max(max_unit_scan, unit_scan);
                        }
                    }

                    result = max_unit_worth <= max_unit_scan;
                }

            } else {
                result = true;
            }

            /* the damage test passes, but not with the attack margin */
            if (result) {
                if (projected_damage * 100 < required_damage * GetAttackMargin()) {
                    if (!margin_held) {
                        AILOG(log, "Attack margin: projected damage {} of {} required holds the attack.",
                              projected_damage, required_damage * GetAttackMargin() / 100);

                        margin_held = true;

                        Ai_CountAttackHeldMargin(m_team);
                    }

                    result = false;

                } else {
                    margin_held = false;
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

bool TaskAttack::PlanMoveForReconUnit() {
    bool result;
    int32_t caution_level;

    AILOG(log, "Determine if moving recon unit is a good idea.");

    if (leader->speed > 0) {
        if (leader_task == leader->GetTask()) {
            if (leader->IsReadyForOrders(&*leader_task)) {
                caution_level = CAUTION_LEVEL_AVOID_ALL_DAMAGE;

                if (op_state >= ATTACK_STATE_ADVANCE) {
                    caution_level = CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE;
                }

                if (!Task_RetreatFromDanger(this, &*leader, caution_level)) {
                    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
                        if (op_state > ATTACK_STATE_GATHER_FORCES && op_state < ATTACK_STATE_NORMAL_SEARCH) {
                            if ((leader->flags & MOBILE_LAND_UNIT) &&
                                Access_GetModifiedSurfaceType(leader->grid_x, leader->grid_y) != SURFACE_TYPE_LAND &&
                                AiPlayer_Teams[m_team].GetStrategy() != AI_STRATEGY_SCOUT_HORDE) {
                                result = MoveReconUnit(caution_level);

                            } else {
                                leader->attack_site.x = leader->grid_x;
                                leader->attack_site.y = leader->grid_y;

                                if (IsAttackUnderControl()) {
                                    result = MoveReconUnit(caution_level);

                                } else {
                                    AILOG_LOG(log, "Not enough units nearby group yet.");

                                    result = false;
                                }
                            }

                        } else {
                            result = MoveReconUnit(caution_level);
                        }

                    } else {
                        AILOG_LOG(log, "No target.");

                        result = false;
                    }

                } else {
                    AILOG_LOG(log, "Leader is retreating.");

                    result = true;
                }

            } else {
                AILOG_LOG(log, "Leader is not ready for orders");

                result = false;
            }

        } else {
            AILOG_LOG(log, "Leader is under control of another task.");

            result = false;
        }

    } else {
        AILOG_LOG(log, "Leader has no movement");

        result = false;
    }

    return result;
}

bool TaskAttack::IsViableLeader(UnitInfo* unit) {
    bool result;

    if (unit->hits > 0) {
        if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
            if (kill_unit_task->GetSpottedUnit()->IsVisible()) {
                if (unit->GetUnitType() == COMMANDO || unit->GetUnitType() == SUBMARNE) {
                    int32_t unit_scan = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);

                    result = Access_GetSquaredDistance(unit, kill_unit_task->GetSpottedUnit()->GetLastPosition()) <=
                             unit_scan * unit_scan;

                } else {
                    result = true;
                }

            } else if (recon_unit && recon_unit != unit) {
                result = false;

            } else {
                result = AiAttack_GetTargetValue(unit) <= unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);
            }

        } else {
            result = true;
        }

    } else {
        result = false;
    }

    return result;
}

Point TaskAttack::GetLeaderDestination() {
    Point result;

    if (leader->GetOrder() == ORDER_IDLE) {
        result = leader->attack_site;

    } else if (leader->speed > 0 && leader->path) {
        result = leader->path->GetPosition(&*leader);

    } else if (leader->speed > 0 && (leader->attack_site.x || leader->attack_site.y)) {
        result = leader->attack_site;

    } else {
        result.x = leader->grid_x;
        result.y = leader->grid_y;
    }

    return result;
}

void TaskAttack::FindNewSiteForUnit(UnitInfo* unit) {
    const World* world = ResourceManager_GetActiveWorld();
    AccessMap access_map(world);
    auto info_map = AiPlayer_Teams[m_team].GetInfoMap();
    int32_t caution_level = unit->ammo > 0 ? CAUTION_LEVEL_AVOID_NEXT_TURNS_FIRE : CAUTION_LEVEL_AVOID_ALL_DAMAGE;

    access_map.GetMap().Init(unit, 0x01, caution_level);

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            if ((it2->Get()) != unit) {
                access_map((*it2).attack_site.x, (*it2).attack_site.y) = 0;
            }
        }
    }

    if (support_attack_task) {
        for (auto it = support_attack_task->GetUnits().Begin(), it_end = support_attack_task->GetUnits().End();
             it != it_end; ++it) {
            if ((it->Get()) != unit) {
                access_map((*it).attack_site.x, (*it).attack_site.y) = 0;
            }
        }
    }

    if (recon_unit && recon_unit != unit) {
        access_map(recon_unit->attack_site.x, recon_unit->attack_site.y) = 0;
    }

    Point position;
    Point destination = GetLeaderDestination();
    Point site(unit->grid_x, unit->grid_y);
    Point best_site(site);
    int32_t unit_angle = UnitsManager_GetTargetAngle(destination.x - site.x, destination.y - site.y);
    if (Autoplay_GetSwitch(m_team, AUTOPLAY_SWITCH_LOCAL_FORCE, 0) == 1 && secondary_targets.GetCount() >= 2 &&
        (unit->GetId() & 1)) {
        unit_angle = (unit_angle + 1) & 0x7;
    }
    int32_t distance;
    int32_t minimum_distance = 50 * Access_GetApproximateDistance(destination, best_site);
    int32_t direction1;
    int32_t direction2;
    int32_t limit;

    for (int32_t i = 1; i < minimum_distance / 100; ++i) {
        direction1 = (unit_angle + 2) & 0x7;
        position.x = destination.x + DIRECTION_OFFSETS[direction1].x * i;
        position.y = destination.y + DIRECTION_OFFSETS[direction1].y * i;

        direction1 = (unit_angle + 3) & 0x6;
        direction2 = unit_angle & 0x01;

        for (; direction2 < 5; direction2 += 2) {
            switch (direction2) {
                case 0: {
                    limit = i;
                } break;

                case 1:
                case 2: {
                    limit = i * 2;
                } break;

                case 3: {
                    limit = i * 2 + 1;
                } break;

                default: {
                    limit = i + 1;
                } break;
            }

            for (int32_t j = 0; j < limit; ++j) {
                if (position.x >= 0 && position.x < ResourceManager_MapSize.x && position.y >= 0 &&
                    position.y < ResourceManager_MapSize.y && access_map(position.x, position.y) > 0 &&
                    (!info_map || !(info_map[position.x][position.y] & INFO_MAP_CLEAR_OUT_ZONE))) {
                    distance = 50 * Access_GetApproximateDistance(position, destination) +
                               Access_GetApproximateDistance(position, site);

                    if (distance < minimum_distance) {
                        minimum_distance = distance;
                        best_site = position;
                    }
                }

                position += DIRECTION_OFFSETS[direction1];
            }

            direction1 = (unit_angle + 2) & 0x7;
        }
    }

    unit->attack_site = best_site;
}

bool TaskAttack::MoveUnits() {
    bool result;

    if (DetermineLeader()) {
        Task_RemindMoveFinished(&*leader, true);
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        if ((*it).MoveUnits()) {
            return true;
        }
    }

    if (support_attack_task) {
        result = support_attack_task->AddReminders();

    } else {
        result = false;
    }

    return result;
}

bool TaskAttack::IsAnyTargetInRange() {
    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            int32_t unit_range = (*it2).GetBaseValues()->GetAttribute(ATTRIB_RANGE);

            unit_range = unit_range * unit_range;

            for (auto it3 = secondary_targets.Begin(), it3_end = secondary_targets.End(); it3 != it3_end; ++it3) {
                if ((*it3).GetSpottedUnit() &&
                    Access_GetSquaredDistance(it2->Get(), (*it3).GetSpottedUnit()->GetLastPosition()) <= unit_range) {
                    return true;
                }
            }
        }
    }

    return false;
}

bool TaskAttack::IsReconUnitAvailable() {
    bool result;

    if (recon_unit) {
        result = true;

    } else {
        int32_t safe_distance_air = 0;
        int32_t safe_distance_ground = 0;
        UnitValues* unit_values;

        GetSafeDistances(&safe_distance_air, &safe_distance_ground);

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                unit_values = (*it2).GetBaseValues();

                if ((*it2).flags & MOBILE_AIR_UNIT) {
                    if (unit_values->GetAttribute(ATTRIB_SCAN) >= safe_distance_air) {
                        return true;
                    }

                } else {
                    if (unit_values->GetAttribute(ATTRIB_SCAN) >= safe_distance_ground) {
                        return true;
                    }
                }
            }
        }

        result = false;
    }

    return result;
}

void TaskAttack::EvaluateAttackReadiness() {
    int32_t required_damage = 0;
    int32_t projected_damage = 0;

    AILOG(log, "Considering readiness of attack.");

    if (op_state < ATTACK_STATE_WAIT) {
        op_state = ATTACK_STATE_WAIT;
    }

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        if (!kill_unit_task->GetSpottedUnit()->IsVisible() && !IsReconUnitAvailable()) {
            AILOG_LOG(log, "Task has no spotter.");

            op_state = ATTACK_STATE_WAIT;

            return;
        }

        const Point target_position = kill_unit_task->GetSpottedUnit()->GetLastPosition();

        for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
            if ((it->Get()) == &*kill_unit_task || IsWithinAttackRange((*it).GetSpottedUnit(), target_position)) {
                required_damage += (*it).GetRequiredDamage();
            }

            projected_damage += (*it).GetProjectedDamage();
        }
    }

    const bool has_target = kill_unit_task && kill_unit_task->GetSpottedUnit();

    // without a target there is nothing to be ready for
    if (has_target && projected_damage * 100 >= required_damage * GetAttackMargin()) {
        margin_held = false;

        if (op_state == ATTACK_STATE_WAIT) {
            AILOG_LOG(log, "Enough units available.");

            op_state = ATTACK_STATE_GATHER_FORCES;
            attack_zone_reached = false;
            gather_held = false;
            gather_waived = false;
            gather_start_turn = GameManager_TurnCounter;
        }

    } else if (has_target) {
        /* an attack is called off by the plain required damage, the attack margin only keeps it from starting */
        if (projected_damage < required_damage) {
            margin_held = false;

            if (op_state > ATTACK_STATE_WAIT && (op_state < ATTACK_STATE_ATTACK || !IsAnyTargetInRange())) {
                AILOG_LOG(log, "Halt attack, too many losses.");

                op_state = ATTACK_STATE_WAIT;
            }

        } else if (op_state == ATTACK_STATE_WAIT && !margin_held) {
            AILOG_LOG(log, "Attack margin: projected damage {} of {} required holds the attack.", projected_damage,
                      required_damage * GetAttackMargin() / 100);

            margin_held = true;

            Ai_CountAttackHeldMargin(m_team);
        }
    }

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        if (op_state == ATTACK_STATE_NORMAL_SEARCH && !IsTargetGroupInSight()) {
            AILOG_LOG(log, "Reverting to Advance, all units hidden.");

            op_state = ATTACK_STATE_ADVANCE;
        }

        if (op_state >= ATTACK_STATE_GATHER_FORCES && op_state < ATTACK_STATE_NORMAL_SEARCH) {
            if (DetermineLeader() && attack_zone_reached && Task_IsReadyToTakeOrders(&*leader) && leader->speed > 0 &&
                IsAttackUnderControl()) {
                if (IsGatherShareReached()) {
                    AILOG_LOG(log, "Ready for next stage of attack.");

                    ++op_state;
                    attack_zone_reached = false;
                    gather_held = false;

                    MoveUnits();

                } else if (!gather_held) {
                    AILOG_LOG(log, "Attack gathering: units are not near the leader yet, the attack waits.");

                    gather_held = true;

                    Ai_CountAttackHeldGather(m_team);
                }
            }

            if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
                return;
            }

            Point position = kill_unit_task->GetSpottedUnit()->GetLastPosition();

            for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
                for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
                    int32_t unit_range = (*it2).GetAttackRange();

                    if (Access_GetSquaredDistance(it2->Get(), position) <= unit_range * unit_range) {
                        if (op_state < ATTACK_STATE_NORMAL_SEARCH && !IsGatherShareReached()) {
                            /* the unit holds, see MoveCombatUnit; the attack goes on when the share is there */
                            if (!gather_held) {
                                AILOG_LOG(log, "Attack gathering: {} at [{},{}] is in assault range, the attack waits.",
                                          ResourceManager_GetUnit((*it2).GetUnitType()).GetSingularName().data(),
                                          (*it2).grid_x + 1, (*it2).grid_y + 1);

                                gather_held = true;

                                Ai_CountAttackHeldGather(m_team);
                            }

                            return;
                        }

                        AILOG_LOG(log, "{} at [{},{}] is in assault range, shifting to attack mode.",
                                  ResourceManager_GetUnit((*it2).GetUnitType()).GetSingularName().data(),
                                  (*it2).grid_x + 1, (*it2).grid_y + 1);

                        if (op_state < ATTACK_STATE_NORMAL_SEARCH) {
                            ATTACK_CENSUS_COUNT_ASSAULT(m_team);
                        }

                        op_state = ATTACK_STATE_NORMAL_SEARCH;
                        attack_zone_reached = false;

                        MoveUnits();
                    }
                }
            }
        }

        if (!kill_unit_task || !kill_unit_task->GetSpottedUnit()) {
            return;
        }

        if (op_state == ATTACK_STATE_NORMAL_SEARCH || op_state == ATTACK_STATE_BOLD_SEARCH) {
            if (kill_unit_task->GetSpottedUnit()->IsVisible()) {
                AILOG_LOG(log, "Target is visible.");

                op_state = ATTACK_STATE_ATTACK;
                attack_zone_reached = false;

                MoveUnits();
            }
        }

        if (op_state == ATTACK_STATE_ATTACK && kill_unit_task && kill_unit_task->GetSpottedUnit() &&
            !kill_unit_task->GetSpottedUnit()->IsVisible()) {
            AILOG_LOG(log, "Target not visible, changing from Attack to Search.");

            op_state = ATTACK_STATE_NORMAL_SEARCH;
            attack_zone_reached = false;

            MoveUnits();
        }

    } else {
        if (op_state > ATTACK_STATE_WAIT) {
            AILOG_LOG(log, "Target is destroyed, halting attack.");

            op_state = ATTACK_STATE_WAIT;
        }
    }
}

bool TaskAttack::IsDefenderDangerous(SpottedUnit* spotted_unit) {
    for (auto it = primary_targets.Begin(), it_end = primary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit() && IsWithinAttackRange(spotted_unit, (*it).GetSpottedUnit()->GetLastPosition())) {
            return true;
        }
    }

    return false;
}

void TaskAttack::RemoveTask(TaskKillUnit* task) {
    primary_targets.Remove(*task);
    secondary_targets.Remove(*task);
    task->RemoveSelf();
}

// the kill task of a target the team no longer knows of ends and gives back its units; the attack ends with its last
// target
void TaskAttack::EventTargetLost(SpottedUnit& target) {
    SmartPointer<TaskKillUnit> lost_task;

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end && !lost_task; ++it) {
        if ((*it).GetSpottedUnit() == &target) {
            lost_task = it->Get();
        }
    }

    for (auto it = primary_targets.Begin(), it_end = primary_targets.End(); it != it_end && !lost_task; ++it) {
        if ((*it).GetSpottedUnit() == &target) {
            lost_task = it->Get();
        }
    }

    target.SetTask(nullptr);

    if (lost_task) {
        AILOG(log, "Task Attack: target {} lost.",
              ResourceManager_GetUnit(target.GetUnitType()).GetSingularName().data());

        RemoveTask(&*lost_task);
    }
}

void TaskAttack::AssessEnemyUnits() {
    bool is_relevant;

    AILOG(log, "Assess which enemy units protect primary targets.");

    access_flags |= MOBILE_AIR_UNIT;

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        if ((*it).GetSpottedUnit()) {
            (*it).GetSpottedUnit()->SetTask(nullptr);
        }
    }

    m_base_priority = TASK_PRIORITY_ATTACK_DEFAULT;

    for (auto it = primary_targets.Begin(), it_end = primary_targets.End(); it != it_end; ++it) {
        SpottedUnit* const target = (*it).GetSpottedUnit();

        if (target) {
            is_relevant = false;

            if ((target->GetUnitFlags() & BUILDING) || target->GetUnitType() == CONSTRCT) {
                is_relevant = AiPlayer_Teams[m_team].IsEnemyTeam(target->GetUnitTeam());

                if (is_relevant && m_base_priority > TASK_PRIORITY_ATTACK_PRIORITY_TARGET &&
                    AiAttack_IsPriorityTarget(*target, m_team)) {
                    m_base_priority = TASK_PRIORITY_ATTACK_PRIORITY_TARGET;
                }

            } else {
                if (target->GetUnitTeam() == PLAYER_TEAM_ALIEN) {
                    is_relevant = true;

                } else if (AiAttack_IsWithinReach(*target, m_team)) {
                    is_relevant = true;

                    m_base_priority = TASK_PRIORITY_ATTACK_MOBILE;
                }
            }

            if (is_relevant) {
                target->SetTask(this);

            } else {
                RemoveTask(it->Get());
            }
        }
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        SpottedUnit* target = (*it).GetSpottedUnit();

        if (target && (target->GetTask() == this || IsDefenderDangerous(target))) {
            target->SetTask(this);

        } else {
            RemoveTask(it->Get());
        }
    }

    for (auto it = AiPlayer_Teams[m_team].GetSpottedUnits().Begin(),
              it_end = AiPlayer_Teams[m_team].GetSpottedUnits().End();
         it != it_end; ++it) {
        if (AiPlayer_Teams[m_team].IsEnemyTeam((*it).GetUnitTeam()) && (*it).GetTask() != this &&
            IsDefenderDangerous(it->Get())) {
            TaskAttack* attack_task = dynamic_cast<TaskAttack*>((*it).GetTask());

            if (attack_task) {
                if (attack_task->GetAccessFlags() == access_flags &&
                    (attack_task->GetPriority() & TASK_PRIORITY_MASK) == m_base_priority) {
                    AILOG_LOG(log, "Merging attack tasks.");

                    attack_task->CopyTargets(this);

                    secondary_targets.Clear();

                    RecordEnd(AUTOPLAY_ATTACK_MERGED);
                    Finish();

                    return;
                }

            } else {
                SmartPointer<TaskKillUnit> task_kill_unit(new (std::nothrow)
                                                              TaskKillUnit(this, it->Get(), m_base_priority));

                (*it).SetTask(this);
                secondary_targets.PushBack(*task_kill_unit);

                TaskManager.AppendTask(*task_kill_unit);
            }
        }
    }

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        (*it).SetPriority(m_base_priority);
    }
}

bool TaskAttack::IsExecutionPhase() { return op_state >= ATTACK_STATE_ADVANCE; }

int32_t TaskAttack::GetUnitValue() {
    std::vector<UnitInfo*> escorts;
    int32_t result = 0;

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            result += (*it2).GetNormalRateBuildCost();
        }

        (*it).GetEscorts(escorts);
    }

    for (UnitInfo* escort : escorts) {
        result += escort->GetNormalRateBuildCost();
    }

    return result;
}

std::vector<AiForceEntry> TaskAttack::GetGroupForce(int32_t* armed_count, bool* has_spotter) {
    std::vector<AiForceEntry> group;
    std::vector<UnitInfo*> escorts;
    int32_t armed = 0;
    bool spotter = (recon_unit != nullptr);

    auto add_unit = [&group, &armed, &spotter](UnitInfo* u) {
        if (!u || u->hits <= 0) {
            return;
        }
        const ResourceID utype = u->GetUnitType();
        if (utype == SCANNER || utype == AWAC || utype == SCOUT) {
            spotter = true;
        }
        const AiUnitCombatStats stats = AiPlayer_FillUnitCombatStats(u);
        if (stats.attack > 0 && stats.shots > 0) {
            AiEnemyModel_MergeForceEntry(group, stats, 1.0f);
            ++armed;
        }
    };

    for (auto it = secondary_targets.Begin(), it_end = secondary_targets.End(); it != it_end; ++it) {
        for (auto it2 = (*it).GetUnits().Begin(), it2_end = (*it).GetUnits().End(); it2 != it2_end; ++it2) {
            add_unit(it2->Get());
        }
        (*it).GetEscorts(escorts);
    }

    for (UnitInfo* escort : escorts) {
        add_unit(escort);
    }

    if (armed_count) {
        *armed_count = armed;
    }
    if (has_spotter) {
        *has_spotter = spotter;
    }
    return group;
}

int32_t TaskAttack::GetDefendersFire() {
    SpottedUnit* const target = kill_unit_task ? kill_unit_task->GetSpottedUnit() : nullptr;

    if (!target) {
        return 0;
    }

    if (target != fire_target || fire_turn != GameManager_TurnCounter) {
        fire_target = target;
        fire_turn = GameManager_TurnCounter;
        defenders_fire = CountDefendersFire(*target);
    }

    return defenders_fire;
}

int32_t TaskAttack::CountDefendersFire(SpottedUnit& target) const {
    const Point position = target.GetLastPosition();
    int32_t result = 0;

    // the armed enemies covering the target fire at the attackers on their way in, each counts once
    for (auto it = AiPlayer_Teams[m_team].GetSpottedUnits().Begin(),
              it_end = AiPlayer_Teams[m_team].GetSpottedUnits().End();
         it != it_end; ++it) {
        if (it->Get() != &target && (*it).GetHits() > 0 && (*it).GetAmmo() > 0 &&
            AiPlayer_Teams[m_team].IsEnemyTeam((*it).GetUnitTeam())) {
            const int32_t range = (*it).GetAttackRange();

            if (range > 0 && Access_GetSquaredDistance((*it).GetLastPosition(), position) <= range * range) {
                result +=
                    (*it).GetValues()->GetAttribute(ATTRIB_ATTACK) * (*it).GetValues()->GetAttribute(ATTRIB_ROUNDS);
            }
        }
    }

    return result;
}

bool TaskAttack::IsCurrentTarget(const TaskKillUnit* task) const { return kill_unit_task.Get() == task; }

/* The kill task that takes the reserve's finishers: the one the attack works on, or its first one before it chose.
 */
TaskKillUnit* TaskAttack::GetFinisherTask() const {
    TaskKillUnit* result = nullptr;

    if (kill_unit_task && kill_unit_task->GetSpottedUnit()) {
        result = kill_unit_task.Get();

    } else if (secondary_targets.GetCount() > 0 && secondary_targets[0].GetSpottedUnit()) {
        result = &secondary_targets[0];
    }

    return result;
}
