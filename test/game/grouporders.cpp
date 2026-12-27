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


#include "access.hpp"
#include "gametest.hpp"
#include "units_manager.hpp"
#include "unitvalues.hpp"

/* What the units of a group do at the end of the turn: they go on to their own places in the formation around the
 * target of the leader, also when the leader has arrived already.
 */

namespace {

class GroupOrdersTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();

        /* sent to 7,41 with the others right of the leader */
        for (int32_t i = 0; i < 3; ++i) {
            units.push_back(AddReal(TANK, PLAYER_TEAM_RED, i + 1, 20 + i, 30));
            units[i]->attack_site = Point(20 + i, 30);
            units[i]->speed = 4;

            if (i) {
                units[i]->AssignUnitList(units[0].Get());
            }
        }

        units[0]->MoveToFrontInUnitList();
    }

    void TearDown() override {
        for (auto& unit : units) {
            unit->ClearUnitList();
        }

        units.clear();
        RealUnitsTest::TearDown();
    }

    static void Send(UnitInfo& unit, int32_t grid_x, int32_t grid_y) {
        unit.SetOrder(ORDER_MOVE);
        unit.SetOrderState(ORDER_STATE_EXECUTING_ORDER);
        unit.move_to_grid_x = grid_x;
        unit.move_to_grid_y = grid_y;
    }

    /* the move is over: the order beneath comes back with its own target, which was never set */
    static void Arrive(UnitInfo& unit, int32_t grid_x, int32_t grid_y) {
        unit.SetOrder(ORDER_AWAIT);
        unit.SetOrderState(ORDER_STATE_EXECUTING_ORDER);
        unit.grid_x = grid_x;
        unit.grid_y = grid_y;
        unit.move_to_grid_x = 0;
        unit.move_to_grid_y = 0;
    }

    static void EndTurn() { Access_RenewAttackOrders(UnitsManager_MobileLandSeaUnits, PLAYER_TEAM_RED); }

    static Point GetTarget(const UnitInfo& unit) { return Point(unit.move_to_grid_x, unit.move_to_grid_y); }

    std::vector<SmartPointer<UnitInfo>> units;
};

TEST_F(GroupOrdersTest, OnTheWayTheGroupKeepsItsFormation) {
    Send(*units[0], 7, 41);
    Send(*units[1], 8, 41);
    Send(*units[2], 30, 3);
    EndTurn();

    EXPECT_EQ(GetTarget(*units[1]), Point(8, 41));
    EXPECT_EQ(GetTarget(*units[2]), Point(9, 41));
}

/* issue 9 on GitHub: the others drove to the corner of the map */
TEST_F(GroupOrdersTest, WithoutItsLeaderTheOthersKeepTheirTargets) {
    Arrive(*units[0], 7, 41);
    Send(*units[1], 8, 41);
    Arrive(*units[2], 9, 41);
    EndTurn();

    EXPECT_EQ(units[1]->GetOrder(), ORDER_MOVE);
    EXPECT_EQ(units[1]->GetOrderState(), ORDER_STATE_NEW_ORDER);
    EXPECT_EQ(GetTarget(*units[1]), Point(8, 41));

    /* those that have arrived stay */
    EXPECT_EQ(units[0]->GetOrder(), ORDER_AWAIT);
    EXPECT_EQ(units[2]->GetOrder(), ORDER_AWAIT);
}

TEST_F(GroupOrdersTest, WhenAllHaveArrivedNobodyMoves) {
    for (int32_t i = 0; i < 3; ++i) {
        Arrive(*units[i], 7 + i, 41);
    }

    EndTurn();

    for (const auto& unit : units) {
        EXPECT_EQ(unit->GetOrder(), ORDER_AWAIT);
        EXPECT_EQ(unit->GetOrderState(), ORDER_STATE_EXECUTING_ORDER);
    }
}

/* aircraft get their orders from the same place, and a path of their own right after */
TEST_F(GroupOrdersTest, AircraftKeepTheirTargetsToo) {
    std::vector<SmartPointer<UnitInfo>> planes;

    for (int32_t i = 0; i < 2; ++i) {
        planes.push_back(AddReal(FIGHTER, PLAYER_TEAM_RED, 11 + i, 50 + i, 30));
        planes[i]->attack_site = Point(50 + i, 30);
        planes[i]->speed = 4;
    }

    planes[1]->AssignUnitList(planes[0].Get());
    planes[0]->MoveToFrontInUnitList();
    Arrive(*planes[0], 60, 41);
    Send(*planes[1], 61, 41);
    Access_GroupAttackOrder(planes[0].Get(), false);

    EXPECT_EQ(planes[0]->GetOrder(), ORDER_AWAIT);
    EXPECT_EQ(planes[1]->GetOrder(), ORDER_MOVE);
    EXPECT_EQ(GetTarget(*planes[1]), Point(61, 41));

    UnitsManager_PendingAirGroupLeader = nullptr;
    planes[1]->ClearUnitList();
}

/* the leader has reached its enemy, the others still go after it */
TEST_F(GroupOrdersTest, AChaseGoesOnWithoutTheLeader) {
    const auto enemy = AddReal(TANK, PLAYER_TEAM_GREEN, 9, 40, 30);

    Show(*enemy);
    Arrive(*units[0], 36, 30);
    Arrive(*units[2], 37, 30);
    Send(*units[1], 40, 30);
    units[1]->SetOrder(ORDER_MOVE_TO_ATTACK);
    units[1]->SetEnemy(enemy.Get());
    EndTurn();

    EXPECT_EQ(units[1]->GetOrder(), ORDER_MOVE_TO_ATTACK);
    EXPECT_EQ(units[1]->GetEnemy(), enemy.Get());
    EXPECT_EQ(GetTarget(*units[1]), Point(40, 30));
}

}  // namespace
