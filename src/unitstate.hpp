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

#ifndef UNITSTATE_HPP
#define UNITSTATE_HPP

#include <string>

class UnitInfo;

/* The states a unit passes through on its way from one stable state to the next: a step between two squares, a path
 * on its way, an air unit landing or taking off, scaling into or out of a container, firing. A save or the end of a
 * turn waits for them.
 */

/// \return true for an air unit in the middle of loading, unloading, landing or taking off.
[[nodiscard]] bool UnitState_IsAirTransition(const UnitInfo& unit);

/// \return true while the unit is in a state that a save should not capture.
[[nodiscard]] bool UnitState_IsBusy(UnitInfo& unit);

/// \return true for a unit stored inside a container (transport, depot, hangar, dock, barracks, factory).
[[nodiscard]] bool UnitState_IsStored(const UnitInfo& unit);

/// \return A short text naming the unit, its team, square, order and state, for the log.
[[nodiscard]] std::string UnitState_Describe(const UnitInfo& unit);

#endif /* UNITSTATE_HPP */
