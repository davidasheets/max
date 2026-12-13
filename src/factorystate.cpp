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

#include "factorystate.hpp"

bool FactoryState_IsFactoryType(ResourceID unit_type) {
    return unit_type == SHIPYARD || unit_type == LIGHTPLT || unit_type == LANDPLT || unit_type == AIRPLT ||
           unit_type == TRAINHAL;
}

bool FactoryState_IsIdle(ResourceID unit_type, int32_t hits, UnitOrderType order, UnitOrderStateType order_state) {
    if (!FactoryState_IsFactoryType(unit_type) || hits <= 0) {
        return false;
    }

    switch (order) {
        case ORDER_AWAIT:
            /* the other states of a factory that awaits are in the middle of a change of its order */
            return order_state == ORDER_STATE_EXECUTING_ORDER || order_state == ORDER_STATE_READY_TO_EXECUTE_ORDER;

        case ORDER_HALT_BUILDING:
        case ORDER_HALT_BUILDING_2:
            return true;

        default:
            /* ORDER_IDLE / ORDER_STATE_BUILDING_READY is a newly finished factory whose constructor has not stepped
             * off the construction site yet (item 248, bug reports 046/047/050), not an active idle factory
             */
            return false;
    }
}
