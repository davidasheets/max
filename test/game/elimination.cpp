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


#include "elimination.hpp"

#include <nlohmann/json.hpp>

#include "gametest.hpp"
#include "repairupgrade.hpp"
#include "units_manager.hpp"

namespace {

class EliminationTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        Elimination_InitOff();

        /* a computer player without units would be eliminated with a message on the screen */
        for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
            if (team != PLAYER_TEAM_RED) {
                UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_NONE;
            }
        }
    }

    void TearDown() override {
        Elimination_InitOff();
        GameTest::TearDown();
    }

    static int32_t GetCounter(uint16_t team) {
        return nlohmann::json::parse(Elimination_SaveState())["counters"][team].get<int32_t>();
    }
};

TEST_F(EliminationTest, OffCountsNothing) {
    EXPECT_FALSE(Elimination_IsOn());
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);
}

TEST_F(EliminationTest, ATeamWithFewUnitsAndNothingElseIsCounted) {
    Elimination_SetRules(2, 10, true);
    AddUnit(TANK, PLAYER_TEAM_RED, 1);
    AddUnit(TANK, PLAYER_TEAM_RED, 2);

    Elimination_EndTurn();
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 2);

    /* one unit more and it is back */
    AddUnit(TANK, PLAYER_TEAM_RED, 3);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);
}

TEST_F(EliminationTest, ABuilderOrABuildingKeepsATeamAlive) {
    Elimination_SetRules(5, 10, true);

    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);

    AddUnit(ENGINEER, PLAYER_TEAM_RED, 1);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);

    UnitsManager_MobileLandSeaUnits.Clear();
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);

    AddBuilding(POWGEN, PLAYER_TEAM_RED, 2);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);
}

TEST_F(EliminationTest, TurretsAreUnitsAndRoadsAreNothing) {
    Elimination_SetRules(1, 10, true);

    AddBuilding(GUNTURRT, PLAYER_TEAM_RED, 1);
    AddBuilding(ROAD, PLAYER_TEAM_RED, 2);
    AddBuilding(CNCT_4W, PLAYER_TEAM_RED, 3);
    AddBuilding(LANDMINE, PLAYER_TEAM_RED, 4);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);

    AddBuilding(RADAR, PLAYER_TEAM_RED, 5);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);
}

TEST_F(EliminationTest, UnitsOfOtherTeamsDoNotCount) {
    Elimination_SetRules(1, 10, true);
    AddUnit(ENGINEER, PLAYER_TEAM_GREEN, 1);
    AddBuilding(POWGEN, PLAYER_TEAM_GREEN, 2);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);
}

TEST_F(EliminationTest, PeoplePlayOnUnlessTheRuleIsForThemToo) {
    Elimination_SetRules(1, 1, false);
    AddUnit(TANK, PLAYER_TEAM_RED, 1);
    Elimination_EndTurn();
    Elimination_EndTurn();

    EXPECT_EQ(UnitsManager_MobileLandSeaUnits.GetCount(), 1u);
    EXPECT_EQ(UnitsManager_TeamInfo[PLAYER_TEAM_RED].team_type, TEAM_TYPE_PLAYER);
}

TEST_F(EliminationTest, RulesStayInTheirLimitsAndOffForgetsTheCount) {
    Elimination_SetRules(1000, 0, true);
    EXPECT_EQ(Elimination_GetUnits(), ELIMINATION_MAX_UNITS);
    EXPECT_EQ(Elimination_GetTurns(), 1);

    Elimination_SetRules(1, 10, true);
    Elimination_EndTurn();
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);
    Elimination_SetRules(0, 10, true);
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 0);
}

TEST_F(EliminationTest, OriginalGameSwitchesItOff) {
    Elimination_SetRules(1, 10, true);
    EXPECT_TRUE(Elimination_IsOn());
    OriginalGame_SetOn(true);
    EXPECT_FALSE(Elimination_IsOn());
    OriginalGame_SetOn(false);
}

TEST_F(EliminationTest, SaveAndLoad) {
    Elimination_SetRules(3, 4, true);
    Elimination_EndTurn();

    const std::string state = Elimination_SaveState();

    Elimination_InitOff();
    EXPECT_TRUE(Elimination_LoadState(state));
    EXPECT_EQ(Elimination_GetUnits(), 3);
    EXPECT_EQ(Elimination_GetTurns(), 4);
    EXPECT_TRUE(Elimination_GetHumans());
    EXPECT_EQ(GetCounter(PLAYER_TEAM_RED), 1);
}

}  // namespace
