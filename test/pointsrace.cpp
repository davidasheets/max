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

#include "pointsrace.hpp"

#include <gtest/gtest.h>

TEST(PointsRace, NobodyHasPointsSoNothingIsNeeded) {
    EXPECT_EQ(PointsRace_GetNeed({0, 0}, {}, 100), 0);
    EXPECT_EQ(PointsRace_GetNeed({0, 0}, {{0, 0}, {0, 0}}, 100), 0);
}

TEST(PointsRace, ATeamThatEndsAheadNeedsNothing) {
    EXPECT_EQ(PointsRace_GetNeed({50, 5}, {{40, 1}, {90, 1}}, 100), 0);
    /* behind in points now, but with more eco-spheres it passes the leader in time */
    EXPECT_EQ(PointsRace_GetNeed({50, 8}, {{100, 4}}, 60), 0);
}

TEST(PointsRace, TheNeedGrowsWithTheGap) {
    /* the first eco-sphere of a rival, more are expected: 101 + 500 points in 90 turns */
    EXPECT_EQ(PointsRace_GetNeed({0, 0}, {{1, 1}}, 100), 7);

    /* 60 + 440 + 605 points against 220, in 100 turns */
    const int32_t need = PointsRace_GetNeed({0, 2}, {{60, 4}}, 110);

    EXPECT_EQ(need, 11);
    /* a stronger leader, a weaker leader, more points of its own */
    EXPECT_GT(PointsRace_GetNeed({0, 2}, {{120, 6}}, 110), need);
    EXPECT_LT(PointsRace_GetNeed({0, 2}, {{60, 2}}, 110), need);
    EXPECT_LT(PointsRace_GetNeed({300, 2}, {{60, 4}}, 110), need);
    /* the strongest rival counts */
    EXPECT_EQ(PointsRace_GetNeed({0, 2}, {{10, 1}, {60, 4}, {0, 0}}, 110), need);
}

TEST(PointsRace, TheNeededNumberIsEnoughWhenItWorksInTime) {
    for (const int32_t turns : {15, 40, 90, 180}) {
        for (const PointsRaceTeam& rival : {PointsRaceTeam{30, 3}, PointsRaceTeam{200, 8}, PointsRaceTeam{500, 1}}) {
            const PointsRaceTeam own{20, 2};
            const int32_t need = PointsRace_GetNeed(own, {rival}, turns);
            const int32_t extra = need > 0 ? (need - own.spheres) * (turns - POINTSRACE_BUILD_TURNS) : 0;

            EXPECT_GT(own.points + own.spheres * turns + extra, rival.points + rival.spheres * turns);
        }
    }
}

TEST(PointsRace, TooCloseToTheEndNothingIsNeeded) {
    EXPECT_EQ(PointsRace_GetNeed({0, 0}, {{500, 10}}, POINTSRACE_BUILD_TURNS), 0);
    EXPECT_EQ(PointsRace_GetNeed({0, 0}, {{500, 10}}, 0), 0);
}

TEST(PointsRace, ARivalThatKeepsAddingEcoSpheresAsksForMore) {
    EXPECT_EQ(PointsRace_GetFinalPoints({60, 3}, 100, false), 360);
    /* 3 eco-spheres and 60 points: one more every 13 turns so far */
    EXPECT_EQ(PointsRace_GetFinalPoints({60, 3}, 100, true), 360 + 10000 / 26);
    /* one point says little, the growth has a limit */
    EXPECT_EQ(PointsRace_GetFinalPoints({1, 1}, 100, true), 101 + 500);
    /* a team that has lost its eco-spheres does not grow */
    EXPECT_EQ(PointsRace_GetFinalPoints({80, 0}, 100, true), 80);

    /* without the growth, 5 would do */
    EXPECT_EQ(PointsRace_GetNeed({10, 1}, {{60, 3}}, 100), 1 + (360 + 384 - 110) / 90 + 1);
}

TEST(PointsRace, TurnsLeft) {
    EXPECT_EQ(PointsRace_GetTurnsLeft(false, 200, 50, {0, 0}, {{100, 9}}), 150);
    EXPECT_EQ(PointsRace_GetTurnsLeft(false, 200, 210, {0, 0}, {}), 0);
    /* a score victory ends when the first team has the points */
    EXPECT_EQ(PointsRace_GetTurnsLeft(true, 200, 50, {0, 0}, {{100, 10}, {150, 1}}), 10);
    EXPECT_EQ(PointsRace_GetTurnsLeft(true, 200, 50, {180, 10}, {{100, 10}}), 2);
    EXPECT_EQ(PointsRace_GetTurnsLeft(true, 200, 50, {0, 0}, {{0, 0}}), 200);
    EXPECT_EQ(PointsRace_GetTurnsLeft(true, 200, 50, {0, 0}, {{230, 3}}), 0);
}
