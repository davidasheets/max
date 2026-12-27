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

#include "rangeoutline.hpp"

#include <algorithm>

int32_t RangeOutline_GetReach(int32_t range, int32_t row) {
    int32_t reach{-1};

    while (range >= 0 && (reach + 1) * (reach + 1) + row * row <= range * range) {
        ++reach;
    }

    return reach;
}

std::vector<RangeOutlineLine> RangeOutline_GetLines(int32_t range) {
    std::vector<RangeOutlineLine> lines;

    if (range <= 0) {
        return lines;
    }

    int32_t previous{-1};
    int32_t first_row{-range};

    /* rows of the same reach share their side lines, the row after the last one closes the outline */
    for (int32_t row = -range; row <= range + 1; ++row) {
        const int32_t reach = RangeOutline_GetReach(range, row);

        if (reach == previous) {
            continue;
        }

        if (previous >= 0) {
            lines.push_back({Point(-previous, first_row), Point(-previous, row)});
            lines.push_back({Point(previous + 1, first_row), Point(previous + 1, row)});
        }

        const int32_t inner = std::min(previous, reach);
        const int32_t outer = std::max(previous, reach);

        if (inner < 0) {
            lines.push_back({Point(-outer, row), Point(outer + 1, row)});

        } else {
            lines.push_back({Point(-outer, row), Point(-inner, row)});
            lines.push_back({Point(inner + 1, row), Point(outer + 1, row)});
        }

        previous = reach;
        first_row = row;
    }

    return lines;
}
