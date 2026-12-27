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
#include "taskautobulldozer.hpp"

#include <SDL3/SDL.h>

#include <format>
#include <algorithm>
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
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a bulldozer that has nothing to do is no sooner than this many milliseconds */
constexpr uint64_t AutoBulldozer_IdleDelay{500};

/* the debris of the bulldozers by the id of the bulldozer, not saved: after a load the bulldozers claim again */
std::map<uint16_t, uint16_t> AutoBulldozer_Claims;

UnitInfo* AutoBulldozer_FindBulldozer(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id && (*it).GetUnitType() == BULLDOZR) {
            return it->Get();
        }
    }

    return nullptr;
}

/* the other auto bulldozer of the team of \p unit that is alive, still heads for \p rubble and has claimed it, nullptr
 * if there is none; claims of bulldozers that are gone or have stopped are dropped on the way
 */
UnitInfo* AutoBulldozer_GetClaimer(const UnitInfo* rubble, const UnitInfo* unit) {
    for (auto it = AutoBulldozer_Claims.begin(); it != AutoBulldozer_Claims.end();) {
        UnitInfo* const owner = AutoBulldozer_FindBulldozer(it->first);

        if (!owner || owner->hits <= 0 || !owner->auto_bulldozer || owner->team != unit->team) {
            it = AutoBulldozer_Claims.erase(it);

        } else {
            if (it->second == rubble->GetId() && owner != unit) {
                return owner;
            }

            ++it;
        }
    }

    return nullptr;
}

/* \p unit claims \p rubble; a bulldozer that had claimed it before loses it to the nearer one (item 256) */
void AutoBulldozer_Claim(const UnitInfo* unit, const UnitInfo* rubble) {
    UnitInfo* const owner = AutoBulldozer_GetClaimer(rubble, unit);

    if (owner) {
        AutoBulldozer_Claims.erase(owner->GetId());
        AutoUnits_ClaimTakenOver(owner);
    }

    AutoBulldozer_Claims[unit->GetId()] = rubble->GetId();
}

bool AutoBulldozer_IsRubble(const UnitInfo* unit) {
    return unit->GetUnitType() == SMLRUBLE || unit->GetUnitType() == LRGRUBLE;
}

}  // namespace

void AutoBulldozer_Release(UnitInfo* unit) {
    if (unit) {
        AutoBulldozer_Claims.erase(unit->GetId());
    }
}

void AutoBulldozer_Stop(UnitInfo* unit) {
    if (unit && unit->auto_bulldozer) {
        unit->auto_bulldozer = false;

        AutoBulldozer_Release(unit);
        unit->RemoveTasks();
    }
}

void AutoBulldozer_Abandon(UnitInfo* unit) {
    for (auto it = unit->GetTasks().Begin(), it_end = unit->GetTasks().End(); it != it_end; ++it) {
        if ((*it).GetType() == TaskType_TaskAutoBulldozer) {
            static_cast<TaskAutoBulldozer&>(*it).Abandon();

            return;
        }
    }

    AutoBulldozer_Release(unit);
}

void AutoBulldozer_ListClaims(std::vector<AutoClaimInfo>& claims) {
    for (const auto& [owner_id, rubble_id] : AutoBulldozer_Claims) {
        const UnitInfo* const owner = AutoBulldozer_FindBulldozer(owner_id);
        AutoClaimInfo claim;

        claim.unit_id = owner_id;
        claim.team = owner ? owner->team : 0;
        claim.kind = "bulldozer";
        claim.target_id = rubble_id;

        for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End();
             it != it_end; ++it) {
            if ((*it).GetId() == rubble_id) {
                claim.square = Point((*it).grid_x, (*it).grid_y);
                break;
            }
        }

        claims.push_back(claim);
    }
}

void AutoBulldozer_Clear() {
    AutoBulldozer_Claims.clear();
    AutoUnits_ClearLostClaims();
}

std::string AutoBulldozer_SaveState() {
    json ids = json::array();

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetUnitType() == BULLDOZR && (*it).auto_bulldozer && (*it).hits > 0) {
            ids.push_back((*it).GetId());
        }
    }

    return ids.dump();
}

bool AutoBulldozer_LoadState(const std::string& text) {
    AutoBulldozer_Clear();

    try {
        const json ids = json::parse(text);

        if (!ids.is_array()) {
            return false;
        }

        for (const auto& id : ids) {
            if (!id.is_number_integer()) {
                continue;
            }

            UnitInfo* const unit = AutoBulldozer_FindBulldozer(static_cast<uint16_t>(id.get<int32_t>()));

            /* the task comes with the first turn processing of the unit, see UnitsManager_PerformAutoBulldozer */
            if (unit && unit->hits > 0 && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
                unit->auto_bulldozer = true;
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Auto bulldozers of the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

TaskAutoBulldozer::TaskAutoBulldozer(UnitInfo* unit_)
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

TaskAutoBulldozer::~TaskAutoBulldozer() {}

std::string TaskAutoBulldozer::WriteStatusLog() const { return "Auto Bulldozer"; }

void TaskAutoBulldozer::DebugDescribe(std::vector<std::string>& lines) {
    AutoUnits_TaskState state;
    const int32_t capacity = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

    state.target = target.Get();
    state.stand_square = stand_square;
    state.idle_turn = idle_turn;
    state.idle_tick = idle_tick;
    state.last_move_from = last_move_from;
    state.last_move_to = last_move_to;
    state.last_move_turn = last_move_turn;
    state.unreachable = unreachable_turn == GameManager_TurnCounter ? &unreachable : nullptr;

    AutoUnits_DescribeTaskState(&*unit, state, lines);

    lines.push_back(std::format("cargo {}/{}{}", unit->storage, capacity,
                                unit->storage >= capacity ? ", full: delivers to the nearest complex" : ""));

    struct Job {
        UnitInfo* rubble;
        int32_t distance;
    };

    std::vector<Job> jobs;

    for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const rubble = it->Get();

        if (AutoBulldozer_IsRubble(rubble) && rubble->storage > 0) {
            jobs.push_back({rubble, Access_GetSquaredDistance(&*unit, Point(rubble->grid_x, rubble->grid_y))});
        }
    }

    std::sort(jobs.begin(), jobs.end(), [](const Job& a, const Job& b) { return a.distance < b.distance; });

    if (jobs.size() > 15) {
        jobs.resize(15);
    }

    for (const Job& job : jobs) {
        UnitInfo* const rubble = job.rubble;
        const Point square(rubble->grid_x, rubble->grid_y);
        const int32_t material = unit->GetDebrisMaterialAt(rubble, square);
        const char* why_not = "";
        bool fits = true;

        if (!rubble->IsVisibleToTeam(m_team)) {
            fits = false;
            why_not = "not seen by the team";

        } else if (Access_GetRemovableRubble(m_team, square.x, square.y) != rubble) {
            fits = false;
            why_not = "not removable from its square (covered)";

        } else if (unit->storage > 0 && unit->storage + material > capacity) {
            fits = false;
            why_not = "does not fit in the cargo";
        }

        lines.push_back(std::format("  {} {} at [{},{}], material {}, squared distance {}: {}",
                                    ResourceManager_ResourceIdList[rubble->GetUnitType()], rubble->GetId(), square.x + 1,
                                    square.y + 1, material, job.distance,
                                    AutoUnits_DescribeJob(&*unit, rubble, square, fits, why_not,
                                                          fits && IsUnreachable(rubble),
                                                          fits ? AutoBulldozer_GetClaimer(rubble, &*unit) : nullptr)));
    }

    if (jobs.empty()) {
        lines.push_back("  no debris on the map");
    }
}

AutoReasonState TaskAutoBulldozer::GetReasonState() {
    AutoReasonState state;
    const int32_t capacity = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

    AutoReason_SetOrders(state, &*unit, target.Get());

    state.unloads = unit->storage > 0;
    state.no_store = blocked_turn == GameManager_TurnCounter;

    for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const rubble = it->Get();
        const Point square(rubble->grid_x, rubble->grid_y);

        /* debris the team does not see, or that something stands on, is no job and not told about */
        if (!AutoBulldozer_IsRubble(rubble) || rubble->storage <= 0 || !rubble->IsVisibleToTeam(m_team) ||
            Access_GetRemovableRubble(m_team, square.x, square.y) != rubble) {
            continue;
        }

        const AutoJobState job = AutoUnits_GetJobState(&*unit, square, IsUnreachable(rubble),
                                                       AutoBulldozer_GetClaimer(rubble, &*unit));
        const bool fits = unit->storage <= 0 || unit->storage + unit->GetDebrisMaterialAt(rubble, square) <= capacity;

        state.jobs.push_back(job == AUTO_JOB_FREE && !fits ? AUTO_JOB_CARGO : job);
    }

    return state;
}

uint8_t TaskAutoBulldozer::GetType() const { return TaskType_TaskAutoBulldozer; }

void TaskAutoBulldozer::Init() { unit->AddTask(this); }

bool TaskAutoBulldozer::IsUnreachable(const UnitInfo* rubble) {
    if (unreachable_turn != GameManager_TurnCounter) {
        unreachable.clear();
        unreachable_turn = GameManager_TurnCounter;
    }

    return std::find(unreachable.begin(), unreachable.end(), rubble->GetId()) != unreachable.end();
}

void TaskAutoBulldozer::MarkUnreachable(const UnitInfo* rubble) {
    if (!IsUnreachable(rubble)) {
        unreachable.push_back(rubble->GetId());
    }
}

void TaskAutoBulldozer::ReleaseTarget() {
    target = nullptr;

    if (unit) {
        AutoBulldozer_Release(&*unit);
    }
}

void TaskAutoBulldozer::Abandon() {
    /* the debris is the parent of the unit while it clears, and the target of the task if it chose it */
    if (target) {
        MarkUnreachable(&*target);

    } else if (unit && unit->GetParent()) {
        MarkUnreachable(unit->GetParent());
    }

    ReleaseTarget();
    idle_turn = -1;
}

void TaskAutoBulldozer::Stop() {
    ReleaseTarget();

    if (unit) {
        unit->auto_bulldozer = false;
        unit->RemoveTasks();
    }
}

void TaskAutoBulldozer::SetIdle() {
    idle_turn = GameManager_TurnCounter;
    idle_tick = TickTimer_GetGameTime() + AutoBulldozer_IdleDelay;
}

bool TaskAutoBulldozer::OrderMove(Point destination) {
    const Point position(unit->grid_x, unit->grid_y);

    /* a destination chosen earlier is checked again before the unit sets out (item 58) */
    if (AutoUnits_IsSquareDangerous(&*unit, destination)) {
        AILOG(log, "Auto bulldozer: the move to [{},{}] is skipped, enemy fire reaches it.", destination.x + 1,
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

/* the steps of TaskRemoveRubble: the debris is below the bulldozer */
void TaskAutoBulldozer::StartClearing(UnitInfo* rubble) {
    AILOG(log, "Auto bulldozer: clear debris at [{},{}].", rubble->grid_x + 1, rubble->grid_y + 1);

    unit->build_time = (rubble->flags & BUILDING) ? 4 : 1;

    UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_CLEAR, ORDER_STATE_INIT, {.parent = rubble});
}

/* orders the move to, or the clearing of, the nearest debris that fits, false if there is none */
bool TaskAutoBulldozer::PickTarget() {
    const int32_t capacity = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

    if (unit->storage >= capacity) {
        return false;
    }

    struct Candidate {
        UnitInfo* rubble;
        Point stand;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const rubble = it->Get();

        if (!AutoBulldozer_IsRubble(rubble) || rubble->storage <= 0 || !rubble->IsVisibleToTeam(m_team) ||
            IsUnreachable(rubble)) {
            continue;
        }

        /* debris another bulldozer has claimed is taken over when this one is clearly nearer (item 256) */
        UnitInfo* const owner = AutoBulldozer_GetClaimer(rubble, &*unit);

        const int32_t size = rubble->GetUnitType() == LRGRUBLE ? 2 : 1;
        bool found = false;
        Candidate best{rubble, Point(), 0};

        /* large debris is cleared from any of its squares, the nearest one that fits counts */
        for (int32_t dy = 0; dy < size; ++dy) {
            for (int32_t dx = 0; dx < size; ++dx) {
                const Point stand(rubble->grid_x + dx, rubble->grid_y + dy);
                const int32_t distance = Access_GetSquaredDistance(&*unit, stand);

                if (found && distance >= best.distance) {
                    continue;
                }

                /* item 54: the work area of the bulldozer, a stand square inside it counts */
                if (!AutoUnits_InArea(&*unit, stand.x, stand.y)) {
                    continue;
                }

                if (Access_GetRemovableRubble(m_team, stand.x, stand.y) != rubble) {
                    continue;
                }

                /* an empty bulldozer takes debris of any size, the rest of it is lost as with a manual clear */
                if (unit->storage > 0 && unit->storage + unit->GetDebrisMaterialAt(rubble, stand) > capacity) {
                    continue;
                }

                best.stand = stand;
                best.distance = distance;
                found = true;
            }
        }

        if (found && AutoUnits_MayTakeOver(&*unit, owner, best.stand)) {
            candidates.push_back(best);
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.rubble->GetId() < b.rubble->GetId();
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        if (candidate.distance == 0) {
            target = candidate.rubble;
            stand_square = candidate.stand;
            AutoBulldozer_Claim(&*unit, candidate.rubble);

            StartClearing(candidate.rubble);

            return true;
        }

        if (unit->speed <= 0) {
            /* it cannot drive now, the debris is for the next turn */
            break;
        }

        /* the debris lies in the fire of a known enemy: not now */
        if (AutoUnits_IsSquareDangerous(&*unit, Point(candidate.rubble->grid_x, candidate.rubble->grid_y))) {
            AILOG(log, "Auto bulldozer: debris at [{},{}] is skipped, enemy fire reaches it.",
                  candidate.rubble->grid_x + 1, candidate.rubble->grid_y + 1);

            MarkUnreachable(candidate.rubble);

            continue;
        }

        if (!map) {
            map = std::make_unique<TransporterMap>(&*unit, 2, AutoUnits_GetCautionLevel(m_team));
        }

        if (!map->Search(candidate.stand) || !OrderMove(candidate.stand)) {
            if (AutoUnits_AvoidsDanger(&*unit) && EnemyRange_IsSquareThreatened(&*unit, candidate.stand)) {
                AILOG(log, "Auto bulldozer: debris at [{},{}] is skipped, enemy fire reaches it.",
                      candidate.rubble->grid_x + 1, candidate.rubble->grid_y + 1);

            } else {
                AILOG(log, "Auto bulldozer: debris at [{},{}] is out of reach.", candidate.rubble->grid_x + 1,
                      candidate.rubble->grid_y + 1);
            }

            MarkUnreachable(candidate.rubble);

            continue;
        }

        AILOG(log, "Auto bulldozer: drive to debris at [{},{}].", candidate.rubble->grid_x + 1,
              candidate.rubble->grid_y + 1);

        target = candidate.rubble;
        stand_square = candidate.stand;
        AutoBulldozer_Claim(&*unit, candidate.rubble);

        return true;
    }

    return false;
}

/* brings the material to the nearest complex with room for raw material, as TaskRemoveRubble::DumpMaterials does */
bool TaskAutoBulldozer::Deliver() {
    if (blocked_turn == GameManager_TurnCounter) {
        return false;
    }

    struct Candidate {
        UnitInfo* building;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* const store = it->Get();

        if (store->team != m_team || store->hits <= 0 ||
            store->storage >= store->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) ||
            ResourceManager_GetUnit(store->GetUnitType()).GetCargoType() != Unit::CargoType::CARGO_TYPE_RAW ||
            !store->GetComplex()) {
            continue;
        }

        for (auto building = UnitsManager_StationaryUnits.Begin(), building_end = UnitsManager_StationaryUnits.End();
             building != building_end; ++building) {
            if ((*building).GetComplex() != store->GetComplex() || (*building).hits <= 0) {
                continue;
            }

            if (Task_IsAdjacent(building->Get(), &*unit)) {
                AILOG(log, "Auto bulldozer: transfer {} to the complex.", unit->storage);

                unit->transfer_cargo = std::min(static_cast<int32_t>(unit->storage),
                                                store->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) - store->storage);

                UnitsManager_SetNewOrder(&*unit, ORDER_REQUEST_COMMAND, ORDER_TRANSFER, ORDER_STATE_INIT,
                                         {.parent = store});

                return true;
            }

            if (std::none_of(candidates.begin(), candidates.end(),
                             [&building](const Candidate& known) { return known.building == building->Get(); })) {
                candidates.push_back({building->Get(), Access_GetApproximateDistance(building->Get(), &*unit)});
            }
        }
    }

    if (unit->speed > 0) {
        std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            return a.distance != b.distance ? a.distance < b.distance : a.building->GetId() < b.building->GetId();
        });

        std::unique_ptr<TransporterMap> map;

        for (const auto& candidate : candidates) {
            const UnitInfo* const building = candidate.building;
            const int32_t size = (building->flags & BUILDING) ? 2 : 1;
            bool found = false;
            Point best;
            int32_t best_distance{0};

            /* the squares around the building, the ones next to its corners too */
            for (int32_t x = building->grid_x - 1; x <= building->grid_x + size; ++x) {
                for (int32_t y = building->grid_y - 1; y <= building->grid_y + size; ++y) {
                    if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                        (x >= building->grid_x && x < building->grid_x + size && y >= building->grid_y &&
                         y < building->grid_y + size)) {
                        continue;
                    }

                    const Point square(x, y);
                    const int32_t distance = Access_GetSquaredDistance(&*unit, square);

                    if ((found && distance >= best_distance) ||
                        !Access_IsAccessible(BULLDOZR, m_team, x, y, AccessModifier_SameClassBlocks)) {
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

            if (found && OrderMove(best)) {
                AILOG(log, "Auto bulldozer: drive to the complex at [{},{}].", building->grid_x + 1,
                      building->grid_y + 1);

                return true;
            }
        }
    }

    if (unit->speed > 0) {
        /* no complex with room that it can reach: wait, and look again next turn */
        blocked_turn = GameManager_TurnCounter;
    }

    return false;
}

bool TaskAutoBulldozer::Execute(UnitInfo& unit_) {
    /* item 284: the log entries of this unit's decisions are kept for [WHY id] */
    AILOG_CAPTURE(unit_.GetId());

    if (unit.Get() != &unit_ || !unit->IsReadyForOrders(this) || !GameManager_IsActiveTurn(m_team)) {
        return false;
    }

    if (!unit->auto_bulldozer || !AutoBulldozers_IsOn() ||
        UnitsManager_TeamInfo[m_team].team_type != TEAM_TYPE_PLAYER) {
        Stop();

        return false;
    }

    /* on its way, or between two steps of the clearing or the transfer */
    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    /* a nearer bulldozer took over the debris it drove to (item 256): it decides again at once */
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

    const int32_t capacity = unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
    const Point position(unit->grid_x, unit->grid_y);

    /* standing on the debris it drove to */
    if (target) {
        if (position == stand_square && Access_GetRemovableRubble(m_team, position.x, position.y) == target &&
            (unit->storage == 0 || unit->storage + unit->GetDebrisMaterialAt(&*target, position) <= capacity)) {
            StartClearing(&*target);
            idle_turn = -1;

            return true;
        }

        /* it is gone, does not fit any more or the move ended elsewhere: decide again */
        ReleaseTarget();
    }

    /* the unit moves at the end of the turn (item 78): no new job and no drive before the player ends the turn */
    if (!AutoUnits_MayPickJob(&*unit)) {
        return false;
    }

    if (PickTarget() || (unit->storage > 0 && Deliver())) {
        idle_turn = -1;

        return true;
    }

    SetIdle();

    return false;
}

void TaskAutoBulldozer::RemoveSelf() {
    if (unit) {
        AutoBulldozer_Release(&*unit);
        unit->RemoveTasks();
    }

    unit = nullptr;
    target = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAutoBulldozer::RemoveUnit(UnitInfo& unit_) {
    if (unit.Get() == &unit_) {
        AutoBulldozer_Release(&unit_);

        unit = nullptr;
        target = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
