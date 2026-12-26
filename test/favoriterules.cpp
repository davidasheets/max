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

#include "favoriterules.hpp"

#include <gtest/gtest.h>

/* attack, shots, range, armor, hits, speed, scan as the game starts with them */
static constexpr FavoriteTopicValues TankValues{16, 2, 4, 10, 24, 6, 4};
static constexpr FavoriteTopicValues TankSteps{2, 1, 1, 2, 2, 1, 1};
static constexpr FavoriteTopicValues LauncherValues{22, 1, 10, 4, 24, 6, 4};
static constexpr FavoriteTopicValues LauncherSteps{2, 1, 2, 1, 2, 1, 1};

static constexpr int32_t Bit(FavoriteUnit unit) { return 1 << unit; }

TEST(FavoriteRulesTest, UnitsAndTypesMatch) {
    for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
        EXPECT_EQ(Favorite_GetUnit(Favorite_GetUnitType(i)), i);
    }

    EXPECT_EQ(Favorite_GetUnitType(-1), INVALID_ID);
    EXPECT_EQ(Favorite_GetUnitType(FAVORITE_UNIT_COUNT), INVALID_ID);
    EXPECT_EQ(Favorite_GetUnit(ENGINEER), -1);
    EXPECT_EQ(Favorite_GetUnit(INVALID_ID), -1);
}

TEST(FavoriteRulesTest, EveryRollPicksAnAllowedUnit) {
    for (int32_t units = 0; units <= FAVORITE_UNITS_ALL; ++units) {
        const int32_t weights = Favorite_GetPickWeights(units, false);
        int32_t seen = 0;

        for (int32_t roll = 0; roll < weights; ++roll) {
            const int32_t unit = Favorite_GetUnit(Favorite_Pick(units, false, roll));

            ASSERT_GE(unit, 0);

            seen |= 1 << unit;
        }

        EXPECT_EQ(seen, units);
    }
}

TEST(FavoriteRulesTest, OnlyAircraftOnIslands) {
    EXPECT_EQ(Favorite_Pick(FAVORITE_UNITS_ALL, true, 0), BOMBER);
    EXPECT_EQ(Favorite_GetPickWeights(FAVORITE_UNITS_ALL, true),
              Favorite_GetPickWeight(FAVORITE_UNITS_ALL, true, FAVORITE_UNIT_BOMBER));
    EXPECT_EQ(Favorite_GetPickWeights(Bit(FAVORITE_UNIT_TANK) | Bit(FAVORITE_UNIT_SCOUT), true), 0);
    EXPECT_EQ(Favorite_Pick(Bit(FAVORITE_UNIT_TANK), true, 0), INVALID_ID);
}

TEST(FavoriteRulesTest, StrategiesNameTheirUnit) {
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_AIR), BOMBER);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_FAST_ATTACK), SCOUT);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_TANK_HORDE), TANK);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_MISSILES), MISSLLCH);
    /* these prefer no unit */
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_BUILDER), INVALID_ID);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, false, AI_STRATEGY_RANDOM), INVALID_ID);
    /* a unit the player took from the list, and a land unit on islands */
    EXPECT_EQ(Favorite_GetStrategyUnit(Bit(FAVORITE_UNIT_TANK), false, AI_STRATEGY_AIR), INVALID_ID);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, true, AI_STRATEGY_TANK_HORDE), INVALID_ID);
    EXPECT_EQ(Favorite_GetStrategyUnit(FAVORITE_UNITS_ALL, true, AI_STRATEGY_AIR), BOMBER);
}

TEST(FavoriteRulesTest, UpgradeGivesTheMostForItsPrice) {
    FavoriteTopicValues costs{};

    /* nothing can be bought */
    EXPECT_EQ(Favorite_GetUpgradeTopic(TANK, TankValues, TankSteps, costs, 1), -1);

    /* the only one that can */
    costs[RESEARCH_TOPIC_HITS] = 500;
    EXPECT_EQ(Favorite_GetUpgradeTopic(TANK, TankValues, TankSteps, costs, 1), RESEARCH_TOPIC_HITS);

    /* a tank gains more from armor than from hits at the same price */
    costs[RESEARCH_TOPIC_ARMOR] = 500;
    EXPECT_EQ(Favorite_GetUpgradeTopic(TANK, TankValues, TankSteps, costs, 1), RESEARCH_TOPIC_ARMOR);

    /* but not at any price */
    costs[RESEARCH_TOPIC_ARMOR] = 50000;
    EXPECT_EQ(Favorite_GetUpgradeTopic(TANK, TankValues, TankSteps, costs, 1), RESEARCH_TOPIC_HITS);

    /* more scan alone is no reason to spend gold */
    costs.fill(0);
    costs[RESEARCH_TOPIC_SCAN] = 1;
    EXPECT_EQ(Favorite_GetUpgradeTopic(TANK, TankValues, TankSteps, costs, 1), -1);
    EXPECT_EQ(Favorite_GetUpgradeTopic(ENGINEER, TankValues, TankSteps, costs, 1), -1);
}

TEST(FavoriteRulesTest, LaunchersWantRangeMoreThanTanks) {
    FavoriteTopicValues costs{};

    costs[RESEARCH_TOPIC_RANGE] = 100;
    costs[RESEARCH_TOPIC_HITS] = 100;

    EXPECT_EQ(Favorite_GetUpgradeTopic(MISSLLCH, LauncherValues, LauncherSteps, costs, 100), RESEARCH_TOPIC_RANGE);
    EXPECT_EQ(Favorite_GetResearchPercent(MISSLLCH, RESEARCH_TOPIC_RANGE), 300);
    EXPECT_EQ(Favorite_GetResearchPercent(TANK, RESEARCH_TOPIC_RANGE), 100);
    EXPECT_EQ(Favorite_GetResearchPercent(TANK, RESEARCH_TOPIC_ARMOR), 300);
    EXPECT_EQ(Favorite_GetResearchPercent(INVALID_ID, RESEARCH_TOPIC_ARMOR), 100);
}

TEST(FavoriteRulesTest, SharesOfTheGold) {
    /* 600 of 1000 */
    EXPECT_TRUE(Favorite_CanSpend(60, 500, 900, 100, 100));
    EXPECT_FALSE(Favorite_CanSpend(60, 501, 900, 100, 100));
    EXPECT_TRUE(Favorite_CanSpend(60, 0, 0, 10, 6));
    /* the share the player chose */
    EXPECT_TRUE(Favorite_CanSpend(10, 0, 900, 100, 100));
    EXPECT_FALSE(Favorite_CanSpend(10, 1, 900, 100, 100));
    EXPECT_TRUE(Favorite_CanSpend(100, 900, 900, 100, 100));
    EXPECT_FALSE(Favorite_CanSpend(100, 900, 900, 100, 101));
    /* 250 of 1000 */
    EXPECT_TRUE(Favorite_CanRangeRaceSpend(150, 900, 100, 100));
    EXPECT_FALSE(Favorite_CanRangeRaceSpend(151, 900, 100, 100));
}

TEST(FavoriteRulesTest, MoreFavoritesUpToHalfOfTheArmy) {
    EXPECT_EQ(Favorite_GetBuildWeight(5, 10, 0, 0), 15);
    EXPECT_EQ(Favorite_GetBuildWeight(1, 10, 40, 100), 10);
    EXPECT_EQ(Favorite_GetBuildWeight(1, 10, 50, 100), 1);
    /* a unit that is no choice for this target does not become one */
    EXPECT_EQ(Favorite_GetBuildWeight(0, 10, 0, 100), 0);
}
