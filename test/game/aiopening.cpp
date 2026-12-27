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


#include "aiopening.hpp"

#include "aiplayer.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"

namespace {

class AiOpeningTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        /* a strategy looks up what can be built */
        LoadGameData();
        AiOpening_Clear();
        InitTeam(PLAYER_TEAM_GREEN, AI_STRATEGY_BUILDER);
        InitTeam(PLAYER_TEAM_BLUE, AI_STRATEGY_TANK_HORDE);
    }

    void TearDown() override {
        AiOpening_Clear();
        InitTeam(PLAYER_TEAM_GREEN, AI_STRATEGY_RANDOM);
        InitTeam(PLAYER_TEAM_BLUE, AI_STRATEGY_RANDOM);
        GameTest::TearDown();
    }

    /* a computer player before its first turn */
    static void InitTeam(uint16_t team, int32_t strategy) {
        AiPlayer_Teams[team].Init(team);
        AiPlayer_Teams[team].SetStrategy(strategy);
    }
};

TEST_F(AiOpeningTest, BuilderAndCreeperPlayByIt) {
    EXPECT_EQ(AiOpening_GetRules(PLAYER_TEAM_GREEN), OPENING_ALL);
    EXPECT_EQ(AiOpening_GetRules(PLAYER_TEAM_BLUE), OPENING_NONE);

    InitTeam(PLAYER_TEAM_BLUE, AI_STRATEGY_CREEPER);
    EXPECT_EQ(AiOpening_GetRules(PLAYER_TEAM_BLUE), OPENING_ALL);
}

TEST_F(AiOpeningTest, ATeamWithoutWeaponsNeedsTurrets) {
    GameManager_TurnCounter = 1;
    EXPECT_FALSE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));

    GameManager_TurnCounter = 40;
    EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));
    EXPECT_FALSE(AiOpening_NeedsCover(PLAYER_TEAM_BLUE));

    EXPECT_TRUE(AiOpening_IsUrgent(PLAYER_TEAM_GREEN, GUNTURRT));
    EXPECT_TRUE(AiOpening_IsUrgent(PLAYER_TEAM_GREEN, ANTIMSSL));
    EXPECT_FALSE(AiOpening_IsUrgent(PLAYER_TEAM_GREEN, HABITAT));
    EXPECT_FALSE(AiOpening_IsUrgent(PLAYER_TEAM_BLUE, GUNTURRT));
}

TEST_F(AiOpeningTest, ATurnIsLookedAtOnce) {
    GameManager_TurnCounter = 40;

    for (int32_t i = 0; i < 3; ++i) {
        EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));
    }

    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 1);
    GameManager_TurnCounter = 41;
    EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));
    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 2);

    AiOpening_Reset(PLAYER_TEAM_GREEN);
    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 0);
}

TEST_F(AiOpeningTest, SaveAndLoad) {
    GameManager_TurnCounter = 40;
    EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));

    const std::string state = AiOpening_SaveState();

    AiOpening_Clear();
    EXPECT_TRUE(AiOpening_LoadState(state));
    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 1);

    /* the loaded turn is not counted again */
    EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));
    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 1);
}

}  // namespace
