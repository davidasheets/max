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

#include "surveylanes.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace {

/* an open field: everything passable, nothing surveyed */
SurveyLaneMap MakeField(int32_t width, int32_t height) {
    SurveyLaneMap map(width, height);

    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            map.Add(x, y, SurveyLaneMap::PASSABLE);
        }
    }

    return map;
}

void Survey(SurveyLaneMap& map, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    for (int32_t y = y0; y <= y1; ++y) {
        for (int32_t x = x0; x <= x1; ++x) {
            map.Add(x, y, SurveyLaneMap::SURVEYED);
        }
    }
}

int32_t CountNew(const SurveyLaneMap& map) {
    int32_t count = 0;

    for (int32_t y = 0; y < map.GetHeight(); ++y) {
        for (int32_t x = 0; x < map.GetWidth(); ++x) {
            count += map.IsNew(x, y) ? 1 : 0;
        }
    }

    return count;
}

}  // namespace

TEST(SurveyLanes, OpenFieldGivesALongStraightLane) {
    const SurveyLaneMap map = MakeField(30, 12);
    const auto lane = SurveyLanes_Plan(map, Point(2, 5));

    ASSERT_TRUE(lane.has_value());
    EXPECT_TRUE(lane->step.x == 0 || lane->step.y == 0);
    EXPECT_GE(lane->length, 20);
    /* a lane that runs along the length of the field reveals 3 squares per square driven, or less at the edge */
    EXPECT_GE(lane->new_squares, 3 * lane->length);
    EXPECT_EQ(lane->approach, std::max(std::abs(lane->start.x - 2), std::abs(lane->start.y - 5)));
}

TEST(SurveyLanes, TheLaneStaysOnPassableSquaresAndEndsAtAWall) {
    SurveyLaneMap map = MakeField(30, 9);

    /* a wall of rock across the field at x = 12, one square gap kept shut: nothing passable in column 12 */
    for (int32_t y = 0; y < 9; ++y) {
        map.Add(12, y, SurveyLaneMap::FORBIDDEN);
    }

    Survey(map, 13, 0, 29, 8);

    const auto lane = SurveyLanes_Plan(map, Point(1, 4));

    ASSERT_TRUE(lane.has_value());

    for (const Point& square : SurveyLanes_GetLaneSquares(lane->start, lane->end)) {
        EXPECT_TRUE(map.IsDrivable(square.x, square.y)) << square.x << "," << square.y;
        EXPECT_LT(square.x, 12);
    }
}

TEST(SurveyLanes, TheNextLaneIsThreeSquaresAsideAndGoesBack) {
    SurveyLaneMap map = MakeField(26, 14);

    /* the surveyor drove the lane along row 1 from x = 1 to x = 24: its band is rows 0 to 2 */
    Survey(map, 0, 0, 25, 2);

    const auto lane = SurveyLanes_Plan(map, Point(24, 1));

    ASSERT_TRUE(lane.has_value());
    /* the lane next to it: row 4 (rows 3 to 5 are its band), driven back west from the end */
    EXPECT_EQ(lane->start.y, 4);
    EXPECT_EQ(lane->end.y, 4);
    EXPECT_EQ(lane->step.x, -1);
    EXPECT_EQ(lane->start.x, 24);
    EXPECT_EQ(lane->approach, 3);
    /* its band is 3 squares wide, 2 columns longer than the lane at the ends */
    EXPECT_EQ(lane->new_squares, 3 * (lane->length + 2));
}

TEST(SurveyLanes, AfterALaneTheNextOneIsAsideAndGoesBack) {
    SurveyLaneMap map = MakeField(60, 14);

    /* the surveyor drove the lane along row 1 from x = 1 to x = 40; the ground goes on beyond its end, but the lawn
     * mower pattern turns into the lane next to it
     */
    Survey(map, 0, 0, 41, 2);

    SurveyLane previous;

    previous.start = Point(1, 1);
    previous.end = Point(40, 1);
    previous.step = Point(1, 0);
    previous.length = 40;

    const auto lane = SurveyLanes_PlanNext(map, Point(40, 1), previous);

    ASSERT_TRUE(lane.has_value());
    EXPECT_EQ(lane->start.x, 40);
    EXPECT_EQ(lane->start.y, 4);
    EXPECT_EQ(lane->step.x, -1);
    EXPECT_EQ(lane->step.y, 0);
    EXPECT_EQ(lane->approach, 3);
}

TEST(SurveyLanes, AfterALaneAMostlySurveyedNextLaneIsSkipped) {
    SurveyLaneMap map = MakeField(30, 20);

    /* the lane along row 1 was driven, and the ground on the next lane (rows 3 to 5) is surveyed already */
    Survey(map, 0, 0, 29, 5);

    SurveyLane previous;

    previous.start = Point(1, 1);
    previous.end = Point(28, 1);
    previous.step = Point(1, 0);
    previous.length = 28;

    const auto lane = SurveyLanes_PlanNext(map, Point(28, 1), previous);

    ASSERT_TRUE(lane.has_value());
    /* a new lane elsewhere: below the surveyed block */
    EXPECT_GE(lane->start.y, 6);
}

TEST(SurveyLanes, ASurveyedFieldHasNoLane) {
    SurveyLaneMap map = MakeField(20, 20);

    Survey(map, 0, 0, 19, 19);

    EXPECT_FALSE(SurveyLanes_Plan(map, Point(10, 10)).has_value());
}

TEST(SurveyLanes, SquaresThatCannotBeSurveyedOrUsedDoNotCount) {
    SurveyLaneMap map = MakeField(20, 12);

    /* everything but a strip of 3 rows is surveyed, and the strip is forbidden (outside of the work area) */
    Survey(map, 0, 0, 19, 3);
    Survey(map, 0, 8, 19, 11);

    for (int32_t y = 4; y <= 7; ++y) {
        for (int32_t x = 0; x < 20; ++x) {
            map.Add(x, y, SurveyLaneMap::FORBIDDEN);
        }
    }

    EXPECT_EQ(CountNew(map), 0);
    EXPECT_FALSE(SurveyLanes_Plan(map, Point(5, 5)).has_value());
}

TEST(SurveyLanes, ClaimedBandsAreKeptFree) {
    SurveyLaneMap map = MakeField(26, 14);

    Survey(map, 0, 0, 25, 2);

    /* another surveyor has claimed the lane along row 4 (band rows 3 to 5) */
    for (const Point& square : SurveyLanes_GetBand(Point(1, 4), Point(24, 4))) {
        map.Add(square, SurveyLaneMap::CLAIMED);
    }

    const auto lane = SurveyLanes_Plan(map, Point(24, 1));

    ASSERT_TRUE(lane.has_value());

    /* no square of the lane is in the claimed band, and the new squares do not include it */
    for (const Point& square : SurveyLanes_GetLaneSquares(lane->start, lane->end)) {
        EXPECT_FALSE(square.y >= 3 && square.y <= 5) << square.x << "," << square.y;
    }

    /* the lane just below the claimed one: row 7 (band rows 6 to 8) */
    EXPECT_EQ(lane->start.y, 7);
    EXPECT_EQ(lane->end.y, 7);
}

TEST(SurveyLanes, AvoidingGapsPutsTheLaneNextToTheSurveyedArea) {
    SurveyLaneMap map = MakeField(26, 14);

    /* rows 0 to 2 are surveyed; the surveyor stands on row 5, whose band (rows 4 to 6) would leave row 3 */
    Survey(map, 0, 0, 25, 2);

    SurveyLaneOptions options;

    options.avoid_gaps = true;

    const auto lane = SurveyLanes_Plan(map, Point(24, 5), options);

    ASSERT_TRUE(lane.has_value());
    EXPECT_EQ(lane->start.y, 4);
    EXPECT_EQ(lane->end.y, 4);
    EXPECT_EQ(lane->gap_squares, 0);

    /* without the option the lane on the row of the surveyor wins and leaves the strip */
    const auto plain = SurveyLanes_Plan(map, Point(24, 5));

    ASSERT_TRUE(plain.has_value());
    EXPECT_EQ(plain->start.y, 5);
}

TEST(SurveyLanes, TheRingLimitKeepsTheLanesRoundTheBase) {
    SurveyLaneMap map = MakeField(41, 41);
    const Point anchor(20, 20);

    /* the base and 6 squares round it are surveyed: the frontier is the ring 7 squares out */
    Survey(map, 14, 14, 26, 26);

    EXPECT_EQ(SurveyLanes_GetFrontier(map, anchor), 7);

    SurveyLaneOptions options;

    options.use_base_anchor = true;
    options.base_anchor = anchor;
    options.avoid_gaps = true;
    options.max_base_distance = 8;

    /* the surveyor stands far out to the north, the open field there does not draw it away */
    const auto lane = SurveyLanes_Plan(map, Point(20, 2), options);

    ASSERT_TRUE(lane.has_value());

    for (const Point& square : SurveyLanes_GetLaneSquares(lane->start, lane->end)) {
        EXPECT_LE(std::max(std::abs(square.x - anchor.x), std::abs(square.y - anchor.y)), 8)
            << square.x << "," << square.y;
    }

    /* it runs along the ring next to the surveyed square */
    EXPECT_EQ(lane->gap_squares, 0);

    Survey(map, 0, 0, 40, 40);

    EXPECT_EQ(SurveyLanes_GetFrontier(map, anchor), -1);
}

TEST(SurveyLanes, TwoSurveyorsDoNotPlanTheSameLane) {
    SurveyLaneMap map = MakeField(24, 16);
    const auto first = SurveyLanes_Plan(map, Point(1, 1));

    ASSERT_TRUE(first.has_value());

    for (const Point& square : SurveyLanes_GetBand(first->start, first->end)) {
        map.Add(square, SurveyLaneMap::CLAIMED);
    }

    const auto second = SurveyLanes_Plan(map, Point(1, 2));

    ASSERT_TRUE(second.has_value());

    const auto first_squares = SurveyLanes_GetBand(first->start, first->end);

    for (const Point& square : SurveyLanes_GetLaneSquares(second->start, second->end)) {
        EXPECT_EQ(std::count(first_squares.begin(), first_squares.end(), square), 0);
    }
}

TEST(SurveyLanes, TheMinimumsOfTheOptionsApply) {
    /* a surveyed field with a pocket of 2 x 2 squares that were not surveyed */
    SurveyLaneMap map = MakeField(12, 12);

    Survey(map, 0, 0, 11, 4);
    Survey(map, 0, 7, 11, 11);
    Survey(map, 0, 5, 4, 6);
    Survey(map, 7, 5, 11, 6);

    /* too little for the default lane (4 squares long, 8 new squares) */
    EXPECT_FALSE(SurveyLanes_Plan(map, Point(6, 6)).has_value());

    SurveyLaneOptions options;

    options.min_length = 2;
    options.min_new_squares = 1;

    const auto lane = SurveyLanes_Plan(map, Point(6, 6), options);

    ASSERT_TRUE(lane.has_value());
    EXPECT_GE(lane->length, 2);
    EXPECT_GE(lane->new_squares, 1);
}

TEST(SurveyLanes, DiagonalLanesWhenAsked) {
    /* a diagonal corridor of passable squares: only a diagonal lane drives it */
    SurveyLaneMap map(12, 12);

    for (int32_t i = 0; i < 12; ++i) {
        map.Add(i, i, SurveyLaneMap::PASSABLE);
    }

    SurveyLaneOptions options;

    EXPECT_FALSE(SurveyLanes_Plan(map, Point(0, 0), options).has_value());

    options.diagonals = true;

    const auto lane = SurveyLanes_Plan(map, Point(0, 0), options);

    ASSERT_TRUE(lane.has_value());
    EXPECT_EQ(lane->step.x, 1);
    EXPECT_EQ(lane->step.y, 1);
    /* the last square of the corridor reveals nothing that the one before did not */
    EXPECT_EQ(lane->length, 11);
}

TEST(SurveyLanes, BandOfALane) {
    const auto band = SurveyLanes_GetBand(Point(2, 2), Point(5, 2));

    /* 4 squares in a row: 6 columns of 3 rows */
    EXPECT_EQ(band.size(), 18u);
    EXPECT_EQ(SurveyLanes_GetLaneSquares(Point(5, 2), Point(2, 2)).size(), 4u);
    EXPECT_EQ(SurveyLanes_GetLaneSquares(Point(1, 1), Point(4, 4)).size(), 4u);
}

TEST(SurveyLanes, PlanningAWindowIsFast) {
    const SurveyLaneMap map = MakeField(49, 49);
    const auto begin = std::chrono::steady_clock::now();
    constexpr int32_t RUNS = 20;

    for (int32_t run = 0; run < RUNS; ++run) {
        ASSERT_TRUE(SurveyLanes_Plan(map, Point(24, 24)).has_value());
    }

    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / RUNS;

    std::printf("[ INFO ] planning a lane in a 49 x 49 window: %.3f ms\n", ms);
}
