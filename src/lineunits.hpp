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


#ifndef LINEUNITS_HPP
#define LINEUNITS_HPP

#include <cstdint>
#include <functional>
#include <vector>

#include "point.hpp"
#include "resourcetable.hpp"

class UnitInfo;

/* Item 244b: units in the way of a line, square or series of a builder of the player.
 *
 * Units (any team) standing on squares of a line do not keep the player from picking it. When the builder reaches a
 * square that a unit stands on, the preference "line_units_in_way" says what it does: 0 (the default) it skips that
 * square and goes on with the rest of the line, 1 it waits until the unit has left. With the preference
 * "line_move_own_units" (on by default) the player's own units that are only waiting there (idle or on sentry, auto
 * helpers between jobs; never a builder at work, a bulldozer clearing or an enemy unit) are first sent 1 or 2 squares
 * aside, clear of the rest of the line, and the builder waits for them.
 *
 * What an engineer waits for is not kept in the save: after a load it stands where it stopped.
 */

[[nodiscard]] bool LineUnits_IsSkipMode();
[[nodiscard]] bool LineUnits_IsMoveOwnOn();

/* a unit (land or sea, of any team) stands on the square */
[[nodiscard]] bool LineUnits_IsOccupied(int32_t grid_x, int32_t grid_y);

/* \p check with the units on \p squares (land and sea, any team) left out of the map: a square they block counts as
 * free
 */
[[nodiscard]] bool LineUnits_IgnoringUnits(const std::vector<Point>& squares, const std::function<bool()>& check);

/* sends the own units of \p builder's team that wait on \p squares 1 or 2 squares aside, onto squares that are not in
 * \p keep_clear; returns how many were sent
 */
int32_t LineUnits_MoveOwnUnitsAside(const UnitInfo* builder, const std::vector<Point>& squares,
                                    const std::vector<Point>& keep_clear);

/* An engineer building a line found a unit on its next square \p next: true when the line goes on later (it waits or
 * goes round the square), false when the line simply ends as before.
 */
bool LineUnits_OnEngineerBlocked(UnitInfo* unit, Point next);

/* the engineer waits to go on with its line */
[[nodiscard]] bool LineUnits_IsPending(const UnitInfo* unit);

void LineUnits_Tick();
void LineUnits_Clear();

#endif /* LINEUNITS_HPP */
