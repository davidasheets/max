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

#include "buildwait.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"
#include "hash.hpp"
#include "waypoints.hpp"

/* A build command for a builder that is moving is held until the move is over, and dropped when it is no longer wanted.
 */

namespace {

class BuildWaitTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        BuildWait_Clear();
        Waypoints_ClearAll();
        GameManager_IsMainMenuEnabled = true;
        old_state = GameManager_GameState;
        old_mode = GameManager_PlayMode;
        old_turn = GameManager_TurnCounter;
        old_team = GameManager_PlayerTeam;
        old_active = GameManager_ActiveTurnTeam;
        GameManager_GameState = GAME_STATE_8_IN_GAME;
        GameManager_PlayMode = PLAY_MODE_TURN_BASED;
        GameManager_PlayerTeam = PLAYER_TEAM_RED;
        GameManager_ActiveTurnTeam = PLAYER_TEAM_RED;

        builder = AddUnit(ENGINEER, PLAYER_TEAM_RED, 1, 10, 10);
        builder->flags |= MOBILE_LAND_UNIT | SELECTABLE;
        builder->x = 10 * 64 + 32;
        builder->y = 10 * 64 + 32;
        Hash_UnitHash.PushBack(builder.Get());
        GameManager_SelectedUnit = builder;
        Send(14, 10);
    }

    void TearDown() override {
        BuildWait_Clear();
        GameManager_SelectedUnit = nullptr;
        GameManager_GameState = old_state;
        GameManager_PlayMode = old_mode;
        GameManager_TurnCounter = old_turn;
        GameManager_PlayerTeam = old_team;
        GameManager_ActiveTurnTeam = old_active;
        GameTest::TearDown();
    }

    void Send(int32_t grid_x, int32_t grid_y) {
        builder->move_to_grid_x = grid_x;
        builder->move_to_grid_y = grid_y;
        builder->SetOrder(ORDER_MOVE);
        builder->SetOrderState(ORDER_STATE_IN_PROGRESS);
        builder->path = new GroundPath(grid_x, grid_y);
    }

    void StopAt(int32_t grid_x, int32_t grid_y) {
        builder->grid_x = grid_x;
        builder->grid_y = grid_y;
        builder->x = grid_x * 64 + 32;
        builder->y = grid_y * 64 + 32;
        builder->path = nullptr;
        /* the end of a move brings back the order before it, with its square */
        builder->move_to_grid_x = 0;
        builder->move_to_grid_y = 0;
        builder->SetOrder(ORDER_AWAIT);
        builder->SetOrderState(ORDER_STATE_EXECUTING_ORDER);
    }

    bool Hold(BuildWaitCommand kind) {
        return BuildWait_Hold(builder.Get(), kind, [this](UnitInfo*) { ++runs; });
    }

    /* the command as the main loop treats it, for some ticks */
    void Process(int32_t ticks) {
        for (int32_t i = 0; i < ticks; ++i) {
            BuildWait_Process(true);
        }
    }

    SmartPointer<UnitInfo> builder;
    int32_t runs{0};
    uint8_t old_state;
    uint8_t old_mode;
    int32_t old_turn;
    uint8_t old_team;
    uint8_t old_active;
};

TEST_F(BuildWaitTest, ABuilderAtRestGetsTheCommandAtOnce) {
    StopAt(10, 10);

    EXPECT_FALSE(Hold(BUILD_WAIT_MENU));
    EXPECT_FALSE(BuildWait_IsWaiting());
}

TEST_F(BuildWaitTest, RunsOnceWhenTheBuilderHasArrived) {
    ASSERT_TRUE(Hold(BUILD_WAIT_BUILD));
    Process(5);
    EXPECT_EQ(runs, 0);

    StopAt(14, 10);
    Process(BUILD_WAIT_REST_TICKS - 1);
    EXPECT_EQ(runs, 0);
    Process(1);
    EXPECT_EQ(runs, 1);
    EXPECT_FALSE(BuildWait_IsWaiting());
    Process(5);
    EXPECT_EQ(runs, 1);
}

/* only ticks of the game count, not the passes of the main loop between them */
TEST_F(BuildWaitTest, CountsTheTicksOfTheGame) {
    ASSERT_TRUE(Hold(BUILD_WAIT_MENU));

    for (int32_t i = 0; i < BUILD_WAIT_MAX_TICKS * 2; ++i) {
        ASSERT_EQ(BuildWait_Update(false), BUILD_WAIT_WAITS);
    }

    for (int32_t i = 1; i < BUILD_WAIT_MAX_TICKS; ++i) {
        ASSERT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);
    }

    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_TIMED_OUT);
}

/* a key builds where the player sent the builder or not at all, the menu can open anywhere */
TEST_F(BuildWaitTest, ABuilderThatStopsShortOnlyOpensTheMenu) {
    ASSERT_TRUE(Hold(BUILD_WAIT_BUILD));
    StopAt(12, 10);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_STOPPED_SHORT);

    Send(14, 10);
    ASSERT_TRUE(Hold(BUILD_WAIT_MENU));
    StopAt(12, 10);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_RUNS);
}

TEST_F(BuildWaitTest, ANewDestinationDropsTheCommand) {
    ASSERT_TRUE(Hold(BUILD_WAIT_MENU));
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);

    /* the new way is not found yet */
    Send(3, 3);
    builder->path = nullptr;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
}

/* the search ends the way next to a square that cannot be reached */
TEST_F(BuildWaitTest, TheWayMayEndNextToTheSquare) {
    builder->path = nullptr;
    ASSERT_TRUE(Hold(BUILD_WAIT_BUILD));
    Send(13, 10);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);

    StopAt(13, 10);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_RUNS);
}

TEST_F(BuildWaitTest, DroppedWhenThePlayerOrTheBuilderIsElsewhere) {
    ASSERT_TRUE(Hold(BUILD_WAIT_MENU));

    GameManager_SelectedUnit = nullptr;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    GameManager_SelectedUnit = builder;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_WAITS);

    ++GameManager_TurnCounter;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    --GameManager_TurnCounter;

    GameManager_GameState = GAME_STATE_9_END_TURN;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    GameManager_GameState = GAME_STATE_8_IN_GAME;

    GameManager_ActiveTurnTeam = PLAYER_TEAM_GREEN;
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    GameManager_ActiveTurnTeam = PLAYER_TEAM_RED;

    builder->SetDisabled(true);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    builder->SetDisabled(false);

    builder->SetOrder(ORDER_IDLE);
    EXPECT_EQ(BuildWait_Update(true), BUILD_WAIT_DROPPED);
    builder->SetOrder(ORDER_MOVE);

    builder->hits = 0;
    Process(1);
    EXPECT_FALSE(BuildWait_IsWaiting());
    EXPECT_EQ(runs, 0);
}

TEST_F(BuildWaitTest, ALostBuilderDropsTheCommand) {
    ASSERT_TRUE(Hold(BUILD_WAIT_MENU));
    Hash_UnitHash.Clear();

    Process(1);
    EXPECT_FALSE(BuildWait_IsWaiting());
    EXPECT_EQ(runs, 0);
}

TEST_F(BuildWaitTest, ANewerCommandTakesThePlace) {
    int32_t others = 0;

    ASSERT_TRUE(BuildWait_Hold(builder.Get(), BUILD_WAIT_MENU, [&others](UnitInfo*) { ++others; }));
    ASSERT_TRUE(Hold(BUILD_WAIT_BUILD));
    StopAt(14, 10);
    Process(5);

    EXPECT_EQ(others, 0);
    EXPECT_EQ(runs, 1);
}

}  // namespace
