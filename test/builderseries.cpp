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

#include "builderseries.hpp"

#include <gtest/gtest.h>

TEST(BuilderSeriesTest, LineEast) {
    const auto sites = BuilderSeries_GetLine(10, 10, 15, 10);

    ASSERT_EQ(sites.size(), 3u);
    EXPECT_EQ(sites[0], (SeriesSite{10, 10}));
    EXPECT_EQ(sites[1], (SeriesSite{12, 10}));
    EXPECT_EQ(sites[2], (SeriesSite{14, 10}));
}

TEST(BuilderSeriesTest, LineWestHasFirstSiteWestOfBuilder) {
    const auto sites = BuilderSeries_GetLine(10, 10, 5, 11);

    ASSERT_EQ(sites.size(), 3u);
    EXPECT_EQ(sites[0], (SeriesSite{9, 10}));
    EXPECT_EQ(sites[1], (SeriesSite{7, 10}));
    EXPECT_EQ(sites[2], (SeriesSite{5, 10}));
    EXPECT_TRUE(BuilderSeries_Covers(sites, 10 - 1, 10));
}

TEST(BuilderSeriesTest, LineNorthAndSouth) {
    const auto north = BuilderSeries_GetLine(10, 10, 9, 5);
    ASSERT_FALSE(north.empty());
    EXPECT_EQ(north[0], (SeriesSite{9, 9}));

    const auto south = BuilderSeries_GetLine(10, 10, 10, 13);
    ASSERT_EQ(south.size(), 2u);
    EXPECT_EQ(south[0], (SeriesSite{10, 10}));
    EXPECT_EQ(south[1], (SeriesSite{10, 12}));
}

TEST(BuilderSeriesTest, LineOfOneAndBesideTheLine) {
    EXPECT_EQ(BuilderSeries_GetLine(10, 10, 10, 10).size(), 1u);
    EXPECT_EQ(BuilderSeries_GetLine(10, 10, 11, 11).size(), 1u);
    /* the mouse is two rows off the line */
    EXPECT_TRUE(BuilderSeries_GetLine(10, 10, 20, 13).empty());
}

TEST(BuilderSeriesTest, LineEndsOnTheMouseSquare) {
    /* item 189: constructor on 133,18 building west; towards 131 the first site covers 133-134 */
    const auto west_odd = BuilderSeries_GetLine(133, 18, 131, 18);
    ASSERT_EQ(west_odd.size(), 2u);
    EXPECT_EQ(west_odd[0], (SeriesSite{133, 18}));
    EXPECT_EQ(west_odd[1], (SeriesSite{131, 18}));

    /* one square farther the line shifts: 132-133, 130-131 */
    const auto west_even = BuilderSeries_GetLine(133, 18, 130, 18);
    ASSERT_EQ(west_even.size(), 2u);
    EXPECT_EQ(west_even[0], (SeriesSite{132, 18}));
    EXPECT_EQ(west_even[1], (SeriesSite{130, 18}));

    /* east: the mouse square is the right edge of the last site */
    const auto east = BuilderSeries_GetLine(10, 10, 14, 10);
    ASSERT_EQ(east.size(), 3u);
    EXPECT_EQ(east[0], (SeriesSite{9, 10}));
    EXPECT_EQ(east[2], (SeriesSite{13, 10}));

    /* every line covers the constructor's square and the mouse square */
    for (int32_t mouse = 2; mouse <= 18; ++mouse) {
        const auto line = BuilderSeries_GetLine(10, 10, mouse, 10);

        EXPECT_TRUE(BuilderSeries_Covers(line, 10, 10)) << mouse;
        EXPECT_TRUE(BuilderSeries_Covers(line, mouse, 10)) << mouse;
    }
}

TEST(BuilderSeriesTest, LineIsLimited) {
    EXPECT_EQ(BuilderSeries_GetLine(10, 10, 100, 10).size(), static_cast<size_t>(BUILDERSERIES_MAX_LINE));
}

TEST(BuilderSeriesTest, SquareGoesRound) {
    const auto sites = BuilderSeries_GetSquare(10, 10, 13, 13);

    ASSERT_EQ(sites.size(), 4u);
    EXPECT_EQ(sites[0], (SeriesSite{10, 10}));
    EXPECT_EQ(sites[1], (SeriesSite{12, 10}));
    EXPECT_EQ(sites[2], (SeriesSite{12, 12}));
    EXPECT_EQ(sites[3], (SeriesSite{10, 12}));
    EXPECT_TRUE(BuilderSeries_Covers(sites, 13, 13));
    EXPECT_FALSE(BuilderSeries_Covers(sites, 14, 10));
}

TEST(BuilderSeriesTest, SquareNorthWest) {
    const auto sites = BuilderSeries_GetSquare(10, 10, 7, 7);

    ASSERT_EQ(sites.size(), 4u);
    EXPECT_EQ(sites[0], (SeriesSite{9, 9}));
    EXPECT_EQ(sites[1], (SeriesSite{7, 9}));
    EXPECT_EQ(sites[2], (SeriesSite{7, 7}));
    EXPECT_EQ(sites[3], (SeriesSite{9, 7}));
    EXPECT_TRUE(BuilderSeries_GetSquare(10, 10, 20, 10).empty());
}

TEST(BuilderSeriesTest, SquareWithTheConstructorInside) {
    /* the mouse at (12,12) is the lower right corner: the block 9..12 x 9..12, the constructor in its upper left
     * quarter but not in that quarter's corner
     */
    auto sites = BuilderSeries_GetSquare(10, 10, 12, 12);

    ASSERT_EQ(sites.size(), 4u);
    EXPECT_EQ(sites[0], (SeriesSite{9, 9}));
    EXPECT_EQ(sites[1], (SeriesSite{11, 9}));
    EXPECT_EQ(sites[2], (SeriesSite{11, 11}));
    EXPECT_EQ(sites[3], (SeriesSite{9, 11}));

    /* the mouse at (9,12): the block 9..12 along x, 9..12 along y, the constructor (11,10) in the upper right quarter
     */
    sites = BuilderSeries_GetSquare(11, 10, 9, 12);

    ASSERT_EQ(sites.size(), 4u);
    EXPECT_EQ(sites[0], (SeriesSite{11, 9}));
    EXPECT_EQ(sites[1], (SeriesSite{9, 9}));
    EXPECT_EQ(sites[2], (SeriesSite{9, 11}));
    EXPECT_EQ(sites[3], (SeriesSite{11, 11}));

    /* every block that holds the constructor can be picked with one of its corners, and every site is a 2x2 */
    for (int32_t mx = 7; mx <= 13; ++mx) {
        for (int32_t my = 7; my <= 13; ++my) {
            sites = BuilderSeries_GetSquare(10, 10, mx, my);

            ASSERT_EQ(sites.size(), 4u);
            EXPECT_TRUE(BuilderSeries_Covers(sites, 10, 10));
            EXPECT_TRUE(BuilderSeries_Covers(sites, mx, my));
            EXPECT_TRUE(10 >= sites[0].x && 10 <= sites[0].x + 1 && 10 >= sites[0].y && 10 <= sites[0].y + 1);
        }
    }
}

TEST(BuilderSeriesTest, ExitIsNextToTheBuilding) {
    /* built site (10,10), next site east (12,10), the constructor stood at (11,11) */
    EXPECT_EQ(BuilderSeries_GetExit({10, 10}, {12, 10}, 11, 11), (SeriesSite{12, 11}));
    /* next site west (8,10) */
    EXPECT_EQ(BuilderSeries_GetExit({10, 10}, {8, 10}, 10, 10), (SeriesSite{9, 10}));
    /* next site south (10,12) */
    EXPECT_EQ(BuilderSeries_GetExit({10, 10}, {10, 12}, 11, 11), (SeriesSite{11, 12}));
    /* next site north (10,8) */
    EXPECT_EQ(BuilderSeries_GetExit({10, 10}, {10, 8}, 10, 10), (SeriesSite{10, 9}));
}

TEST(AutoTransferTest, Amount) {
    EXPECT_EQ(AutoTransfer_GetAmount(30, 10, 40, 100), 20);
    /* capacity and the complex limit it */
    EXPECT_EQ(AutoTransfer_GetAmount(30, 10, 25, 100), 15);
    EXPECT_EQ(AutoTransfer_GetAmount(30, 10, 40, 7), 7);
    /* nothing is lacking, nothing is taken */
    EXPECT_EQ(AutoTransfer_GetAmount(30, 40, 40, 100), 0);
    EXPECT_EQ(AutoTransfer_GetAmount(30, 10, 40, 0), 0);
}

TEST(BuilderSeriesTest, ChainLineStartsNextToTheLastSite) {
    /* item 205b: the last site of the line before is 10-11, 20-21 */
    const SeriesSite last{10, 20};

    /* east: the mouse on 15 is in the second site 14-15 */
    const auto east = BuilderSeries_GetChainLine(last, 15, 21);
    ASSERT_EQ(east.size(), 2u);
    EXPECT_EQ(east[0], (SeriesSite{12, 20}));
    EXPECT_EQ(east[1], (SeriesSite{14, 20}));

    /* south, a turn of the chain: the mouse on 22 is in the first site 22-23 */
    const auto south = BuilderSeries_GetChainLine(last, 11, 22);
    ASSERT_EQ(south.size(), 1u);
    EXPECT_EQ(south[0], (SeriesSite{10, 22}));

    /* west and north */
    EXPECT_EQ(BuilderSeries_GetChainLine(last, 7, 20).back(), (SeriesSite{6, 20}));
    EXPECT_EQ(BuilderSeries_GetChainLine(last, 10, 17).back(), (SeriesSite{10, 16}));

    /* on the last site, or beside the line */
    EXPECT_TRUE(BuilderSeries_GetChainLine(last, 11, 21).empty());
    EXPECT_TRUE(BuilderSeries_GetChainLine(last, 16, 24).empty());
}
