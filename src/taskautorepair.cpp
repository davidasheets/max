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
#include "taskautorepair.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "ailog.hpp"
#include "autounits.hpp"
#include "enemyrange.hpp"
#include "game_manager.hpp"
#include "repairupgrade.hpp"
#include "task_manager.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a repair unit that has nothing to do is no sooner than this many milliseconds */
constexpr uint64_t AutoRepair_IdleDelay{500};

/* the jobs of the auto repair units by the id of the repair unit, not saved: after a load the units claim again */
std::map<uint16_t, uint16_t> AutoRepair_Claims;

UnitInfo* AutoRepair_FindRepairUnit(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id && (*it).GetUnitType() == REPAIR) {
            return it->Get();
        }
    }

    return nullptr;
}

/* \p target is claimed by another auto repair unit of the team of \p unit that is alive and still works,
 * claims of repair units that are gone or have stopped are dropped on the way
 */
bool AutoRepair_IsClaimedByOther(const UnitInfo* target, const UnitInfo* unit) {
    for (auto it = AutoRepair_Claims.begin(); it != AutoRepair_Claims.end();) {
        const UnitInfo* const owner = AutoRepair_FindRepairUnit(it->first);

        if (!owner || owner->hits <= 0 || (!owner->auto_repair && !owner->auto_upgrade) ||
            owner->team != unit->team) {
            it = AutoRepair_Claims.erase(it);

        } else {
            if (it->second == target->GetId() && owner != unit) {
                return true;
            }

            ++it;
        }
    }

    return false;
}

void AutoRepair_Claim(const UnitInfo* unit, const UnitInfo* target) {
    AutoRepair_Claims[unit->GetId()] = target->GetId();
}

/* a damaged own unit that the repair cursor of a repair unit could work on: on the ground, not stored, not disabled */
bool AutoRepair_IsRepairTarget(const UnitInfo* unit2) {
    return unit2->hits > 0 && unit2->hits < unit2->GetBaseValues()->GetAttribute(ATTRIB_HITS) &&
           unit2->GetOrder() != ORDER_DISABLE && !(unit2->flags & HOVERING) && !(unit2->flags & GROUND_COVER) &&
           unit2->GetUnitType() != LANDPAD && !(unit2->GetOrder() == ORDER_IDLE && unit2->GetParent());
}

/* an own unit with upgradeable attributes that a repair unit could upgrade (the checks of
 * RepairUpgrade_CanUpgrade() without the neighbourhood)
 */
bool AutoRepair_IsUpgradeTarget(const UnitInfo* unit2) {
    return unit2->hits > 0 && (unit2->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT)) &&
           !(unit2->flags & (STATIONARY | MOBILE_AIR_UNIT)) && unit2->GetOrder() != ORDER_DISABLE &&
           !(unit2->GetOrder() == ORDER_IDLE && unit2->GetParent()) && unit2->HasUpgradeableAttributes();
}

}  // namespace

void AutoRepair_Release(UnitInfo* unit) {
    if (unit) {
        AutoRepair_Claims.erase(unit->GetId());
    }
}

void AutoRepair_Stop(UnitInfo* unit) {
    if (unit) {
        unit->auto_repair = false;
        unit->auto_upgrade = false;

        AutoRepair_Release(unit);
        unit->RemoveTasks();
    }
}

void AutoRepair_UpdateTask(UnitInfo* unit) {
    if (!unit) {
        return;
    }

    if ((unit->auto_repair || unit->auto_upgrade) && AutoRepair_IsOn() &&
        UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        if (!unit->GetTask()) {
            SmartPointer<Task> task(new (std::nothrow) TaskAutoRepair(unit));

            if (task) {
                TaskManager.AppendTask(*task);
            }
        }

    } else {
        AutoRepair_Stop(unit);
    }
}

void AutoRepair_Clear() { AutoRepair_Claims.clear(); }

std::string AutoRepair_SaveState() {
    json data = json::object();
    json repair = json::array();
    json upgrade = json::array();

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetUnitType() == REPAIR && (*it).hits > 0) {
            if ((*it).auto_repair) {
                repair.push_back((*it).GetId());
            }

            if ((*it).auto_upgrade) {
                upgrade.push_back((*it).GetId());
            }
        }
    }

    data["repair"] = repair;
    data["upgrade"] = upgrade;

    return data.dump();
}

bool AutoRepair_LoadState(const std::string& text) {
    AutoRepair_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const auto load = [&data](const char* key, bool repair) {
            const json ids = data.value(key, json::array());

            if (!ids.is_array()) {
                return;
            }

            for (const auto& id : ids) {
                if (!id.is_number_integer()) {
                    continue;
                }

                UnitInfo* const unit = AutoRepair_FindRepairUnit(static_cast<uint16_t>(id.get<int32_t>()));

                /* the task comes with the first turn processing of the unit, see UnitsManager_PerformAutoRepair */
                if (unit && unit->hits > 0 && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
                    if (repair) {
                        unit->auto_repair = true;

                    } else {
                        unit->auto_upgrade = true;
                    }
                }
            }
        };

        load("repair", true);
        load("upgrade", false);

    } catch (const std::exception& e) {
        SDL_Log("Auto repair units of the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

TaskAutoRepair::TaskAutoRepair(UnitInfo* unit_)
    : Task(unit_->team, nullptr, TASK_PRIORITY_AUTO_SURVEY),
      unit(unit_),
      stand_square(unit_->grid_x, unit_->grid_y),
      repair_job(true),
      unreachable_turn(-1),
      blocked_turn(-1),
      last_move_from(-1, -1),
      last_move_to(-1, -1),
      last_move_turn(-1),
      idle_turn(-1),
      idle_tick(0) {}

TaskAutoRepair::~TaskAutoRepair() {}

std::string TaskAutoRepair::WriteStatusLog() const { return "Auto Repair"; }

uint8_t TaskAutoRepair::GetType() const { return TaskType_TaskAutoRepair; }

void TaskAutoRepair::Init() { unit->AddTask(this); }

void TaskAutoRepair::MarkUnreachable(const UnitInfo* unit2) {
    if (std::find(unreachable.begin(), unreachable.end(), unit2->GetId()) == unreachable.end()) {
        unreachable.push_back(unit2->GetId());
    }
}

bool TaskAutoRepair::IsUnreachable(const UnitInfo* unit2) {
    if (unreachable_turn != GameManager_TurnCounter) {
        unreachable.clear();
        unreachable_turn = GameManager_TurnCounter;
    }

    return std::find(unreachable.begin(), unreachable.end(), unit2->GetId()) != unreachable.end();
}

void TaskAutoRepair::ReleaseTarget() {
    target = nullptr;

    if (unit) {
        AutoRepair_Release(&*unit);
    }
}

void TaskAutoRepair::Stop() {
    ReleaseTarget();

    if (unit) {
        unit->auto_repair = false;
        unit->auto_upgrade = false;
        unit->RemoveTasks();
    }
}

void TaskAutoRepair::SetIdle() {
    idle_turn = GameManager_TurnCounter;
    idle_tick = SDL_GetTicks() + AutoRepair_IdleDelay;
}

bool TaskAutoRepair::OrderMove(Point destination) {
    const Point position(unit->grid_x, unit->grid_y);

    if (last_move_turn == GameManager_TurnCounter && last_move_from == position && last_move_to == destination) {
        /* the same move was ordered from this square before and led nowhere */
        return false;
    }

    last_move_turn = GameManager_TurnCounter;
    last_move_from = position;
    last_move_to = destination;

    unit->move_to_grid_x = destination.x;
    unit->move_to_grid_y = destination.y;

    UnitsManager_SetNewOrder(&*unit, ORDER_MOVE, ORDER_STATE_INIT);

    return true;
}

/* the unit stands next to \p unit2: pays for and orders the job, false when the cargo does not pay for it */
bool TaskAutoRepair::OrderJob(UnitInfo& unit2, bool repair) {
    if (repair) {
        if (unit->storage <= 0) {
            return false;
        }

        AILOG(log, "Auto repair: repair {} at [{},{}].",
              ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data(), unit2.grid_x + 1,
              unit2.grid_y + 1);

        unit->SetParent(&unit2);

        UnitsManager_SetNewOrder(&*unit, ORDER_REPAIR, ORDER_STATE_INIT);

    } else {
        const int32_t cost = unit2.GetUpgradeCost();

        if (unit->storage < cost) {
            return false;
        }

        AILOG(log, "Auto repair: upgrade {} at [{},{}].",
              ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data(), unit2.grid_x + 1,
              unit2.grid_y + 1);

        unit->SetParent(&unit2);

        UnitsManager_SetNewOrder(&*unit, ORDER_UPGRADE, ORDER_STATE_INIT);
    }

    return true;
}

/* finds the nearest own unit the modes ask for, drives to it or works on it; sets material_needed when a unit next to
 * the repair unit only waits for cargo; returns false if there is no job to order */
bool TaskAutoRepair::PickJob(bool& material_needed) {
    const bool want_repair = unit->auto_repair;
    const bool want_upgrade = unit->auto_upgrade && RepairUpgrade_IsOn();

    material_needed = false;

    if (!want_repair && !want_upgrade) {
        return false;
    }

    struct Candidate {
        UnitInfo* unit2;
        bool repair;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    if (want_repair) {
        const auto consider = [&](SmartList<UnitInfo>& units) {
            for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
                UnitInfo* const unit2 = it->Get();

                if (unit2->team != m_team || !AutoRepair_IsRepairTarget(unit2) || IsUnreachable(unit2) ||
                    AutoRepair_IsClaimedByOther(unit2, &*unit)) {
                    continue;
                }

                candidates.push_back({unit2, true, Access_GetApproximateDistance(unit2, &*unit)});
            }
        };

        consider(UnitsManager_MobileLandSeaUnits);
        consider(UnitsManager_StationaryUnits);
        consider(UnitsManager_MobileAirUnits);
    }

    if (want_upgrade) {
        for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
             it != it_end; ++it) {
            UnitInfo* const unit2 = it->Get();

            if (!AutoRepair_IsUpgradeTarget(unit2) || IsUnreachable(unit2) ||
                AutoRepair_IsClaimedByOther(unit2, &*unit)) {
                continue;
            }

            /* a damaged unit that repair mode also takes is already in the list, the repair comes first */
            bool known = false;

            for (const auto& candidate : candidates) {
                if (candidate.unit2 == unit2) {
                    known = true;
                    break;
                }
            }

            if (!known) {
                candidates.push_back({unit2, false, Access_GetApproximateDistance(unit2, &*unit)});
            }
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance
               : (a.repair != b.repair) ? a.repair > b.repair
                                        : a.unit2->GetId() < b.unit2->GetId();
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        UnitInfo* const unit2 = candidate.unit2;
        const int32_t size = (unit2->flags & BUILDING) ? 2 : 1;
        bool found = false;
        Point best;
        int32_t best_distance{0};

        /* the squares around the unit to work on, the ones next to its corners too */
        for (int32_t x = unit2->grid_x - 1; x <= unit2->grid_x + size; ++x) {
            for (int32_t y = unit2->grid_y - 1; y <= unit2->grid_y + size; ++y) {
                if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                    (x >= unit2->grid_x && x < unit2->grid_x + size && y >= unit2->grid_y &&
                     y < unit2->grid_y + size)) {
                    continue;
                }

                const Point square(x, y);
                const int32_t distance = Access_GetSquaredDistance(&*unit, square);

                if ((found && distance >= best_distance) ||
                    !Access_IsAccessible(REPAIR, m_team, x, y, AccessModifier_SameClassBlocks)) {
                    continue;
                }

                if (!map) {
                    map = std::make_unique<TransporterMap>(&*unit, 2, AutoUnits_GetCautionLevel(m_team));
                }

                if (map->Search(square)) {
                    found = true;
                    best = square;
                    best_distance = distance;
                }
            }
        }

        if (!found) {
            AILOG(log, "Auto repair: {} at [{},{}] is out of reach.",
                  ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                  unit2->grid_y + 1);

            MarkUnreachable(unit2);

            continue;
        }

        if (Task_IsAdjacent(unit2, unit->grid_x, unit->grid_y)) {
            if (OrderJob(*unit2, candidate.repair)) {
                target = unit2;
                stand_square = Point(unit->grid_x, unit->grid_y);
                repair_job = candidate.repair;
                AutoRepair_Claim(&*unit, unit2);

                return true;
            }

            /* it stands next to the unit but the cargo does not pay for the job */
            material_needed = true;

            continue;
        }

        if (unit->speed <= 0) {
            /* it cannot drive now, the unit is for the next turn */
            break;
        }

        if (!map->Search(best) || !OrderMove(best)) {
            if (AutoUnits_AvoidsDanger(&*unit) && EnemyRange_IsSquareThreatened(&*unit, best)) {
                AILOG(log, "Auto repair: {} at [{},{}] is skipped, enemy fire reaches it.",
                      ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                      unit2->grid_y + 1);

            } else {
                AILOG(log, "Auto repair: {} at [{},{}] is out of reach.",
                      ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                      unit2->grid_y + 1);
            }

            MarkUnreachable(unit2);

            continue;
        }

        AILOG(log, "Auto repair: drive to {} at [{},{}].",
              ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
              unit2->grid_y + 1);

        target = unit2;
        stand_square = best;
        repair_job = candidate.repair;
        AutoRepair_Claim(&*unit, unit2);

        return true;
    }

    return false;
}

/* takes raw material from the nearest complex of the team that has some, as the player's fill button does */
bool TaskAutoRepair::Refill() {
    if (blocked_turn == GameManager_TurnCounter) {
        return false;
    }

    struct Candidate {
        Complex* complex;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const building = it->Get();
        Complex* const complex = building->GetComplex();

        if (!complex || building->team != m_team || building->hits <= 0 || building->GetOrder() == ORDER_CLEAR ||
            building->GetOrder() == ORDER_DISABLE || complex->material <= 0 ||
            ResourceManager_GetUnit(building->GetUnitType()).GetCargoType() != Unit::CargoType::CARGO_TYPE_RAW) {
            continue;
        }

        bool known = false;

        for (const auto& candidate : candidates) {
            if (candidate.complex == complex) {
                known = true;
                break;
            }
        }

        if (!known) {
            candidates.push_back({complex, Access_GetApproximateDistance(building, &*unit)});
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.complex < b.complex;
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        const int32_t free_space = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - unit->storage;
        const int32_t amount = std::min(free_space, static_cast<int32_t>(candidate.complex->material));

        if (amount <= 0) {
            continue;
        }

        bool found = false;
        Point best;
        UnitInfo* best_building = nullptr;
        int32_t best_distance{0};

        for (auto building = UnitsManager_StationaryUnits.Begin(), building_end = UnitsManager_StationaryUnits.End();
             building != building_end; ++building) {
            if ((*building).GetComplex() != candidate.complex || (*building).hits <= 0) {
                continue;
            }

            const int32_t size = ((*building).flags & BUILDING) ? 2 : 1;

            /* the squares around the building, the ones next to its corners too */
            for (int32_t x = (*building).grid_x - 1; x <= (*building).grid_x + size; ++x) {
                for (int32_t y = (*building).grid_y - 1; y <= (*building).grid_y + size; ++y) {
                    if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                        (x >= (*building).grid_x && x < (*building).grid_x + size && y >= (*building).grid_y &&
                         y < (*building).grid_y + size)) {
                        continue;
                    }

                    const Point square(x, y);
                    const int32_t distance = Access_GetSquaredDistance(&*unit, square);

                    if ((found && distance >= best_distance) ||
                        !Access_IsAccessible(REPAIR, m_team, x, y, AccessModifier_SameClassBlocks)) {
                        continue;
                    }

                    if (!map) {
                        map = std::make_unique<TransporterMap>(&*unit, 2, AutoUnits_GetCautionLevel(m_team));
                    }

                    if (map->Search(square)) {
                        found = true;
                        best = square;
                        best_building = building->Get();
                        best_distance = distance;
                    }
                }
            }
        }

        if (found) {
            if (Task_IsAdjacent(best_building, unit->grid_x, unit->grid_y)) {
                AILOG(log, "Auto repair: take {} material from the complex.", amount);

                unit->transfer_cargo = -amount;
                unit->SetParent(best_building);

                UnitsManager_SetNewOrder(&*unit, ORDER_TRANSFER, ORDER_STATE_INIT);

                return true;
            }

            if (unit->speed > 0 && OrderMove(best)) {
                AILOG(log, "Auto repair: drive to the complex for material.");

                return true;
            }
        }
    }

    if (unit->speed > 0) {
        /* no complex with material that it can reach: wait, and look again next turn */
        blocked_turn = GameManager_TurnCounter;
    }

    return false;
}

bool TaskAutoRepair::Execute(UnitInfo& unit_) {
    if (unit.Get() != &unit_ || !unit->IsReadyForOrders(this) || !GameManager_IsActiveTurn(m_team)) {
        return false;
    }

    if ((!unit->auto_repair && !unit->auto_upgrade) || !AutoRepair_IsOn() ||
        UnitsManager_TeamInfo[m_team].team_type != TEAM_TYPE_PLAYER) {
        Stop();

        return false;
    }

    /* on its way, or between two steps of the repair, the upgrade or the transfer */
    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    /* in the fire of a known enemy: out of it first, then the job goes on */
    if (AutoUnits_LeaveDanger(&*unit)) {
        ReleaseTarget();
        idle_turn = -1;

        return true;
    }

    if (idle_turn == GameManager_TurnCounter && SDL_GetTicks() < idle_tick) {
        return false;
    }

    const Point position(unit->grid_x, unit->grid_y);

    /* empty cargo can never pay for a job: fill up before looking for work */
    if (unit->storage <= 0 && Refill()) {
        idle_turn = -1;

        return true;
    }

    /* standing at the unit it drove to */
    if (target) {
        const bool repair = repair_job;
        const bool still_wanted = target->team == m_team && target->hits > 0 &&
                                  (repair ? AutoRepair_IsRepairTarget(&*target) : AutoRepair_IsUpgradeTarget(&*target));

        if (still_wanted && Task_IsAdjacent(&*target, position.x, position.y) && OrderJob(*target, repair)) {
            return true;
        }

        /* the work is done, the unit is gone or the mode changed: decide again */
        ReleaseTarget();
    }

    bool material_needed = false;

    if (PickJob(material_needed)) {
        idle_turn = -1;

        return true;
    }

    /* no job could be ordered: the cargo may be too small for an upgrade, the complex has more */
    if (material_needed && Refill()) {
        idle_turn = -1;

        return true;
    }

    SetIdle();

    return false;
}

void TaskAutoRepair::RemoveSelf() {
    if (unit) {
        AutoRepair_Release(&*unit);
        unit->RemoveTasks();
    }

    unit = nullptr;
    target = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAutoRepair::RemoveUnit(UnitInfo& unit_) {
    if (unit.Get() == &unit_) {
        AutoRepair_Release(&unit_);

        unit = nullptr;
        target = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
