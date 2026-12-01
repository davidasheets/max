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
    const auto sites = BuilderSeries_GetSquare(10, 10, 8, 8);

    ASSERT_EQ(sites.size(), 4u);
    EXPECT_EQ(sites[0], (SeriesSite{9, 9}));
    EXPECT_EQ(sites[1], (SeriesSite{7, 9}));
    EXPECT_EQ(sites[2], (SeriesSite{7, 7}));
    EXPECT_EQ(sites[3], (SeriesSite{9, 7}));
    EXPECT_TRUE(BuilderSeries_GetSquare(10, 10, 20, 10).empty());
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
