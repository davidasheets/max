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
#include "complex.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "repairupgrade.hpp"

/* Where a builder takes material from and how much: the Fill and Empty buttons, fill on arrival, the T boxes of the
 * build menu and the auto transfer all ask GameManager_GetFillEmptyStorage(). An engineer holds 40, a store 50.
 */

namespace {

class MaterialsTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        AutoTransfer_Clear();
        AutoTransfer_SetOn(true);
        engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 1, 10, 10);
        engineer->storage = 10;
    }

    void TearDown() override {
        AutoTransfer_Clear();
        RealUnitsTest::TearDown();
    }

    /* a store in a complex of its own */
    static SmartPointer<UnitInfo> AddStore(uint32_t id, int32_t grid_x, int32_t grid_y, int32_t material,
                                           uint16_t team = PLAYER_TEAM_RED) {
        auto store = AddReal(ADUMP, team, id, grid_x, grid_y);

        store->storage = material;
        store->AttachToPrimaryComplex();

        return store;
    }

    UnitInfo* Find(bool fill, const Footprint* site = nullptr) {
        return GameManager_GetFillEmptyStorage(engineer.Get(), fill, amount, site);
    }

    SmartPointer<UnitInfo> engineer;
    int32_t amount{-1};
};

TEST_F(MaterialsTest, FillTakesWhatFitsOrWhatIsThere) {
    const auto store = AddStore(2, 11, 10, 50);

    EXPECT_EQ(Find(true), store.Get());
    EXPECT_EQ(amount, 30);

    store->storage = 12;
    EXPECT_EQ(Find(true), store.Get());
    EXPECT_EQ(amount, 12);
}

TEST_F(MaterialsTest, EmptyGivesWhatTheStoreHasRoomFor) {
    const auto store = AddStore(2, 11, 10, 20);

    EXPECT_EQ(Find(false), store.Get());
    EXPECT_EQ(amount, 10);

    store->storage = 46;
    EXPECT_EQ(Find(false), store.Get());
    EXPECT_EQ(amount, 4);
}

TEST_F(MaterialsTest, OnlyAnOwnComplexNextToTheBuilder) {
    AddStore(2, 13, 10, 50);
    AddStore(3, 10, 11, 50, PLAYER_TEAM_GREEN);
    EXPECT_EQ(Find(true), nullptr);
    EXPECT_EQ(amount, 0);
}

TEST_F(MaterialsTest, TheFullerOfTwoComplexes) {
    AddStore(2, 11, 10, 15);

    const auto fuller = AddStore(3, 9, 10, 25);

    EXPECT_EQ(Find(true), fuller.Get());
    EXPECT_EQ(amount, 25);

    /* the one with more room takes it back */
    EXPECT_NE(Find(false), fuller.Get());
}

TEST_F(MaterialsTest, AnyBuildingOfTheComplexWillDo) {
    const auto store = AddStore(2, 12, 10, 50);
    const auto generator = AddReal(POWGEN, PLAYER_TEAM_RED, 3, 11, 10);

    EXPECT_EQ(Find(true), nullptr);

    generator->connectors = CONNECTOR_EAST_TOP;
    generator->AttachToPrimaryComplex();
    ASSERT_EQ(generator->GetComplex(), store->GetComplex());
    EXPECT_EQ(Find(true), store.Get());
    EXPECT_EQ(amount, 30);
}

TEST_F(MaterialsTest, ASiteNextToTheComplexCountsForTheBuilderOnIt) {
    const auto store = AddStore(2, 12, 10, 50);
    const Footprint site{10, 10, 2};

    EXPECT_EQ(Find(true), nullptr);
    EXPECT_EQ(Find(true, &site), store.Get());
}

TEST_F(MaterialsTest, AnItemCostsTheSameWhateverTheBuilderHolds) {
    /* a gun turret takes 4 turns, an engineer uses 2 a turn */
    EXPECT_EQ(AutoTransfer_GetItemCost(engineer.Get(), GUNTURRT), 8);

    engineer->storage = 0;
    EXPECT_EQ(AutoTransfer_GetItemCost(engineer.Get(), GUNTURRT), 8);

    /* one turn at x4 */
    engineer->SetBuildRate(4);
    EXPECT_EQ(AutoTransfer_GetItemCost(engineer.Get(), GUNTURRT), 24);
}

TEST_F(MaterialsTest, TheAutoTransferWaitsForAStoreThatIsGiving) {
    EXPECT_EQ(AutoTransfer_Request(engineer.Get(), 30), AUTO_TRANSFER_NONE);

    const auto store = AddStore(2, 11, 10, 0);

    EXPECT_EQ(AutoTransfer_Request(engineer.Get(), 30), AUTO_TRANSFER_NONE);

    store->storage = 50;
    store->SetOrder(ORDER_TRANSFER);
    EXPECT_EQ(AutoTransfer_Request(engineer.Get(), 30), AUTO_TRANSFER_PENDING);

    AutoTransfer_SetOn(false);
    EXPECT_EQ(AutoTransfer_Request(engineer.Get(), 30), AUTO_TRANSFER_NONE);
}

}  // namespace
