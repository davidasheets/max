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

#include "pathlines.hpp"

#include <cmath>

std::vector<PathLeg> PathLines_GetLegs(const std::vector<PathMark>& marks, PathPixel start, PathPixel end,
                                       int32_t style) {
    std::vector<PathLeg> legs;

    if (style != PATH_STYLE_STRAIGHT && style != PATH_STYLE_LINES) {
        return legs;
    }

    int32_t last_angle = -1;

    const auto add = [&](int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t angle) {
        if (from_x == to_x && from_y == to_y) {
            return;
        }

        if (!legs.empty() && last_angle == angle) {
            legs.back().to_x = to_x;
            legs.back().to_y = to_y;

        } else {
            legs.push_back({from_x, from_y, to_x, to_y, false});
            last_angle = angle;
        }
    };

    if (marks.empty()) {
        /* an aircraft that is almost there */
        add(start.x, start.y, end.x, end.y, 0);

    } else {
        for (size_t i = 0; i < marks.size(); ++i) {
            const bool is_last = i + 1 == marks.size();

            add(marks[i].x, marks[i].y, is_last ? end.x : marks[i + 1].x, is_last ? end.y : marks[i + 1].y,
                marks[i].angle);
        }
    }

    if (legs.empty()) {
        return legs;
    }

    if (style == PATH_STYLE_STRAIGHT) {
        const PathLeg leg{legs.front().from_x, legs.front().from_y, legs.back().to_x, legs.back().to_y, true};

        legs.clear();

        if (leg.from_x != leg.to_x || leg.from_y != leg.to_y) {
            legs.push_back(leg);
        }

    } else {
        legs.back().has_arrow = true;
    }

    return legs;
}

PathArrow PathLines_GetArrow(const PathLeg& leg, int32_t size) {
    const PathPixel tip{leg.to_x, leg.to_y};
    const double dx = leg.to_x - leg.from_x;
    const double dy = leg.to_y - leg.from_y;
    const double length = std::hypot(dx, dy);

    if (length <= 0.0) {
        return {tip, tip};
    }

    /* the strokes go back by the size and out by half of it */
    const double back_x = dx / length * size;
    const double back_y = dy / length * size;

    const auto round = [](double value) { return static_cast<int32_t>(std::lround(value)); };

    return {{round(tip.x - back_x + back_y / 2), round(tip.y - back_y - back_x / 2)},
            {round(tip.x - back_x - back_y / 2), round(tip.y - back_y + back_x / 2)}};
}

std::vector<Point> PathLines_GetLineEnds(const std::vector<Point>& sites) {
    std::vector<Point> ends;

    const auto get_sign = [](int32_t value) { return (value > 0) - (value < 0); };

    for (size_t i = 2; i < sites.size(); ++i) {
        const Point& first = sites[i - 2];
        const Point& middle = sites[i - 1];
        const Point& last = sites[i];

        if (get_sign(middle.x - first.x) != get_sign(last.x - middle.x) ||
            get_sign(middle.y - first.y) != get_sign(last.y - middle.y)) {
            ends.push_back(middle);
        }
    }

    if (!sites.empty()) {
        ends.push_back(sites.back());
    }

    return ends;
}
