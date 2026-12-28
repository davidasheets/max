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

#ifndef SERIESCONT_HPP
#define SERIESCONT_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* "Cont" of a builder working on a series (item 241).
 *
 * The popup of an engineer building a line or a square (or a chain of lines, item 205) and of a constructor building
 * a series of sites (items 150, 205b) has the button "Cont". It starts the picking of more lines that follow the
 * builder's work, with the building and build rate of its series: the next line starts at the end of the last line
 * (the last site) the builder has to build. A click picks the end of a line; with Shift the line is kept and the next
 * one starts at its end, a click without Shift adds the picked lines to the builder's work and ends the picking. A click
 * again on the end of the last picked line takes that line out (item 242), a right click ends the picking with the
 * lines picked so far, and so does the end of the turn; Escape or Cont again cancels it. The builder's current work
 * goes on meanwhile.
 */

/* the builder of the player builds a series that can be continued */
[[nodiscard]] bool SeriesCont_IsButtonAvailable(const UnitInfo* unit);

/* the picking is under way for the unit */
[[nodiscard]] bool SeriesCont_IsPicking(const UnitInfo* unit);

/* the button: the picking starts, or ends when it is under way */
void SeriesCont_PopupClick(UnitInfo* unit);

/* the cursor on the square while picking: the line from the last end to the square can be picked or not */
[[nodiscard]] uint8_t SeriesCont_GetPickCursor(UnitInfo* unit, int32_t grid_x, int32_t grid_y);

/* a left click while picking, \p is_shift with Shift held */
void SeriesCont_PickClick(UnitInfo* unit, int32_t grid_x, int32_t grid_y, bool is_shift);

/* a right click while picking: the lines picked so far are added, the picking ends */
void SeriesCont_Finish(UnitInfo* unit);

/* the player with \p unit selected ends the turn: the lines picked so far are added, no picking goes on after that */
void SeriesCont_EndTurn(UnitInfo* unit);

/* a game begins or is loaded: no picking is under way */
void SeriesCont_Clear();

/* the picking ends without adding lines */
void SeriesCont_CancelPick(const UnitInfo* unit, bool show_message);

/* the frames to draw: the squares (1x1, engineer) or sites (2x2, constructor) of the lines picked so far and of the line
 * the mouse is on
 */
struct SeriesContFrame {
    int32_t x;
    int32_t y;
    int32_t size;
    bool is_picked;
    /* the number of the line among the picked ones, from 0; the line the mouse is on is the last */
    int32_t line{0};
};

[[nodiscard]] std::vector<SeriesContFrame> SeriesCont_GetFrames();

/* the squares of an engineer line from the square after \p origin to \p end, none when it is not along x or y */
[[nodiscard]] std::vector<Point> SeriesCont_GetLineSquares(Point origin, Point end);

#endif /* SERIESCONT_HPP */
