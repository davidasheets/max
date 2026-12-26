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

#include "airangerace.hpp"

#include <gtest/gtest.h>

static constexpr int32_t GROUND{AI_RANGE_RACE_GROUND};
static constexpr int32_t AIR{AI_RANGE_RACE_AIR};

/* launcher, turret, anti-air, then the enemies' tower, siege unit and bomber */

TEST(AiRangeRaceTest, NoRaceWithoutAKnownEnemy) {
    EXPECT_FALSE(AiRangeRace_IsOn(GROUND | AIR, {10, 11, 8, 0, 0, 0}));
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND | AIR, {10, 11, 8, 0, 0, 0}), INVALID_ID);
}

TEST(AiRangeRaceTest, GroundAndAirAreApart) {
    /* outranged on the ground only */
    const AiRangeRace ground{10, 11, 12, 11, 0, 4};

    EXPECT_TRUE(AiRangeRace_IsOn(GROUND, ground));
    EXPECT_FALSE(AiRangeRace_IsOn(AIR, ground));
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND | AIR, ground), MISSLLCH);

    /* outranged in the air only */
    const AiRangeRace air{16, 17, 8, 12, 10, 7};

    EXPECT_FALSE(AiRangeRace_IsOn(GROUND, air));
    EXPECT_TRUE(AiRangeRace_IsOn(AIR, air));
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND | AIR, air), ANTIAIR);
}

TEST(AiRangeRaceTest, TheLargestGapComesFirst) {
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND, {14, 11, 8, 13, 0, 0}), ANTIMSSL);
    /* a siege unit is a danger for the turrets, not for the launchers */
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND, {15, 13, 8, 13, 16, 0}), ANTIMSSL);
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND, {13, 13, 8, 13, 0, 0}), MISSLLCH);
    EXPECT_EQ(AiRangeRace_GetUpgrade(GROUND | AIR, {14, 15, 8, 13, 0, 9}), ANTIAIR);
}

TEST(AiRangeRaceTest, EndsWithTheLead) {
    EXPECT_TRUE(AiRangeRace_IsOn(GROUND, {14, 15, 8, 13, 0, 0}));
    EXPECT_FALSE(AiRangeRace_IsOn(GROUND, {15, 15, 8, 13, 0, 0}));
    EXPECT_TRUE(AiRangeRace_IsOn(AIR, {10, 11, 8, 0, 0, 5}));
    EXPECT_FALSE(AiRangeRace_IsOn(AIR, {10, 11, 9, 0, 0, 5}));
}

TEST(AiRangeRaceTest, HalfOfTheGoldIsForTheRest) {
    EXPECT_TRUE(AiRangeRace_CanSpend(GROUND, 0, 0, 140, 70));
    EXPECT_FALSE(AiRangeRace_CanSpend(GROUND, 0, 0, 139, 70));
    EXPECT_FALSE(AiRangeRace_CanSpend(GROUND, 70, 70, 100, 100));
    EXPECT_TRUE(AiRangeRace_CanSpend(GROUND | AI_RANGE_RACE_ALL_GOLD, 70, 70, 0, 100));
}

TEST(AiRangeRaceTest, LaunchersComeWhenTheyOutrangeTheTowers) {
    const int32_t parts = GROUND | AI_RANGE_RACE_LAUNCHERS;

    EXPECT_EQ(AiRangeRace_GetLauncherWeightPercent(parts, {12, 13, 8, 12, 0, 0}), 100);
    EXPECT_EQ(AiRangeRace_GetLauncherWeightPercent(parts, {14, 13, 8, 12, 0, 0}), 400);
    EXPECT_EQ(AiRangeRace_GetLauncherWeightPercent(parts, {14, 13, 8, 0, 0, 0}), 100);
    EXPECT_EQ(AiRangeRace_GetLauncherWeightPercent(GROUND, {14, 13, 8, 12, 0, 0}), 100);
}

TEST(AiRangeRaceTest, TheEconomyFollowsOnlyDuringARace) {
    const int32_t parts = GROUND | AI_RANGE_RACE_ECONOMY;

    EXPECT_EQ(AiRangeRace_GetGoldDemand(parts, {10, 11, 8, 11, 0, 0}, 6), 6);
    EXPECT_EQ(AiRangeRace_GetGoldDemand(parts, {13, 13, 8, 11, 0, 0}, 6), 0);
    EXPECT_EQ(AiRangeRace_GetGoldDemand(GROUND, {10, 11, 8, 11, 0, 0}, 6), 0);
    EXPECT_EQ(AiRangeRace_GetRefineryMines(parts, {10, 11, 8, 11, 0, 0}, 8), 4);
    EXPECT_EQ(AiRangeRace_GetRefineryMines(parts, {13, 13, 8, 11, 0, 0}, 8), 8);
    /* refineries that are switched off stay off */
    EXPECT_EQ(AiRangeRace_GetRefineryMines(parts, {10, 11, 8, 11, 0, 0}, 0), 0);
}
