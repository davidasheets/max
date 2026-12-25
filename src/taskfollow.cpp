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

#include "taskfollow.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "ailog.hpp"
#include "autounits.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "message_manager.hpp"
#include "path.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task_manager.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "ticktimer.hpp"
#include "transportermap.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "unitpath.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a re-check of a follower that stands where it should be is no sooner than this many milliseconds */
constexpr uint64_t Follow_IdleDelay{500};

/* a followed unit is looked for at most this many links deep, a longer chain cannot be real */
constexpr int32_t Follow_MaxChain{64};

UnitInfo* Follow_FindUnit(uint16_t id) {
    if (id == Follow_NoTarget) {
        return nullptr;
    }

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        if ((*it).GetId() == id) {
            return it->Get();
        }
    }

    for (auto it = UnitsManager_MobileAirUnits.Begin(), it_end = UnitsManager_MobileAirUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetId() == id) {
            return it->Get();
        }
    }

    return nullptr;
}

/* in a transport, a factory, a depot, a hangar or a dock */
bool Follow_IsStored(const UnitInfo* unit) {
    return unit->GetOrder() == ORDER_IDLE && (unit->GetOrderState() == ORDER_STATE_STORE || unit->GetParent());
}

bool Follow_IsMobile(const UnitInfo* unit) {
    return (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) != 0;
}

/* the units of the player: followers of the computer players do not exist */
bool Follow_IsHuman(const UnitInfo* unit) { return UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER; }

void Follow_Say(const UnitInfo* unit, const char* text) {
    if (unit->team == GameManager_PlayerTeam) {
        MessageManager_DrawMessage(text, MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }
}

}  // namespace

bool Follow_IsOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("follow_button", 1) != 0;
}

bool Follow_IsLineOn() {
    return !Remote_IsNetworkGame && ResourceManager_GetSettings()->GetNumericValue("follow_line", 1) != 0;
}

bool Follow_IsButtonAvailable(const UnitInfo* unit) {
    return Follow_IsOn() && Follow_IsHuman(unit) && Follow_IsMobile(unit) && unit->hits > 0 &&
           unit->GetOrder() != ORDER_BUILD && unit->GetOrder() != ORDER_CLEAR && !Follow_IsStored(unit);
}

UnitInfo* Follow_GetTarget(const UnitInfo* unit) { return Follow_FindUnit(unit->follow_target_id); }

bool Follow_IsValidTarget(const UnitInfo* follower, const UnitInfo* target) {
    return target && target != follower && target->team == follower->team && Follow_IsMobile(target) &&
           target->hits > 0 && !Follow_IsStored(target);
}

bool Follow_WouldLoop(const UnitInfo* follower, const UnitInfo* target) {
    const UnitInfo* current = target;

    for (int32_t depth = 0; current && depth < Follow_MaxChain; ++depth) {
        if (current == follower) {
            return true;
        }

        current = Follow_GetTarget(current);
    }

    return current != nullptr;
}

void Follow_Stop(UnitInfo* unit, const char* reason) {
    if (!unit || (unit->follow_target_id == Follow_NoTarget && !unit->follow_pick)) {
        return;
    }

    const bool was_following = unit->follow_target_id != Follow_NoTarget;
    char name[100];

    unit->GetName(name, sizeof(name));

    AILOG(log, "Follow: {} stops following{}{}.", name, reason ? ": " : "", reason ? reason : "");

    unit->follow_target_id = Follow_NoTarget;
    unit->follow_dx = 0;
    unit->follow_dy = 0;
    unit->follow_pick = false;

    if (was_following) {
        unit->RemoveTasks();

        if (reason) {
            char message[300];

            SDL_snprintf(message, sizeof(message), _(ddeb), name, reason);
            Follow_Say(unit, message);
        }

        if (GameManager_SelectedUnit == unit) {
            GameManager_UpdateInfoDisplay(unit);
            GameManager_UpdateDrawBounds();
        }
    }
}

void Follow_UpdateTask(UnitInfo* unit) {
    if (!unit) {
        return;
    }

    if (unit->follow_target_id != Follow_NoTarget && Follow_IsHuman(unit) && !Remote_IsNetworkGame) {
        if (!unit->GetTask()) {
            SmartPointer<Task> task(new (std::nothrow) TaskFollow(unit));

            if (task) {
                TaskManager.AppendTask(*task);
            }
        }

    } else {
        Follow_Stop(unit);
    }
}

void Follow_Clear() {
    for (auto units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            (*it).follow_target_id = Follow_NoTarget;
            (*it).follow_dx = 0;
            (*it).follow_dy = 0;
            (*it).follow_pick = false;
        }
    }
}

std::string Follow_SaveState() {
    json data = json::array();

    for (auto units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).follow_target_id != Follow_NoTarget && (*it).hits > 0) {
                json entry = json::object();

                entry["unit"] = (*it).GetId();
                entry["target"] = (*it).follow_target_id;
                entry["dx"] = (*it).follow_dx;
                entry["dy"] = (*it).follow_dy;

                data.push_back(entry);
            }
        }
    }

    return data.dump();
}

bool Follow_LoadState(const std::string& text) {
    Follow_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_array()) {
            return false;
        }

        for (const auto& entry : data) {
            if (!entry.is_object() || !entry.value("unit", json()).is_number_integer() ||
                !entry.value("target", json()).is_number_integer()) {
                continue;
            }

            UnitInfo* const unit = Follow_FindUnit(static_cast<uint16_t>(entry["unit"].get<int32_t>()));
            const UnitInfo* const target = Follow_FindUnit(static_cast<uint16_t>(entry["target"].get<int32_t>()));

            /* the task comes with the first turn processing of the unit, see UnitsManager_PerformFollow */
            if (unit && unit->hits > 0 && Follow_IsHuman(unit) && Follow_IsValidTarget(unit, target) &&
                !Follow_WouldLoop(unit, target)) {
                unit->follow_target_id = target->GetId();
                unit->follow_dx = static_cast<int16_t>(
                    std::clamp<int32_t>(entry.value("dx", 0), -Follow_MaxOffset, Follow_MaxOffset));
                unit->follow_dy = static_cast<int16_t>(
                    std::clamp<int32_t>(entry.value("dy", 0), -Follow_MaxOffset, Follow_MaxOffset));
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Followers of the save file are damaged (%s).", e.what());

        return false;
    }

    return true;
}

void Follow_CancelPick(UnitInfo* unit, bool show_message) {
    if (unit && unit->follow_pick) {
        unit->follow_pick = false;

        if (show_message) {
            Follow_Say(unit, _(ddf1));
        }

        if (GameManager_SelectedUnit == unit) {
            GameManager_UpdateInfoDisplay(unit);
        }
    }
}

namespace {

/* where the follower stands seen from the target (follower square - target square; the follower keeps to target square
 * + offset), shortened along the same direction to at most Follow_MaxOffset squares
 */
Point Follow_GetOffset(const UnitInfo* follower, const UnitInfo* target) {
    int32_t dx = follower->grid_x - target->grid_x;
    int32_t dy = follower->grid_y - target->grid_y;
    const int32_t longest = std::max(std::abs(dx), std::abs(dy));

    if (longest > Follow_MaxOffset) {
        dx = static_cast<int32_t>(std::lround(static_cast<double>(dx) * Follow_MaxOffset / longest));
        dy = static_cast<int32_t>(std::lround(static_cast<double>(dy) * Follow_MaxOffset / longest));
    }

    return Point(dx, dy);
}

void Follow_Start(UnitInfo* follower, UnitInfo* target) {
    const Point offset = Follow_GetOffset(follower, target);
    char name[100];
    char target_name[100];
    char message[300];

    follower->GetName(name, sizeof(name));
    target->GetName(target_name, sizeof(target_name));

    AILOG(log, "Follow: {} follows {} with offset [{},{}].", name, target_name, offset.x, offset.y);

    /* any order ends the Auto modes, and a move that was left unfinished */
    follower->auto_survey = false;
    AutoBulldozer_Stop(follower);
    AutoRepair_Stop(follower);
    AutoSupply_Stop(follower);
    AutoScout_Stop(follower);
    follower->RemoveTasks();
    follower->area_mode = false;
    follower->path = nullptr;

    if (follower->GetOrder() == ORDER_SENTRY) {
        UnitsManager_SetNewOrder(follower, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    }

    follower->follow_pick = false;
    follower->follow_target_id = target->GetId();
    follower->follow_dx = static_cast<int16_t>(offset.x);
    follower->follow_dy = static_cast<int16_t>(offset.y);

    Follow_UpdateTask(follower);

    SDL_snprintf(message, sizeof(message), _(dde8), target_name);
    Follow_Say(follower, message);

    GameManager_UpdateInfoDisplay(follower);
    GameManager_UpdateDrawBounds();
}

/* the unit of the follower's team on the square that could be picked, nullptr if there is none */
UnitInfo* Follow_GetPickAt(UnitInfo* follower, int32_t grid_x, int32_t grid_y) {
    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return nullptr;
    }

    UnitInfo* const unit = Access_GetTeamUnit(grid_x, grid_y, follower->team, SELECTABLE);

    return unit && Follow_IsValidTarget(follower, unit) ? unit : nullptr;
}

}  // namespace

bool Follow_StartFollowing(UnitInfo* follower, UnitInfo* target) {
    if (!Follow_IsButtonAvailable(follower) || !Follow_IsValidTarget(follower, target) ||
        Follow_WouldLoop(follower, target)) {
        return false;
    }

    Follow_Start(follower, target);

    return true;
}

void Follow_PopupClick(UnitInfo* unit) {
    if (unit->follow_target_id != Follow_NoTarget) {
        /* the button is pressed while the unit follows: it stops */
        char name[100];
        char message[200];

        unit->GetName(name, sizeof(name));
        SDL_snprintf(message, sizeof(message), _(ddea), name);

        Follow_Stop(unit);
        Follow_Say(unit, message);

        GameManager_UpdateInfoDisplay(unit);

    } else if (unit->follow_pick) {
        Follow_CancelPick(unit, true);

    } else {
        unit->targeting_mode = 0;
        unit->enter_mode = 0;
        unit->area_mode = false;
        unit->cursor = CURSOR_HIDDEN;
        unit->follow_pick = true;

        Follow_Say(unit, _(dde9));

        GameManager_UpdateInfoDisplay(unit);
    }
}

uint8_t Follow_GetPickCursor(UnitInfo* follower, int32_t grid_x, int32_t grid_y) {
    const UnitInfo* const target = Follow_GetPickAt(follower, grid_x, grid_y);

    return target && !Follow_WouldLoop(follower, target) ? CURSOR_FRIEND : CURSOR_UNIT_NO_GO;
}

void Follow_PickClick(UnitInfo* follower, int32_t grid_x, int32_t grid_y) {
    UnitInfo* const target = Follow_GetPickAt(follower, grid_x, grid_y);

    follower->follow_pick = false;

    if (target && Follow_WouldLoop(follower, target)) {
        AILOG(log, "Follow: the unit on [{},{}] follows the follower already.", grid_x + 1, grid_y + 1);

        Follow_Say(follower, _(ddf0));
        GameManager_UpdateInfoDisplay(follower);

    } else if (target) {
        Follow_Start(follower, target);

    } else {
        Follow_Say(follower, _(ddf1));
        GameManager_UpdateInfoDisplay(follower);
    }
}

TaskFollow::TaskFollow(UnitInfo* unit_)
    : Task(unit_->team, nullptr, TASK_PRIORITY_AUTO_SURVEY),
      unit(unit_),
      last_move_from(-1, -1),
      last_move_to(-1, -1),
      last_move_leader(-1, -1),
      last_move_turn(-1),
      unreachable_turn(-1),
      unreachable_leader(-1, -1),
      idle_turn(-1),
      idle_tick(0),
      idle_leader(-1, -1) {}

TaskFollow::~TaskFollow() {}

std::string TaskFollow::WriteStatusLog() const { return "Follow"; }

uint8_t TaskFollow::GetType() const { return TaskType_TaskFollow; }

void TaskFollow::Init() { unit->AddTask(this); }

bool TaskFollow::IsUnreachable(Point square) {
    if (unreachable_turn != GameManager_TurnCounter) {
        unreachable.clear();
        unreachable_turn = GameManager_TurnCounter;
    }

    return std::find(unreachable.begin(), unreachable.end(), square) != unreachable.end();
}

/* Where the followed unit is going: the end of a move it is making or about to make (the followers then set out at the
 * same time, also in the moves at the end of the turn, item 204), otherwise the square it stands on. A move that waits
 * for the next turn or End Turn (ORDER_STATE_EXECUTING_ORDER) does not count until it goes on.
 */
static Point Follow_GetLeaderSquare(const UnitInfo* target) {
    if (target->GetOrder() == ORDER_MOVE && target->GetOrderState() != ORDER_STATE_EXECUTING_ORDER &&
        target->move_to_grid_x >= 0 && target->move_to_grid_y >= 0 &&
        target->move_to_grid_x < ResourceManager_MapSize.x && target->move_to_grid_y < ResourceManager_MapSize.y) {
        return Point(target->move_to_grid_x, target->move_to_grid_y);
    }

    return Point(target->grid_x, target->grid_y);
}

void TaskFollow::SetIdle() {
    const UnitInfo* const target = Follow_GetTarget(&*unit);

    idle_leader = target ? Follow_GetLeaderSquare(target) : Point(-1, -1);
    idle_turn = GameManager_TurnCounter;
    idle_tick = TickTimer_GetGameTime() + Follow_IdleDelay;
}

bool TaskFollow::OrderMove(Point destination, Point leader) {
    const Point position(unit->grid_x, unit->grid_y);

    if (last_move_turn == GameManager_TurnCounter && last_move_from == position && last_move_to == destination &&
        last_move_leader == leader) {
        /* the same move was ordered from this square before, with the followed unit where it is now, and led nowhere */
        return false;
    }

    last_move_turn = GameManager_TurnCounter;
    last_move_from = position;
    last_move_to = destination;
    last_move_leader = leader;

    unit->move_to_grid_x = destination.x;
    unit->move_to_grid_y = destination.y;

    UnitsManager_SetNewOrder(&*unit, ORDER_MOVE, ORDER_STATE_INIT);

    return true;
}

bool TaskFollow::Execute(UnitInfo& unit_) {
    if (unit.Get() != &unit_ || !GameManager_IsActiveTurn(m_team)) {
        return false;
    }

    /* the stop conditions, before every decision */
    const char* reason{nullptr};
    UnitInfo* const target = Follow_GetTarget(&*unit);
    bool stop{false};

    if (unit->follow_target_id == Follow_NoTarget || unit->team != m_team || !Follow_IsHuman(&*unit) ||
        Remote_IsNetworkGame) {
        stop = true;

    } else if (unit->GetOrder() == ORDER_BUILD || unit->GetOrder() == ORDER_CLEAR) {
        stop = true;
        reason = _(ddf5);

    } else if (Follow_IsStored(&*unit)) {
        stop = true;
        reason = _(ddef);

    } else if (!target || target->hits <= 0) {
        stop = true;
        reason = _(ddec);

    } else if (target->team != unit->team) {
        stop = true;
        reason = _(dded);

    } else if (Follow_IsStored(target)) {
        stop = true;
        reason = _(ddee);
    }

    if (stop) {
        Follow_Stop(&*unit, reason);

        return false;
    }

    if (!unit->IsReadyForOrders(this)) {
        return false;
    }

    /* a move that was cut short (its path was blocked, an enemy came into view) waits with its path in the order
     * ORDER_MOVE; the follower plans a new move as soon as the followed unit is on another square than the one the
     * move was planned for (item 138)
     */
    const Point leader_square = Follow_GetLeaderSquare(target);
    const bool is_move_cut_short{unit->GetOrder() == ORDER_MOVE &&
                                 unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER && unit->path != nullptr};

    if (is_move_cut_short) {
        if (leader_square == last_move_leader) {
            return false;
        }

    } else if (unit->GetOrder() != ORDER_AWAIT || unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        /* on its way, or between two steps of a move */
        return false;
    }

    if (!is_move_cut_short && idle_turn == GameManager_TurnCounter && TickTimer_GetGameTime() < idle_tick &&
        leader_square == idle_leader) {
        return false;
    }

    if (unit->speed <= 0) {
        /* it cannot drive now, the next turn gives the moves back */
        SetIdle();

        return false;
    }

    if (leader_square != unreachable_leader) {
        /* the followed unit moved: a square that was not reachable around it may be now */
        unreachable.clear();
        unreachable_leader = leader_square;
    }

    const Point position(unit->grid_x, unit->grid_y);
    const Point target_square = leader_square;
    const Point desired(std::clamp<int32_t>(target_square.x + unit->follow_dx, 0, ResourceManager_MapSize.x - 1),
                        std::clamp<int32_t>(target_square.y + unit->follow_dy, 0, ResourceManager_MapSize.y - 1));

    /* item 140: squares that would block the followed unit next turn (on its path, or right in front of it) are the
     * last choice
     */
    const auto blocks_leader = [target](Point square) {
        if (target->path != nullptr && target->path->IsInPath(square.x - target->grid_x, square.y - target->grid_y)) {
            return true;
        }

        const Point front(target->grid_x + DIRECTION_OFFSETS[target->angle & 0x07].x,
                          target->grid_y + DIRECTION_OFFSETS[target->angle & 0x07].y);

        return square == front && (target->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT)) != 0;
    };

    if (position == desired && !blocks_leader(position)) {
        SetIdle();

        return false;
    }

    /* the desired square first, then the squares around it in rings of 1 and 2, nearest to the desired square first,
     * then nearest to the unit
     */
    struct Candidate {
        Point square;
        bool blocks;
        int32_t ring;
        int32_t distance;
    };

    std::vector<Candidate> candidates;

    for (int32_t x = desired.x - 2; x <= desired.x + 2; ++x) {
        for (int32_t y = desired.y - 2; y <= desired.y + 2; ++y) {
            if (x < 0 || y < 0 || x >= ResourceManager_MapSize.x || y >= ResourceManager_MapSize.y ||
                Point(x, y) == target_square) {
                continue;
            }

            const Point square(x, y);

            candidates.push_back({square, blocks_leader(square),
                                  std::max(std::abs(x - desired.x), std::abs(y - desired.y)),
                                  Access_GetSquaredDistance(&*unit, square)});
        }
    }

    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.blocks != b.blocks ? b.blocks
               : a.ring != b.ring   ? a.ring < b.ring
               : a.distance != b.distance
                   ? a.distance < b.distance
                   : (a.square.x != b.square.x ? a.square.x < b.square.x : a.square.y < b.square.y);
    });

    std::unique_ptr<TransporterMap> map;

    for (const auto& candidate : candidates) {
        if (candidate.square == position) {
            /* as near to the desired square as the free squares allow */
            SetIdle();

            return false;
        }

        if (!Access_IsAccessible(unit->GetUnitType(), m_team, candidate.square.x, candidate.square.y,
                                 AccessModifier_SameClassBlocks) ||
            IsUnreachable(candidate.square)) {
            continue;
        }

        if (!map) {
            /* a follower escorts into enemy fire, so it does not avoid danger */
            map = std::make_unique<TransporterMap>(&*unit, 2, CAUTION_LEVEL_NONE);
        }

        if (!map->Search(candidate.square)) {
            unreachable.push_back(candidate.square);

            continue;
        }

        if (!OrderMove(candidate.square, leader_square)) {
            continue;
        }

        AILOG(log, "Follow: {} {} [{},{}] for the square [{},{}] (followed unit at [{},{}]).",
              ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(),
              candidate.ring == 0 ? "drives to" : "drives next to", candidate.square.x + 1, candidate.square.y + 1,
              desired.x + 1, desired.y + 1, target_square.x + 1, target_square.y + 1);

        return true;
    }

    AILOG(log, "Follow: {} finds no square near [{},{}] to drive to.",
          ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), desired.x + 1, desired.y + 1);

    SetIdle();

    return false;
}

void TaskFollow::RemoveSelf() {
    if (unit) {
        unit->RemoveTasks();
    }

    unit = nullptr;
    m_parent = nullptr;

    TaskManager.RemoveTask(*this);
}

void TaskFollow::RemoveUnit(UnitInfo& unit_) {
    if (unit.Get() == &unit_) {
        unit = nullptr;

        TaskManager.RemoveTask(*this);
    }
}
