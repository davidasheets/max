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


#include "idlecost.hpp"

#include <string>

#include "complex.hpp"
#include "economyreport.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "ignoredunits.hpp"
#include "teamunits.hpp"
#include "units_manager.hpp"

/* Item 342: what a turn left unused, for the economy report and the "Begin turn" message. */

namespace {

class IdleCostTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        EconomyReport_ClearHistory();
        IgnoredUnits_Clear();
        engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 10, 10);
        factory = AddReal(LANDPLT, PLAYER_TEAM_RED, 2, 20, 20);
    }

    void TearDown() override {
        EconomyReport_ClearHistory();
        IgnoredUnits_Clear();
        RealUnitsTest::TearDown();
    }

    SmartPointer<UnitInfo> engineer;
    SmartPointer<UnitInfo> factory;
};

TEST_F(IdleCostTest, CountsWhatHasNothingToDo) {
    AddReal(CONSTRCT, PLAYER_TEAM_RED, 3, 11, 10);
    AddReal(SURVEYOR, PLAYER_TEAM_RED, 4, 12, 10);
    AddReal(CONSTRCT, PLAYER_TEAM_GREEN, 5, 13, 10);

    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).builders, 2);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).factories, 1);
    /* any team, not only the one at the screen */
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_GREEN).builders, 1);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_GREEN).factories, 0);
}

TEST_F(IdleCostTest, BusyParkedAndIgnoredUnitsDoNotCount) {
    engineer->SetOrder(ORDER_BUILD);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).builders, 0);

    engineer->SetOrder(ORDER_AWAIT);
    engineer->SetSentry(true);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).builders, 0);

    engineer->SetSentry(false);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).builders, 1);

    EXPECT_TRUE(IgnoredUnits_Toggle(engineer.Get()));
    EXPECT_TRUE(IgnoredUnits_Toggle(factory.Get()));
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).builders, 0);
    EXPECT_EQ(IdleCost_Count(PLAYER_TEAM_RED).factories, 0);
}

TEST_F(IdleCostTest, TheHistoryAndTheMessage) {
    EXPECT_TRUE(IdleCost_GetMessage(PLAYER_TEAM_RED, 4).empty());

    EconomyReport_RecordTurn(4);

    EconomyStats stats = EconomyReport_GetHistory(PLAYER_TEAM_RED).back().stats;

    EXPECT_EQ(stats[ECONOMY_IDLE_BUILDERS], 1);
    EXPECT_EQ(stats[ECONOMY_IDLE_FACTORIES], 1);
    EXPECT_EQ(stats[ECONOMY_RAW_LOST], 0);

    /* the losses are known after the turn was recorded; another turn's are not taken */
    EconomyReport_SetLoss(PLAYER_TEAM_RED, 3, 99, 99);
    EXPECT_EQ(EconomyReport_GetCurrentStats(PLAYER_TEAM_RED)[ECONOMY_RAW_LOST], 0);

    EconomyReport_SetLoss(PLAYER_TEAM_RED, 4, 14, 3);
    stats = EconomyReport_GetCurrentStats(PLAYER_TEAM_RED);
    EXPECT_EQ(stats[ECONOMY_RAW_LOST], 14);
    EXPECT_EQ(stats[ECONOMY_FUEL_LOST], 3);

    EXPECT_EQ(IdleCost_GetMessage(PLAYER_TEAM_RED, 4),
              "Last turn: idle builders 1, idle factories 1, material lost 14.\n");
    EXPECT_TRUE(IdleCost_GetMessage(PLAYER_TEAM_RED, 5).empty());

    Set("idle_cost_message", 0);
    EXPECT_TRUE(IdleCost_GetMessage(PLAYER_TEAM_RED, 4).empty());
}

TEST_F(IdleCostTest, NoMessageAfterATurnWithoutWaste) {
    engineer->SetOrder(ORDER_BUILD);
    factory->SetOrder(ORDER_BUILD);
    EconomyReport_RecordTurn(4);

    EXPECT_TRUE(IdleCost_GetMessage(PLAYER_TEAM_RED, 4).empty());
}

/* what the stores took is subtracted from the stock of the complex, the rest is lost */
TEST_F(IdleCostTest, TheLossOfTheComplexes) {
    Complex* const complex = UnitsManager_TeamInfo[PLAYER_TEAM_RED].team_units->CreateComplex();

    EconomyReport_RecordTurn(4);

    complex->material = 14;
    complex->fuel = -2;
    IdleCost_RecordLoss(PLAYER_TEAM_RED, 4);

    EXPECT_EQ(EconomyReport_GetCurrentStats(PLAYER_TEAM_RED)[ECONOMY_RAW_LOST], 14);
    EXPECT_EQ(EconomyReport_GetCurrentStats(PLAYER_TEAM_RED)[ECONOMY_FUEL_LOST], 0);
}

TEST_F(IdleCostTest, SavedWithTheHistory) {
    EconomyReport_RecordTurn(4);
    EconomyReport_SetLoss(PLAYER_TEAM_RED, 4, 14, 3);

    const std::string text = EconomyReport_SaveState();

    EconomyReport_ClearHistory();
    ASSERT_TRUE(EconomyReport_LoadState(text));

    const EconomyStats& stats = EconomyReport_GetHistory(PLAYER_TEAM_RED).back().stats;

    EXPECT_EQ(stats[ECONOMY_IDLE_BUILDERS], 1);
    EXPECT_EQ(stats[ECONOMY_RAW_LOST], 14);
}

}  // namespace
