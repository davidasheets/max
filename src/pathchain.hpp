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

#ifndef PATHCHAIN_HPP
#define PATHCHAIN_HPP

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "point.hpp"
#include "resourcetable.hpp"

class UnitInfo;

/* Item 205: chained Path builds of engineers. While the player picks the end of a Path, Shift + click adds the line to
 * a list and the next line starts at its end; the click without Shift picks the last end. The engineer builds the first
 * line at once and the others one after the other: when a line is done it steps onto the square after the end of the
 * line, in the direction of the next end, and builds the next line from there. Any other order of the player ends the
 * chain. The rule "chained_paths" (Controls, Unit actions) switches it; not in network games.
 */

[[nodiscard]] bool PathChain_IsAvailable(const UnitInfo* unit);

/* \p first_end is the end of the line the engineer builds now, \p ends the ends of the lines after it */
void PathChain_Begin(UnitInfo* unit, ResourceID unit_type, int32_t build_rate, Point first_end,
                     const std::vector<Point>& ends);

[[nodiscard]] bool PathChain_IsActive(const UnitInfo* unit);
void PathChain_End(const UnitInfo* unit);

/* the lines still to build after the one under way, as pairs of start and end squares */
[[nodiscard]] std::vector<std::pair<Point, Point>> PathChain_GetRemainingLines(const UnitInfo* unit);

/* the first square of the line from the end \p from to \p to: one step from \p from towards \p to */
[[nodiscard]] Point PathChain_GetLineStart(Point from, Point to);

/* item 241: the end of the last line the engineer has to build (its chain's last end, or the end of the line it builds
 * now when it has no chain); none when it builds no line
 */
[[nodiscard]] std::optional<Point> PathChain_GetLastEnd(const UnitInfo* unit);

/* item 241: the lines that end at \p ends follow the engineer's work: added to its chain, or a chain is started with
 * the line it builds now as its first line (its building type and build rate)
 */
void PathChain_Append(UnitInfo* unit, const std::vector<Point>& ends);

void PathChain_Tick();

void PathChain_Clear();
[[nodiscard]] std::string PathChain_SaveState();
[[nodiscard]] bool PathChain_LoadState(const std::string& text);

#endif /* PATHCHAIN_HPP */
