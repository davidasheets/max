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


#include "whynot.hpp"

#include <set>
#include <string>

#include "access.hpp"
#include "enums.hpp"
#include "gametest.hpp"
#include "unitvalues.hpp"

/* Item 340: the reason next to the no-go cursor. */

namespace {

class WhyNotTest : public RealUnitsTest {
protected:
    static WhyNotInfo Get(const SmartPointer<UnitInfo>& unit, int32_t grid_x, int32_t grid_y) {
        return WhyNot_Get(unit.Get(), PLAYER_TEAM_RED, Point(grid_x, grid_y), Point(unit->grid_x, unit->grid_y));
    }

    static SmartPointer<UnitInfo> AddEnemy(ResourceID unit_type, uint32_t id, int32_t grid_x, int32_t grid_y) {
        auto enemy = AddReal(unit_type, PLAYER_TEAM_GREEN, id, grid_x, grid_y);

        Show(*enemy);

        return enemy;
    }
};

TEST_F(WhyNotTest, NothingToExplain) {
    const auto enemy = AddEnemy(TANK, 2, 20, 20);

    EXPECT_EQ(WhyNot_Get(nullptr, PLAYER_TEAM_RED, Point(5, 5), Point()).reason, WHY_NOT_NONE);
    EXPECT_EQ(Get(enemy, 5, 5).reason, WHY_NOT_NONE);
    EXPECT_EQ(Get(AddReal(LANDPLT, PLAYER_TEAM_RED, 1, 10, 10), 20, 20).reason, WHY_NOT_NONE);
    EXPECT_EQ(Get(AddReal(TANK, PLAYER_TEAM_RED, 3, 12, 12), 64, 0).reason, WHY_NOT_NONE);
}

TEST_F(WhyNotTest, ATurretOutOfRangeTellsByHowMuch) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_RED, 1, 10, 10);

    AddEnemy(TANK, 2, 30, 10);

    const WhyNotInfo info = Get(turret, 30, 10);
    const int32_t range = turret->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    ASSERT_EQ(info.reason, WHY_NOT_OUT_OF_RANGE);
    EXPECT_FALSE(Access_IsWithinAttackRange(turret.Get(), 30, 10, range + info.amount - 1));
    EXPECT_TRUE(Access_IsWithinAttackRange(turret.Get(), 30, 10, range + info.amount));
    EXPECT_NE(WhyNot_GetText(info).find(std::to_string(info.amount)), std::string::npos);
}

/* a tank drives into range, only its attack mode asks for the range where it stands */
TEST_F(WhyNotTest, AttackMode) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 10, 10);

    tank->targeting_mode = true;
    EXPECT_EQ(Get(tank, 30, 10).reason, WHY_NOT_OUT_OF_RANGE);
    EXPECT_EQ(Get(tank, 12, 10).reason, WHY_NOT_NONE);

    tank->shots = 0;
    EXPECT_EQ(Get(tank, 12, 10).reason, WHY_NOT_NO_SHOTS);

    tank->ammo = 0;
    EXPECT_EQ(Get(tank, 12, 10).reason, WHY_NOT_NO_AMMO);
}

TEST_F(WhyNotTest, WhatAUnitCannotHit) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 10, 10);
    const auto plane = AddEnemy(FIGHTER, 2, 12, 10);

    plane->flags |= HOVERING;
    EXPECT_EQ(Get(tank, 12, 10).reason, WHY_NOT_CANNOT_HIT_AIR);

    AddEnemy(SUBMARNE, 3, 12, 12);
    EXPECT_EQ(Get(tank, 12, 12).reason, WHY_NOT_CANNOT_HIT_SUBMARINE);

    AddEnemy(TANK, 4, 10, 12);
    EXPECT_EQ(Get(AddReal(ANTIAIR, PLAYER_TEAM_RED, 5, 11, 12), 10, 12).reason, WHY_NOT_CANNOT_HIT_LAND);
    EXPECT_EQ(Get(AddReal(ENGINEER, PLAYER_TEAM_RED, 6, 11, 13), 10, 12).reason, WHY_NOT_UNARMED);
}

/* the answer never tells about a unit the player does not see */
TEST_F(WhyNotTest, AHiddenUnitChangesNothing) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 10, 10);
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 2, 10, 11);
    const auto before = Get(tank, 12, 10);
    const auto before2 = Get(engineer, 12, 10);
    const auto hidden = AddReal(SUBMARNE, PLAYER_TEAM_GREEN, 3, 12, 10);

    EXPECT_EQ(Get(tank, 12, 10).reason, before.reason);
    EXPECT_EQ(Get(engineer, 12, 10).reason, before2.reason);

    Show(*hidden);
    EXPECT_NE(Get(tank, 12, 10).reason, before.reason);
}

TEST_F(WhyNotTest, Surfaces) {
    const uint8_t land = SURFACE_TYPE_LAND | SURFACE_TYPE_COAST;
    const uint8_t sea = SURFACE_TYPE_WATER | SURFACE_TYPE_COAST;

    EXPECT_EQ(WhyNot_GetSurfaceReason(land, SURFACE_TYPE_WATER), WHY_NOT_WATER);
    EXPECT_EQ(WhyNot_GetSurfaceReason(sea, SURFACE_TYPE_LAND), WHY_NOT_LAND);
    EXPECT_EQ(WhyNot_GetSurfaceReason(land, SURFACE_TYPE_AIR), WHY_NOT_BLOCKED);
    EXPECT_EQ(WhyNot_GetSurfaceReason(sea, SURFACE_TYPE_AIR), WHY_NOT_BLOCKED);
    EXPECT_EQ(WhyNot_GetSurfaceReason(land, SURFACE_TYPE_LAND), WHY_NOT_OCCUPIED);
}

TEST_F(WhyNotTest, OtherModes) {
    const auto infantry = AddReal(INFANTRY, PLAYER_TEAM_RED, 1, 10, 10);

    infantry->enter_mode = true;
    EXPECT_EQ(Get(infantry, 12, 10).reason, WHY_NOT_NOTHING_TO_ENTER);

    infantry->SetDisabled(true);
    EXPECT_EQ(Get(infantry, 12, 10).reason, WHY_NOT_DISABLED);

    const auto bulldozer = AddReal(BULLDOZR, PLAYER_TEAM_RED, 2, 20, 20);

    bulldozer->SetOrder(ORDER_CLEAR);
    EXPECT_TRUE(Get(bulldozer, 25, 20).reason == WHY_NOT_CLEARING || Get(bulldozer, 25, 20).reason == WHY_NOT_NONE);
}

TEST_F(WhyNotTest, SitesOfBuilders) {
    const auto constructor = AddReal(CONSTRCT, PLAYER_TEAM_RED, 1, 10, 10);
    const auto engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 2, 20, 20);

    for (const auto& unit : {constructor, engineer}) {
        unit->SetOrder(ORDER_BUILD);
        unit->SetOrderState(ORDER_STATE_SELECT_SITE);
    }

    EXPECT_EQ(Get(constructor, 13, 10).reason, WHY_NOT_NEXT_TO_BUILDER);
    EXPECT_EQ(Get(constructor, 11, 10).reason, WHY_NOT_CANNOT_BUILD);
    EXPECT_EQ(Get(engineer, 23, 22).reason, WHY_NOT_STRAIGHT_LINE);
    EXPECT_EQ(Get(engineer, 23, 20).reason, WHY_NOT_CANNOT_BUILD);
}

TEST_F(WhyNotTest, EveryReasonHasItsText) {
    std::set<std::string> texts;

    EXPECT_TRUE(WhyNot_GetText({WHY_NOT_NONE}).empty());

    for (int32_t reason = WHY_NOT_NONE + 1; reason < WHY_NOT_REASON_COUNT; ++reason) {
        const std::string text = WhyNot_GetText({static_cast<WhyNotReason>(reason), 2});

        EXPECT_FALSE(text.empty()) << reason;
        EXPECT_TRUE(texts.insert(text).second) << text;
    }
}

}  // namespace
