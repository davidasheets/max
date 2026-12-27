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


#include "ai.hpp"
#include "aibuildspeed.hpp"
#include "aieconomy.hpp"
#include "aiplayer.hpp"
#include "airangerace.hpp"
#include "aistealth.hpp"
#include "aistores.hpp"
#include "gametest.hpp"

/* What the strategies play by without test switches. A change of these values needs a new AI_VERSION. */

namespace {

class AiDefaultsTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        /* a computer player looks up what can be built */
        LoadGameData();
    }

    void TearDown() override {
        SetStrategy(AI_STRATEGY_RANDOM);
        GameTest::TearDown();
    }

    static void SetStrategy(int32_t strategy) {
        AiPlayer_Teams[PLAYER_TEAM_GREEN].Init(PLAYER_TEAM_GREEN);
        AiPlayer_Teams[PLAYER_TEAM_GREEN].SetStrategy(strategy);
    }
};

TEST_F(AiDefaultsTest, OnlyBuilderWantsMoreLaunchers) {
    for (const int32_t strategy : {AI_STRATEGY_DEFENSIVE, AI_STRATEGY_MISSILES, AI_STRATEGY_VANGUARD, AI_STRATEGY_APEX,
                                   AI_STRATEGY_SOVEREIGN, AI_STRATEGY_BUILDER, AI_STRATEGY_CREEPER}) {
        const bool is_builder = strategy == AI_STRATEGY_BUILDER;

        SetStrategy(strategy);
        EXPECT_EQ(AiPlayer_GetWantedLaunchers(PLAYER_TEAM_GREEN), is_builder ? 12 : 0) << strategy;
        EXPECT_EQ(AiPlayer_GetArmyPlants(PLAYER_TEAM_GREEN), is_builder ? 2 : 0) << strategy;
    }

    EXPECT_EQ(AiPlayer_GetWantedLaunchers(PLAYER_TEAM_ALIEN), 0);
    EXPECT_EQ(AiPlayer_GetArmyPlants(PLAYER_TEAM_ALIEN), 0);
}

TEST_F(AiDefaultsTest, BuilderAndCreeperRaceForRange) {
    for (const int32_t strategy : {AI_STRATEGY_DEFENSIVE, AI_STRATEGY_APEX, AI_STRATEGY_BUILDER, AI_STRATEGY_CREEPER}) {
        const bool is_racing = strategy == AI_STRATEGY_BUILDER || strategy == AI_STRATEGY_CREEPER;

        SetStrategy(strategy);
        EXPECT_EQ(AiPlayer_GetRangeRaceParts(PLAYER_TEAM_GREEN), is_racing ? AI_RANGE_RACE_DEFAULT : 0) << strategy;
    }
}

TEST_F(AiDefaultsTest, AllKeepWhatTheyMine) {
    for (const int32_t strategy : {AI_STRATEGY_DEFENSIVE, AI_STRATEGY_AIR, AI_STRATEGY_VANGUARD, AI_STRATEGY_APEX,
                                   AI_STRATEGY_SOVEREIGN, AI_STRATEGY_BUILDER, AI_STRATEGY_CREEPER}) {
        SetStrategy(strategy);
        EXPECT_EQ(AiEconomy_GetStoreRules(PLAYER_TEAM_GREEN), AI_STORES_ALL) << strategy;
    }

    EXPECT_EQ(AiEconomy_GetStoreRules(PLAYER_TEAM_ALIEN), AI_STORES_NONE);
}

class AiStoreSpeedTest : public RealUnitsTest {};

/* a store goes as fast as the builder can, unless the team never builds faster than x1 */
TEST_F(AiStoreSpeedTest, StoresGoFastUnlessX1Only) {
    const auto constructor = AddReal(CONSTRCT, PLAYER_TEAM_GREEN, 1, 10, 10);
    const AiEconomyTeamConfigs old_configs = AiEconomy_GetTeamConfigs();
    AiEconomyTeamConfigs configs = old_configs;
    AiEconomyConfig config = AiEconomy_GetConfig(PLAYER_TEAM_GREEN);

    constructor->storage = 40;

    config.values[AI_ECONOMY_BUILD_SPEED] = AI_BUILD_SPEED_ORIGINAL;
    configs.teams[PLAYER_TEAM_GREEN] = config;
    AiEconomy_SetTeamConfigs(configs);
    EXPECT_GT(AiBuildSpeed_Choose(constructor.Get(), ADUMP, 1), 1);

    config.values[AI_ECONOMY_BUILD_SPEED] = AI_BUILD_SPEED_X1_ONLY;
    configs.teams[PLAYER_TEAM_GREEN] = config;
    AiEconomy_SetTeamConfigs(configs);
    EXPECT_EQ(AiBuildSpeed_Choose(constructor.Get(), ADUMP, 1), 1);

    AiEconomy_SetTeamConfigs(old_configs);
}

class AiStealthTest : public RealUnitsTest {};

/* a submarine of the last game is no reason to build detectors in the next one */
TEST_F(AiStealthTest, ANewGameForgetsStealthThreats) {
    const auto building = AddReal(MININGST, PLAYER_TEAM_GREEN, 1, 10, 10);
    const auto submarine = AddReal(SUBMARNE, PLAYER_TEAM_RED, 2, 14, 10);
    const AiEconomyTeamConfigs old_configs = AiEconomy_GetTeamConfigs();
    AiEconomyTeamConfigs configs = old_configs;
    AiEconomyConfig config = AiEconomy_GetConfig(PLAYER_TEAM_GREEN);

    config.values[AI_ECONOMY_STEALTH_WATCH] = 1;
    configs.teams[PLAYER_TEAM_GREEN] = config;
    AiEconomy_SetTeamConfigs(configs);

    AiStealth_UnitSpotted(submarine.Get(), PLAYER_TEAM_GREEN);
    EXPECT_TRUE(AiStealth_IsThreatActive(PLAYER_TEAM_GREEN, AI_STEALTH_SEA));

    Ai_Init();
    AiEconomy_SetTeamConfigs(configs);
    EXPECT_FALSE(AiStealth_IsThreatActive(PLAYER_TEAM_GREEN, AI_STEALTH_SEA));

    AiEconomy_SetTeamConfigs(old_configs);
}

}  // namespace
