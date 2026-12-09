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
#include "settings.hpp"
#include "task_manager.hpp"
#include "taskmove.hpp"
#include "taskobtainunits.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "world.hpp"

TaskExplore::TaskExplore(uint16_t team_, Point point_)
    : TaskAbstractSearch(team_, nullptr, TASK_PRIORITY_EXPLORE, point_) {
    InitRequests();
}

void TaskExplore::InitRequests() {
    memset(obtain_requests, 0, sizeof(obtain_requests));

    obtain_requests[SCOUT] = 1;
    obtain_requests[AWAC] = Builder_IsBuildable(m_team, AWAC);
    obtain_requests[SUBMARNE] =
        Builder_IsBuildable(m_team, SUBMARNE) && AiDifficulty_GetLevel(m_team) >= OPPONENT_TYPE_AVERAGE;
    obtain_requests[COMMANDO] =
        Builder_IsBuildable(m_team, COMMANDO) && AiDifficulty_GetLevel(m_team) >= OPPONENT_TYPE_EXPERT;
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
void TaskExplore::BeginTurn() {
    if (rescouting && AiRescout_GetTurns(m_team) > 0) {
        AiRescout_Update(m_team);
        InitRequests();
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
        InitRequests();
    }

    TaskAbstractSearch::BeginTurn();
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
    auto info_map = AiPlayer_Teams[m_team].GetInfoMap();
    auto world = ResourceManager_GetActiveWorld();

    if (unit.GetUnitType() == FASTBOAT || unit.GetUnitType() == SUBMARNE) {
        if (world->GetSurfaceType(point.x, point.y) != SURFACE_TYPE_WATER) {
            return true;
        }

    } else if (world->GetSurfaceType(point.x, point.y) != SURFACE_TYPE_LAND) {
        return true;
    }

    /* item 232: while re-scouting a square is visited when the team saw it in the last rescout turns */
    if (rescouting && AiRescout_GetTurns(m_team) > 0) {
        return !AiRescout_IsStale(m_team, point);
    }

    return info_map && (info_map[point.x][point.y] & INFO_MAP_EXPLORED);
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

    if (obtain_requests[SUBMARNE]) {
        obtain_units_task->AddUnit(SUBMARNE);
    }

    if (obtain_requests[COMMANDO]) {
        obtain_units_task->AddUnit(COMMANDO);
    }

    TaskManager.AppendTask(*obtain_units_task);
}
