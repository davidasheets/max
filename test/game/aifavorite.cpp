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


#include "aifavorite.hpp"

#include "gametest.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"

namespace {

constexpr int32_t Launcher{1 << FAVORITE_UNIT_LAUNCHER};
constexpr int32_t Tank{1 << FAVORITE_UNIT_TANK};

class AiFavoriteTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        /* the log names the units */
        LoadGameData();
        Randomizer_SetSeed(1);
        AiFavorite_InitOff();
    }

    void TearDown() override {
        AiFavorite_InitOff();
        GameTest::TearDown();
    }

    static ResourceID Pick(uint16_t team, int32_t strategy = AI_STRATEGY_BUILDER, bool is_islands = false) {
        AiFavorite_BeginTurn(team, strategy, is_islands);

        return AiFavorite_Get(team);
    }
};

TEST_F(AiFavoriteTest, OffNobodyHasOne) {
    AiFavorite_SetRules(false, 100, 60, false, FAVORITE_UNITS_ALL);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), INVALID_ID);
}

TEST_F(AiFavoriteTest, AComputerPlayerPicksAnAllowedUnitAndKeepsIt) {
    AiFavorite_SetRules(true, 100, 60, false, Launcher);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), MISSLLCH);

    /* more units to choose from change nothing */
    AiFavorite_SetRules(true, 100, 60, false, FAVORITE_UNITS_ALL);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), MISSLLCH);

    /* a unit that is not allowed any more gives way to another one */
    AiFavorite_SetRules(true, 1, 60, false, Tank);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), TANK);
}

TEST_F(AiFavoriteTest, PeopleNetworkGamesAndOriginalGameHaveNone) {
    AiFavorite_SetRules(true, 100, 60, false, Launcher);
    EXPECT_EQ(Pick(PLAYER_TEAM_RED), INVALID_ID);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), MISSLLCH);

    OriginalGame_SetOn(true);
    EXPECT_EQ(AiFavorite_Get(PLAYER_TEAM_GREEN), INVALID_ID);
    OriginalGame_SetOn(false);

    Remote_IsNetworkGame = true;
    EXPECT_EQ(AiFavorite_Get(PLAYER_TEAM_GREEN), INVALID_ID);
    Remote_IsNetworkGame = false;
    EXPECT_EQ(AiFavorite_Get(PLAYER_TEAM_GREEN), MISSLLCH);
}

TEST_F(AiFavoriteTest, NothingAllowedStaysNothing) {
    AiFavorite_SetRules(true, 100, 60, false, Tank);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN, AI_STRATEGY_BUILDER, true), INVALID_ID);

    AiFavorite_SetRules(true, 100, 60, false, FAVORITE_UNITS_ALL);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN), INVALID_ID);
}

TEST_F(AiFavoriteTest, TheStrategyNamesTheUnitWhereItCan) {
    AiFavorite_SetRules(true, 100, 60, true, FAVORITE_UNITS_ALL);
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN, AI_STRATEGY_MISSILES), MISSLLCH);
    EXPECT_EQ(Pick(PLAYER_TEAM_BLUE, AI_STRATEGY_AIR), BOMBER);
    EXPECT_NE(Pick(PLAYER_TEAM_GRAY, AI_STRATEGY_BUILDER), INVALID_ID);

    /* a new strategy brings its unit */
    EXPECT_EQ(Pick(PLAYER_TEAM_GREEN, AI_STRATEGY_TANK_HORDE), TANK);
}

TEST_F(AiFavoriteTest, RulesStayInTheirLimits) {
    AiFavorite_SetRules(true, 0, 1000, false, 0xFFFF);
    EXPECT_EQ(AiFavorite_GetStoredValue("ai_favorite_chance"), 1);
    EXPECT_EQ(AiFavorite_GetGoldPercent(), 100);

    for (int32_t unit = 0; unit < FAVORITE_UNIT_COUNT; ++unit) {
        EXPECT_EQ(AiFavorite_GetStoredValue(AiFavorite_GetSettingName(unit)), 1);
    }
}

TEST_F(AiFavoriteTest, SaveAndLoad) {
    AiFavorite_SetRules(true, 100, 70, true, Launcher | Tank);
    const ResourceID favorite = Pick(PLAYER_TEAM_GREEN);
    const std::string state = AiFavorite_SaveState();

    AiFavorite_InitOff();
    EXPECT_TRUE(AiFavorite_LoadState(state));
    EXPECT_EQ(AiFavorite_Get(PLAYER_TEAM_GREEN), favorite);
    EXPECT_EQ(AiFavorite_GetGoldPercent(), 70);
    EXPECT_EQ(AiFavorite_GetStoredValue("ai_favorite_by_strategy"), 1);
    EXPECT_EQ(AiFavorite_GetStoredValue("ai_favorite_scout"), 0);
    EXPECT_EQ(AiFavorite_GetStoredValue("ai_favorite_tank"), 1);
}

}  // namespace
