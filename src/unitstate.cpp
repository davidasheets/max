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

#include "unitstate.hpp"

#include <format>

#include "paths_manager.hpp"
#include "resource_manager.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

bool UnitState_IsAirTransition(const UnitInfo& unit) {
    if (!(unit.flags & MOBILE_AIR_UNIT)) {
        return false;
    }

    const auto order = unit.GetOrder();

    /* each of these orders ends in another order (AWAIT, IDLE in a container, or the order before) */
    return order == ORDER_LOAD || order == ORDER_UNLOAD || order == ORDER_LAND || order == ORDER_TAKE_OFF;
}

bool UnitState_IsBusy(UnitInfo& unit) {
    const auto order = unit.GetOrder();
    const auto state = unit.GetOrderState();

    if (unit.IsInTransit() || UnitState_IsAirTransition(unit)) {
        return true;
    }

    if (order == ORDER_FIRE || order == ORDER_EXPLODE || order == ORDER_ACTIVATE ||
        order == ORDER_AWAIT_TAPE_POSITIONING || order == ORDER_AWAIT_DISABLE_UNIT || order == ORDER_AWAIT_STEAL_UNIT ||
        order == ORDER_AWAIT_SCALING || state == ORDER_STATE_DESTROY) {
        return true;
    }

    if ((order == ORDER_MOVE || order == ORDER_MOVE_TO_UNIT || order == ORDER_MOVE_TO_ATTACK) &&
        state != ORDER_STATE_EXECUTING_ORDER) {
        return true;
    }

    /* a path on its way is not part of a save */
    return ResourceManager_GetPathsManager().HasRequest(&unit);
}

bool UnitState_IsStored(const UnitInfo& unit) {
    return unit.GetOrder() == ORDER_IDLE &&
           (unit.GetOrderState() == ORDER_STATE_STORE || unit.GetOrderState() == ORDER_STATE_PREPARE_STORE) &&
           unit.GetParent() != nullptr;
}

std::string UnitState_Describe(const UnitInfo& unit) {
    return std::format("{} id {} (team {}, square {},{}, order {}, state {}, prior {}/{}{})",
                       ResourceManager_GetUnit(unit.GetUnitType()).GetSingularName().data(), unit.GetId(),
                       unit.team + 1, unit.grid_x + 1, unit.grid_y + 1, static_cast<int32_t>(unit.GetOrder()),
                       static_cast<int32_t>(unit.GetOrderState()), static_cast<int32_t>(unit.GetPriorOrder()),
                       static_cast<int32_t>(unit.GetPriorOrderState()), unit.IsInTransit() ? ", in transit" : "");
}
