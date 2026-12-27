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

#include <gtest/gtest.h>

#include <set>
#include <utility>

namespace {

bool IsInRange(int32_t range, int32_t x, int32_t y) { return x * x + y * y <= range * range; }

/* the steps of the outline, one square long: the left or upper end of each */
using Steps = std::set<std::pair<int32_t, int32_t>>;

void GetSteps(int32_t range, Steps& horizontal, Steps& vertical) {
    for (const RangeOutlineLine& line : RangeOutline_GetLines(range)) {
        ASSERT_TRUE((line.start.x == line.end.x) != (line.start.y == line.end.y));
        ASSERT_LE(line.start.x, line.end.x);
        ASSERT_LE(line.start.y, line.end.y);

        for (int32_t x = line.start.x; x < line.end.x; ++x) {
            EXPECT_TRUE(horizontal.emplace(x, line.start.y).second) << "drawn twice";
        }

        for (int32_t y = line.start.y; y < line.end.y; ++y) {
            EXPECT_TRUE(vertical.emplace(line.start.x, y).second) << "drawn twice";
        }
    }
}

}  // namespace

TEST(RangeOutline, NoRangeHasNoOutline) {
    EXPECT_TRUE(RangeOutline_GetLines(0).empty());
    EXPECT_TRUE(RangeOutline_GetLines(-1).empty());
}

TEST(RangeOutline, RangeOneIsACross) {
    Steps horizontal;
    Steps vertical;

    GetSteps(1, horizontal, vertical);

    EXPECT_EQ(horizontal, (Steps{{0, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {0, 2}}));
    EXPECT_EQ(vertical, (Steps{{0, -1}, {1, -1}, {-1, 0}, {2, 0}, {0, 1}, {1, 1}}));
}

/* a line runs between two squares exactly when one of them is in range and the other is not */
TEST(RangeOutline, SeparatesTheSquaresInRangeFromTheOthers) {
    for (int32_t range = 1; range <= 30; ++range) {
        Steps horizontal;
        Steps vertical;

        GetSteps(range, horizontal, vertical);

        for (int32_t y = -range - 2; y <= range + 2; ++y) {
            for (int32_t x = -range - 2; x <= range + 2; ++x) {
                EXPECT_EQ(horizontal.count({x, y}) > 0, IsInRange(range, x, y) != IsInRange(range, x, y - 1))
                    << "range " << range << " at " << x << ", " << y;
                EXPECT_EQ(vertical.count({x, y}) > 0, IsInRange(range, x, y) != IsInRange(range, x - 1, y))
                    << "range " << range << " at " << x << ", " << y;
            }
        }
    }
}

TEST(RangeOutline, ReachOfARow) {
    EXPECT_EQ(RangeOutline_GetReach(5, 0), 5);
    EXPECT_EQ(RangeOutline_GetReach(5, 3), 4);
    EXPECT_EQ(RangeOutline_GetReach(5, -5), 0);
    EXPECT_EQ(RangeOutline_GetReach(5, 6), -1);
}
