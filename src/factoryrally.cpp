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

#include "factoryrally.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <unordered_map>
#include <vector>

#include "access.hpp"
#include "ailog.hpp"
#include "cursor.hpp"
#include "factorystate.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "message_manager.hpp"
#include "rallypoints.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

/* a unit that left its factory and waits for the end of its activation, to be sent to the rally point */
struct FactoryRally_Pending {
    uint32_t unit_id;
    uint32_t factory_id;
    Point rally;
    int32_t turn;
};

/* the turns after which a unit that did not leave its factory (or got another order) is forgotten */
constexpr int32_t FactoryRally_PendingTurns{2};

std::vector<FactoryRally_Pending> FactoryRally_PendingUnits;

/* the factory whose rally point the player picks, empty if none */
std::optional<uint32_t> FactoryRally_PickingId;

/* the turn a factory tried to bring its unit out last: one try per turn, a factory with no free square next to it waits
 * for the next turn
 */
std::unordered_map<uint32_t, int32_t> FactoryRally_TryTurns;

bool FactoryRally_IsHuman(const UnitInfo* unit) {
    return unit->team < PLAYER_TEAM_MAX && UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER;
}

void FactoryRally_Say(const UnitInfo* unit, const char* text) {
    if (unit->team == GameManager_PlayerTeam) {
        MessageManager_DrawMessage(text, MESSAGE_BOX_NOTICE, MESSAGE_BOX_MODELESS);
    }
}

/* this computer's player can give orders now, with no dialog in the way */
bool FactoryRally_CanAct(uint16_t team) {
    return team < PLAYER_TEAM_MAX && team == GameManager_PlayerTeam && GameManager_GameState == GAME_STATE_8_IN_GAME &&
           GameManager_IsMainMenuEnabled && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER &&
           !UnitsManager_TeamInfo[team].finished_turn && GameManager_IsActiveTurn(team);
}

/* the finished unit waits inside the factory for the player to place it (UnitInfo::BuildOrder) */
UnitInfo* FactoryRally_GetReadyUnit(UnitInfo* factory) {
    if (factory->GetOrder() != ORDER_BUILD || factory->GetOrderState() != ORDER_STATE_UNIT_READY ||
        factory->GetTask() != nullptr) {
        return nullptr;
    }

    UnitInfo* const unit = factory->GetParent();

    if (unit == nullptr || unit->GetParent() != factory || unit->GetOrder() != ORDER_IDLE ||
        unit->GetOrderState() != ORDER_STATE_STORE || unit->hits <= 0) {
        return nullptr;
    }

    return unit;
}

/* lets the finished unit leave onto the free square next to the factory that is nearest to the rally point, the
 * order of the click on that square (the cursor CURSOR_ACTIVATE and CURSOR_UNIT_GO of the factory's unit)
 */
void FactoryRally_BringOut(UnitInfo* factory, UnitInfo* unit, Point rally) {
    const uint16_t team = factory->team;
    const ResourceID type = unit->GetUnitType();

    /* an aircraft without moves left cannot take off, see UnitsManager_ActivateUnit */
    if ((unit->flags & MOBILE_AIR_UNIT) && unit->speed <= 0) {
        return;
    }

    const auto exit = RallyPoints_FindExit(
        factory->grid_x, factory->grid_y, (factory->flags & BUILDING) ? 2 : 1, rally, [&](int32_t x, int32_t y) {
            return Access_IsAccessible(type, team, x, y, AccessModifier_SameClassBlocks) != 0;
        });

    if (!exit) {
        AILOG(log, "Rally: no free square next to factory {}, its unit waits.", factory->GetId());

        return;
    }

    factory->move_to_grid_x = exit->x;
    factory->move_to_grid_y = exit->y;

    factory->SetParent(unit);

    UnitsManager_SetNewOrder(factory, ORDER_ACTIVATE, ORDER_STATE_EXECUTING_ORDER);

    FactoryRally_PendingUnits.push_back({unit->GetId(), factory->GetId(), rally, GameManager_TurnCounter});
}

/* the unit stands next to its factory: it goes to the free square nearest to the rally point, a move order like the one
 * a click on the map gives (UnitsManager_SetNewOrder also sends it to the other players of a network game)
 */
void FactoryRally_SendToRally(UnitInfo* unit, const FactoryRally_Pending& pending) {
    const UnitInfo* const factory = Hash_UnitHash[pending.factory_id];
    const int32_t size = (factory != nullptr && (factory->flags & BUILDING)) ? 2 : 1;
    const int32_t factory_x2 = factory != nullptr ? 2 * factory->grid_x + size : 2 * unit->grid_x + 1;
    const int32_t factory_y2 = factory != nullptr ? 2 * factory->grid_y + size : 2 * unit->grid_y + 1;
    const ResourceID type = unit->GetUnitType();
    const uint16_t team = unit->team;
    const Point position(unit->grid_x, unit->grid_y);

    const auto target = RallyPoints_FindTarget(
        pending.rally, factory_x2, factory_y2,
        [&](int32_t x, int32_t y) {
            return (x == position.x && y == position.y) ||
                   Access_IsAccessible(type, team, x, y, AccessModifier_SameClassBlocks) != 0;
        },
        RallyPoints_GetClaims(pending.factory_id, GameManager_TurnCounter));

    if (!target) {
        AILOG(log, "Rally: no free square near the rally point of factory {}, unit {} stays.", pending.factory_id,
              unit->GetId());

        return;
    }

    RallyPoints_Claim(pending.factory_id, GameManager_TurnCounter, *target);

    if (*target == position) {
        return;
    }

    unit->move_to_grid_x = target->x;
    unit->move_to_grid_y = target->y;

    UnitsManager_SetNewOrder(unit, ORDER_MOVE, ORDER_STATE_INIT);

    if (GameManager_SelectedUnit.Get() == unit) {
        GameManager_UpdateInfoDisplay(unit);
    }
}

}  // namespace

bool FactoryRally_IsOn() { return ResourceManager_GetSettings()->GetNumericValue("factory_rally", 1) != 0; }

bool FactoryRally_IsLineOn() { return ResourceManager_GetSettings()->GetNumericValue("rally_line", 1) != 0; }

bool FactoryRally_IsButtonAvailable(const UnitInfo* unit) {
    return FactoryRally_IsOn() && FactoryState_IsFactoryType(unit->GetUnitType()) && FactoryRally_IsHuman(unit) &&
           unit->team == GameManager_PlayerTeam && unit->hits > 0;
}

std::optional<Point> FactoryRally_GetPoint(const UnitInfo* unit) {
    if (!FactoryState_IsFactoryType(unit->GetUnitType())) {
        return std::nullopt;
    }

    return RallyPoints_Get(unit->GetId());
}

bool FactoryRally_IsPicking(const UnitInfo* unit) {
    return unit != nullptr && FactoryRally_PickingId.has_value() && *FactoryRally_PickingId == unit->GetId();
}

void FactoryRally_CancelPick(const UnitInfo* unit, bool show_message) {
    if (!FactoryRally_IsPicking(unit)) {
        return;
    }

    FactoryRally_PickingId.reset();

    if (show_message) {
        FactoryRally_Say(unit, _(de8e));
    }

    if (GameManager_SelectedUnit.Get() == unit) {
        GameManager_UpdateInfoDisplay(GameManager_SelectedUnit.Get());
    }
}

void FactoryRally_PopupClick(UnitInfo* unit) {
    if (FactoryRally_IsPicking(unit)) {
        FactoryRally_CancelPick(unit, true);

    } else if (FactoryRally_GetPoint(unit)) {
        (void)RallyPoints_Remove(unit->GetId());

        FactoryRally_Say(unit, _(de8d));

        GameManager_UpdateInfoDisplay(unit);
        GameManager_UpdateDrawBounds();

    } else {
        unit->targeting_mode = 0;
        unit->enter_mode = 0;
        unit->area_mode = false;
        unit->cursor = CURSOR_HIDDEN;

        FactoryRally_PickingId = unit->GetId();

        FactoryRally_Say(unit, _(de8b));

        GameManager_UpdateInfoDisplay(unit);
    }
}

uint8_t FactoryRally_GetPickCursor(const UnitInfo* factory, int32_t grid_x, int32_t grid_y) {
    return grid_x >= 0 && grid_y >= 0 && grid_x < ResourceManager_MapSize.x && grid_y < ResourceManager_MapSize.y
               ? CURSOR_UNIT_GO
               : CURSOR_UNIT_NO_GO;
}

void FactoryRally_PickClick(UnitInfo* factory, int32_t grid_x, int32_t grid_y) {
    FactoryRally_PickingId.reset();

    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y ||
        !RallyPoints_Set(factory->team, factory->GetId(), Point(grid_x, grid_y))) {
        FactoryRally_Say(factory, _(de8e));

    } else {
        char text[100];

        SDL_snprintf(text, sizeof(text), _(de8c), grid_x + 1, grid_y + 1);

        FactoryRally_Say(factory, text);
    }

    GameManager_UpdateInfoDisplay(factory);
    GameManager_UpdateDrawBounds();
}

void FactoryRally_Clear() {
    RallyPoints_Clear();

    FactoryRally_PendingUnits.clear();
    FactoryRally_TryTurns.clear();
    FactoryRally_PickingId.reset();
}

std::string FactoryRally_SaveState() { return RallyPoints_SaveState(); }

void FactoryRally_LoadState(const std::string& text) {
    FactoryRally_Clear();

    RallyPoints_LoadState(text);
}

void FactoryRally_Tick() {
    if (RallyPoints_Count() == 0 && FactoryRally_PendingUnits.empty()) {
        return;
    }

    /* a destroyed or captured factory loses its rally point */
    (void)RallyPoints_Prune([](uint16_t factory_id, int32_t team) {
        const UnitInfo* const factory = Hash_UnitHash[factory_id];

        return factory != nullptr && factory->hits > 0 && factory->team == team &&
               FactoryState_IsFactoryType(factory->GetUnitType());
    });

    if (FactoryRally_PickingId.has_value() && !RallyPoints_Get(static_cast<uint16_t>(*FactoryRally_PickingId)) &&
        Hash_UnitHash[*FactoryRally_PickingId] == nullptr) {
        FactoryRally_PickingId.reset();
    }

    if (!FactoryRally_IsOn() || !FactoryRally_CanAct(GameManager_PlayerTeam)) {
        return;
    }

    const int32_t turn = GameManager_TurnCounter;

    /* the units that left a factory in an earlier tick */
    for (auto it = FactoryRally_PendingUnits.begin(); it != FactoryRally_PendingUnits.end();) {
        UnitInfo* const unit = Hash_UnitHash[it->unit_id];
        bool done = unit == nullptr || unit->hits <= 0 || unit->team != GameManager_PlayerTeam ||
                    turn - it->turn > FactoryRally_PendingTurns;

        if (!done && unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER &&
            unit->GetParent() == nullptr) {
            FactoryRally_SendToRally(unit, *it);

            done = true;
        }

        it = done ? FactoryRally_PendingUnits.erase(it) : it + 1;
    }

    /* the factories with a finished unit inside */
    for (const uint16_t factory_id : RallyPoints_GetFactories()) {
        UnitInfo* const factory = Hash_UnitHash[factory_id];

        if (factory == nullptr || factory->team != GameManager_PlayerTeam) {
            continue;
        }

        UnitInfo* const unit = FactoryRally_GetReadyUnit(factory);

        if (unit == nullptr) {
            continue;
        }

        const auto tried = FactoryRally_TryTurns.find(factory_id);

        if (tried != FactoryRally_TryTurns.end() && tried->second == turn) {
            continue;
        }

        FactoryRally_TryTurns[factory_id] = turn;

        if (const auto rally = RallyPoints_Get(factory_id)) {
            FactoryRally_BringOut(factory, unit, *rally);
        }
    }
}
