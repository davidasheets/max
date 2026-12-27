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

#include "buildwait.hpp"

#include <SDL3/SDL.h>

#include <utility>

#include "buildmenu.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "message_manager.hpp"
#include "resource_manager.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "waypoints.hpp"

/* the message that the command waits comes after this many ticks, the last step of a move needs none */
static constexpr int32_t BuildWait_NoticeTicks{12};

struct BuildWaitState {
    std::function<void(UnitInfo*)> command;
    BuildWaitCommand kind;
    uint32_t unit_id;
    int32_t turn;
    int32_t ticks;
    int32_t rest_ticks;
    /* where the player sent the builder, and whether its way there was found yet */
    Point destination;
    bool has_way;
};

static BuildWaitState BuildWait_State;

static Point BuildWait_GetDestination(const UnitInfo* unit) {
    return Point(unit->move_to_grid_x, unit->move_to_grid_y);
}

static bool BuildWait_IsAtRest(const UnitInfo* unit) {
    return (unit->GetOrder() == ORDER_AWAIT || unit->GetOrder() == ORDER_MOVE) &&
           unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER && !BuildMenu_IsBuilderMoving(unit);
}

bool BuildWait_Hold(UnitInfo* unit, BuildWaitCommand kind, std::function<void(UnitInfo*)> command) {
    BuildWait_Clear();

    if (!BuildMenu_IsBuilderMoving(unit)) {
        return false;
    }

    BuildWait_State = {std::move(command), kind, unit->GetId(), GameManager_TurnCounter, 0, 0,
                       BuildWait_GetDestination(unit), unit->path != nullptr};

    return true;
}

BuildWaitResult BuildWait_Update(bool is_tick) {
    BuildWaitState& wait = BuildWait_State;

    if (!wait.command) {
        return BUILD_WAIT_DROPPED;
    }

    const UnitInfo* const unit = Hash_UnitHash[wait.unit_id];

    if (!unit || unit->hits <= 0 || unit != GameManager_SelectedUnit.Get() || unit->team != GameManager_PlayerTeam ||
        unit->IsDisabled() || unit->GetOrder() == ORDER_IDLE || unit->GetOrder() == ORDER_EXPLODE ||
        GameManager_TurnCounter != wait.turn || GameManager_GameState != GAME_STATE_8_IN_GAME ||
        (GameManager_PlayMode == PLAY_MODE_TURN_BASED && GameManager_ActiveTurnTeam != GameManager_PlayerTeam)) {
        return BUILD_WAIT_DROPPED;
    }

    const bool is_at_rest = BuildWait_IsAtRest(unit);

    if (is_at_rest || !unit->HasMoveOrder()) {
        /* the end of a move brings back the square of the order before it */

    } else if (!wait.has_way || Waypoints_Has(unit)) {
        /* a way ends where the search finds that it can, and the next waypoint belongs to the same trip */
        wait.has_way = unit->path != nullptr;
        wait.destination = BuildWait_GetDestination(unit);

    } else if (wait.destination != BuildWait_GetDestination(unit)) {
        return BUILD_WAIT_DROPPED;
    }

    if (is_tick) {
        ++wait.ticks;
        wait.rest_ticks = is_at_rest ? wait.rest_ticks + 1 : 0;
    }

    if (wait.rest_ticks >= BUILD_WAIT_REST_TICKS && GameManager_IsMainMenuEnabled) {
        const bool is_there = Point(unit->grid_x, unit->grid_y) == wait.destination;

        return wait.kind == BUILD_WAIT_BUILD && !is_there ? BUILD_WAIT_STOPPED_SHORT : BUILD_WAIT_RUNS;
    }

    return wait.ticks >= BUILD_WAIT_MAX_TICKS ? BUILD_WAIT_TIMED_OUT : BUILD_WAIT_WAITS;
}

static void BuildWait_DrawMessage(const char* format, const UnitInfo* unit) {
    char text[300];

    SDL_snprintf(text, sizeof(text), format, ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

    MessageManager_DrawMessage(text, MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
}

void BuildWait_Process(bool is_tick) {
    if (!BuildWait_IsWaiting()) {
        return;
    }

    const BuildWaitResult result = BuildWait_Update(is_tick);
    UnitInfo* const unit = Hash_UnitHash[BuildWait_State.unit_id];

    if (result == BUILD_WAIT_WAITS) {
        if (is_tick && BuildWait_State.ticks == BuildWait_NoticeTicks) {
            BuildWait_DrawMessage(_(dfa1), unit);
        }

        return;
    }

    /* the command may open a menu and hold another command */
    const auto command = std::move(BuildWait_State.command);
    const bool has_notice = BuildWait_State.ticks >= BuildWait_NoticeTicks;

    BuildWait_Clear();

    if (has_notice) {
        MessageManager_ClearMessageBox();
    }

    switch (result) {
        case BUILD_WAIT_RUNS: {
            command(unit);
        } break;

        case BUILD_WAIT_STOPPED_SHORT: {
            BuildWait_DrawMessage(_(dfa2), unit);
        } break;

        case BUILD_WAIT_TIMED_OUT: {
            BuildWait_DrawMessage(_(dfa3), unit);
        } break;

        default: {
        } break;
    }
}

bool BuildWait_IsWaiting() { return static_cast<bool>(BuildWait_State.command); }

void BuildWait_Clear() { BuildWait_State = {}; }
