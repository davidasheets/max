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

#include <format>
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
#include "hash.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task_manager.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a repair unit that has nothing to do is no sooner than this many milliseconds */
constexpr uint64_t AutoRepair_IdleDelay{500};

/* the jobs of the auto repair units by the id of the repair unit, not saved: after a load the units claim again */
std::map<uint16_t, uint16_t> AutoRepair_Claims;

/* where the claimed unit stood when it was claimed, by the id of the claiming unit (item 208) */
std::map<uint16_t, Point> AutoRepair_ClaimPositions;

UnitInfo* AutoRepair_FindRepairUnit(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id && (*it).GetUnitType() == REPAIR) {
            return it->Get();
        }
    }

    return nullptr;
}

/* the other auto repair unit of the team of \p unit that is alive, still works and has claimed \p target, nullptr if
 * there is none; claims of repair units that are gone or have stopped are dropped on the way
 */
UnitInfo* AutoRepair_GetClaimer(const UnitInfo* target, const UnitInfo* unit) {
    for (auto it = AutoRepair_Claims.begin(); it != AutoRepair_Claims.end();) {
        UnitInfo* const owner = AutoRepair_FindRepairUnit(it->first);

        if (!owner || owner->hits <= 0 || (!owner->auto_repair && !owner->auto_upgrade) ||
            owner->team != unit->team) {
            AutoRepair_ClaimPositions.erase(it->first);
            it = AutoRepair_Claims.erase(it);

        } else {
            if (it->second == target->GetId() && owner != unit) {
                return owner;
            }

            ++it;
        }
    }

    return nullptr;
}

/* \p unit claims \p target; a repair unit that had claimed it before loses it to the nearer one (item 256) */
void AutoRepair_Claim(const UnitInfo* unit, const UnitInfo* target) {
    UnitInfo* const owner = AutoRepair_GetClaimer(target, unit);

    if (owner) {
        AutoRepair_Claims.erase(owner->GetId());
        AutoRepair_ClaimPositions.erase(owner->GetId());
        AutoUnits_ClaimTakenOver(owner);
    }

    AutoRepair_Claims[unit->GetId()] = target->GetId();
    AutoRepair_ClaimPositions[unit->GetId()] = Point(target->grid_x, target->grid_y);
}

/* an own builder that is actively building (or waiting to exit a finished site): skipped by auto repair/upgrade
 * unless the user turns "auto_repair_busy_builders" on (item 177)
 */
bool AutoRepair_IsBusyBuilder(const UnitInfo* unit2) {
    if (!unit2 || (unit2->GetUnitType() != CONSTRCT && unit2->GetUnitType() != ENGINEER)) {
        return false;
    }

    const UnitOrderType order = unit2->GetOrder();

    return order == ORDER_BUILD || order == ORDER_AWAIT_TAPE_POSITIONING;
}

bool AutoRepair_ShouldSkipBusyBuilder(const UnitInfo* unit2) {
    return AutoRepair_IsBusyBuilder(unit2) &&
           !ResourceManager_GetSettings()->GetNumericValue("auto_repair_busy_builders", 0);
}

/* a damaged own unit that the repair cursor of a repair unit could work on: on the ground, not stored, not disabled */
bool AutoRepair_IsRepairTarget(const UnitInfo* unit2) {
    return unit2->hits > 0 && unit2->hits < unit2->GetBaseValues()->GetAttribute(ATTRIB_HITS) &&
           !unit2->IsDisabled() && !(unit2->flags & HOVERING) && !(unit2->flags & GROUND_COVER) &&
           unit2->GetUnitType() != LANDPAD && !(unit2->GetOrder() == ORDER_IDLE && unit2->GetParent()) &&
           !AutoRepair_ShouldSkipBusyBuilder(unit2);
}

/* an own unit with upgradeable attributes that a repair unit could upgrade (the checks of
 * RepairUpgrade_CanUpgrade() without the neighbourhood)
 */
bool AutoRepair_IsUpgradeTarget(const UnitInfo* unit2) {
    return unit2->hits > 0 && (unit2->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT)) &&
           !(unit2->flags & (STATIONARY | MOBILE_AIR_UNIT)) && !unit2->IsDisabled() &&
           !(unit2->GetOrder() == ORDER_IDLE && unit2->GetParent()) && unit2->HasUpgradeableAttributes() &&
           !AutoRepair_ShouldSkipBusyBuilder(unit2);
}

}  // namespace

void AutoRepair_Release(UnitInfo* unit) {
    if (unit) {
        AutoRepair_Claims.erase(unit->GetId());
        AutoRepair_ClaimPositions.erase(unit->GetId());
    }
}

UnitInfo* AutoRepair_GetClaimedTarget(const UnitInfo* unit, Point* claimed_position) {
    if (!unit) {
        return nullptr;
    }

    const auto it = AutoRepair_Claims.find(unit->GetId());
    const auto position = AutoRepair_ClaimPositions.find(unit->GetId());

    if (it == AutoRepair_Claims.end() || position == AutoRepair_ClaimPositions.end()) {
        return nullptr;
    }

    *claimed_position = position->second;

    return Hash_UnitHash[it->second];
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

void AutoRepair_ListClaims(std::vector<AutoClaimInfo>& claims) {
    for (const auto& [owner_id, target_id] : AutoRepair_Claims) {
        AutoClaimInfo claim;

        claim.unit_id = owner_id;
        claim.kind = "repair";
        claim.target_id = target_id;

        for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                if ((*it).GetId() == owner_id) {
                    claim.team = (*it).team;
                }

                if ((*it).GetId() == target_id) {
                    claim.square = Point((*it).grid_x, (*it).grid_y);
                }
            }
        }

        claims.push_back(claim);
    }
}

void AutoRepair_Clear() {
    AutoRepair_Claims.clear();
    AutoRepair_ClaimPositions.clear();
    AutoUnits_ClearLostClaims();
}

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

void TaskAutoRepair::DebugDescribe(std::vector<std::string>& lines) {
    AutoUnits_TaskState state;

    state.target = target.Get();
    state.stand_square = stand_square;
    state.idle_turn = idle_turn;
    state.idle_tick = idle_tick;
    state.last_move_from = last_move_from;
    state.last_move_to = last_move_to;
    state.last_move_turn = last_move_turn;
    state.unreachable = unreachable_turn == GameManager_TurnCounter ? &unreachable : nullptr;

    AutoUnits_DescribeTaskState(&*unit, state, lines);

    lines.push_back(std::format("repair {} upgrade {} (rule {}), cargo {}/{}", unit->auto_repair, unit->auto_upgrade,
                                RepairUpgrade_IsOn(), unit->storage,
                                unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)));

    struct Job {
        UnitInfo* unit2;
        int32_t distance;
    };

    std::vector<Job> jobs;

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* const unit2 = it->Get();

            if (unit2 != &*unit && unit2->team == m_team &&
                ((unit->auto_repair && AutoRepair_IsRepairTarget(unit2)) ||
                 (unit->auto_upgrade && RepairUpgrade_IsOn() && AutoRepair_IsUpgradeTarget(unit2)))) {
                jobs.push_back({unit2, Access_GetApproximateDistance(unit2, &*unit)});
            }
        }
    }

    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.distance < b.distance; });

    if (jobs.empty()) {
        lines.push_back("  no damaged or outdated unit of its team");
    }

    if (jobs.size() > 15) {
        lines.push_back(std::format("  the nearest 15 of {}:", jobs.size()));
        jobs.resize(15);
    }

    for (const Job& job : jobs) {
        UnitInfo* const unit2 = job.unit2;
        const bool repair = unit->auto_repair && AutoRepair_IsRepairTarget(unit2);
        const int32_t cost = repair ? 1 : unit2->GetUpgradeCost();
        const bool fits = unit->storage >= cost;
        const std::string why_not =
            std::format("the cargo {} is below the {} cost {} (waits for a refill)", unit->storage,
                        repair ? "repair" : "upgrade", cost);

        lines.push_back(std::format("  {} {} at [{},{}], distance {}, {} (cost {}{}): {}",
                                    ResourceManager_ResourceIdList[unit2->GetUnitType()], unit2->GetId(),
                                    unit2->grid_x + 1, unit2->grid_y + 1, job.distance, repair ? "repair" : "upgrade",
                                    cost, repair ? " or more" : "",
                                    AutoUnits_DescribeJob(&*unit, unit2, Point(unit2->grid_x, unit2->grid_y), fits,
                                                          why_not.c_str(), fits && IsUnreachable(unit2),
                                                          fits ? AutoRepair_GetClaimer(unit2, &*unit) : nullptr)));
    }
}

AutoReasonState TaskAutoRepair::GetReasonState() {
    AutoReasonState state;

    AutoReason_SetOrders(state, &*unit, target.Get());

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* const unit2 = it->Get();

            if (unit2 == &*unit || unit2->team != m_team) {
                continue;
            }

            const bool repair = unit->auto_repair && AutoRepair_IsRepairTarget(unit2);
            const bool upgrade = unit->auto_upgrade && RepairUpgrade_IsOn() && AutoRepair_IsUpgradeTarget(unit2);

            if (!repair && !upgrade) {
                continue;
            }

            AutoJobState job = AutoUnits_GetJobState(&*unit, Point(unit2->grid_x, unit2->grid_y), IsUnreachable(unit2),
                                                     AutoRepair_GetClaimer(unit2, &*unit));

            if (job == AUTO_JOB_FREE && (repair ? unit->storage <= 0 : unit->storage < unit2->GetUpgradeCost())) {
                job = AUTO_JOB_CARGO;
            }

            state.jobs.push_back(job);
        }
    }

    return state;
}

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
    idle_tick = TickTimer_GetGameTime() + AutoRepair_IdleDelay;
}

bool TaskAutoRepair::OrderMove(Point destination) {
    const Point position(unit->grid_x, unit->grid_y);

    /* a destination chosen earlier is checked again before the unit sets out (item 58) */
    if (AutoUnits_IsSquareDangerous(&*unit, destination)) {
        AILOG(log, "Auto repair: the move to [{},{}] is skipped, enemy fire reaches it.", destination.x + 1,
              destination.y + 1);

        return false;
    }

    if (last_move_turn == GameManager_TurnCounter && last_move_from == position && last_move_to == destination) {
        /* the same move was ordered from this square before and led nowhere */
        return false;
    }

    last_move_turn = GameManager_TurnCounter;
    last_move_from = position;
    last_move_to = destination;

    UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_MOVE, ORDER_STATE_INIT, {.move_to = destination});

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

        UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_REPAIR, ORDER_STATE_INIT, {.parent = &unit2});

    } else {
        if (!RepairUpgrade_CanUpgrade(&*unit, &unit2)) {
            return false;
        }

        const int32_t cost = unit2.GetUpgradeCost();

        if (unit->storage < cost) {
            return false;
        }

        AILOG(log, "Auto repair: upgrade {} at [{},{}].",
              ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data(), unit2.grid_x + 1,
              unit2.grid_y + 1);

        UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_UPGRADE, ORDER_STATE_INIT, {.parent = &unit2});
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

                if (unit2 == &*unit || unit2->team != m_team || !AutoRepair_IsRepairTarget(unit2) ||
                    IsUnreachable(unit2) || !AutoUnits_InArea(&*unit, unit2->grid_x, unit2->grid_y) ||
                    !AutoUnits_MayTakeOver(&*unit, AutoRepair_GetClaimer(unit2, &*unit),
                                           Point(unit2->grid_x, unit2->grid_y))) {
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

            if (unit2 == &*unit || unit2->team != m_team || !AutoRepair_IsUpgradeTarget(unit2) ||
                IsUnreachable(unit2) || !AutoUnits_InArea(&*unit, unit2->grid_x, unit2->grid_y) ||
                !AutoUnits_MayTakeOver(&*unit, AutoRepair_GetClaimer(unit2, &*unit),
                                       Point(unit2->grid_x, unit2->grid_y))) {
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

    /* refill earlier (David 2026-12-15): a nearer job waits for material and either a complex is nearer than the job
     * the cargo can still pay or the cargo is below a quarter, so the unit tops up first instead of driving on with a
     * few materials (an infantry upgrade costs nothing, and such cheap jobs kept units with 1 material away from the
     * jobs around them); not when a refill failed this turn
     */
    int32_t refill_distance = -2;

    for (const auto& candidate : candidates) {
        UnitInfo* const unit2 = candidate.unit2;

        /* standing next to it already: the job needs no free square around it (in a crowded base the squares next to
         * the unit are often all taken, the repair unit's own square among them)
         */
        if (Task_IsAdjacent(unit2, &*unit)) {
            if (OrderJob(*unit2, candidate.repair)) {
                target = unit2;
                stand_square = Point(unit->grid_x, unit->grid_y);
                repair_job = candidate.repair;
                AutoRepair_Claim(&*unit, unit2);

                return true;
            }

            /* only request a refill when the failure was actually due to low cargo; otherwise skip this target so
             * the repair unit never loops stuck next to a unit it cannot service (item 177) */
            if (candidate.repair ? unit->storage <= 0 : unit->storage < unit2->GetUpgradeCost()) {
                material_needed = true;
            } else {
                MarkUnreachable(unit2);
            }

            continue;
        }

        /* driving to a unit whose job the cargo cannot pay is no use: the unit would arrive, fail and drive on (item
         * 155); it is for after a refill
         */
        if (candidate.repair ? unit->storage <= 0 : unit->storage < unit2->GetUpgradeCost()) {
            material_needed = true;

            continue;
        }

        if (material_needed && blocked_turn != GameManager_TurnCounter) {
            if (refill_distance == -2) {
                refill_distance = AutoUnits_GetRefillDistance(&*unit);
            }

            const bool low_cargo = unit->storage * 4 < unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

            if (refill_distance >= 0 && (low_cargo || refill_distance < candidate.distance)) {
                AILOG(log, "Auto repair: a nearer job waits for material, refill before driving to {} at [{},{}].",
                      ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                      unit2->grid_y + 1);

                return false;
            }
        }

        /* a builder at work on a 2x2 site counts as all four squares (item 148) */
        const Footprint footprint = Access_GetUnitFootprint(unit2);
        bool found = false;
        bool best_blocks_builder = false;
        Point best;
        int32_t best_distance{0};

        /* the squares around the unit to work on, the ones next to its corners too; avoid standing on a line/square
         * builder's next planned build square(s) when another adjacent square is reachable (item 177) */
        for (int32_t x = footprint.ulx - 1; x <= footprint.ulx + footprint.size; ++x) {
            for (int32_t y = footprint.uly - 1; y <= footprint.uly + footprint.size; ++y) {
                if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                    Footprint_Contains(footprint, x, y)) {
                    continue;
                }

                const Point square(x, y);
                const int32_t distance = Access_GetSquaredDistance(&*unit, square);
                const bool blocks_builder = AutoUnits_IsBuilderPlannedSquare(unit2, square);
                const bool is_better = !found || (best_blocks_builder && !blocks_builder) ||
                                       (best_blocks_builder == blocks_builder && distance < best_distance);

                if (!is_better || !Access_IsAccessible(REPAIR, m_team, x, y, AccessModifier_SameClassBlocks)) {
                    continue;
                }

                if (!map) {
                    map = std::make_unique<TransporterMap>(&*unit, 2, AutoUnits_GetCautionLevel(m_team));
                }

                if (map->Search(square)) {
                    found = true;
                    best = square;
                    best_distance = distance;
                    best_blocks_builder = blocks_builder;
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

        if (unit->speed <= 0) {
            /* it cannot drive now, the unit is for the next turn */
            break;
        }

        /* the unit to work on stands in the fire of a known enemy: not now */
        if (AutoUnits_IsSquareDangerous(&*unit, Point(unit2->grid_x, unit2->grid_y))) {
            AILOG(log, "Auto repair: {} at [{},{}] is skipped, enemy fire reaches it.",
                  ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                  unit2->grid_y + 1);

            MarkUnreachable(unit2);

            continue;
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
    return AutoUnits_RefillFromComplex(&*unit, blocked_turn, REPAIR, "Auto repair",
                                       [this](Point destination) { return OrderMove(destination); });
}

bool TaskAutoRepair::Execute(UnitInfo& unit_) {
    /* item 284: the log entries of this unit's decisions are kept for [WHY id] */
    AILOG_CAPTURE(unit_.GetId());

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

    /* a nearer repair unit took over the unit it drove to (item 256): it decides again at once */
    if (AutoUnits_TakeLostClaim(&*unit)) {
        target = nullptr;
        idle_turn = -1;
    }

    /* in the fire of a known enemy: out of it first, then the job goes on */
    if (AutoUnits_LeaveDanger(&*unit)) {
        ReleaseTarget();
        idle_turn = -1;

        return true;
    }

    if (idle_turn == GameManager_TurnCounter && TickTimer_GetGameTime() < idle_tick) {
        return false;
    }

    const Point position(unit->grid_x, unit->grid_y);

    /* the unit moves at the end of the turn (item 78): a job at the unit it stands at goes on, but it picks no new job
     * and drives nowhere before the player ends the turn
     */
    const bool may_pick = AutoUnits_MayPickJob(&*unit);

    /* empty cargo can never pay for a job: fill up before looking for work */
    if (may_pick && unit->storage <= 0 && Refill()) {
        idle_turn = -1;

        return true;
    }

    /* standing at the unit it drove to */
    if (target) {
        const bool repair = repair_job;
        const bool still_wanted = target->team == m_team && target->hits > 0 &&
                                  (repair ? AutoRepair_IsRepairTarget(&*target) : AutoRepair_IsUpgradeTarget(&*target));

        if (still_wanted) {
            if (Task_IsAdjacent(&*target, position.x, position.y)) {
                if (OrderJob(*target, repair)) {
                    return true;
                }

                if (!(repair ? unit->storage <= 0 : unit->storage < target->GetUpgradeCost())) {
                    MarkUnreachable(&*target);
                }

            } else if (last_move_turn == GameManager_TurnCounter && position == last_move_from) {
                /* the move to this target could not advance at all: skip it this turn and pick another unit */
                MarkUnreachable(&*target);
            }
        }

        /* the work is done, the unit is gone or the mode changed: decide again */
        ReleaseTarget();
    }

    if (!may_pick) {
        return false;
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
