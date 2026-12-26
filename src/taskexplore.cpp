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

#include "taskexplore.hpp"

#include "access.hpp"
#include "aidifficulty.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "airescout.hpp"
#include "builder.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "task_manager.hpp"
#include "taskmove.hpp"
#include "taskobtainunits.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "world.hpp"

/* Land units explore land, ships water and aircraft every surface.
 */
static uint32_t TaskExplore_GetSurfaces(uint32_t unit_flags) {
    uint32_t result = SURFACE_TYPE_NONE;

    if (unit_flags & MOBILE_AIR_UNIT) {
        result = SURFACE_TYPE_LAND | SURFACE_TYPE_WATER | SURFACE_TYPE_COAST;

    } else {
        if (unit_flags & MOBILE_LAND_UNIT) {
            result |= SURFACE_TYPE_LAND;
        }

        if (unit_flags & MOBILE_SEA_UNIT) {
            result |= SURFACE_TYPE_WATER;
        }
    }

    return result;
}

TaskExplore::TaskExplore(uint16_t team_, Point point_)
    : TaskAbstractSearch(team_, nullptr, TASK_PRIORITY_EXPLORE, point_), home(point_) {
    memset(explore_types, 0, sizeof(explore_types));

    explore_types[SCOUT] = true;
    explore_types[AWAC] = Builder_IsBuildable(m_team, AWAC);

    memcpy(obtain_requests, explore_types, sizeof(obtain_requests));
}

bool TaskExplore::HasShipyard() const {
    bool result = false;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End();
         it != it_end && !result; ++it) {
        result = (*it).team == m_team && (*it).GetUnitType() == SHIPYARD;
    }

    return result;
}

/* The task's unit types that explore one of the surfaces, with Fast Boats where the team has a Shipyard.
 */
void TaskExplore::RequestTypes(uint32_t surfaces) {
    memcpy(obtain_requests, explore_types, sizeof(obtain_requests));

    obtain_requests[FASTBOAT] = Builder_IsBuildable(m_team, FASTBOAT) && HasShipyard();

    for (int32_t unit_type = 0; unit_type < UNIT_END; ++unit_type) {
        if (obtain_requests[unit_type] &&
            !(TaskExplore_GetSurfaces(ResourceManager_GetUnit(static_cast<ResourceID>(unit_type)).GetFlags()) &
              surfaces)) {
            obtain_requests[unit_type] = false;
        }
    }
}

/* A search for an enemy team takes the task's unit types back at each turn start and heads for the newest lost contact.
 * Otherwise a kill zone edge not seen since its newest loss takes back the types that explore its surfaces, and the
 * task heads for the open edge nearest home. Without either a type stays dropped once it found nothing.
 */
void TaskExplore::BeginTurn() {
    AiPlayer& player = AiPlayer_Teams[m_team];
    Point recon_point;
    uint32_t recon_surfaces;

    if (player.IsSearching()) {
        RequestTypes(SURFACE_TYPE_LAND | SURFACE_TYPE_WATER | SURFACE_TYPE_COAST);

        point = player.GetSearchPoint(home);

    } else if (player.FindReconPoint(home, recon_point, recon_surfaces)) {
        RequestTypes(recon_surfaces);

        point = recon_point;

        AILOG(log, "Explore: kill zone edge at [{},{}].", point.x + 1, point.y + 1);

    } else {
        UpdateRescouting();

        point = home;
    }

    TaskAbstractSearch::BeginTurn();
}

TaskExplore::~TaskExplore() {}

bool TaskExplore::IsUnitUsable(UnitInfo& unit) {
    bool result;

    if (obtain_requests[unit.GetUnitType()]) {
        int32_t unit_count = 0;

        AILOG(log, "Can explore task use {}?", ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data());

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).GetUnitType() == unit.GetUnitType()) {
                ++unit_count;
            }
        }

        AILOG_LOG(log, "Task has {} {}", unit_count,
                  ResourceManager_GetUnit(unit.GetUnitType()).GetPluralName().data());

        if (unit.GetUnitType() == SCOUT || unit.GetUnitType() == FASTBOAT) {
            /* step 4: while watching, as many scouts as the task wants */
            result = unit_count < std::max(3, AiRescout_GetWatchUnitsWanted(m_team));

        } else {
            result = unit_count == 0;
        }

    } else {
        result = false;
    }

    return result;
}

/* step 4, keep: a watcher with a post stays */
bool TaskExplore::IsUnitTransferable(UnitInfo& unit) {
    if (AiRescout_IsWatching(m_team) && AiRescout_GetWatchConfig(m_team).keep && watch_posts.contains(unit.GetId())) {
        return false;
    }

    return Task::IsUnitTransferable(unit);
}

/* step 4: one explorer and the watchers of the known bases; one unit as in the original game otherwise */
int32_t TaskExplore::GetDesiredUnitCount() const { return AiRescout_GetWatchUnitsWanted(m_team); }

std::string TaskExplore::WriteStatusLog() const { return "Explore map."; }

uint8_t TaskExplore::GetType() const { return TaskType_TaskExplore; }

bool TaskExplore::Execute(UnitInfo& unit) {
    bool result;

    if (unit.IsReadyForOrders(this) && unit.speed) {
        AILOG(log, "Explore: Move Finished");

        /* item 232: what the team sees now counts as seen before the next destination is picked */
        AiRescout_Update(m_team);

        if (!Watch(unit)) {
            FindDestination(unit, unit.GetBaseValues()->GetAttribute(ATTRIB_SCAN));
        }

        result = true;

    } else {
        result = false;
    }

    return result;
}

/* item 232 step 4: a post out of known enemy reach from which the unit sees a base no other watcher covers */
bool TaskExplore::Watch(UnitInfo& unit) {
    const uint32_t id = unit.GetId();

    if (!AiRescout_IsWatching(m_team)) {
        watch_posts.erase(id);

        return false;
    }

    /* the unit was at its post when these orders came */
    const auto previous = watch_posts.find(id);
    const bool was_at_post =
        previous != watch_posts.end() && unit.grid_x == previous->second.x && unit.grid_y == previous->second.y;

    if (watch_blocked.contains(id)) {
        watch_posts.erase(id);

        return false;
    }

    if (Task_RetreatFromDanger(this, &unit, CAUTION_LEVEL_AVOID_ALL_DAMAGE)) {
        AILOG(log, "Explore: watcher retreats from danger.");

        AiRescout_Count(m_team, AIRESCOUT_WATCH_RETREATS);

        if (was_at_post) {
            AiRescout_Count(m_team, AIRESCOUT_WATCH_LEFT_POST);
        }

        watch_posts.erase(id);

        return true;
    }

    std::vector<AiRescoutWatcher> watchers;

    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        const auto post = watch_posts.find((*it).GetId());

        if ((*it).GetId() != id && post != watch_posts.end()) {
            watchers.push_back({post->second, (*it).GetBaseValues()->GetAttribute(ATTRIB_SCAN)});
        }
    }

    Point post;

    std::vector<Point> unreachable;

    for (const auto& entry : watch_unreachable) {
        if (entry.unit_type == unit.GetUnitType()) {
            unreachable.push_back(entry.post);
        }
    }

    if (!AiRescout_FindWatchPost(unit, watchers, unreachable, post)) {
        if (was_at_post) {
            AiRescout_Count(m_team, AIRESCOUT_WATCH_LEFT_POST);
        }

        watch_posts.erase(id);

        return false;
    }

    watch_posts[id] = post;

    if (unit.grid_x == post.x && unit.grid_y == post.y) {
        AILOG(log, "Explore: watching from [{},{}].", post.x + 1, post.y + 1);

        AiRescout_Count(m_team, AIRESCOUT_WATCH_STAYED);

        return true;
    }

    if (was_at_post) {
        AiRescout_Count(m_team, AIRESCOUT_WATCH_LEFT_POST);
    }

    AiRescout_Count(m_team, AIRESCOUT_WATCH_MOVES);

    AILOG(log, "Explore: moving to watch post [{},{}].", post.x + 1, post.y + 1);

    SmartPointer<Task> move_task = new (std::nothrow)
        TaskMove(&unit, this, 0, CAUTION_LEVEL_AVOID_ALL_DAMAGE, post, &WatchMoveFinishedCallback);

    TaskManager.AppendTask(*move_task);

    return true;
}

void TaskExplore::WatchMoveFinishedCallback(Task* task, UnitInfo* unit, char result) {
    TaskExplore* explore_task = dynamic_cast<TaskExplore*>(task);

    if (explore_task && unit && (result == TASKMOVE_RESULT_BLOCKED || result == TASKMOVE_RESULT_CANCELLED)) {
        AiRescout_Count(explore_task->GetTeam(), result == TASKMOVE_RESULT_BLOCKED ? AIRESCOUT_WATCH_BLOCKED
                                                                                   : AIRESCOUT_WATCH_CANCELLED);

        /* risky_path: once a turn, the same post again on a path that only avoids reaction fire */
        const auto post = explore_task->watch_posts.find(unit->GetId());

        if (result == TASKMOVE_RESULT_BLOCKED && post != explore_task->watch_posts.end() &&
            AiRescout_GetWatchConfig(explore_task->GetTeam()).risky_path &&
            !explore_task->watch_risky.contains(unit->GetId())) {
            explore_task->watch_risky.insert(unit->GetId());

            AiRescout_Count(explore_task->GetTeam(), AIRESCOUT_WATCH_RISKY);

            SmartPointer<Task> move_task = new (std::nothrow) TaskMove(
                unit, explore_task, 0, CAUTION_LEVEL_AVOID_REACTION_FIRE, post->second, &WatchMoveFinishedCallback);

            TaskManager.AppendTask(*move_task);

            return;
        }
        /* no path: the post is passed over for units of this type for a while */
        if (result == TASKMOVE_RESULT_BLOCKED && post != explore_task->watch_posts.end()) {
            explore_task->watch_unreachable.push_back(
                {unit->GetUnitType(), post->second, static_cast<int32_t>(GameManager_TurnCounter)});
        }

        explore_task->watch_posts.erase(unit->GetId());
        explore_task->watch_blocked.insert(unit->GetId());
    }
}

void TaskExplore::RemoveUnit(UnitInfo& unit) {
    /* a unit another task takes while it is alive (not one this task releases, not one destroyed) */
    if (!is_releasing && unit.hits > 0 && unit.GetOrder() != ORDER_EXPLODE) {
        AiRescout_CountExplore(m_team, AIRESCOUT_EXPLORE_TAKEN);
    }

    watch_posts.erase(unit.GetId());
    watch_blocked.erase(unit.GetId());
    watch_risky.erase(unit.GetId());

    TaskAbstractSearch::RemoveUnit(unit);
}

/* item 232: once it re-scouts, the task asks for its scouts again every turn, the squares it visits go stale */
void TaskExplore::UpdateRescouting() {
    if (rescouting && AiRescout_GetTurns(m_team) > 0) {
        AiRescout_Update(m_team);
        memcpy(obtain_requests, explore_types, sizeof(obtain_requests));
    }

    /* step 4: a blocked watcher tries again, the task keeps asking for its scouts */
    if (AiRescout_IsWatching(m_team)) {
        int32_t count = 0;

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            const auto post = watch_posts.find((*it).GetId());

            if (post != watch_posts.end() && (*it).grid_x == post->second.x && (*it).grid_y == post->second.y) {
                ++count;
            }
        }

        AiRescout_SetWatcherCount(m_team, count);
        watch_blocked.clear();
        watch_risky.clear();

        std::erase_if(watch_unreachable, [](const UnreachablePost& entry) {
            return static_cast<int32_t>(GameManager_TurnCounter) - entry.turn >= AIRESCOUT_UNREACHABLE_TURNS;
        });
        memcpy(obtain_requests, explore_types, sizeof(obtain_requests));
    }
}

void TaskExplore::OnUnitReleased(UnitInfo& unit) {
    /* item 232: nothing is left to explore, the unit stays and re-scouts from the next turn on */
    if (!rescouting && AiRescout_GetTurns(m_team) > 0) {
        AILOG(log, "Explore: nothing left to explore, re-scouting from now on.");

        rescouting = true;

        return;
    }

    /* step 4: the unit stays to watch the bases found later */
    if (AiRescout_IsWatching(m_team)) {
        return;
    }

    obtain_requests[unit.GetUnitType()] = false;

    AiRescout_CountExplore(m_team, AIRESCOUT_EXPLORE_RELEASED);

    is_releasing = true;
    TaskManager.ClearUnitTasksAndRemindAvailable(&unit);
    is_releasing = false;
}

void TaskExplore::AddUnit(UnitInfo& unit) {
    AiRescout_CountExplore(m_team, AIRESCOUT_EXPLORE_ADDED);

    TaskAbstractSearch::AddUnit(unit);
}

bool TaskExplore::IsVisited(UnitInfo& unit, Point point) {
    const uint32_t surfaces = TaskExplore_GetSurfaces(unit.flags);
    bool result;

    if (ResourceManager_GetActiveWorld()->GetSurfaceType(point.x, point.y) & surfaces) {
        result = AiPlayer_Teams[m_team].IsSearched(point, surfaces);

    } else {
        result = true;
    }

    /* item 232: while re-scouting a square is visited when the team saw it in the last rescout turns */
    if (rescouting && AiRescout_GetTurns(m_team) > 0) {
        return !AiRescout_IsStale(m_team, point);
    }

    return result;
}

void TaskExplore::ObtainUnit() {
    AiRescout_CountExplore(m_team, AIRESCOUT_EXPLORE_REQUESTS);

    /* step 4, single_requests: one unit at a time, a scout, or an AWAC once the task has a scout and no AWAC */
    if (AiRescout_IsWatching(m_team) && AiRescout_GetWatchConfig(m_team).single_requests) {
        int32_t scouts = 0;
        int32_t awacs = 0;

        for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
            if ((*it).GetUnitType() == SCOUT) {
                ++scouts;

            } else if ((*it).GetUnitType() == AWAC) {
                ++awacs;
            }
        }

        SmartPointer<TaskObtainUnits> single_task = new (std::nothrow) TaskObtainUnits(this, point);

        single_task->AddUnit(obtain_requests[AWAC] && scouts > 0 && awacs == 0 ? AWAC : SCOUT);

        TaskManager.AppendTask(*single_task);

        return;
    }

    SmartPointer<TaskObtainUnits> obtain_units_task = new (std::nothrow) TaskObtainUnits(this, point);

    if (obtain_requests[SCOUT]) {
        obtain_units_task->AddUnit(SCOUT);
    }

    if (obtain_requests[AWAC]) {
        obtain_units_task->AddUnit(AWAC);
    }

    if (obtain_requests[FASTBOAT]) {
        obtain_units_task->AddUnit(FASTBOAT);
    }

    TaskManager.AppendTask(*obtain_units_task);
}
