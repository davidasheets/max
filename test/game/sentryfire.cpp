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


#include "sentryfire.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"
#include "repairupgrade.hpp"

/* What the turrets and units on sentry shoot at when the player ends the turn. A gun turret reaches 6 squares. */

namespace {

class SentryFireTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        SentryFire_Clear();
        TurretsTargetBuildings_SetOn(true);
        turret = AddOnSentry(GUNTURRT, 1, 10, 10);
    }

    void TearDown() override {
        SentryFire_Clear();
        RealUnitsTest::TearDown();
    }

    static SmartPointer<UnitInfo> AddOnSentry(ResourceID unit_type, uint32_t id, int32_t grid_x, int32_t grid_y) {
        auto unit = AddReal(unit_type, PLAYER_TEAM_RED, id, grid_x, grid_y);

        unit->SetSentry(true);

        return unit;
    }

    static SmartPointer<UnitInfo> AddEnemy(ResourceID unit_type, uint32_t id, int32_t grid_x, int32_t grid_y) {
        auto enemy = AddReal(unit_type, PLAYER_TEAM_GREEN, id, grid_x, grid_y);

        Show(*enemy);

        return enemy;
    }

    /* what the unit was ordered to attack, nullptr for nothing */
    static UnitInfo* EndTurn(const SmartPointer<UnitInfo>& unit) {
        SentryFire_RunEndTurnPass(PLAYER_TEAM_RED);

        return unit->GetOrder() == ORDER_MOVE_TO_ATTACK ? unit->GetEnemy() : nullptr;
    }

    SmartPointer<UnitInfo> turret;
};

TEST_F(SentryFireTest, ATurretShootsAtABuildingAndGoesBackOnSentry) {
    const auto generator = AddEnemy(POWGEN, 2, 14, 10);

    EXPECT_EQ(EndTurn(turret), generator.Get());
    EXPECT_TRUE(SentryFire_ReturnsToSentry(turret.Get()));
    EXPECT_TRUE(SentryFire_IsAttackFromSentry(turret.Get()));

    /* the end of the turn waits for the shot, but not for one at a building that is gone */
    EXPECT_TRUE(SentryFire_IsPending(*turret));
    generator->hits = 0;
    EXPECT_FALSE(SentryFire_IsPending(*turret));
}

TEST_F(SentryFireTest, OnlyWhatIsInRangeAndSeen) {
    AddEnemy(POWGEN, 2, 17, 10);
    AddReal(POWGEN, PLAYER_TEAM_GREEN, 3, 12, 10);
    AddReal(POWGEN, PLAYER_TEAM_RED, 4, 10, 12);
    EXPECT_EQ(EndTurn(turret), nullptr);
}

TEST_F(SentryFireTest, TurretsAndUnitsHaveARuleEach) {
    const auto tank = AddOnSentry(TANK, 5, 12, 12);

    AddEnemy(POWGEN, 2, 14, 10);
    TurretsTargetBuildings_SetOn(false);
    EXPECT_EQ(EndTurn(turret), nullptr);

    UnitsTargetBuildings_SetOn(true);
    EXPECT_NE(EndTurn(tank), nullptr);
    EXPECT_EQ(turret->GetOrder(), ORDER_AWAIT);
}

TEST_F(SentryFireTest, NotWithoutSentryShotsOrAmmunition) {
    AddEnemy(POWGEN, 2, 14, 10);

    turret->SetSentry(false);
    EXPECT_EQ(EndTurn(turret), nullptr);

    turret->SetSentry(true);
    turret->shots = 0;
    EXPECT_EQ(EndTurn(turret), nullptr);

    turret->shots = 2;
    turret->ammo = 0;
    EXPECT_EQ(EndTurn(turret), nullptr);

    turret->ammo = 5;
    EXPECT_NE(EndTurn(turret), nullptr);
}

TEST_F(SentryFireTest, OnlyForPeople) {
    const auto enemy_turret = AddEnemy(GUNTURRT, 2, 14, 10);

    enemy_turret->SetSentry(true);
    Show(*turret, PLAYER_TEAM_GREEN);
    SentryFire_RunEndTurnPass(PLAYER_TEAM_GREEN);
    EXPECT_EQ(enemy_turret->GetOrder(), ORDER_AWAIT);
}

TEST_F(SentryFireTest, WhatCanFireAtThePlayerComesFirst) {
    AddEnemy(CNCT_4W, 2, 11, 10);
    AddEnemy(POWGEN, 3, 12, 10);

    const auto enemy_turret = AddEnemy(GUNTURRT, 4, 15, 10);

    EXPECT_EQ(EndTurn(turret), enemy_turret.Get());
}

TEST_F(SentryFireTest, AConnectorComesLast) {
    AddEnemy(CNCT_4W, 2, 11, 10);

    const auto generator = AddEnemy(POWGEN, 3, 15, 10);

    EXPECT_EQ(EndTurn(turret), generator.Get());
}

TEST_F(SentryFireTest, TheModeBuildingsLeavesTheUnitsAlone) {
    const auto tank = AddEnemy(TANK, 2, 12, 10);
    const auto generator = AddEnemy(POWGEN, 3, 14, 10);

    BuildingAttackButton_SetOn(true);
    EXPECT_EQ(EndTurn(turret), nullptr) << "a unit without the mode does not take part";

    SentryFire_SetMode(turret.Get(), SENTRY_MODE_BUILDINGS, false);
    EXPECT_EQ(EndTurn(turret), generator.Get());
    EXPECT_EQ(turret->sentry_buildings, true);
}

TEST_F(SentryFireTest, TheModeBothTakesTheTankFirst) {
    const auto tank = AddEnemy(TANK, 2, 12, 10);

    AddEnemy(POWGEN, 3, 14, 10);
    BuildingAttackButton_SetOn(true);
    SentryFire_SetMode(turret.Get(), SENTRY_MODE_BOTH, false);
    EXPECT_EQ(EndTurn(turret), tank.Get());
}

}  // namespace
