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
#include "taskautosupply.hpp"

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
#include "task_manager.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a supply truck that has nothing to do is no sooner than this many milliseconds */
constexpr uint64_t AutoSupply_IdleDelay{500};

/* the claims of the auto supply trucks by the id of the truck, not saved: after a load the trucks claim again */
std::map<uint16_t, uint16_t> AutoSupply_Claims;

/* where the claimed unit stood when it was claimed, by the id of the claiming unit (item 208) */
std::map<uint16_t, Point> AutoSupply_ClaimPositions;

UnitInfo* AutoSupply_FindSupplyUnit(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id && (*it).GetUnitType() == SPLYTRCK) {
            return it->Get();
        }
    }

    return nullptr;
}

/* the other auto supply truck of the team of \p unit that is alive, still works and has claimed \p builder, nullptr if
 * there is none; claims of trucks that are gone or have stopped are dropped on the way
 */
UnitInfo* AutoSupply_GetClaimer(const UnitInfo* builder, const UnitInfo* unit) {
    for (auto it = AutoSupply_Claims.begin(); it != AutoSupply_Claims.end();) {
        UnitInfo* const owner = AutoSupply_FindSupplyUnit(it->first);

        if (!owner || owner->hits <= 0 || !owner->auto_supply || owner->team != unit->team) {
            AutoSupply_ClaimPositions.erase(it->first);
            it = AutoSupply_Claims.erase(it);

        } else {
            if (it->second == builder->GetId() && owner != unit) {
                return owner;
            }

            ++it;
        }
    }

    return nullptr;
}

/* \p unit claims \p builder; a truck that had claimed it before loses it to the nearer one (item 256) */
void AutoSupply_Claim(const UnitInfo* unit, const UnitInfo* builder) {
    UnitInfo* const owner = AutoSupply_GetClaimer(builder, unit);

    if (owner) {
        AutoSupply_Claims.erase(owner->GetId());
        AutoSupply_ClaimPositions.erase(owner->GetId());
        AutoUnits_ClaimTakenOver(owner);
    }

    AutoSupply_Claims[unit->GetId()] = builder->GetId();
    AutoSupply_ClaimPositions[unit->GetId()] = Point(builder->grid_x, builder->grid_y);
}

/* a builder at work that will run short of material for the item it builds: it has nothing to spare for the rest of
 * the item, the next payment or a rate change eats into its reserve
 */
bool AutoSupply_IsSupplyTarget(UnitInfo* unit2) {
    if (unit2->hits <= 0 || (unit2->GetUnitType() != CONSTRCT && unit2->GetUnitType() != ENGINEER) ||
        !(unit2->flags & MOBILE_LAND_UNIT) || unit2->GetOrder() != ORDER_BUILD ||
        unit2->GetOrderState() != ORDER_STATE_BUILD_IN_PROGRESS || unit2->build_time <= 0 ||
        unit2->build_list.GetCount() == 0) {
        return false;
    }

    int32_t turns{0};
    const int32_t needed = unit2->GetTurnsToBuild(*unit2->build_list[0], unit2->GetBuildRate(), &turns);

    if (unit2->storage > needed) {
        return false;
    }

    return unit2->storage < unit2->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
}

}  // namespace

void AutoSupply_Release(UnitInfo* unit) {
    if (unit) {
        AutoSupply_Claims.erase(unit->GetId());
        AutoSupply_ClaimPositions.erase(unit->GetId());
    }
}

UnitInfo* AutoSupply_GetClaimedTarget(const UnitInfo* unit, Point* claimed_position) {
    if (!unit) {
        return nullptr;
    }

    const auto it = AutoSupply_Claims.find(unit->GetId());
    const auto position = AutoSupply_ClaimPositions.find(unit->GetId());

    if (it == AutoSupply_Claims.end() || position == AutoSupply_ClaimPositions.end()) {
        return nullptr;
    }

    *claimed_position = position->second;

    return Hash_UnitHash[it->second];
}

void AutoSupply_Stop(UnitInfo* unit) {
    if (unit) {
        unit->auto_supply = false;

        AutoSupply_Release(unit);
        unit->RemoveTasks();
    }
}

void AutoSupply_UpdateTask(UnitInfo* unit) {
    if (!unit) {
        return;
    }

    if (unit->auto_supply && AutoSupply_IsOn() &&
        UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        if (!unit->GetTask()) {
            SmartPointer<Task> task(new (std::nothrow) TaskAutoSupply(unit));

            if (task) {
                TaskManager.AppendTask(*task);
            }
        }

    } else {
        AutoSupply_Stop(unit);
    }
}

void AutoSupply_ListClaims(std::vector<AutoClaimInfo>& claims) {
    for (const auto& [owner_id, target_id] : AutoSupply_Claims) {
        AutoClaimInfo claim;

        claim.unit_id = owner_id;
        claim.kind = "supply";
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

void AutoSupply_Clear() {
    AutoSupply_Claims.clear();
    AutoSupply_ClaimPositions.clear();
    AutoUnits_ClearLostClaims();
}

std::string AutoSupply_SaveState() {
    json data = json::object();
    json supply = json::array();

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetUnitType() == SPLYTRCK && (*it).hits > 0 && (*it).auto_supply) {
            supply.push_back((*it).GetId());
        }
    }

    data["supply"] = supply;

    return data.dump();
}

bool AutoSupply_LoadState(const std::string& text) {
    AutoSupply_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const json ids = data.value("supply", json::array());

        if (!ids.is_array()) {
            return false;
        }

        for (const auto& id : ids) {
            if (!id.is_number_integer()) {
                continue;
            }

            UnitInfo* const unit = AutoSupply_FindSupplyUnit(static_cast<uint16_t>(id.get<int32_t>()));

            /* the task comes with the first turn processing of the unit, see UnitsManager_PerformAutoSupply */
            if (unit && unit->hits > 0 && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
                unit->auto_supply = true;
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Auto supply trucks of the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

TaskAutoSupply::TaskAutoSupply(UnitInfo* unit_)
    : Task(unit_->team, nullptr, TASK_PRIORITY_AUTO_SURVEY),
      unit(unit_),
      stand_square(unit_->grid_x, unit_->grid_y),
      unreachable_turn(-1),
      blocked_turn(-1),
      last_move_from(-1, -1),
      last_move_to(-1, -1),
      last_move_turn(-1),
      idle_turn(-1),
      idle_tick(0) {}

TaskAutoSupply::~TaskAutoSupply() {}

std::string TaskAutoSupply::WriteStatusLog() const { return "Auto Supply"; }

void TaskAutoSupply::DebugDescribe(std::vector<std::string>& lines) {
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

    lines.push_back(std::format("cargo {}/{}", unit->storage, unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)));

    struct Job {
        UnitInfo* unit2;
        int32_t distance;
    };

    std::vector<Job> jobs;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit2 = it->Get();

        if (unit2->team == m_team && (unit2->GetUnitType() == CONSTRCT || unit2->GetUnitType() == ENGINEER)) {
            jobs.push_back({unit2, Access_GetApproximateDistance(unit2, &*unit)});
        }
    }

    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.distance < b.distance; });

    int32_t supplied = 0;

    for (const Job& job : jobs) {
        UnitInfo* const unit2 = job.unit2;
        const bool fits = AutoSupply_IsSupplyTarget(unit2);

        /* builders whose material lasts are counted, the nearest few listed */
        if (!fits && ++supplied > 3) {
            continue;
        }

        lines.push_back(std::format("  {} {} at [{},{}], distance {}: {}", ResourceManager_ResourceIdList[unit2->GetUnitType()],
                                    unit2->GetId(), unit2->grid_x + 1, unit2->grid_y + 1, job.distance,
                                    AutoUnits_DescribeJob(&*unit, unit2, Point(unit2->grid_x, unit2->grid_y), fits,
                                                          "its material lasts, nothing to deliver",
                                                          fits && IsUnreachable(unit2),
                                                          fits ? AutoSupply_GetClaimer(unit2, &*unit) : nullptr)));
    }

    if (supplied > 3) {
        lines.push_back(std::format("  ... and {} more builders whose material lasts", supplied - 3));
    }
}

AutoReasonState TaskAutoSupply::GetReasonState() {
    AutoReasonState state;

    AutoReason_SetOrders(state, &*unit, target.Get());

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit2 = it->Get();

        if (unit2->team != m_team || !AutoSupply_IsSupplyTarget(unit2)) {
            continue;
        }

        const AutoJobState job = AutoUnits_GetJobState(&*unit, Point(unit2->grid_x, unit2->grid_y),
                                                       IsUnreachable(unit2), AutoSupply_GetClaimer(unit2, &*unit));

        state.jobs.push_back(job == AUTO_JOB_FREE && unit->storage <= 0 ? AUTO_JOB_CARGO : job);
    }

    return state;
}

uint8_t TaskAutoSupply::GetType() const { return TaskType_TaskAutoSupply; }

void TaskAutoSupply::Init() { unit->AddTask(this); }

void TaskAutoSupply::MarkUnreachable(const UnitInfo* unit2) {
    if (std::find(unreachable.begin(), unreachable.end(), unit2->GetId()) == unreachable.end()) {
        unreachable.push_back(unit2->GetId());
    }
}

bool TaskAutoSupply::IsUnreachable(const UnitInfo* unit2) {
    if (unreachable_turn != GameManager_TurnCounter) {
        unreachable.clear();
        unreachable_turn = GameManager_TurnCounter;
    }

    return std::find(unreachable.begin(), unreachable.end(), unit2->GetId()) != unreachable.end();
}

void TaskAutoSupply::ReleaseTarget() {
    target = nullptr;

    if (unit) {
        AutoSupply_Release(&*unit);
    }
}

void TaskAutoSupply::Stop() {
    ReleaseTarget();

    if (unit) {
        unit->auto_supply = false;
        unit->RemoveTasks();
    }
}

void TaskAutoSupply::SetIdle() {
    idle_turn = GameManager_TurnCounter;
    idle_tick = TickTimer_GetGameTime() + AutoSupply_IdleDelay;
}

bool TaskAutoSupply::OrderMove(Point destination) {
    const Point position(unit->grid_x, unit->grid_y);

    /* a destination chosen earlier is checked again before the unit sets out (item 58) */
    if (AutoUnits_IsSquareDangerous(&*unit, destination)) {
        AILOG(log, "Auto supply: the move to [{},{}] is skipped, enemy fire reaches it.", destination.x + 1,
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

/* the truck stands next to \p unit2: fills the builder's free cargo space from the truck, false when the truck is
 * empty
 */
bool TaskAutoSupply::OrderJob(UnitInfo& unit2) {
    if (unit->storage <= 0) {
        return false;
    }

    const int32_t free_space = unit2.GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - unit2.storage;
    const int32_t amount = std::min(static_cast<int32_t>(unit->storage), free_space);

    if (amount <= 0) {
        return false;
    }

    AILOG(log, "Auto supply: give {} material to {} at [{},{}].", amount,
          ResourceManager_GetUnit(unit2.GetUnitType()).GetSingularName().data(), unit2.grid_x + 1, unit2.grid_y + 1);

    unit->transfer_cargo = amount;

    UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT, {.parent = &unit2});

    return true;
}

/* finds the nearest builder at work that will run short of material, drives to it or supplies it; sets
 * material_needed when the truck cannot pay for the delivery; returns false if there is no job to order
 */
bool TaskAutoSupply::PickJob(bool& material_needed) {
    material_needed = false;

    struct Candidate {
        UnitInfo* unit2;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        UnitInfo* const unit2 = it->Get();

        /* a builder another truck has claimed is taken over when this truck is clearly nearer (item 256) */
        if (unit2->team != m_team || !AutoSupply_IsSupplyTarget(unit2) || IsUnreachable(unit2) ||
            !AutoUnits_InArea(&*unit, unit2->grid_x, unit2->grid_y) ||
            !AutoUnits_MayTakeOver(&*unit, AutoSupply_GetClaimer(unit2, &*unit), Point(unit2->grid_x, unit2->grid_y))) {
            continue;
        }

        candidates.push_back({unit2, Access_GetApproximateDistance(unit2, &*unit)});
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.unit2->GetId() < b.unit2->GetId();
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        UnitInfo* const unit2 = candidate.unit2;

        /* standing next to it already: the delivery needs no free square around the builder (in a crowded base the
         * squares next to it are often all taken, the truck's own square among them)
         */
        if (Task_IsAdjacent(unit2, &*unit)) {
            if (OrderJob(*unit2)) {
                target = unit2;
                stand_square = Point(unit->grid_x, unit->grid_y);
                AutoSupply_Claim(&*unit, unit2);

                return true;
            }

            /* only request a refill when the truck is empty; otherwise skip this builder so it never loops stuck */
            if (unit->storage <= 0) {
                material_needed = true;
            } else {
                MarkUnreachable(unit2);
            }

            continue;
        }

        bool found = false;
        bool best_blocks_builder = false;
        Point best;
        int32_t best_distance{0};

        /* the squares around the builder: all four squares of a 2x2 site it works on count (item 148); avoid standing
         * on a line/square builder's next planned build square(s) when another adjacent square is reachable (item 177)
         */
        const Footprint footprint = Access_GetUnitFootprint(unit2);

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

                if (!is_better || !Access_IsAccessible(SPLYTRCK, m_team, x, y, AccessModifier_SameClassBlocks)) {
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
            AILOG(log, "Auto supply: {} at [{},{}] is out of reach.",
                  ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                  unit2->grid_y + 1);

            MarkUnreachable(unit2);

            continue;
        }

        if (unit->speed <= 0) {
            /* it cannot drive now, the unit is for the next turn */
            break;
        }

        /* the builder stands in the fire of a known enemy: not now */
        if (AutoUnits_IsSquareDangerous(&*unit, Point(unit2->grid_x, unit2->grid_y))) {
            AILOG(log, "Auto supply: {} at [{},{}] is skipped, enemy fire reaches it.",
                  ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                  unit2->grid_y + 1);

            MarkUnreachable(unit2);

            continue;
        }

        if (!map->Search(best) || !OrderMove(best)) {
            if (AutoUnits_AvoidsDanger(&*unit) && EnemyRange_IsSquareThreatened(&*unit, best)) {
                AILOG(log, "Auto supply: {} at [{},{}] is skipped, enemy fire reaches it.",
                      ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                      unit2->grid_y + 1);

            } else {
                AILOG(log, "Auto supply: {} at [{},{}] is out of reach.",
                      ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
                      unit2->grid_y + 1);
            }

            MarkUnreachable(unit2);

            continue;
        }

        AILOG(log, "Auto supply: drive to {} at [{},{}].",
              ResourceManager_GetUnit(unit2->GetUnitType()).GetSingularName().data(), unit2->grid_x + 1,
              unit2->grid_y + 1);

        target = unit2;
        stand_square = best;
        AutoSupply_Claim(&*unit, unit2);

        return true;
    }

    return false;
}

/* takes raw material from the nearest complex of the team that has some, as the player's fill button does */
bool TaskAutoSupply::Refill() {
    return AutoUnits_RefillFromComplex(&*unit, blocked_turn, SPLYTRCK, "Auto supply",
                                       [this](Point destination) { return OrderMove(destination); });
}

bool TaskAutoSupply::Execute(UnitInfo& unit_) {
    /* item 284: the log entries of this unit's decisions are kept for [WHY id] */
    AILOG_CAPTURE(unit_.GetId());

    if (unit.Get() != &unit_ || !unit->IsReadyForOrders(this) || !GameManager_IsActiveTurn(m_team)) {
        return false;
    }

    if (!unit->auto_supply || !AutoSupply_IsOn() || UnitsManager_TeamInfo[m_team].team_type != TEAM_TYPE_PLAYER) {
        Stop();

        return false;
    }

    /* on its way, or between two steps of the transfer */
    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    /* a nearer truck took over the builder it drove to (item 256): it decides again at once */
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

    /* the unit moves at the end of the turn (item 78): a job at the builder it stands at goes on, but it picks no new
     * job and drives nowhere before the player ends the turn
     */
    const bool may_pick = AutoUnits_MayPickJob(&*unit);

    /* empty cargo can never pay for a delivery: fill up before looking for work */
    if (may_pick && unit->storage <= 0 && Refill()) {
        idle_turn = -1;

        return true;
    }

    /* standing at the builder it drove to */
    if (target) {
        const bool still_wanted = target->team == m_team && target->hits > 0 && AutoSupply_IsSupplyTarget(&*target);

        if (still_wanted) {
            if (Task_IsAdjacent(&*target, position.x, position.y)) {
                if (OrderJob(*target)) {
                    return true;
                }

                if (unit->storage > 0) {
                    MarkUnreachable(&*target);
                }

            } else if (last_move_turn == GameManager_TurnCounter && position == last_move_from) {
                /* the move to this builder could not advance at all: skip it this turn and pick another */
                MarkUnreachable(&*target);
            }
        }

        /* the builder is supplied, gone or no longer short: decide again */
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

    /* no job could be ordered: the cargo may be empty, the complex has more; a truck with nothing to do and half of
     * its cargo or less fills up meanwhile, so that it is ready for the next builder (item 257)
     */
    if ((material_needed || unit->storage * 2 <= unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE)) && Refill()) {
        idle_turn = -1;

        return true;
    }

    SetIdle();

    return false;
}

void TaskAutoSupply::RemoveSelf() {
    if (unit) {
        AutoSupply_Release(&*unit);
        unit->RemoveTasks();
    }

    unit = nullptr;
    target = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAutoSupply::RemoveUnit(UnitInfo& unit_) {
    if (unit.Get() == &unit_) {
        AutoSupply_Release(&unit_);

        unit = nullptr;
        target = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
