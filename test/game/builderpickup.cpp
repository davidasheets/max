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


#include "builderpickup.hpp"

#include "gametest.hpp"
#include "repairupgrade.hpp"

/* A transport picks up a builder that waits in the building it finished (rule "transport_builders"). */

namespace {

class BuilderPickupTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        TransportBuilders_SetOn(true);
        mine = AddReal(MININGST, PLAYER_TEAM_RED, 1, 20, 20);
        mine->SetOrder(ORDER_IDLE);
        mine->SetOrderState(ORDER_STATE_BUILDING_READY);
        constructor = AddReal(CONSTRCT, PLAYER_TEAM_RED, 2, 20, 20);
        constructor->SetOrder(ORDER_BUILD);
        constructor->SetOrderState(ORDER_STATE_UNIT_READY);
        constructor->SetParent(mine.Get());
    }

    void TearDown() override {
        constructor->SetParent(nullptr);
        RealUnitsTest::TearDown();
    }

    static UnitInfo* Find(int32_t grid_x, int32_t grid_y, uint16_t team = PLAYER_TEAM_RED) {
        return BuilderPickup_GetWaitingBuilder(grid_x, grid_y, team);
    }

    SmartPointer<UnitInfo> mine;
    SmartPointer<UnitInfo> constructor;
};

TEST_F(BuilderPickupTest, EverySquareOfTheBuildingLeadsToTheBuilder) {
    for (int32_t x = 19; x <= 22; ++x) {
        for (int32_t y = 19; y <= 22; ++y) {
            const bool is_inside = x >= 20 && x <= 21 && y >= 20 && y <= 21;

            EXPECT_EQ(Find(x, y), is_inside ? constructor.Get() : nullptr) << x << "," << y;
            EXPECT_EQ(BuilderPickup_IsNextToBuilding(constructor.Get(), x, y), !is_inside) << x << "," << y;
        }
    }

    EXPECT_FALSE(BuilderPickup_IsNextToBuilding(constructor.Get(), 18, 20));
    EXPECT_FALSE(BuilderPickup_IsNextToBuilding(constructor.Get(), 23, 20));
}

TEST_F(BuilderPickupTest, OnlyWithTheRuleAndForTheOwnTeam) {
    EXPECT_EQ(Find(20, 20, PLAYER_TEAM_GREEN), nullptr);

    TransportBuilders_SetOn(false);
    EXPECT_EQ(Find(20, 20), nullptr);
}

TEST_F(BuilderPickupTest, NotWhileItStillBuilds) {
    constructor->SetOrderState(ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(BuilderPickup_IsWaiting(constructor.Get()));

    constructor->SetOrderState(ORDER_STATE_UNIT_READY);
    EXPECT_TRUE(BuilderPickup_IsWaiting(constructor.Get()));

    constructor->hits = 0;
    EXPECT_FALSE(BuilderPickup_IsWaiting(constructor.Get()));
    EXPECT_FALSE(BuilderPickup_IsWaiting(nullptr));
}

TEST_F(BuilderPickupTest, ASmallBuildingHasOneSquare) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_RED, 3, 30, 30);
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 4, 30, 30);

    turret->SetOrder(ORDER_IDLE);
    turret->SetOrderState(ORDER_STATE_BUILDING_READY);
    engineer->SetOrder(ORDER_BUILD);
    engineer->SetOrderState(ORDER_STATE_UNIT_READY);
    engineer->SetParent(turret.Get());

    EXPECT_EQ(Find(30, 30), engineer.Get());
    EXPECT_EQ(Find(31, 30), nullptr);
    EXPECT_TRUE(BuilderPickup_IsNextToBuilding(engineer.Get(), 31, 31));
    engineer->SetParent(nullptr);
}

TEST_F(BuilderPickupTest, ABuilderThatShrinksIntoTheTransportStillCounts) {
    constructor->PushOrder();
    constructor->SetOrder(ORDER_AWAIT_SCALING);
    constructor->SetOrderState(ORDER_STATE_INIT);
    EXPECT_FALSE(BuilderPickup_IsWaiting(constructor.Get()));
    EXPECT_TRUE(BuilderPickup_IsBeingPickedUp(constructor.Get()));
}

}  // namespace
