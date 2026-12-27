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
#include "units_manager.hpp"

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

/* The first cover against early rushes (item 364) with real units. */
class AiFirstCoverTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        AiOpening_Clear();
        AiPlayer_Teams[PLAYER_TEAM_GREEN].Init(PLAYER_TEAM_GREEN);
        AiPlayer_Teams[PLAYER_TEAM_GREEN].SetStrategy(AI_STRATEGY_CREEPER);
        GameManager_TurnCounter = 1;
    }

    void TearDown() override {
        AiOpening_Clear();
        AiPlayer_Teams[PLAYER_TEAM_GREEN].Init(PLAYER_TEAM_GREEN);
        AiPlayer_Teams[PLAYER_TEAM_GREEN].SetStrategy(AI_STRATEGY_RANDOM);
        RealUnitsTest::TearDown();
    }
};

TEST_F(AiFirstCoverTest, OnlyBuilderAndCreeperBuildIt) {
    for (const int32_t strategy : {AI_STRATEGY_DEFENSIVE, AI_STRATEGY_APEX, AI_STRATEGY_BUILDER, AI_STRATEGY_CREEPER}) {
        const bool has_cover = strategy == AI_STRATEGY_BUILDER || strategy == AI_STRATEGY_CREEPER;

        AiPlayer_Teams[PLAYER_TEAM_GREEN].Init(PLAYER_TEAM_GREEN);
        AiPlayer_Teams[PLAYER_TEAM_GREEN].SetStrategy(strategy);

        EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, GUNTURRT), has_cover ? 4 : 0) << strategy;
        EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, ANTIMSSL), has_cover ? 2 : 0) << strategy;
        EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, RADAR), has_cover ? 2 : 0) << strategy;
        EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, HABITAT), 0) << strategy;
        EXPECT_FALSE(AiOpening_IsFastMine(PLAYER_TEAM_GREEN, MININGST)) << strategy;
    }

    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_ALIEN, GUNTURRT), 0);
}

TEST_F(AiFirstCoverTest, ItEndsWithTheSecondGunTurretOrTurn40) {
    const auto first = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 1, 10, 10);
    const auto radar = AddReal(RADAR, PLAYER_TEAM_GREEN, 2, 12, 10);

    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, GUNTURRT), 4);
    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, RADAR), 0);

    const auto second = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 3, 14, 10);

    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, GUNTURRT), 0);
    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, ANTIMSSL), 2);

    GameManager_TurnCounter = 41;
    EXPECT_EQ(AiOpening_GetFirstCoverRate(PLAYER_TEAM_GREEN, ANTIMSSL), 0);
}

TEST_F(AiFirstCoverTest, EveryTurretCountsOnce) {
    const auto standing = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 1, 10, 10);
    const auto finished = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 12, 10);
    const auto done = AddReal(ENGINEER, PLAYER_TEAM_GREEN, 3, 12, 10);
    const auto at_work = AddReal(ENGINEER, PLAYER_TEAM_GREEN, 4, 14, 10);
    const auto waiting = AddReal(ENGINEER, PLAYER_TEAM_GREEN, 5, 16, 10);
    const auto enemy = AddReal(GUNTURRT, PLAYER_TEAM_RED, 6, 20, 10);
    ResourceID unit_type = GUNTURRT;

    /* the engineer that is done has no build list any more, its turret waits for it to drive away */
    finished->SetOrder(ORDER_IDLE);
    finished->SetParent(done.Get());
    done->SetParent(finished.Get());
    done->SetOrder(ORDER_BUILD);
    done->SetOrderState(ORDER_STATE_UNIT_READY);

    SmartObjectArray<ResourceID> build_list;

    build_list.PushBack(&unit_type);
    at_work->SetBuildList(build_list);
    at_work->SetOrder(ORDER_BUILD);
    at_work->SetOrderState(ORDER_STATE_BUILD_IN_PROGRESS);

    EXPECT_EQ(AiOpening_CountBuildings(PLAYER_TEAM_GREEN, GUNTURRT), 3);
    EXPECT_EQ(AiOpening_CountBuildings(PLAYER_TEAM_GREEN, RADAR), 0);
    EXPECT_EQ(AiOpening_CountBuildings(PLAYER_TEAM_RED, GUNTURRT), 1);

    done->SetParent(nullptr);
    finished->SetParent(nullptr);
}

TEST_F(AiFirstCoverTest, AnEnemyNearTheBaseRaisesTheAlarm) {
    const auto mine = AddReal(MININGST, PLAYER_TEAM_GREEN, 1, 10, 10);
    const auto scout = AddReal(SCOUT, PLAYER_TEAM_RED, 2, 20, 14);

    UnitsManager_TeamInfo[PLAYER_TEAM_RED].team_type = TEAM_TYPE_COMPUTER;
    EXPECT_FALSE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));

    Show(*scout, PLAYER_TEAM_GREEN);
    GameManager_TurnCounter = 2;
    EXPECT_TRUE(AiOpening_NeedsCover(PLAYER_TEAM_GREEN));

    const std::string state = AiOpening_SaveState();

    EXPECT_TRUE(AiOpening_LoadState(state));
    EXPECT_EQ(AiOpening_SaveState(), state);
    /* saves of AI version 64 also have the place of the enemy */
    EXPECT_TRUE(AiOpening_LoadState(
        R"({"1":{"turn":5,"alarm_turn":4,"cover_turns":2,"needs_cover":1,"enemy":[20,14]}})"));
    EXPECT_EQ(AiOpening_GetCoverTurns(PLAYER_TEAM_GREEN), 2);
}

}  // namespace
