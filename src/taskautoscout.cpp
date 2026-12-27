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
#include "taskautoscout.hpp"

#include <SDL3/SDL.h>

#include <format>
#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>

#include "ailog.hpp"
#include "autounits.hpp"
#include "game_manager.hpp"
#include "repairupgrade.hpp"
#include "task_manager.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a scout that has nothing to do is no sooner than this many milliseconds */
constexpr uint64_t AutoScout_IdleDelay{500};

/* the destinations are sampled on a grid of this many squares */
constexpr int32_t AutoScout_GridStep{4};

/* the last seen maps of the human teams, not saved */
std::map<uint16_t, ScoutMap> AutoScout_Maps;

struct AutoScout_Claim {
    uint16_t team;
    ScoutClaim claim;
};

/* the areas the scouts have claimed by the id of the scout, not saved: after a load the scouts claim again */
std::map<uint16_t, AutoScout_Claim> AutoScout_Claims;

UnitInfo* AutoScout_FindUnit(uint16_t id) {
    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id && AutoScout_IsScoutType((*it).GetUnitType())) {
            return it->Get();
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetId() == id && AutoScout_IsScoutType((*it).GetUnitType())) {
            return it->Get();
        }
    }

    return nullptr;
}

/* the map of the team, a new one when there is none or the map size changed */
ScoutMap& AutoScout_GetMap(uint16_t team) {
    auto it = AutoScout_Maps.find(team);

    if (it == AutoScout_Maps.end() || it->second.GetWidth() != ResourceManager_MapSize.x ||
        it->second.GetHeight() != ResourceManager_MapSize.y) {
        AutoScout_Maps.erase(team);
        it = AutoScout_Maps.emplace(team, ScoutMap(ResourceManager_MapSize.x, ResourceManager_MapSize.y)).first;
    }

    return it->second;
}

/* the claims of the other auto scouts of \p unit's team that are alive and still work, claims of scouts that are gone
 * or have stopped are dropped on the way
 */
std::vector<ScoutClaim> AutoScout_GetOtherClaims(const UnitInfo* unit) {
    std::vector<ScoutClaim> claims;

    for (auto it = AutoScout_Claims.begin(); it != AutoScout_Claims.end();) {
        const UnitInfo* const owner = AutoScout_FindUnit(it->first);

        if (!owner || owner->hits <= 0 || !owner->auto_scout || owner->team != it->second.team) {
            it = AutoScout_Claims.erase(it);

        } else {
            if (owner != unit && owner->team == unit->team) {
                claims.push_back(it->second.claim);
            }

            ++it;
        }
    }

    return claims;
}

}  // namespace

bool AutoScout_IsScoutType(ResourceID unit_type) {
    return unit_type == SCOUT || unit_type == AWAC || unit_type == FASTBOAT;
}

void AutoScout_Release(UnitInfo* unit) {
    if (unit) {
        AutoScout_Claims.erase(unit->GetId());
    }
}

void AutoScout_Stop(UnitInfo* unit) {
    if (unit) {
        unit->auto_scout = false;

        AutoScout_Release(unit);
        unit->RemoveTasks();
    }
}

void AutoScout_UpdateTask(UnitInfo* unit) {
    if (!unit) {
        return;
    }

    if (unit->auto_scout && AutoScouting_IsOn() && AutoScout_IsScoutType(unit->GetUnitType()) &&
        UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
        if (!unit->GetTask()) {
            SmartPointer<Task> task(new (std::nothrow) TaskAutoScout(unit));

            if (task) {
                TaskManager.AppendTask(*task);
            }
        }

    } else {
        AutoScout_Stop(unit);
    }
}

void AutoScout_UpdateSeen(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX - 1 || UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER ||
        !UnitsManager_TeamInfo[team].heat_map) {
        return;
    }

    ScoutMap& map = AutoScout_GetMap(team);
    const HeatMap& heat_map = *UnitsManager_TeamInfo[team].heat_map;

    for (int32_t y = 0; y < map.GetHeight(); ++y) {
        for (int32_t x = 0; x < map.GetWidth(); ++x) {
            if (heat_map.GetComplete(x, y) > 0) {
                map.MarkSeen(x, y, GameManager_TurnCounter);
            }
        }
    }
}

void AutoScout_UpdateAllSeen() {
    /* only teams that have a scout on Auto keep a map, others have none to update */
    for (auto& entry : AutoScout_Maps) {
        AutoScout_UpdateSeen(entry.first);
    }
}

void AutoScout_ListClaims(std::vector<AutoClaimInfo>& claims) {
    for (const auto& [owner_id, scout_claim] : AutoScout_Claims) {
        AutoClaimInfo claim;

        claim.unit_id = owner_id;
        claim.team = scout_claim.team;
        claim.kind = "scout";
        claim.square = scout_claim.claim.center;
        claim.radius = scout_claim.claim.radius;

        claims.push_back(claim);
    }
}

void AutoScout_Clear() {
    AutoScout_Maps.clear();
    AutoScout_Claims.clear();
}

std::string AutoScout_SaveState() {
    json data = json::object();
    json scouts = json::array();

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if (AutoScout_IsScoutType((*it).GetUnitType()) && (*it).hits > 0 && (*it).auto_scout) {
            scouts.push_back((*it).GetId());
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if (AutoScout_IsScoutType((*it).GetUnitType()) && (*it).hits > 0 && (*it).auto_scout) {
            scouts.push_back((*it).GetId());
        }
    }

    data["scouts"] = scouts;

    return data.dump();
}

bool AutoScout_LoadState(const std::string& text) {
    AutoScout_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const json ids = data.value("scouts", json::array());

        if (!ids.is_array()) {
            return false;
        }

        for (const auto& id : ids) {
            if (!id.is_number_integer()) {
                continue;
            }

            UnitInfo* const unit = AutoScout_FindUnit(static_cast<uint16_t>(id.get<int32_t>()));

            /* the task comes with the first turn processing of the unit, see UnitsManager_PerformAutoScout */
            if (unit && unit->hits > 0 && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
                unit->auto_scout = true;
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Auto scouts of the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

TaskAutoScout::TaskAutoScout(UnitInfo* unit_)
    : Task(unit_->team, nullptr, TASK_PRIORITY_AUTO_SURVEY),
      unit(unit_),
      last_move_from(-1, -1),
      last_move_to(-1, -1),
      last_move_turn(-1),
      idle_turn(-1),
      idle_tick(0) {}

TaskAutoScout::~TaskAutoScout() {}

std::string TaskAutoScout::WriteStatusLog() const { return "Auto Scout"; }

void TaskAutoScout::DebugDescribe(std::vector<std::string>& lines) {
    AutoUnits_TaskState state;

    state.idle_turn = idle_turn;
    state.idle_tick = idle_tick;
    state.last_move_from = last_move_from;
    state.last_move_to = last_move_to;
    state.last_move_turn = last_move_turn;

    AutoUnits_DescribeTaskState(&*unit, state, lines);

    /* the job line of a scout is its area, the claim line says it */
    if (!lines.empty() && lines.front() == "job: none") {
        lines.erase(lines.begin());
    }

    for (const ScoutClaim& claim : AutoScout_GetOtherClaims(&*unit)) {
        lines.push_back(std::format("  other scout area [{},{}] radius {}", claim.center.x + 1, claim.center.y + 1,
                                    claim.radius));
    }
}

AutoReasonState TaskAutoScout::GetReasonState() {
    AutoReasonState state;

    AutoReason_SetOrders(state, &*unit, nullptr);

    state.has_jobs = false;
    state.found_nothing = idle_turn == GameManager_TurnCounter;

    return state;
}

uint8_t TaskAutoScout::GetType() const { return TaskType_TaskAutoScout; }

void TaskAutoScout::Init() { unit->AddTask(this); }

void TaskAutoScout::ReleaseClaim() {
    if (unit) {
        AutoScout_Release(&*unit);
    }
}

void TaskAutoScout::Stop() {
    ReleaseClaim();

    if (unit) {
        unit->auto_scout = false;
        unit->RemoveTasks();
    }
}

void TaskAutoScout::SetIdle() {
    idle_turn = GameManager_TurnCounter;
    idle_tick = TickTimer_GetGameTime() + AutoScout_IdleDelay;
}

bool TaskAutoScout::OrderMove(Point destination) {
    const Point position(unit->grid_x, unit->grid_y);

    /* the destination is checked again before the unit sets out (item 58) */
    if (AutoUnits_IsSquareDangerous(&*unit, destination)) {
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

/* picks the destination with the most to see for the unit, claims it and orders the move; false if there is none */
bool TaskAutoScout::PickDestination() {
    AutoScout_UpdateSeen(m_team);

    const ScoutMap& map = AutoScout_GetMap(m_team);
    const int32_t radius = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);
    const Point position(unit->grid_x, unit->grid_y);
    ScoutArea area = map.GetFullArea();

    if (AutoUnits_HasArea(&*unit)) {
        area = {unit->area_x0, unit->area_y0, unit->area_x1, unit->area_y1};
    }

    const std::vector<ScoutClaim> claims = AutoScout_GetOtherClaims(&*unit);
    const std::vector<ScoutCandidate> candidates =
        map.RankCandidates(position, radius, GameManager_TurnCounter, AutoScout_GridStep, claims, area);

    TransporterMap transporter_map(&*unit, 2, AutoUnits_GetCautionLevel(m_team));

    /* a grid square that cannot be reached (water for a tank, a mountain) is tried again two squares aside */
    static constexpr Point offsets[] = {{0, 0}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}};

    for (const auto& candidate : candidates) {
        for (const Point offset : offsets) {
            const Point square(candidate.square.x + offset.x, candidate.square.y + offset.y);

            if (square.x < 0 || square.y < 0 || square.x >= ResourceManager_MapSize.x ||
                square.y >= ResourceManager_MapSize.y || square == position ||
                !AutoUnits_InArea(&*unit, square.x, square.y) || AutoUnits_IsSquareDangerous(&*unit, square) ||
                !transporter_map.Search(square)) {
                continue;
            }

            if (!OrderMove(square)) {
                continue;
            }

            AILOG(log, "Auto scout: drive to [{},{}] (gain {}, score {:.0f}).", square.x + 1, square.y + 1,
                  candidate.gain, candidate.score);

            AutoScout_Claims[unit->GetId()] = {m_team, {square, radius}};

            return true;
        }
    }

    return false;
}

bool TaskAutoScout::Execute(UnitInfo& unit_) {
    /* item 284: the log entries of this unit's decisions are kept for [WHY id] */
    AILOG_CAPTURE(unit_.GetId());

    if (unit.Get() != &unit_ || !unit->IsReadyForOrders(this) || !GameManager_IsActiveTurn(m_team)) {
        return false;
    }

    if (!unit->auto_scout || !AutoScouting_IsOn() || UnitsManager_TeamInfo[m_team].team_type != TEAM_TYPE_PLAYER) {
        Stop();

        return false;
    }

    /* on its way, or between two steps of an order */
    if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return false;
    }

    /* in the fire of a known enemy: out of it first, then it looks for a destination from where it stops, a scout
     * that spotted an enemy backs off and keeps watching
     */
    if (AutoUnits_LeaveDanger(&*unit)) {
        ReleaseClaim();
        idle_turn = -1;

        return true;
    }

    /* it waits for orders: it has arrived, or the move was cancelled */
    if (!AutoUnits_MayPickJob(&*unit)) {
        /* the unit moves at the end of the turn (item 78): it stays where it is until the player ends the turn */
        ReleaseClaim();

        return false;
    }

    if (idle_turn == GameManager_TurnCounter && TickTimer_GetGameTime() < idle_tick) {
        return false;
    }

    ReleaseClaim();

    if (unit->speed <= 0) {
        /* it cannot drive now, the next turn */
        return false;
    }

    if (PickDestination()) {
        idle_turn = -1;

        return true;
    }

    /* everything it can reach was seen this turn */
    SetIdle();

    return false;
}

void TaskAutoScout::RemoveSelf() {
    if (unit) {
        AutoScout_Release(&*unit);
        unit->RemoveTasks();
    }

    unit = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskAutoScout::RemoveUnit(UnitInfo& unit_) {
    if (unit.Get() == &unit_) {
        AutoScout_Release(&unit_);

        unit = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
