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

#include "aistyle.hpp"

#include "enums.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"

namespace {

class AiStyleTest : public GameTest {
protected:
    void TearDown() override {
        AiStyle_ClearAll();
        GameTest::TearDown();
    }

    static void SetStyle(int32_t style) { AiStyle_SetTeam(PLAYER_TEAM_GREEN, AiStyle_GetDefaultConfig(style)); }
};

TEST_F(AiStyleTest, NamesGoBothWays) {
    for (int32_t style = AI_STYLE_TURTLE; style < AI_STYLE_COUNT; ++style) {
        EXPECT_EQ(AiStyle_Find(AiStyle_GetName(style)), style);
    }

    EXPECT_EQ(AiStyle_Find("RUSH"), AI_STYLE_RUSH);
    EXPECT_EQ(AiStyle_Find("nothing like it"), AI_STYLE_NONE);
    EXPECT_STREQ(AiStyle_GetName(-1), "none");
    EXPECT_STREQ(AiStyle_GetName(AI_STYLE_COUNT), "none");
}

TEST_F(AiStyleTest, TeamsWithoutAStylePlayAsBefore) {
    EXPECT_EQ(AiStyle_GetStyle(PLAYER_TEAM_GREEN), AI_STYLE_NONE);
    EXPECT_EQ(AiStyle_GetUnitWeightPercent(PLAYER_TEAM_GREEN, TANK), 100);
    EXPECT_EQ(AiStyle_GetFirstFactory(PLAYER_TEAM_GREEN), INVALID_ID);
    EXPECT_FALSE(AiStyle_IsAttackHeld(PLAYER_TEAM_GREEN));
    EXPECT_FALSE(AiStyle_IsRaidTarget(PLAYER_TEAM_GREEN, MININGST));
    EXPECT_EQ(AiStyle_GetStyle(-1), AI_STYLE_NONE);
    EXPECT_EQ(AiStyle_GetStyle(PLAYER_TEAM_MAX), AI_STYLE_NONE);
}

TEST_F(AiStyleTest, TurtleHoldsItsAttackUntilItsTurn) {
    SetStyle(AI_STYLE_TURTLE);

    GameManager_TurnCounter = 99;
    EXPECT_TRUE(AiStyle_IsAttackHeld(PLAYER_TEAM_GREEN));
    GameManager_TurnCounter = 100;
    EXPECT_FALSE(AiStyle_IsAttackHeld(PLAYER_TEAM_GREEN));
    EXPECT_FALSE(AiStyle_IsAttackHeld(PLAYER_TEAM_BLUE));
}

TEST_F(AiStyleTest, StylesPreferTheirUnitsAndFactories) {
    SetStyle(AI_STYLE_AIR);
    EXPECT_GT(AiStyle_GetUnitWeightPercent(PLAYER_TEAM_GREEN, BOMBER), 100);
    EXPECT_LT(AiStyle_GetUnitWeightPercent(PLAYER_TEAM_GREEN, TANK), 100);
    EXPECT_EQ(AiStyle_GetFirstFactory(PLAYER_TEAM_GREEN), AIRPLT);
    EXPECT_TRUE(AiStyle_IsForcedStrategy(PLAYER_TEAM_GREEN, AI_STRATEGY_AIR));

    SetStyle(AI_STYLE_NAVAL);
    EXPECT_GT(AiStyle_GetUnitWeightPercent(PLAYER_TEAM_GREEN, CORVETTE), 100);
    EXPECT_EQ(AiStyle_GetFirstFactory(PLAYER_TEAM_GREEN), SHIPYARD);

    SetStyle(AI_STYLE_RUSH);
    EXPECT_GT(AiStyle_GetUnitWeightPercent(PLAYER_TEAM_GREEN, TANK), 100);
    EXPECT_TRUE(AiStyle_IsForcedStrategy(PLAYER_TEAM_GREEN, AI_STRATEGY_TANK_HORDE));
}

TEST_F(AiStyleTest, RaidingIsAnOption) {
    AiStyleConfig config = AiStyle_GetDefaultConfig(AI_STYLE_RUSH);

    AiStyle_SetTeam(PLAYER_TEAM_GREEN, config);
    EXPECT_FALSE(AiStyle_IsRaidTarget(PLAYER_TEAM_GREEN, MININGST));

    config.raid = true;
    AiStyle_SetTeam(PLAYER_TEAM_GREEN, config);
    EXPECT_TRUE(AiStyle_IsRaidTarget(PLAYER_TEAM_GREEN, MININGST));
    EXPECT_FALSE(AiStyle_IsRaidTarget(PLAYER_TEAM_GREEN, TANK));
}

}  // namespace
