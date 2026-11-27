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

#include "researchcost.hpp"

#include <gtest/gtest.h>

#include <cmath>

namespace {

TEST(ResearchCostTest, LevelCostFollowsTheFormulaOfTheGame) {
    for (const int32_t factor : {1, 3, 10, 40}) {
        for (int32_t level = 0; level < 30; ++level) {
            const double base = (level / 10.0) + 1.0;
            const int32_t expected = static_cast<int32_t>((std::pow(base + 0.1, 7.5) * 256.0) / factor -
                                                          (std::pow(base, 7.5) * 256.0) / factor);

            EXPECT_EQ(ResearchCost_GetLevelCost(level, factor), expected);
        }
    }
}

TEST(ResearchCostTest, LevelCostGrowsWithTheLevelAndFallsWithTheFactor) {
    EXPECT_LT(ResearchCost_GetLevelCost(0, 4), ResearchCost_GetLevelCost(5, 4));
    EXPECT_LT(ResearchCost_GetLevelCost(5, 4), ResearchCost_GetLevelCost(20, 4));
    EXPECT_GT(ResearchCost_GetLevelCost(5, 2), ResearchCost_GetLevelCost(5, 8));
}

TEST(ResearchCostTest, NoCostForNumbersThatMakeNoSense) {
    EXPECT_EQ(ResearchCost_GetLevelCost(3, 0), 0);
    EXPECT_EQ(ResearchCost_GetLevelCost(3, -5), 0);
    EXPECT_EQ(ResearchCost_GetLevelCost(-1, 5), 0);
}

TEST(ResearchCostTest, TurnsLeftOfALevelThatWasNotStartedIsItsWholeCost) {
    EXPECT_EQ(ResearchCost_GetTurnsLeft(4, 0, 3), ResearchCost_GetLevelCost(4, 3));
    EXPECT_EQ(ResearchCost_GetTurnsLeft(4, 7, 3), 7);
}

TEST(ResearchCostTest, TotalSpentIsTheFinishedLevelsAndTheProgressOfTheCurrentOne) {
    const int32_t factor = 3;

    EXPECT_EQ(ResearchCost_GetTotalSpent(0, 0, factor), 0);

    int64_t finished = 0;

    for (int32_t level = 0; level < 6; ++level) {
        finished += ResearchCost_GetLevelCost(level, factor);
    }

    /* level 6 not started */
    EXPECT_EQ(ResearchCost_GetTotalSpent(6, 0, factor), finished);

    /* level 6 with 5 turns left: its cost less 5 is spent */
    EXPECT_EQ(ResearchCost_GetTotalSpent(6, 5, factor), finished + ResearchCost_GetLevelCost(6, factor) - 5);

    /* a count over the cost gives no negative progress */
    EXPECT_EQ(ResearchCost_GetTotalSpent(6, 100000, factor), finished);
}

}  // namespace
