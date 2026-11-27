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

#include "rallypoints.hpp"

#include <gtest/gtest.h>

#include <set>

namespace {

class RallyPointsTest : public ::testing::Test {
protected:
    void SetUp() override { RallyPoints_Clear(); }
};

/* a free square callback on a grid of 20x20 squares with the given blocked squares */
RallySquareFree MakeGrid(const std::set<std::pair<int, int>>& blocked) {
    return [blocked](int32_t x, int32_t y) {
        return x >= 0 && y >= 0 && x < 20 && y < 20 && blocked.count({x, y}) == 0;
    };
}

TEST_F(RallyPointsTest, SetGetRemove) {
    EXPECT_FALSE(RallyPoints_Get(7).has_value());
    EXPECT_TRUE(RallyPoints_Set(0, 7, Point(10, 12)));
    EXPECT_EQ(RallyPoints_Get(7), Point(10, 12));
    EXPECT_EQ(RallyPoints_GetTeam(7), 0);
    EXPECT_EQ(RallyPoints_Count(), 1);

    /* a second set replaces the point */
    EXPECT_TRUE(RallyPoints_Set(0, 7, Point(3, 4)));
    EXPECT_EQ(RallyPoints_Get(7), Point(3, 4));
    EXPECT_EQ(RallyPoints_Count(), 1);

    EXPECT_TRUE(RallyPoints_Remove(7));
    EXPECT_FALSE(RallyPoints_Remove(7));
    EXPECT_FALSE(RallyPoints_Get(7).has_value());
}

TEST_F(RallyPointsTest, SetRefusesNumbersOutOfRange) {
    EXPECT_FALSE(RallyPoints_Set(-1, 1, Point(1, 1)));
    EXPECT_FALSE(RallyPoints_Set(RALLY_TEAM_COUNT, 1, Point(1, 1)));
    EXPECT_FALSE(RallyPoints_Set(0, 1, Point(-1, 5)));
    EXPECT_EQ(RallyPoints_Count(), 0);
}

TEST_F(RallyPointsTest, PruneRemovesTheFactoriesThatAreGoneOrChangedTeam) {
    RallyPoints_Set(0, 1, Point(1, 1));
    RallyPoints_Set(0, 2, Point(2, 2));
    RallyPoints_Set(1, 3, Point(3, 3));

    /* the game knows factory 2 only: factory 1 is destroyed and factory 3 changed its team */
    const int32_t removed = RallyPoints_Prune([](uint16_t id, int32_t team) { return id == 2 && team == 0; });

    EXPECT_EQ(removed, 2);
    EXPECT_EQ(RallyPoints_GetFactories(), (std::vector<uint16_t>{2}));
}

TEST_F(RallyPointsTest, ClaimsAreForgottenInAnotherTurn) {
    RallyPoints_Claim(5, 10, Point(4, 4));
    RallyPoints_Claim(5, 10, Point(5, 4));

    EXPECT_EQ(RallyPoints_GetClaims(5, 10).size(), 2u);
    EXPECT_TRUE(RallyPoints_GetClaims(5, 11).empty());
    EXPECT_TRUE(RallyPoints_GetClaims(6, 10).empty());

    RallyPoints_Claim(5, 11, Point(9, 9));

    EXPECT_EQ(RallyPoints_GetClaims(5, 11), (std::vector<Point>{Point(9, 9)}));
    EXPECT_TRUE(RallyPoints_GetClaims(5, 10).empty());
}

TEST_F(RallyPointsTest, FindTargetTakesTheRallySquareWhenFree) {
    const auto target = RallyPoints_FindTarget(Point(10, 10), 5, 5, MakeGrid({}), {});

    EXPECT_EQ(target, Point(10, 10));
}

TEST_F(RallyPointsTest, FindTargetPrefersTheNearestRingAndThenTheSquareNearestToTheFactory) {
    /* the rally square is blocked; the factory is to the left (west) of the rally point, so the square on the left of
     * it is the nearest of the ring
     */
    const auto target = RallyPoints_FindTarget(Point(10, 10), 2 * 2 + 2, 2 * 10 + 1, MakeGrid({{10, 10}}), {});

    EXPECT_EQ(target, Point(9, 10));

    /* factory to the right and below: the lower right square of the ring */
    const auto other = RallyPoints_FindTarget(Point(10, 10), 2 * 18 + 2, 2 * 18 + 2, MakeGrid({{10, 10}}), {});

    EXPECT_EQ(other, Point(11, 11));
}

TEST_F(RallyPointsTest, FindTargetSkipsTheSquaresOtherUnitsChose) {
    const std::vector<Point> taken{Point(10, 10), Point(9, 10)};
    const auto target = RallyPoints_FindTarget(Point(10, 10), 2 * 2 + 2, 2 * 10 + 1, MakeGrid({}), taken);

    /* the left ring squares: (9,9) and (9,11) are as near to the factory as each other, the upper one wins */
    EXPECT_EQ(target, Point(9, 9));
}

TEST_F(RallyPointsTest, FindTargetGoesOutwardRingByRing) {
    /* the whole first ring is blocked */
    std::set<std::pair<int, int>> blocked;

    for (int x = 9; x <= 11; ++x) {
        for (int y = 9; y <= 11; ++y) {
            blocked.insert({x, y});
        }
    }

    const auto target = RallyPoints_FindTarget(Point(10, 10), 2 * 2 + 2, 2 * 10 + 1, MakeGrid(blocked), {});

    ASSERT_TRUE(target.has_value());
    EXPECT_EQ(target->x, 8);
    EXPECT_EQ(target->y, 10);
}

TEST_F(RallyPointsTest, FindTargetGivesUpAfterTheLastRing) {
    /* only a square 6 squares away is free */
    const RallySquareFree free_far = [](int32_t x, int32_t y) { return x == 16 && y == 10; };

    EXPECT_FALSE(RallyPoints_FindTarget(Point(10, 10), 5, 5, free_far, {}).has_value());
    EXPECT_EQ(RallyPoints_FindTarget(Point(10, 10), 5, 5, free_far, {}, 6), Point(16, 10));
}

TEST_F(RallyPointsTest, FindTargetStaysOnTheMap) {
    const auto target = RallyPoints_FindTarget(Point(0, 0), 2 * 5 + 2, 2 * 5 + 2, MakeGrid({{0, 0}}), {});

    EXPECT_EQ(target, Point(1, 1));
}

TEST_F(RallyPointsTest, FindExitTakesTheFreeSquareNextToTheFactoryNearestToTheRallyPoint) {
    /* a factory of 2x2 squares at (5,5), the rally point is to the east */
    const auto exit = RallyPoints_FindExit(5, 5, 2, Point(15, 6), MakeGrid({}));

    EXPECT_EQ(exit, Point(7, 6));

    /* the squares on the east side are taken: the corners are next to the factory too */
    const auto corner = RallyPoints_FindExit(5, 5, 2, Point(15, 6), MakeGrid({{7, 5}, {7, 6}}));

    EXPECT_EQ(corner, Point(7, 7));
}

TEST_F(RallyPointsTest, FindExitHasNoSquareWhenAllAreTaken) {
    std::set<std::pair<int, int>> blocked;

    for (int x = 4; x <= 7; ++x) {
        for (int y = 4; y <= 7; ++y) {
            blocked.insert({x, y});
        }
    }

    EXPECT_FALSE(RallyPoints_FindExit(5, 5, 2, Point(15, 6), MakeGrid(blocked)).has_value());
}

TEST_F(RallyPointsTest, FindExitNeverReturnsASquareOfTheFactory) {
    const auto exit = RallyPoints_FindExit(5, 5, 2, Point(5, 5), MakeGrid({}));

    ASSERT_TRUE(exit.has_value());
    EXPECT_FALSE(exit->x >= 5 && exit->x <= 6 && exit->y >= 5 && exit->y <= 6);
}

TEST_F(RallyPointsTest, SaveAndLoadKeepThePoints) {
    RallyPoints_Set(0, 12, Point(30, 40));
    RallyPoints_Set(3, 9, Point(1, 2));

    const std::string text = RallyPoints_SaveState();

    RallyPoints_Clear();
    RallyPoints_LoadState(text);

    EXPECT_EQ(RallyPoints_Count(), 2);
    EXPECT_EQ(RallyPoints_Get(12), Point(30, 40));
    EXPECT_EQ(RallyPoints_GetTeam(12), 0);
    EXPECT_EQ(RallyPoints_Get(9), Point(1, 2));
    EXPECT_EQ(RallyPoints_GetTeam(9), 3);
}

TEST_F(RallyPointsTest, LoadOfDamagedTextLeavesNoPoints) {
    RallyPoints_Set(0, 1, Point(1, 1));

    RallyPoints_LoadState("{not json");

    EXPECT_EQ(RallyPoints_Count(), 0);

    RallyPoints_LoadState("[{\"factory\": 4, \"team\": 0, \"x\": 5}, {\"factory\": 6, \"team\": 1, \"x\": 7, \"y\": 8}]");

    /* the entry without y is skipped, the other one is kept */
    EXPECT_EQ(RallyPoints_Count(), 1);
    EXPECT_EQ(RallyPoints_Get(6), Point(7, 8));
}

}  // namespace
