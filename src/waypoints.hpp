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

#ifndef WAYPOINTS_HPP
#define WAYPOINTS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* Shift-queued movement waypoints (item 176, switch "shift_waypoints" in Controls > Moves):
 * Holding Shift while clicking movement destinations appends sequential move destinations for a unit instead of
 * replacing the current move, draws the chained waypoint path on the map, and advances to the next waypoint as each
 * leg finishes.
 */

[[nodiscard]] bool Waypoints_IsOn();
/* squares outside the map are never waypoints, neither added nor loaded from a save */
void Waypoints_Add(const UnitInfo* unit, Point destination);
/* item 240: a destination already in the unit's series is taken out of it, any other is added; true if it was added */
bool Waypoints_Toggle(const UnitInfo* unit, Point destination);
void Waypoints_Clear(const UnitInfo* unit);
void Waypoints_ClearAll();
[[nodiscard]] bool Waypoints_Has(const UnitInfo* unit);
[[nodiscard]] std::vector<Point> Waypoints_Get(const UnitInfo* unit);

void Waypoints_Tick();

[[nodiscard]] std::string Waypoints_SaveState();
bool Waypoints_LoadState(const std::string& text);

#endif /* WAYPOINTS_HPP */
