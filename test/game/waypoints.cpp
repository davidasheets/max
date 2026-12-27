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

#include "waypoints.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"
#include "remote.hpp"

namespace {

class WaypointsTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        Waypoints_ClearAll();
        unit = AddUnit(TANK, PLAYER_TEAM_RED, 1, 10, 10);
    }

    void TearDown() override {
        Waypoints_ClearAll();
        GameTest::TearDown();
    }

    SmartPointer<UnitInfo> unit;
};

TEST_F(WaypointsTest, AddAndToggle) {
    Waypoints_Add(unit.Get(), Point(1, 1));
    Waypoints_Add(unit.Get(), Point(1, 1));
    EXPECT_EQ(Waypoints_Get(unit.Get()).size(), 1u);

    EXPECT_TRUE(Waypoints_Toggle(unit.Get(), Point(2, 2)));
    EXPECT_FALSE(Waypoints_Toggle(unit.Get(), Point(1, 1)));
    ASSERT_EQ(Waypoints_Get(unit.Get()).size(), 1u);
    EXPECT_EQ(Waypoints_Get(unit.Get())[0], Point(2, 2));

    EXPECT_FALSE(Waypoints_Toggle(unit.Get(), Point(2, 2)));
    EXPECT_FALSE(Waypoints_Has(unit.Get()));
    EXPECT_FALSE(Waypoints_Toggle(nullptr, Point(2, 2)));
}

TEST_F(WaypointsTest, NotInNetworkGames) {
    EXPECT_TRUE(Waypoints_IsOn());
    Remote_IsNetworkGame = true;
    EXPECT_FALSE(Waypoints_IsOn());
    Remote_IsNetworkGame = false;
    Set("shift_waypoints", 0);
    EXPECT_FALSE(Waypoints_IsOn());
}

TEST_F(WaypointsTest, AMovingUnitKeepsThemAnotherOrderEndsThem) {
    Waypoints_Add(unit.Get(), Point(1, 1));

    unit->SetOrder(ORDER_MOVE);
    Waypoints_Tick();
    EXPECT_TRUE(Waypoints_Has(unit.Get()));

    unit->SetOrder(ORDER_BUILD);
    Waypoints_Tick();
    EXPECT_FALSE(Waypoints_Has(unit.Get()));
}

/* it takes no order: before, its waypoints were used up by orders that were refused */
TEST_F(WaypointsTest, ADisabledUnitKeepsThem) {
    Waypoints_Add(unit.Get(), Point(1, 1));
    unit->SetDisabled(true);
    Waypoints_Tick();
    EXPECT_EQ(Waypoints_Get(unit.Get()).size(), 1u);
}

TEST_F(WaypointsTest, TheyWaitForTheTurnOfTheTeam) {
    Waypoints_Add(unit.Get(), Point(10, 10));
    Waypoints_Add(unit.Get(), Point(1, 1));
    GameManager_ActiveTurnTeam = PLAYER_TEAM_GREEN;
    Waypoints_Tick();

    /* the square it stands on is done */
    ASSERT_EQ(Waypoints_Get(unit.Get()).size(), 1u);
    EXPECT_EQ(Waypoints_Get(unit.Get())[0], Point(1, 1));
}

TEST_F(WaypointsTest, LostUnitsLoseThem) {
    Waypoints_Add(unit.Get(), Point(1, 1));
    unit->hits = 0;
    Waypoints_Tick();
    EXPECT_FALSE(Waypoints_Has(unit.Get()));
}

TEST_F(WaypointsTest, SaveAndLoad) {
    Waypoints_Add(unit.Get(), Point(1, 2));
    Waypoints_Add(unit.Get(), Point(3, 4));

    const std::string state = Waypoints_SaveState();

    Waypoints_ClearAll();
    EXPECT_TRUE(Waypoints_LoadState(state));
    ASSERT_EQ(Waypoints_Get(unit.Get()).size(), 2u);
    EXPECT_EQ(Waypoints_Get(unit.Get())[1], Point(3, 4));

    EXPECT_FALSE(Waypoints_LoadState("{broken"));
    EXPECT_FALSE(Waypoints_LoadState("{}"));
    EXPECT_FALSE(Waypoints_Has(unit.Get()));
}

}  // namespace
