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

#ifndef RANGEOUTLINE_HPP
#define RANGEOUTLINE_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

/* The outline of the squares in a weapon or scan range along the grid lines, in place of the circle (setting
 * "range_grid_lines"). The game counts a square as in range when dx * dx + dy * dy <= range * range, measured from
 * the square of the unit (for a large building its upper left one), so the outline shows exactly which squares are in
 * range.
 */

/* a horizontal or vertical line between two corners of squares, relative to the upper left corner of the square of the
 * unit
 */
struct RangeOutlineLine {
    Point start;
    Point end;
};

/* the number of squares in range on each side of the unit's column in the row \p row rows away, -1 for none */
[[nodiscard]] int32_t RangeOutline_GetReach(int32_t range, int32_t row);

/* the lines of the outline, start is never right of or below end */
[[nodiscard]] std::vector<RangeOutlineLine> RangeOutline_GetLines(int32_t range);

#endif /* RANGEOUTLINE_HPP */
