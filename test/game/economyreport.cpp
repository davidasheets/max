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


#include "economyreport.hpp"

#include "aidifficulty.hpp"
#include "gametest.hpp"
#include "units_manager.hpp"

namespace {

class EconomyReportTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        EconomyReport_ClearHistory();
        AiDifficulty_InitDefaults();
        engineer = AddUnit(ENGINEER, PLAYER_TEAM_RED, 1);
        engineer->flags |= MOBILE_LAND_UNIT | SELECTABLE;
    }

    void TearDown() override {
        EconomyReport_ClearHistory();
        AiDifficulty_InitDefaults();
        GameTest::TearDown();
    }

    static int32_t Count(EconomyMetric metric, uint16_t team = PLAYER_TEAM_RED) {
        return EconomyReport_GetTeamStats(team)[metric];
    }

    SmartPointer<UnitInfo> engineer;
};

TEST_F(EconomyReportTest, CountsBuildersAndTurretsOfTheTeam) {
    AddBuilding(GUNTURRT, PLAYER_TEAM_RED, 2);
    AddBuilding(ANTIMSSL, PLAYER_TEAM_RED, 3);
    AddBuilding(RADAR, PLAYER_TEAM_RED, 4);
    AddBuilding(GUNTURRT, PLAYER_TEAM_GREEN, 5);

    EXPECT_EQ(Count(ECONOMY_BUILDERS), 1);
    EXPECT_EQ(Count(ECONOMY_TURRETS), 2);
    EXPECT_EQ(Count(ECONOMY_BUILDERS, PLAYER_TEAM_GREEN), 0);
    EXPECT_EQ(Count(ECONOMY_TURRETS, PLAYER_TEAM_GREEN), 1);
}

TEST_F(EconomyReportTest, SentryCountsDisabledDoesNot) {
    engineer->SetSentry(true);
    EXPECT_EQ(Count(ECONOMY_BUILDERS), 1);

    engineer->SetDisabled(true);
    EXPECT_EQ(Count(ECONOMY_BUILDERS), 0);
}

TEST_F(EconomyReportTest, ABuildingThatIsPutDownDoesNotCountYet) {
    const auto turret = AddBuilding(GUNTURRT, PLAYER_TEAM_RED, 2);

    turret->SetOrder(ORDER_IDLE);
    turret->SetOrderState(ORDER_STATE_BUILDING_READY);
    EXPECT_EQ(Count(ECONOMY_TURRETS), 0);
}

TEST_F(EconomyReportTest, ATurnIsRecordedOnceAndOldOnesAreDropped) {
    EconomyReport_RecordTurn(1);
    EconomyReport_RecordTurn(1);
    ASSERT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_RED).size(), 1u);
    EXPECT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_RED)[0].stats[ECONOMY_BUILDERS], 1);

    for (int32_t turn = 2; turn <= ECONOMY_HISTORY_DEPTH + 5; ++turn) {
        EconomyReport_RecordTurn(turn);
    }

    const auto& history = EconomyReport_GetHistory(PLAYER_TEAM_RED);

    ASSERT_EQ(history.size(), static_cast<size_t>(ECONOMY_HISTORY_DEPTH));
    EXPECT_EQ(history.front().turn, 6);
    EXPECT_EQ(history.back().turn, ECONOMY_HISTORY_DEPTH + 5);
}

TEST_F(EconomyReportTest, OnlyTeamsInPlayAreRecorded) {
    UnitsManager_TeamInfo[PLAYER_TEAM_GREEN].team_type = TEAM_TYPE_ELIMINATED;
    UnitsManager_TeamInfo[PLAYER_TEAM_BLUE].team_type = TEAM_TYPE_NONE;
    EconomyReport_RecordTurn(1);

    EXPECT_TRUE(EconomyReport_GetHistory(PLAYER_TEAM_GREEN).empty());
    EXPECT_TRUE(EconomyReport_GetHistory(PLAYER_TEAM_BLUE).empty());
    EXPECT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_GRAY).size(), 1u);
    EXPECT_TRUE(EconomyReport_GetHistory(PLAYER_TEAM_MAX).empty());
}

TEST_F(EconomyReportTest, SaveAndLoad) {
    EconomyReport_RecordTurn(3);
    EconomyReport_RecordTurn(4);

    const std::string state = EconomyReport_SaveState();

    EconomyReport_ClearHistory();
    EXPECT_TRUE(EconomyReport_LoadState(state));
    ASSERT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_RED).size(), 2u);
    EXPECT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_RED)[1].turn, 4);
    EXPECT_EQ(EconomyReport_GetHistory(PLAYER_TEAM_RED)[1].stats[ECONOMY_BUILDERS], 1);
}

/* the mines of the two strongest computer players bring more than their values say */
TEST_F(EconomyReportTest, DifficultyFactorOfTheMines) {
    AiDifficulty_SetGameLevel(OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(EconomyReport_GetDifficultyFactor(PLAYER_TEAM_GREEN), 4);
    AiDifficulty_SetGameLevel(OPPONENT_TYPE_MASTER);
    EXPECT_EQ(EconomyReport_GetDifficultyFactor(PLAYER_TEAM_GREEN), 5);
    AiDifficulty_SetGameLevel(OPPONENT_TYPE_GOD);
    EXPECT_EQ(EconomyReport_GetDifficultyFactor(PLAYER_TEAM_GREEN), 6);
    EXPECT_EQ(EconomyReport_GetDifficultyFactor(PLAYER_TEAM_RED), 4);
}

}  // namespace
