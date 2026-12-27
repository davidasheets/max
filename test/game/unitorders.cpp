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

#include "game_manager.hpp"
#include "gametest.hpp"
#include "unitstate.hpp"

/* What the features of this version ask the order system of a unit. The order system came from upstream and may change
 * there again: these are the answers that the build menu, the build keys, the building sets, the waypoints and the
 * marks rely on.
 */

namespace {

class UnitOrdersTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        unit = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);
    }

    void Give(UnitOrderType order, UnitOrderStateType state) {
        unit->SetOrder(order);
        unit->SetOrderState(state);
    }

    SmartPointer<UnitInfo> unit;
};

/* a builder that ran out of movement on its way can build: "was still moving and has stopped" must not come */
TEST_F(UnitOrdersTest, AMoveThatRanOutOfMovementIsNotUnderWay) {
    unit->speed = 0;
    Give(ORDER_MOVE, ORDER_STATE_EXECUTING_ORDER);

    EXPECT_TRUE(unit->HasMoveOrder());
    EXPECT_FALSE(unit->IsMoveUnderWay());
    EXPECT_FALSE(UnitState_IsBusy(*unit));
}

TEST_F(UnitOrdersTest, AMoveOnItsWayIsUnderWay) {
    for (const UnitOrderStateType state : {ORDER_STATE_INIT, ORDER_STATE_IN_PROGRESS, ORDER_STATE_MOVE_INIT}) {
        Give(ORDER_MOVE, state);
        EXPECT_TRUE(unit->IsMoveUnderWay()) << static_cast<int32_t>(state);
        EXPECT_TRUE(UnitState_IsBusy(*unit)) << static_cast<int32_t>(state);
    }
}

/* sentry and disabled are flags of a unit at rest, a check for a unit that waits has to ask for them too */
TEST_F(UnitOrdersTest, SentryAndDisabledUnitsAwaitOrders) {
    EXPECT_FALSE(unit->IsOnSentry());
    EXPECT_FALSE(unit->IsDisabled());

    unit->SetSentry(true);
    EXPECT_EQ(unit->GetOrder(), ORDER_AWAIT);
    EXPECT_TRUE(unit->IsOnSentry());

    unit->SetSentry(false);
    unit->SetDisabled(true);
    EXPECT_EQ(unit->GetOrder(), ORDER_AWAIT);
    EXPECT_FALSE(unit->IsOnSentry());
    EXPECT_TRUE(unit->IsDisabled());
    EXPECT_TRUE(unit->IsHeldByDisable());
}

TEST_F(UnitOrdersTest, AUnitOnSentryThatDrivesIsNotAtRest) {
    unit->SetSentry(true);
    Give(ORDER_MOVE, ORDER_STATE_IN_PROGRESS);

    EXPECT_FALSE(unit->IsOnSentry());
    EXPECT_TRUE(unit->IsMoveUnderWay());
}

TEST_F(UnitOrdersTest, OrdersThatASaveWaitsFor) {
    for (const UnitOrderType order : {ORDER_FIRE, ORDER_EXPLODE, ORDER_ACTIVATE, ORDER_AWAIT_SCALING}) {
        Give(order, ORDER_STATE_IN_PROGRESS);
        EXPECT_TRUE(UnitState_IsBusy(*unit)) << static_cast<int32_t>(order);
    }

    Give(ORDER_BUILD, ORDER_STATE_BUILD_IN_PROGRESS);
    EXPECT_FALSE(UnitState_IsBusy(*unit));
}

TEST_F(UnitOrdersTest, OnlyAircraftAreInAnAirTransition) {
    Give(ORDER_LAND, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(UnitState_IsAirTransition(*unit));

    unit->flags |= MOBILE_AIR_UNIT;
    EXPECT_TRUE(UnitState_IsAirTransition(*unit));
    Give(ORDER_MOVE, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(UnitState_IsAirTransition(*unit));
}

/* what draws the circles also asks this to wipe them: half a circle stayed when a bulldozer began to clear */
TEST_F(UnitOrdersTest, AUnitAtWorkHasNoRangeCircles) {
    const uint16_t old_team = GameManager_PlayerTeam;

    GameManager_PlayerTeam = PLAYER_TEAM_RED;
    unit->SetVisibleToTeam(PLAYER_TEAM_RED, true);

    Give(ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    EXPECT_TRUE(GameManager_HasRangeIndicators(unit.Get()));
    Give(ORDER_BUILD, ORDER_STATE_BUILD_IN_PROGRESS);
    EXPECT_TRUE(GameManager_HasRangeIndicators(unit.Get()));
    Give(ORDER_CLEAR, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(GameManager_HasRangeIndicators(unit.Get()));
    Give(ORDER_MOVE, ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(GameManager_HasRangeIndicators(unit.Get()));

    Give(ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    unit->SetVisibleToTeam(PLAYER_TEAM_RED, false);
    EXPECT_FALSE(GameManager_HasRangeIndicators(unit.Get()));

    GameManager_PlayerTeam = old_team;
}

}  // namespace
