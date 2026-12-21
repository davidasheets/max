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

#include "aichokepoint.hpp"

#include <gtest/gtest.h>

TEST(AiChokepointTest, NarrowLandBridgeScoresHighest) {
    auto passable = [](int32_t x, int32_t y) {
        if (y == 10) {
            return x == 10;
        }
        return true;
    };
    EXPECT_EQ(AiChokepoint_ScoreCell(10, 10, 10, 20, 30, 30, passable), 3);
}

TEST(AiChokepointTest, MediumPassScoresPositive) {
    auto passable = [](int32_t x, int32_t y) {
        if (y == 10) {
            return x >= 9 && x <= 11;
        }
        return true;
    };
    // span = left(2) + right(2) - 1 = 3 -> clamp(4 - 3/2, 1, 3) = 3
    EXPECT_GE(AiChokepoint_ScoreCell(10, 10, 10, 20, 30, 30, passable), 2);
}

TEST(AiChokepointTest, OpenPlainAndSingleCoastScoreZero) {
    auto open_plain = [](int32_t, int32_t) { return true; };
    EXPECT_EQ(AiChokepoint_ScoreCell(10, 10, 10, 20, 30, 30, open_plain), 0);

    auto single_coast = [](int32_t x, int32_t) { return x >= 10; };
    EXPECT_EQ(AiChokepoint_ScoreCell(10, 10, 10, 20, 30, 30, single_coast), 0);
}

TEST(AiChokepointTest, DiagonalPassDetected) {
    auto diag = [](int32_t x, int32_t y) {
        if (x + y == 20) {
            return x == 10 && y == 10;
        }
        return true;
    };
    EXPECT_EQ(AiChokepoint_ScoreCell(10, 10, 20, 20, 30, 30, diag), 3);
}

TEST(AiChokepointTest, ForwardFacingDirectionCheck) {
    EXPECT_TRUE(AiChokepoint_IsForwardFacing(12, 10, 10, 10, 20, 10));
    EXPECT_FALSE(AiChokepoint_IsForwardFacing(8, 10, 10, 10, 20, 10));
    EXPECT_FALSE(AiChokepoint_IsForwardFacing(10, 14, 10, 10, 20, 10));
}

TEST(AiChokepointTest, RichSiteBonusAndClaimThreshold) {
    EXPECT_TRUE(AiChokepoint_IsRichClaimSite(12, 4, 0, true));
    EXPECT_TRUE(AiChokepoint_IsRichClaimSite(8, 10, 6, true));
    EXPECT_FALSE(AiChokepoint_IsRichClaimSite(8, 6, 4, true));
    EXPECT_FALSE(AiChokepoint_IsRichClaimSite(16, 10, 6, false));

    EXPECT_GT(AiChokepoint_RichSiteBonus(14, 4, 0, true), 0);
    EXPECT_GT(AiChokepoint_RichSiteBonus(8, 10, 6, true), 0);
    EXPECT_EQ(AiChokepoint_RichSiteBonus(8, 6, 4, true), 0);
    EXPECT_EQ(AiChokepoint_RichSiteBonus(16, 10, 6, false), 0);
}
