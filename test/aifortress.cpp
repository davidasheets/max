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

#include "aifortress.hpp"

#include <gtest/gtest.h>

TEST(AiFortressTest, CoverMapCountsTowersAndFindsTheGap) {
    AiCoverMap map;

    map.Reset(40, 30);
    map.AddTower(10, 10, 5);
    map.AddTower(12, 10, 5);

    EXPECT_EQ(map.GetCover(11, 10), 2);
    EXPECT_EQ(map.GetCover(5, 10), 1);
    EXPECT_EQ(map.GetCover(10, 16), 0);
    EXPECT_EQ(map.GetCover(-1, 0), 255);
    EXPECT_EQ(map.GetCover(40, 0), 255);

    /* every square within 3 is under both towers, one at 4 only under the first, one at 6 under none */
    EXPECT_EQ(map.GetLeastCover(10, 10, 3), 2);
    EXPECT_EQ(map.GetLeastCover(10, 10, 4), 1);
    EXPECT_EQ(map.GetLeastCover(10, 10, 6), 0);
}

TEST(AiFortressTest, RaidsPreferValuableNearUncoveredTargets) {
    EXPECT_EQ(AiFortress_GetRaidWorth(GUNTURRT), 0);
    EXPECT_EQ(AiFortress_GetRaidWorth(CNCT_4W), 0);
    EXPECT_EQ(AiFortress_GetRaidWorth(TANK), 0);
    EXPECT_GT(AiFortress_GetRaidWorth(MININGST), AiFortress_GetRaidWorth(RADAR));

    EXPECT_GT(AiFortress_GetRaidScore(100, 10, 0), AiFortress_GetRaidScore(100, 20, 0));
    EXPECT_GT(AiFortress_GetRaidScore(80, 10, 0), AiFortress_GetRaidScore(100, 10, 1));
    EXPECT_LT(AiFortress_GetRaidScore(0, 0, 0), AiFortress_GetRaidScore(40, 200, 3));
}

TEST(AiFortressTest, BatteriesPreferNearTowers) {
    EXPECT_EQ(AiBattery_GetTargetWorth(MININGST), 0);
    EXPECT_EQ(AiBattery_GetTargetWorth(MISSLLCH), 0);
    EXPECT_GT(AiBattery_GetTargetWorth(ANTIMSSL), AiBattery_GetTargetWorth(GUNTURRT));
    EXPECT_GT(AiBattery_GetTargetWorth(GUNTURRT), AiBattery_GetTargetWorth(RADAR));

    EXPECT_GT(AiBattery_GetTargetScore(80, 5), AiBattery_GetTargetScore(80, 9));
    EXPECT_GT(AiBattery_GetTargetScore(80, 5), AiBattery_GetTargetScore(100, 15));
}

TEST(AiFortressTest, WaysGoAroundClosedSquares) {
    /* 5 x 3 squares, column by column: a wall at x = 2 with a gap at y = 2 */
    const std::vector<uint8_t> costs{4, 4, 4, 4, 4, 4, 0, 0, 4, 4, 4, 4, 4, 4, 4};
    AiWayMap ways;

    ways.Search(costs, 5, 3, 0, 0, 1000);

    EXPECT_EQ(ways.GetLength(0, 0), 0);
    EXPECT_EQ(ways.GetLength(1, 0), 8);
    EXPECT_EQ(ways.GetLength(1, 1), 12);
    EXPECT_EQ(ways.GetLength(2, 0), -1);
    EXPECT_EQ(ways.GetLength(2, 2), 24);
    EXPECT_EQ(ways.GetLength(4, 0), 48);
    EXPECT_EQ(ways.GetLength(5, 0), -1);

    int32_t x = 4;
    int32_t y = 0;

    ways.GetStop(x, y, 30);
    EXPECT_EQ(x, 2);
    EXPECT_EQ(y, 2);

    ways.Search(costs, 5, 3, 0, 0, 30);
    EXPECT_EQ(ways.GetLength(4, 0), -1);

    /* a longer way is better than a square with danger, none where the unit could be destroyed */
    EXPECT_LT(AiBattery_GetSiteScore(40, 0, 20), AiBattery_GetSiteScore(20, 10, 20));
    EXPECT_EQ(AiBattery_GetSiteScore(0, 20, 20), -1);

    /* half of the choices until there are enough launchers, never where the team would not choose one */
    EXPECT_EQ(AiBattery_GetLauncherWeight(5, 60, 3, 12), 60);
    EXPECT_EQ(AiBattery_GetLauncherWeight(5, 60, 12, 12), 5);
    EXPECT_EQ(AiBattery_GetLauncherWeight(0, 60, 3, 12), 0);
}

TEST(AiFortressTest, FortressNeedsTowersAndCover) {
    EXPECT_TRUE(AiFortress_IsFortress(20, 100, 80));
    EXPECT_FALSE(AiFortress_IsFortress(7, 100, 100));
    EXPECT_FALSE(AiFortress_IsFortress(20, 100, 59));
    EXPECT_FALSE(AiFortress_IsFortress(20, 0, 0));
}

TEST(AiFortressTest, ArmyAgainstAFortressOutrangesIt) {
    EXPECT_GT(AiFortress_GetUnitWeightPercent(MISSLLCH, true), 100);
    EXPECT_LT(AiFortress_GetUnitWeightPercent(SCOUT, true), 100);
    EXPECT_GT(AiFortress_GetUnitWeightPercent(BOMBER, false), AiFortress_GetUnitWeightPercent(BOMBER, true));

    EXPECT_FALSE(AiFortress_IsTypeCapped(3, 0));
    EXPECT_TRUE(AiFortress_IsTypeCapped(4, 9));
    EXPECT_FALSE(AiFortress_IsTypeCapped(4, 10));

    EXPECT_GT(AiFortress_GetResearchPercent(RESEARCH_TOPIC_RANGE, 14, 17), 100);
    EXPECT_EQ(AiFortress_GetResearchPercent(RESEARCH_TOPIC_RANGE, 19, 17), 100);
    EXPECT_EQ(AiFortress_GetResearchPercent(RESEARCH_TOPIC_SPEED, 14, 17), 100);
}

TEST(AiWasteTest, ScoutsGrowWithTheArmy) {
    EXPECT_FALSE(AiWaste_IsScoutCapped(5, 0));
    EXPECT_TRUE(AiWaste_IsScoutCapped(6, 0));
    EXPECT_FALSE(AiWaste_IsScoutCapped(11, 60));
    EXPECT_TRUE(AiWaste_IsScoutCapped(12, 60));
}

TEST(AiWasteTest, EveryOtherLatePlantIsHeavy) {
    EXPECT_EQ(AiWaste_GetHeavyPlants(0), 0);
    EXPECT_EQ(AiWaste_GetHeavyPlants(3), 0);
    EXPECT_EQ(AiWaste_GetHeavyPlants(4), 1);
    EXPECT_EQ(AiWaste_GetHeavyPlants(9), 3);
}

TEST(AiWasteTest, RefineriesUseUpMinedAndStoredGold) {
    EXPECT_EQ(AiWaste_GetRefineriesWanted(20, 250, 5, 2), 6);
    EXPECT_EQ(AiWaste_GetRefineriesWanted(20, 10, 5, 2), 2);
    EXPECT_EQ(AiWaste_GetRefineriesWanted(0, 60, 5, 2), 2);
    EXPECT_EQ(AiWaste_GetRefineriesWanted(20, 250, 0, 1), 1);
}

TEST(AiFortressTest, RiskNeedsPatienceAndAnArmy) {
    EXPECT_FALSE(AiFortress_IsRiskDue(0, 100, 5000));
    EXPECT_FALSE(AiFortress_IsRiskDue(15, 14, 5000));
    EXPECT_FALSE(AiFortress_IsRiskDue(15, 15, 599));
    EXPECT_TRUE(AiFortress_IsRiskDue(15, 15, 600));

    EXPECT_LT(AiFortress_GetRequiredExchange(1.0f, true, false), AiFortress_GetRequiredExchange(1.0f, false, false));
    EXPECT_LT(AiFortress_GetRequiredExchange(1.0f, false, true), AiFortress_GetRequiredExchange(1.0f, false, false));
    EXPECT_GE(AiFortress_GetRequiredExchange(0.4f, false, false), AiFortress_GetRequiredExchange(1.0f, false, false));
}
