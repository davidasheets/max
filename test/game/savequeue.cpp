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


#include "savequeue.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"
#include "remote.hpp"
#include "units_manager.hpp"

namespace {

class SaveQueueTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        LoadGameData();
        SaveQueue_Cancel();
        unit = AddUnit(TANK, PLAYER_TEAM_RED, 1);
    }

    void Give(UnitOrderType order, UnitOrderStateType state) {
        unit->SetOrder(order);
        unit->SetOrderState(state);
    }

    SmartPointer<UnitInfo> unit;
};

TEST_F(SaveQueueTest, AQuietMomentOfThePlayerIsSafe) {
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
    EXPECT_EQ(SaveQueue_DescribeWait(), "");
    EXPECT_FALSE(SaveQueue_HasPending());
}

TEST_F(SaveQueueTest, ASaveWaitsForTheTurnOfAComputerPlayer) {
    GameManager_ActiveTurnTeam = PLAYER_TEAM_GREEN;
    EXPECT_FALSE(SaveQueue_IsSafeToSave());
    EXPECT_EQ(SaveQueue_DescribeWait(), "a computer player plays");

    UnitsManager_TeamInfo[PLAYER_TEAM_GREEN].team_type = TEAM_TYPE_PLAYER;
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
}

TEST_F(SaveQueueTest, WithSimultaneousMovesForAllOfThem) {
    GameManager_PlayMode = PLAY_MODE_SIMULTANEOUS_MOVES;

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        UnitsManager_TeamInfo[team].finished_turn = team != PLAYER_TEAM_BLUE && team != PLAYER_TEAM_RED;
    }

    EXPECT_FALSE(SaveQueue_IsSafeToSave());
    UnitsManager_TeamInfo[PLAYER_TEAM_BLUE].finished_turn = true;
    EXPECT_TRUE(SaveQueue_IsSafeToSave());

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        UnitsManager_TeamInfo[team].finished_turn = false;
    }
}

TEST_F(SaveQueueTest, ASaveWaitsForAUnitAtWork) {
    Give(ORDER_MOVE, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(SaveQueue_IsSafeToSave());
    EXPECT_NE(SaveQueue_DescribeWait().find("id 1 "), std::string::npos) << SaveQueue_DescribeWait();

    Give(ORDER_FIRE, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(SaveQueue_IsSafeToSave());
}

/* else a save would wait until the next turn whenever a unit ran out of movement */
TEST_F(SaveQueueTest, NotForAUnitThatRanOutOfMovementOrIsParked) {
    Give(ORDER_MOVE, ORDER_STATE_EXECUTING_ORDER);
    EXPECT_TRUE(SaveQueue_IsSafeToSave());

    Give(ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    unit->SetSentry(true);
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
    unit->SetDisabled(true);
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
}

TEST_F(SaveQueueTest, OffAndInNetworkGamesNothingWaits) {
    Give(ORDER_MOVE, ORDER_STATE_IN_PROGRESS);

    Set("safe_save", 0);
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
    Set("safe_save", 1);
    EXPECT_FALSE(SaveQueue_IsSafeToSave());

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(SaveQueue_IsOn());
    EXPECT_TRUE(SaveQueue_IsSafeToSave());
    Remote_IsNetworkGame = false;
}

}  // namespace
