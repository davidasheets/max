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

#ifndef BUILDERSERIES_HPP
#define BUILDERSERIES_HPP

#include <cstdint>
#include <vector>

/* The pure parts of the series of buildings of a constructor (item 150) and of the auto transfer of the builders
 * (item 149); constructorseries.hpp and autotransfer.hpp have the parts that use the game.
 *
 * A site is a 2x2 area of squares, named by its upper left square. A series is the sites a constructor builds one
 * after the other: a line of adjacent sites, or the four sites of a 4x4 block that go round (first, the one next to it
 * along x, the diagonal one, the one next to the first along y), the constructor anywhere in the block. The first site
 * always holds the constructor's square.
 */
struct SeriesSite {
    int32_t x;
    int32_t y;

    [[nodiscard]] bool operator==(const SeriesSite& other) const { return x == other.x && y == other.y; }
};

/* the longest line of sites that can be picked */
constexpr int32_t BUILDERSERIES_MAX_LINE{16};

/* The sites of a line that starts at the constructor's square (\p builder) and reaches the square the mouse is on. The
 * line runs along x or along y, whichever the mouse is farther away in, and the mouse has to be in the two rows (or
 * columns) of the sites; a mouse on the first site is a line of one. Empty when the mouse is beside the line. The
 * mouse square is the far edge of the last site: the first site covers the constructor's square on the side that
 * gives that, so moving the mouse by one square shifts the whole line by one (item 189).
 */
[[nodiscard]] std::vector<SeriesSite> BuilderSeries_GetLine(int32_t builder_x, int32_t builder_y, int32_t mouse_x,
                                                            int32_t mouse_y);

/* Item 205b: the sites of the next line of a chained series, which starts next to \p last, the last site of the line
 * before: along x or y, whichever the mouse is farther away from \p last in, in the rows (or columns) of \p last, up to
 * the site that holds the mouse square. Empty when the mouse is on \p last or beside the line (the mouse has to be
 * within one row or column of the two of \p last). Every site shares a whole side with the one before it, so the
 * constructor leaves each building onto the next site (BuilderSeries_GetExit).
 */
[[nodiscard]] std::vector<SeriesSite> BuilderSeries_GetChainLine(const SeriesSite& last, int32_t mouse_x,
                                                                 int32_t mouse_y);

/* The four sites of the 4x4 block that has the mouse square in a corner and the constructor's square anywhere in it, in
 * the order they are built (the site with the constructor first). A mouse in the constructor's row or column puts the
 * block on the side of the larger coordinates. Empty when the mouse is more than 3 squares away along x or y.
 */
[[nodiscard]] std::vector<SeriesSite> BuilderSeries_GetSquare(int32_t builder_x, int32_t builder_y, int32_t mouse_x,
                                                              int32_t mouse_y);

/* the square is on one of the sites */
[[nodiscard]] bool BuilderSeries_Covers(const std::vector<SeriesSite>& sites, int32_t grid_x, int32_t grid_y);

/* The square of the site \p next that the constructor on \p builder (a square of the site \p built, which is next to
 * \p next along x or along y) leaves onto: the one next to the finished building, in the constructor's row or column.
 */
[[nodiscard]] SeriesSite BuilderSeries_GetExit(const SeriesSite& built, const SeriesSite& next, int32_t builder_x,
                                               int32_t builder_y);

/* How much a builder takes from a complex for the next item: what the item costs and the builder lacks, no more than
 * the builder can hold and the complex has (all in units of material), never below 0.
 */
[[nodiscard]] int32_t AutoTransfer_GetAmount(int32_t cost, int32_t storage, int32_t capacity, int32_t available);

#endif /* BUILDERSERIES_HPP */
