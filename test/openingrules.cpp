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

#include "openingrules.hpp"

#include <gtest/gtest.h>

TEST(OpeningRules, WithoutTheRulesEverythingIsAsBefore) {
    for (const int32_t turn : {1, 20, 60, 100, 200}) {
        EXPECT_FALSE(Opening_IsMinesFirst(OPENING_NONE, turn, 0, false));
        EXPECT_FALSE(Opening_NeedsCover(OPENING_NONE, turn, turn, 10, 0));
        EXPECT_EQ(Opening_GetLeastYield(OPENING_NONE, turn), OPENING_LEAST_YIELD);
        EXPECT_EQ(Opening_GetMineGoal(OPENING_NONE, turn, false), 0);
    }

    EXPECT_EQ(Opening_GetSitePenalty(OPENING_NONE, 50), 0);
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_NONE, 10, false), 10);
    EXPECT_EQ(Opening_GetStartLoad(OPENING_NONE, CONSTRCT), 40);
    EXPECT_EQ(Opening_GetStartLoad(OPENING_NONE, ENGINEER), 25);
}

TEST(OpeningRules, EveryRuleIsOneBit) {
    EXPECT_EQ(OPENING_ALL, OPENING_NEAR_JOBS + OPENING_MINES_FIRST + OPENING_COVER_FIRST + OPENING_GOOD_MINES +
                               OPENING_CLOSE_SITES + OPENING_MORE_BUILDERS + OPENING_FULL_LOADS);

    constexpr int32_t others = OPENING_ALL & ~OPENING_COVER_FIRST;

    EXPECT_FALSE(Opening_NeedsCover(others, 20, 20, 3, 0));
    EXPECT_TRUE(Opening_IsMinesFirst(others, 20, 0, false));
}

TEST(OpeningRules, NearJobBeatsASlightlyMoreUrgentFarOne) {
    EXPECT_LT(Opening_GetJobScore(0x0E00, 3), Opening_GetJobScore(0x0D00, 10));
    /* a much more urgent job still wins */
    EXPECT_LT(Opening_GetJobScore(0x0480, 10), Opening_GetJobScore(0x1200, 1));
}

TEST(OpeningRules, MinesComeFirstUntilThereAreThree) {
    EXPECT_TRUE(Opening_IsMinesFirst(OPENING_ALL, 1, 0, false));
    EXPECT_TRUE(Opening_IsMinesFirst(OPENING_ALL, 44, 2, false));
    EXPECT_FALSE(Opening_IsMinesFirst(OPENING_ALL, 20, 3, false));
    /* no site found for a long time: the other buildings go on */
    EXPECT_FALSE(Opening_IsMinesFirst(OPENING_ALL, 45, 0, false));
    /* an enemy at the base */
    EXPECT_FALSE(Opening_IsMinesFirst(OPENING_ALL, 20, 0, true));
}

TEST(OpeningRules, OnlyWhatCanWaitIsDelayed) {
    EXPECT_FALSE(Opening_IsDelayed(LIGHTPLT, 0));
    EXPECT_TRUE(Opening_IsDelayed(LIGHTPLT, 1));

    for (const ResourceID unit_type : {LANDPLT, AIRPLT, SHIPYARD, RESEARCH, HABITAT, DEPOT}) {
        EXPECT_TRUE(Opening_IsDelayed(unit_type, 0));
    }

    for (const ResourceID unit_type : {MININGST, POWGEN, ADUMP, FDUMP, GUNTURRT, ANTIMSSL, RADAR, CNCT_4W}) {
        EXPECT_FALSE(Opening_IsDelayed(unit_type, 1));
    }
}

TEST(OpeningRules, EarlyMinesNeedADecentYield) {
    EXPECT_GT(Opening_GetLeastYield(OPENING_ALL, 79), OPENING_LEAST_YIELD);
    EXPECT_EQ(Opening_GetLeastYield(OPENING_ALL, 80), OPENING_LEAST_YIELD);
}

TEST(OpeningRules, MineGoalGrowsUntilTurn120) {
    EXPECT_EQ(Opening_GetMineGoal(OPENING_ALL, 0, false), 1);
    EXPECT_EQ(Opening_GetMineGoal(OPENING_ALL, 50, false), 11);
    EXPECT_EQ(Opening_GetMineGoal(OPENING_ALL, 119, false), 24);
    EXPECT_EQ(Opening_GetMineGoal(OPENING_ALL, 120, false), 0);
    EXPECT_EQ(Opening_GetMineGoal(OPENING_ALL, 50, true), 0);
}

TEST(OpeningRules, FarSitesLoseValue) {
    EXPECT_EQ(Opening_GetSitePenalty(OPENING_ALL, 0), 0);
    EXPECT_EQ(Opening_GetSitePenalty(OPENING_ALL, 10), 30);
}

TEST(OpeningRules, ConstructorsComeFasterButNotDuringAnAlarm) {
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_ALL, 10, false), 5);
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_ALL, 10, true), 15);
    /* a team that sets a faster pace keeps it, one that has none gets none */
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_ALL, 3, false), 3);
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_ALL, 0, false), 0);
    EXPECT_EQ(Opening_GetBuilderTurns(OPENING_ALL, 0, true), 0);
}

TEST(OpeningRules, CoverIsNeededAfterAnAlarm) {
    /* enemies at the base, too few own weapons */
    EXPECT_TRUE(Opening_NeedsCover(OPENING_ALL, 10, 10, 1, 5));
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 10, 10, 1, 6));
    EXPECT_TRUE(Opening_NeedsCover(OPENING_ALL, 10, 10, 5, 9));
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 10, 10, 5, 10));
    /* the alarm lasts 12 turns after they left */
    EXPECT_TRUE(Opening_NeedsCover(OPENING_ALL, 22, 10, 0, 5));
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 23, 10, 0, 5));
}

TEST(OpeningRules, CoverGrowsWithTheTurnsWithoutAnAlarm) {
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 1, OPENING_NEVER, 0, 0));
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 40, OPENING_NEVER, 0, 10));
    EXPECT_TRUE(Opening_NeedsCover(OPENING_ALL, 40, OPENING_NEVER, 0, 9));
    EXPECT_TRUE(Opening_NeedsCover(OPENING_ALL, 100, OPENING_NEVER, 0, 24));
    /* later the usual rules decide */
    EXPECT_FALSE(Opening_NeedsCover(OPENING_ALL, 101, 101, 10, 0));
}

TEST(OpeningRules, TheRulesOnTrialAreOffByDefault) {
    for (const int32_t rule : {OPENING_FIRST_COVER, OPENING_ONE_PLANT, OPENING_FAST_MINES, OPENING_SHELTER}) {
        EXPECT_EQ(OPENING_ALL & rule, 0);
    }

    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_ALL, 1, GUNTURRT, 0), 0);
    EXPECT_FALSE(Opening_IsFastMine(OPENING_ALL, 1, 1));
}

TEST(OpeningRules, TheFirstCoverIsTwoGunsARadarAndAMissileTurret) {
    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, GUNTURRT, 0), 4);
    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, GUNTURRT, 1), 4);
    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, GUNTURRT, 2), 0);

    for (const ResourceID unit_type : {ANTIMSSL, RADAR}) {
        EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, unit_type, 0), 2);
        EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, unit_type, 1), 0);
    }

    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 1, ANTIAIR, 0), 0);
    /* a team that lost its turrets later follows the usual rules */
    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 40, GUNTURRT, 0), 4);
    EXPECT_EQ(Opening_GetFirstCoverRate(OPENING_FIRST_COVER, 41, GUNTURRT, 0), 0);
}

TEST(OpeningRules, TheFirstThreeNewMinesAreFast) {
    EXPECT_TRUE(Opening_IsFastMine(OPENING_FAST_MINES, 1, 1));
    EXPECT_TRUE(Opening_IsFastMine(OPENING_FAST_MINES, 44, 3));
    EXPECT_FALSE(Opening_IsFastMine(OPENING_FAST_MINES, 1, 4));
    EXPECT_FALSE(Opening_IsFastMine(OPENING_FAST_MINES, 45, 1));
}

TEST(OpeningRules, TheShelterIsBehindTheTurret) {
    const Point turret(20, 20);

    EXPECT_EQ(Opening_GetShelter(turret, Point(30, 20)), Point(18, 20));
    EXPECT_EQ(Opening_GetShelter(turret, Point(10, 10)), Point(22, 22));
    EXPECT_EQ(Opening_GetShelter(turret, Point(20, 35)), Point(20, 18));
    /* a little to the side of straight ahead */
    EXPECT_EQ(Opening_GetShelter(turret, Point(30, 19)), Point(18, 20));
    EXPECT_EQ(Opening_GetShelter(turret, turret), turret);
}

TEST(OpeningRules, ABuilderBehindATurretStays) {
    const Point turret(20, 20);
    const Point enemy(30, 20);

    EXPECT_TRUE(Opening_IsSheltered(Point(18, 20), turret, enemy));
    EXPECT_TRUE(Opening_IsSheltered(Point(16, 22), turret, enemy));
    /* in front of it, and too far behind it */
    EXPECT_FALSE(Opening_IsSheltered(Point(22, 20), turret, enemy));
    EXPECT_FALSE(Opening_IsSheltered(Point(15, 20), turret, enemy));
}

TEST(OpeningRules, BuildersStartWithFullLoads) {
    EXPECT_EQ(Opening_GetStartLoad(OPENING_ALL, CONSTRCT), 60);
    EXPECT_EQ(Opening_GetStartLoad(OPENING_ALL, ENGINEER), 40);
}
