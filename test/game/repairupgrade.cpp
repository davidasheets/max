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


#include "repairupgrade.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"
#include "resource_manager.hpp"
#include "unitvalues.hpp"

/* Repair units upgrade the units next to them (rule "repair_upgrades"), paid from their own material. */

namespace {

class RepairUpgradeTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        RepairUpgrade_SetOn(true);
        /* what the player reads needs the window */
        GameManager_PlayerTeam = PLAYER_TEAM_BLUE;
        repair = AddReal(REPAIR, PLAYER_TEAM_RED, 1, 10, 10);
        repair->storage = 20;
        tank = AddReal(TANK, PLAYER_TEAM_RED, 2, 11, 10);
    }

    static void ImproveTanks() {
        Improve(TANK, PLAYER_TEAM_RED, ATTRIB_HITS, 30);
        Improve(TANK, PLAYER_TEAM_RED, ATTRIB_RANGE, 5);
    }

    bool CanUpgrade(const SmartPointer<UnitInfo>& unit) const {
        return RepairUpgrade_CanUpgrade(repair.Get(), unit.Get());
    }

    SmartPointer<UnitInfo> repair;
    SmartPointer<UnitInfo> tank;
};

TEST_F(RepairUpgradeTest, OnlyAUnitWithOldValues) {
    EXPECT_FALSE(CanUpgrade(tank));

    ImproveTanks();
    EXPECT_TRUE(CanUpgrade(tank));
    EXPECT_FALSE(CanUpgrade(AddReal(TANK, PLAYER_TEAM_RED, 3, 10, 11)));
}

TEST_F(RepairUpgradeTest, OnlyWithTheRule) {
    ImproveTanks();
    RepairUpgrade_SetOn(false);
    EXPECT_FALSE(CanUpgrade(tank));

    RepairUpgrade_SetOn(true);
    OriginalGame_SetOn(true);
    EXPECT_FALSE(CanUpgrade(tank));
}

TEST_F(RepairUpgradeTest, OnlyOwnUnitsNextToIt) {
    const auto far_tank = AddReal(TANK, PLAYER_TEAM_RED, 3, 12, 10);
    const auto other_tank = AddReal(TANK, PLAYER_TEAM_GREEN, 4, 9, 10);
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 5, 9, 9);

    ImproveTanks();
    Improve(TANK, PLAYER_TEAM_GREEN, ATTRIB_HITS, 30);
    EXPECT_FALSE(CanUpgrade(far_tank));
    EXPECT_FALSE(CanUpgrade(other_tank));
    EXPECT_FALSE(RepairUpgrade_CanUpgrade(engineer.Get(), tank.Get()));
    EXPECT_FALSE(RepairUpgrade_CanUpgrade(repair.Get(), repair.Get()));
}

TEST_F(RepairUpgradeTest, NoBuildingsAircraftOrUnitsInADepot) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_RED, 3, 10, 11);
    const auto fighter = AddReal(FIGHTER, PLAYER_TEAM_RED, 4, 9, 10);

    ImproveTanks();
    Improve(GUNTURRT, PLAYER_TEAM_RED, ATTRIB_HITS, 40);
    Improve(FIGHTER, PLAYER_TEAM_RED, ATTRIB_HITS, 40);
    EXPECT_FALSE(CanUpgrade(turret));
    EXPECT_FALSE(CanUpgrade(fighter));

    tank->SetOrder(ORDER_IDLE);
    tank->SetParent(turret.Get());
    EXPECT_FALSE(CanUpgrade(tank));
    tank->SetParent(nullptr);
}

TEST_F(RepairUpgradeTest, ItCostsAQuarterOfThePriceAndGivesTheNewValues) {
    ResourceManager_InitHeatMaps(PLAYER_TEAM_RED);
    tank->hits = 14;
    ImproveTanks();

    /* a tank costs 12 */
    ASSERT_EQ(tank->GetUpgradeCost(), 3);
    EXPECT_TRUE(repair->Upgrade(tank.Get()));
    EXPECT_EQ(repair->storage, 17);
    EXPECT_EQ(tank->GetBaseValues()->GetAttribute(ATTRIB_RANGE), 5);

    /* the damage stays */
    EXPECT_EQ(tank->hits, 20);
    EXPECT_FALSE(CanUpgrade(tank));

    /* there is nothing left to pay for */
    EXPECT_FALSE(repair->Upgrade(tank.Get()));
    EXPECT_EQ(repair->storage, 17);
}

TEST_F(RepairUpgradeTest, WithoutTheMaterialNothingHappens) {
    ImproveTanks();
    repair->storage = 2;
    EXPECT_FALSE(repair->Upgrade(tank.Get()));
    EXPECT_EQ(repair->storage, 2);
    EXPECT_EQ(tank->GetBaseValues()->GetAttribute(ATTRIB_RANGE), 4);
}

}  // namespace
