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

#include "autotransfer.hpp"

#include "footprint.hpp"
#include "gametest.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"

namespace {

class AutoTransferTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        AutoTransfer_Clear();
        AutoTransfer_SetOn(true);
    }
};

TEST_F(AutoTransferTest, OnlyTheBuildersOfThePlayer) {
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1).Get()));
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(MakeUnit(CONSTRCT, PLAYER_TEAM_RED, 2).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(MakeUnit(TANK, PLAYER_TEAM_RED, 3).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(MakeUnit(ENGINEER, PLAYER_TEAM_GREEN, 4).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(nullptr));
}

TEST_F(AutoTransferTest, NotInNetworkGamesOrWithTheRuleOff) {
    const auto builder = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));

    Remote_IsNetworkGame = false;
    AutoTransfer_SetOn(false);
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));
}

TEST_F(AutoTransferTest, TheSwitchOfABuilderCountsWithTheButtonOnly) {
    const auto builder = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);

    AutoTransfer_SetUnitSwitch(builder.Get(), false);
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(builder.Get()));

    AutoTransferButton_SetOn(true);
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));

    AutoTransfer_SetUnitSwitch(builder.Get(), true);
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(builder.Get()));
}

TEST_F(AutoTransferTest, SaveAndLoad) {
    const auto off = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);
    const auto on = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 2);

    AutoTransfer_SetUnitSwitch(off.Get(), false);

    const std::string state = AutoTransfer_SaveState();

    AutoTransfer_Clear();
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(off.Get()));

    EXPECT_TRUE(AutoTransfer_LoadState(state));
    EXPECT_FALSE(AutoTransfer_GetUnitSwitch(off.Get()));
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(on.Get()));

    EXPECT_FALSE(AutoTransfer_LoadState("[1, \"x\"]"));
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(off.Get()));
}

class AutoTransferSiteTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        AutoTransfer_Clear();
        AutoTransfer_SetOn(true);

        /* the constructor stands on the site under the building it has just left */
        center = AddReal(RESEARCH, PLAYER_TEAM_RED, 1, 20, 20);
        builder = AddReal(CONSTRCT, PLAYER_TEAM_RED, 2, 20, 22);
        builder->storage = 4;
        center->SetParent(builder.Get());
    }

    AutoTransferResult Request() const { return AutoTransfer_Request(builder.Get(), 60, &site); }

    void SetCenter(UnitOrderType order, UnitOrderStateType state) {
        center->SetOrder(order);
        center->SetOrderState(state);
    }

    SmartPointer<UnitInfo> center;
    SmartPointer<UnitInfo> builder;
    const Footprint site{20, 22, 2};
};

/* bug report 004: at x4 a research center costs 72 material, more than the constructor can ever hold */
TEST_F(AutoTransferSiteTest, AsksForNoMoreThanAFullLoad) {
    const int32_t load = builder->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);

    builder->SetBuildRate(1);

    const int32_t cost = AutoTransfer_GetItemCost(builder.Get(), RESEARCH);

    EXPECT_GT(cost, 0);
    EXPECT_LT(cost, load);

    builder->SetBuildRate(4);
    EXPECT_EQ(AutoTransfer_GetItemCost(builder.Get(), RESEARCH), load);
}

/* bug report 004: three constructors gave up their rows of research centers, the last building was still growing */
TEST_F(AutoTransferSiteTest, WaitsForTheBuildingThatIsAboutToJoin) {
    SetCenter(ORDER_IDLE, ORDER_STATE_BUILDING_READY);
    EXPECT_EQ(Request(), AUTO_TRANSFER_PENDING);

    SetCenter(ORDER_AWAIT_SCALING, ORDER_STATE_EXPAND);
    EXPECT_EQ(Request(), AUTO_TRANSFER_PENDING);

    SetCenter(ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
    EXPECT_EQ(Request(), AUTO_TRANSFER_NONE);
}

TEST_F(AutoTransferSiteTest, DoesNotWaitForABuildingWithAnotherBuilderInIt) {
    const auto other = AddReal(CONSTRCT, PLAYER_TEAM_RED, 3, 20, 20);

    center->SetParent(other.Get());
    SetCenter(ORDER_IDLE, ORDER_STATE_BUILDING_READY);
    EXPECT_EQ(Request(), AUTO_TRANSFER_NONE);
}

TEST_F(AutoTransferSiteTest, DoesNotWaitForABuildingFarAwayOrOfAnEnemy) {
    SetCenter(ORDER_AWAIT_SCALING, ORDER_STATE_EXPAND);

    center->team = PLAYER_TEAM_GREEN;
    EXPECT_EQ(Request(), AUTO_TRANSFER_NONE);

    center->team = PLAYER_TEAM_RED;
    center->grid_y = 10;
    EXPECT_EQ(Request(), AUTO_TRANSFER_NONE);
}

}  // namespace
