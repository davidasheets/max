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

#ifndef FACTORYSTATE_HPP
#define FACTORYSTATE_HPP

#include <cstdint>

#include "enums.hpp"
#include "resourcetable.hpp"

/* What the unit types and orders tell about the factories of a player (items 118 and 119): which buildings make
 * units, and whether such a building has nothing to do. Pure functions of the values, the game state is read by the
 * callers.
 */

/* the buildings that make units: the shipyard, the light and the land vehicle plant, the air plant and the training
 * hall (the buildings of the popup menu with the Build button)
 */
[[nodiscard]] bool FactoryState_IsFactoryType(ResourceID unit_type);

/* The factory (of that type, with those hits, order and order state) has nothing to build and can be given a build
 * order now: it waits for an order or was halted, or it is new and the builder that made it is still inside. A factory
 * that builds, that holds a finished unit, that is switched off or disabled, or that is destroyed is not idle.
 */
[[nodiscard]] bool FactoryState_IsIdle(ResourceID unit_type, int32_t hits, UnitOrderType order,
                                       UnitOrderStateType order_state);

#endif /* FACTORYSTATE_HPP */
