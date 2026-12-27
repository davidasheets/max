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


#include "surveycoordination.hpp"

#include "gametest.hpp"
#include "repairupgrade.hpp"

namespace {

class SurveyCoordinationTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        SurveyCoordination_Clear();
        first = AddUnit(SURVEYOR, PLAYER_TEAM_RED, 1, 10, 10);
        second = AddUnit(SURVEYOR, PLAYER_TEAM_RED, 2, 40, 40);
    }

    void TearDown() override {
        SurveyCoordination_Clear();
        GameTest::TearDown();
    }

    SmartPointer<UnitInfo> first;
    SmartPointer<UnitInfo> second;
};

TEST_F(SurveyCoordinationTest, SquaresNearAnotherSurveyorAreWorse) {
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(40, 40)), SURVEY_COORDINATION_SPACING);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(42, 40)), SURVEY_COORDINATION_SPACING - 2);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(44, 40)), 0);
    /* its own square is not in its way */
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(10, 10)), 0);
}

TEST_F(SurveyCoordinationTest, SoAreSquaresNearItsDestination) {
    SurveyCoordination_Claim(second.Get(), Point(20, 20));
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(21, 20)), SURVEY_COORDINATION_SPACING - 1);
    EXPECT_EQ(SurveyCoordination_GetPenalty(second.Get(), Point(21, 20)), 0);

    /* a new claim takes the place of the old one */
    SurveyCoordination_Claim(second.Get(), Point(30, 30));
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(20, 20)), 0);

    SurveyCoordination_Release(second.Get());
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(30, 30)), 0);
}

TEST_F(SurveyCoordinationTest, ClaimsOfLostAndStoredSurveyorsEnd) {
    SurveyCoordination_Claim(second.Get(), Point(20, 20));
    second->hits = 0;
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(20, 20)), 0);

    /* the claim is gone for good */
    second->hits = 10;
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(20, 20)), 0);

    const auto transport = MakeUnit(CLNTRANS, PLAYER_TEAM_RED, 3);

    SurveyCoordination_Claim(second.Get(), Point(20, 20));
    second->SetParent(transport.Get());
    second->SetOrder(ORDER_IDLE);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(20, 20)), 0);
    second->SetParent(nullptr);
}

TEST_F(SurveyCoordinationTest, OtherTeamsDoNotCount) {
    const auto enemy = AddUnit(SURVEYOR, PLAYER_TEAM_GREEN, 3, 60, 60);

    SurveyCoordination_Claim(enemy.Get(), Point(20, 20));
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(60, 60)), 0);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(20, 20)), 0);
}

TEST_F(SurveyCoordinationTest, TheSwitchOfThePlayerAndOriginalGame) {
    Set("auto_survey_coordination", 0);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(40, 40)), 0);

    Set("auto_survey_coordination", 1);
    EXPECT_GT(SurveyCoordination_GetPenalty(first.Get(), Point(40, 40)), 0);

    OriginalGame_SetOn(true);
    EXPECT_EQ(SurveyCoordination_GetPenalty(first.Get(), Point(40, 40)), 0);
    OriginalGame_SetOn(false);
}

TEST_F(SurveyCoordinationTest, LanesOfTheOthers) {
    SurveyCoordination_ClaimLane(first.Get(), Point(1, 1), Point(1, 9));
    SurveyCoordination_ClaimLane(second.Get(), Point(5, 1), Point(5, 9));

    const auto lanes = SurveyCoordination_GetOtherLanes(first.Get());

    ASSERT_EQ(lanes.size(), 1u);
    EXPECT_EQ(lanes[0].first, Point(5, 1));
    EXPECT_EQ(lanes[0].second, Point(5, 9));

    SurveyCoordination_Claim(second.Get(), Point(5, 9));
    EXPECT_TRUE(SurveyCoordination_GetOtherLanes(first.Get()).empty());
}

TEST_F(SurveyCoordinationTest, SaveAndLoad) {
    SurveyCoordination_Claim(first.Get(), Point(20, 20));
    SurveyCoordination_ClaimLane(second.Get(), Point(5, 1), Point(5, 9));

    const std::string state = SurveyCoordination_SaveState();

    SurveyCoordination_Clear();
    EXPECT_TRUE(SurveyCoordination_LoadState(state));
    EXPECT_EQ(SurveyCoordination_GetOtherLanes(first.Get()).size(), 1u);
    EXPECT_EQ(SurveyCoordination_GetPenalty(second.Get(), Point(20, 20)), SURVEY_COORDINATION_SPACING);
}

}  // namespace
