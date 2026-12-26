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

#include "builderpickup.hpp"

#include <SDL3/SDL.h>

#include "access.hpp"
#include "constructorblocks.hpp"
#include "repairupgrade.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

/* the squares of the building or 2x2 block, from its upper left square */
static Rect BuilderPickup_GetBuildingBounds(const UnitInfo* builder) {
    const UnitInfo* const building = builder->GetParent();
    const int32_t size = ((building->flags & BUILDING) || ConstructorBlocks_IsWaitingInBlock(builder)) ? 2 : 1;

    return {building->grid_x, building->grid_y, building->grid_x + size, building->grid_y + size};
}

bool BuilderPickup_IsWaiting(const UnitInfo* unit) {
    if (!unit || (unit->GetUnitType() != CONSTRCT && unit->GetUnitType() != ENGINEER) || unit->hits <= 0 ||
        unit->GetOrder() != ORDER_BUILD || unit->GetOrderState() != ORDER_STATE_UNIT_READY || unit->path) {
        return false;
    }

    if (ConstructorBlocks_IsWaitingInBlock(unit)) {
        return true;
    }

    const UnitInfo* const building = unit->GetParent();

    return building && building->GetOrder() == ORDER_IDLE && building->GetOrderState() == ORDER_STATE_BUILDING_READY;
}

UnitInfo* BuilderPickup_GetWaitingBuilder(int32_t grid_x, int32_t grid_y, uint16_t team) {
    if (!TransportBuilders_IsOn()) {
        return nullptr;
    }

    for (auto& unit : UnitsManager_MobileLandSeaUnits) {
        if (unit.team != team || !BuilderPickup_IsWaiting(&unit)) {
            continue;
        }

        if (unit.grid_x == grid_x && unit.grid_y == grid_y) {
            return &unit;
        }

        Rect bounds = BuilderPickup_GetBuildingBounds(&unit);
        Point position(grid_x, grid_y);

        if (Access_IsInsideBounds(&bounds, &position)) {
            return &unit;
        }
    }

    return nullptr;
}

bool BuilderPickup_IsBeingPickedUp(const UnitInfo* unit) {
    if (BuilderPickup_IsWaiting(unit)) {
        return true;
    }

    /* a unit that is loaded shrinks first, the order it had comes back afterwards */
    if (!unit || (unit->GetUnitType() != CONSTRCT && unit->GetUnitType() != ENGINEER) || unit->hits <= 0 ||
        unit->GetOrder() != ORDER_AWAIT_SCALING || unit->GetPriorOrder() != ORDER_BUILD ||
        unit->GetPriorOrderState() != ORDER_STATE_UNIT_READY || unit->path) {
        return false;
    }

    const UnitInfo* const building = unit->GetParent();

    return building &&
           ((building->GetOrder() == ORDER_IDLE && building->GetOrderState() == ORDER_STATE_BUILDING_READY) ||
            (unit->GetUnitType() == CONSTRCT && ConstructorBlocks_IsBlockUnitType(building->GetUnitType())));
}

bool BuilderPickup_IsNextToBuilding(const UnitInfo* builder, int32_t grid_x, int32_t grid_y) {
    if (!BuilderPickup_IsWaiting(builder)) {
        return false;
    }

    Rect bounds = BuilderPickup_GetBuildingBounds(builder);
    Point position(grid_x, grid_y);

    if (Access_IsInsideBounds(&bounds, &position)) {
        return false;
    }

    /* the bounds end one past the last square */
    return grid_x >= bounds.ulx - 1 && grid_x <= bounds.lrx && grid_y >= bounds.uly - 1 && grid_y <= bounds.lry;
}

void BuilderPickup_LeaveBuilding(UnitInfo* builder) {
    const SmartPointer<UnitInfo> building(builder->GetParent());

    builder->RefreshScreen();
    Access_DestroyUtilities(builder->grid_x, builder->grid_y, false, false, false, false);

    /* the shrink into the transport ends if it began, then the build */
    if (builder->GetOrder() == ORDER_AWAIT_SCALING) {
        builder->RestoreOrders();
    }

    if (builder->GetOrder() == ORDER_BUILD) {
        builder->RestoreOrders();
    }

    building->SetParent(builder);
    builder->SetParent(nullptr);

    builder->UpdateUnitDrawZones();
    builder->SetSpriteFrameForTerrain(builder->grid_x, builder->grid_y);

    SDL_Log("Builder pickup: unit %i leaves its %i at %i,%i into a transport.", builder->GetId(),
            building->GetUnitType(), builder->grid_x + 1, builder->grid_y + 1);
}
