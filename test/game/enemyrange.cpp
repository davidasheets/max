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


#include "enemyrange.hpp"

#include "game_manager.hpp"
#include "gametest.hpp"

/* Which units the marks "in range of an enemy" show, with the ranges of the game: tank 4, gun turret 6 squares. */

namespace {

class EnemyRangeTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        scout = AddReal(SCOUT, PLAYER_TEAM_RED, 1, 10, 10);
    }

    static SmartPointer<UnitInfo> AddEnemy(ResourceID unit_type, uint32_t id, int32_t grid_x, int32_t grid_y) {
        auto enemy = AddReal(unit_type, PLAYER_TEAM_GREEN, id, grid_x, grid_y);

        Show(*enemy);

        return enemy;
    }

    /* the answers are kept for a moment, a new turn looks again */
    static bool IsThreatened(UnitInfo& unit) {
        ++GameManager_TurnCounter;

        return EnemyRange_IsThreatened(&unit);
    }

    SmartPointer<UnitInfo> scout;
};

TEST_F(EnemyRangeTest, FromTheLastSquareOfTheRangeOn) {
    EXPECT_FALSE(IsThreatened(*scout));

    const auto tank = AddEnemy(TANK, 2, 15, 10);

    EXPECT_FALSE(EnemyRange_CanFireAt(tank.Get(), scout.Get()));
    EXPECT_FALSE(IsThreatened(*scout));

    tank->grid_x = 14;
    EXPECT_TRUE(EnemyRange_CanFireAt(tank.Get(), scout.Get()));
    EXPECT_TRUE(IsThreatened(*scout));

    /* the range is a circle */
    tank->grid_x = 13;
    tank->grid_y = 13;
    EXPECT_FALSE(IsThreatened(*scout));
}

TEST_F(EnemyRangeTest, AnySquareOfALargeBuildingCounts) {
    const auto mine = AddReal(MININGST, PLAYER_TEAM_RED, 3, 20, 20);
    const auto tank = AddEnemy(TANK, 2, 26, 21);

    ASSERT_TRUE(mine->flags & BUILDING);
    EXPECT_FALSE(IsThreatened(*mine));

    /* four squares from the right half, five from the left one */
    tank->grid_x = 25;
    EXPECT_TRUE(IsThreatened(*mine));
}

TEST_F(EnemyRangeTest, AWeaponCountsOnlyForWhatItCanHit) {
    const auto fighter = AddReal(FIGHTER, PLAYER_TEAM_RED, 3, 10, 11);
    const auto turret = AddEnemy(GUNTURRT, 2, 12, 10);

    fighter->flags |= HOVERING;
    EXPECT_TRUE(EnemyRange_CanFireAt(turret.Get(), scout.Get()));
    EXPECT_FALSE(EnemyRange_CanFireAt(turret.Get(), fighter.Get()));

    const auto anti_air = AddEnemy(ANTIAIR, 4, 12, 12);

    EXPECT_FALSE(EnemyRange_CanFireAt(anti_air.Get(), scout.Get()));
    EXPECT_TRUE(EnemyRange_CanFireAt(anti_air.Get(), fighter.Get()));

    /* on the ground an aircraft is a target like the others */
    fighter->flags &= ~HOVERING;
    EXPECT_TRUE(EnemyRange_CanFireAt(turret.Get(), fighter.Get()));
}

TEST_F(EnemyRangeTest, OnlyArmedEnemiesThatThePlayerSees) {
    const auto engineer = AddEnemy(ENGINEER, 2, 11, 10);
    const auto own_tank = AddReal(TANK, PLAYER_TEAM_RED, 3, 10, 11);

    EXPECT_FALSE(IsThreatened(*scout));

    const auto tank = AddReal(TANK, PLAYER_TEAM_GREEN, 4, 11, 11);

    EXPECT_FALSE(EnemyRange_IsKnownArmedEnemy(tank.Get(), PLAYER_TEAM_RED));
    EXPECT_FALSE(IsThreatened(*scout));

    Show(*tank);
    EXPECT_TRUE(EnemyRange_IsKnownArmedEnemy(tank.Get(), PLAYER_TEAM_RED));
    EXPECT_TRUE(IsThreatened(*scout));

    /* a unit in a transport or a depot fires at nobody */
    tank->SetOrder(ORDER_IDLE);
    EXPECT_FALSE(IsThreatened(*scout));

    tank->SetOrder(ORDER_AWAIT);
    tank->hits = 0;
    EXPECT_FALSE(IsThreatened(*scout));
}

TEST_F(EnemyRangeTest, AnUpgradeCountsForTheUnitsThatHaveIt) {
    const auto old_tank = AddEnemy(TANK, 2, 15, 10);

    Improve(TANK, PLAYER_TEAM_GREEN, ATTRIB_RANGE, 5);
    EXPECT_FALSE(IsThreatened(*scout));

    AddEnemy(TANK, 3, 10, 15);
    EXPECT_TRUE(IsThreatened(*scout));
}

TEST_F(EnemyRangeTest, AUnitThatNoEnemySeesIsMarkedAsHidden) {
    AddEnemy(TANK, 2, 12, 10);
    EXPECT_TRUE(IsThreatened(*scout));
    EXPECT_TRUE(EnemyRange_IsThreatenedHidden(scout.Get()));

    Show(*scout, PLAYER_TEAM_GREEN);
    EXPECT_TRUE(IsThreatened(*scout));
    EXPECT_FALSE(EnemyRange_IsThreatenedHidden(scout.Get()));
}

TEST_F(EnemyRangeTest, TheSelectedEnemyHasMarksOfItsOwn) {
    const auto near_tank = AddEnemy(TANK, 2, 12, 10);
    const auto far_tank = AddEnemy(TANK, 3, 30, 10);

    GameManager_SelectedUnit = far_tank;
    EXPECT_TRUE(EnemyRange_IsThreatened(scout.Get()));
    EXPECT_FALSE(EnemyRange_IsThreatenedBySelected(scout.Get()));

    /* another selection is looked at right away */
    GameManager_SelectedUnit = near_tank;
    EXPECT_TRUE(EnemyRange_IsThreatenedBySelected(scout.Get()));
}

TEST_F(EnemyRangeTest, ASquareTheUnitCouldGoTo) {
    const auto tank = AddEnemy(TANK, 2, 20, 10);

    EXPECT_FALSE(EnemyRange_IsSquareThreatened(scout.Get(), Point(15, 10)));
    EXPECT_TRUE(EnemyRange_IsSquareThreatened(scout.Get(), Point(16, 10)));

    /* a destroyed enemy is no danger, even if the list of the enemies is a moment old */
    tank->hits = 0;
    EXPECT_FALSE(EnemyRange_IsSquareThreatened(scout.Get(), Point(16, 10)));
}

}  // namespace
