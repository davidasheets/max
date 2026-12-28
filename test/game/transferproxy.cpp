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

#include "transferproxy.hpp"

#include "complex.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "units_manager.hpp"

/* Transfers through units in between: the engineer at 10,10 (holds 40), other units to its right, then a store (50) */

namespace {

class TransferProxyTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        Set("transfer_proxy", 1);
        engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 10, 10);
        engineer->storage = 10;
    }

    void TearDown() override {
        Remote_IsNetworkGame = false;
        Set("transfer_proxy", 1);
        RealUnitsTest::TearDown();
    }

    static SmartPointer<UnitInfo> AddStore(uint32_t id, int32_t grid_x, int32_t grid_y, int32_t material,
                                           uint16_t team = PLAYER_TEAM_RED) {
        auto store = AddReal(ADUMP, team, id, grid_x, grid_y);

        store->storage = material;
        store->AttachToPrimaryComplex();

        return store;
    }

    static SmartPointer<UnitInfo> AddTruck(uint32_t id, int32_t grid_x, int32_t grid_y, int32_t material,
                                           ResourceID unit_type = SPLYTRCK, uint16_t team = PLAYER_TEAM_RED) {
        auto truck = AddReal(unit_type, team, id, grid_x, grid_y);

        truck->storage = material;

        return truck;
    }

    UnitInfo* Find(bool fill) { return GameManager_GetFillEmptyPartner(engineer.Get(), fill, amount); }

    static bool IsValid(const SmartPointer<UnitInfo>& unit, const SmartPointer<UnitInfo>& partner) {
        return UnitsManager_IsValidPartner(unit.Get(), partner.Get(), ORDER_TRANSFER);
    }

    /* the order as it is carried out */
    static void Transfer(const SmartPointer<UnitInfo>& unit, const SmartPointer<UnitInfo>& partner, int32_t cargo) {
        unit->transfer_cargo = cargo;
        unit->SetParent(partner.Get());
        unit->ProcessTransfer();
    }

    SmartPointer<UnitInfo> engineer;
    int32_t amount{-1};
};

TEST_F(TransferProxyTest, TheUnitInBetweenKeepsItsCargo) {
    const auto truck = AddTruck(2, 11, 10, 7);
    const auto store = AddStore(3, 12, 10, 50);

    ASSERT_EQ(Find(true), store.Get());
    EXPECT_EQ(amount, 30);
    ASSERT_TRUE(IsValid(engineer, store));
    Transfer(engineer, store, -amount);
    EXPECT_EQ(engineer->storage, 40);
    EXPECT_EQ(store->storage, 20);
    EXPECT_EQ(truck->storage, 7);

    ASSERT_EQ(Find(false), store.Get());
    EXPECT_EQ(amount, 30);
    Transfer(engineer, store, amount);
    EXPECT_EQ(engineer->storage, 10);
    EXPECT_EQ(store->storage, 50);
    EXPECT_EQ(truck->storage, 7);
}

TEST_F(TransferProxyTest, SeveralUnitsInARow) {
    const auto truck = AddTruck(2, 11, 11, 0);
    const auto constructor = AddTruck(3, 12, 12, 0, ENGINEER);
    const auto store = AddStore(4, 13, 12, 50);
    const auto far_truck = AddTruck(5, 14, 13, 9);

    EXPECT_EQ(Find(true), store.Get());
    EXPECT_TRUE(IsValid(engineer, store));
    EXPECT_TRUE(IsValid(store, engineer));
    /* unit to unit, but a store is no unit in between */
    EXPECT_TRUE(IsValid(engineer, constructor));
    EXPECT_FALSE(IsValid(engineer, far_truck));

    /* a gap */
    truck->hits = 0;
    EXPECT_EQ(Find(true), nullptr);
    EXPECT_FALSE(IsValid(engineer, store));
    EXPECT_FALSE(IsValid(engineer, constructor));
}

TEST_F(TransferProxyTest, OnlyUnitsThatCouldTransferThemselves) {
    const auto store = AddStore(2, 12, 10, 50);
    const auto truck = AddTruck(3, 11, 10, 5);

    EXPECT_TRUE(IsValid(engineer, store));

    truck->SetOrder(ORDER_MOVE);
    truck->SetOrderState(ORDER_STATE_IN_PROGRESS);
    EXPECT_FALSE(IsValid(engineer, store));

    truck->SetOrderState(ORDER_STATE_EXECUTING_ORDER);
    EXPECT_TRUE(IsValid(engineer, store));

    truck->SetOrder(ORDER_IDLE);
    EXPECT_FALSE(IsValid(engineer, store));

    /* another cargo, no cargo, another team */
    AddTruck(4, 11, 9, 5, FUELTRCK);
    AddTruck(5, 11, 11, 5, SCOUT);
    AddTruck(6, 11, 10, 5, SPLYTRCK, PLAYER_TEAM_GREEN);
    EXPECT_FALSE(IsValid(engineer, store));
    EXPECT_EQ(Find(true), nullptr);
}

TEST_F(TransferProxyTest, TheStoreNextToTheUnitComesFirst) {
    AddTruck(2, 11, 10, 0);

    const auto far_store = AddStore(3, 12, 10, 50);
    const auto near_store = AddStore(4, 9, 10, 5);

    EXPECT_EQ(Find(true), near_store.Get());
    EXPECT_EQ(amount, 5);

    /* it has nothing to give */
    near_store->storage = 0;
    EXPECT_EQ(Find(true), far_store.Get());
    EXPECT_EQ(amount, 30);

    /* neither has the other one */
    far_store->storage = 0;
    EXPECT_EQ(Find(true), near_store.Get());
    EXPECT_EQ(amount, 0);
}

TEST_F(TransferProxyTest, NotForComputersNetworkGamesOrWithTheSettingOff) {
    AddTruck(2, 11, 10, 0);

    const auto store = AddStore(3, 12, 10, 50);

    EXPECT_TRUE(IsValid(engineer, store));

    Set("transfer_proxy", 0);
    EXPECT_FALSE(IsValid(engineer, store));
    EXPECT_EQ(Find(true), nullptr);
    Set("transfer_proxy", 1);

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(IsValid(engineer, store));
    Remote_IsNetworkGame = false;

    UnitsManager_TeamInfo[PLAYER_TEAM_RED].team_type = TEAM_TYPE_COMPUTER;
    EXPECT_FALSE(IsValid(engineer, store));
    EXPECT_EQ(Find(true), nullptr);
}

TEST_F(TransferProxyTest, OtherOrdersAndAutomaticTransfersNeedTheUnitNextToIt) {
    const auto truck = AddTruck(2, 11, 10, 0);
    const auto store = AddStore(3, 12, 10, 50);
    const auto repair_unit = AddReal(REPAIR, PLAYER_TEAM_RED, 4, 10, 11);

    store->hits = 1;
    repair_unit->storage = 10;
    EXPECT_FALSE(UnitsManager_IsValidPartner(repair_unit.Get(), store.Get(), ORDER_REPAIR));
    /* a repair unit carries material, so it can transfer */
    EXPECT_TRUE(IsValid(repair_unit, store));

    EXPECT_EQ(GameManager_GetFillEmptyStorage(engineer.Get(), true, amount), nullptr);
    EXPECT_EQ(truck->storage, 0);
}

}  // namespace
