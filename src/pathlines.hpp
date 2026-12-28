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

#ifndef PATHLINES_HPP
#define PATHLINES_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

/* The paths of the units and the lines of the builders as they are drawn on the map (Paths button and hotkey, setting
 * "path_style"): this file only counts and measures, game_manager.cpp draws. Distances are map pixels, 64 per square.
 */

enum PathStyle : int32_t {
    /* a triangle on every square, as in the original game */
    PATH_STYLE_TRIANGLES,
    /* one straight line from the unit to where it goes */
    PATH_STYLE_STRAIGHT,
    /* straight lines that follow the squares of the path */
    PATH_STYLE_LINES,
    PATH_STYLE_COUNT
};

/* a place on the path of a unit: the middle of a square, or a place on the way of an aircraft */
struct PathMark {
    int32_t x;
    int32_t y;
    /* the direction to the next place, 0 is up, clockwise */
    int32_t angle;
    /* the movement of a turn ends here (green triangle, the others are blue) */
    bool is_turn_end;
    /* the shots the unit still has when it stands here, 0 for none */
    int32_t shots;
};

/* a place on the map in map pixels (the squares of a large map do not fit into a Point) */
struct PathPixel {
    int32_t x;
    int32_t y;

    [[nodiscard]] bool operator==(const PathPixel& other) const = default;
};

struct PathLeg {
    int32_t from_x;
    int32_t from_y;
    int32_t to_x;
    int32_t to_y;
    /* the leg ends with an arrow */
    bool has_arrow;

    [[nodiscard]] bool operator==(const PathLeg& other) const = default;
};

/* The lines of the path \p marks to \p end in the style \p style, none for triangles. \p start is where the unit is, used
 * when the path has no marks.
 */
[[nodiscard]] std::vector<PathLeg> PathLines_GetLegs(const std::vector<PathMark>& marks, PathPixel start,
                                                     PathPixel end, int32_t style);

/* the two ends of the strokes of an arrow head of \p size at the end of the leg, both the end itself for a leg without
 * length
 */
struct PathArrow {
    PathPixel left;
    PathPixel right;
};

[[nodiscard]] PathArrow PathLines_GetArrow(const PathLeg& leg, int32_t size);

/* The places in \p sites where a line of building sites ends: where the direction changes, and the last one. Two lines
 * that go on in the same direction count as one.
 */
[[nodiscard]] std::vector<Point> PathLines_GetLineEnds(const std::vector<Point>& sites);

#endif /* PATHLINES_HPP */
