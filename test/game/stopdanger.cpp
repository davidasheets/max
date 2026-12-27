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


#include "stopdanger.hpp"

#include <fstream>

#include "accessmap.hpp"
#include "fogmemory.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "units_manager.hpp"
#include "unitvalues.hpp"
#include "world.hpp"

/* The damage that known enemies can do to a unit where it stops, and where it stops. Ranges and shots as in the game:
 * gun turret 6 squares.
 */

namespace {

class StopDangerTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        FogMemory_Clear();
        GameManager_RealTime = false;
        tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 10, 10);
    }

    void TearDown() override {
        FogMemory_Clear();
        tank = nullptr;
        RealUnitsTest::TearDown();
    }

    static SmartPointer<UnitInfo> AddEnemy(ResourceID unit_type, uint32_t id, int32_t grid_x, int32_t grid_y) {
        auto enemy = AddReal(unit_type, PLAYER_TEAM_GREEN, id, grid_x, grid_y);

        Show(*enemy);

        return enemy;
    }

    static int32_t GetShotDamage(UnitInfo& enemy, UnitInfo& unit) {
        return UnitsManager_GetAttackDamage(&enemy, &unit, 0);
    }

    static FogMark GetMark(UnitInfo& building) {
        UnitValues* const values = building.GetBaseValues();
        FogMark mark;

        mark.unit_type = building.GetUnitType();
        mark.team = building.team;
        mark.grid_x = building.grid_x;
        mark.grid_y = building.grid_y;
        mark.attack = values->GetAttribute(ATTRIB_ATTACK);
        mark.range = values->GetAttribute(ATTRIB_RANGE);
        mark.shots = values->GetAttribute(ATTRIB_ROUNDS);

        return mark;
    }

    /* a map of 64 x 64 squares that all cost the same */
    AccessMap MakeMap(uint8_t cost) {
        if (!world) {
            const auto path = folder / "FLAT.WRL";
            std::ofstream file(path, std::ios::binary);

            file << std::string("WRL\x01\x00\x40\x00\x40\x00", 9) << std::string(64 * 64, '\0')
                 << std::string(64 * 64 * 2, '\0') << std::string("\x01\x00", 2) << std::string(64 * 64, '\0')
                 << std::string(256 * 3, '\x20') << '\0';
            file.close();
            world = std::make_unique<World>(path, 0);
        }

        AccessMap map(world.get());

        map.Fill(cost);

        return map;
    }

    SmartPointer<UnitInfo> tank;
    std::unique_ptr<World> world;
};

TEST_F(StopDangerTest, AllShotsOfTheEnemiesInRange) {
    const auto turret = AddEnemy(GUNTURRT, 2, 20, 10);
    const int32_t damage = turret->shots * GetShotDamage(*turret, *tank);

    ASSERT_GT(turret->shots, 0);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(13, 10)), 0);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(14, 10)), damage);

    const auto second = AddEnemy(GUNTURRT, 3, 14, 16);

    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(14, 10)), 2 * damage);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(14, 9)), 0);

    second->shots = 0;
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(14, 10)), damage);
}

TEST_F(StopDangerTest, OnlyWeaponsThatCanHit) {
    const auto fighter = AddReal(FIGHTER, PLAYER_TEAM_RED, 4, 10, 11);
    const auto anti_air = AddEnemy(ANTIAIR, 2, 14, 10);

    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), 0);
    /* in the air at the stop, also when it stands on the ground now */
    EXPECT_FALSE(fighter->flags & HOVERING);
    EXPECT_EQ(StopDanger_GetDamage(fighter.Get(), Point(12, 10)), anti_air->shots * GetShotDamage(*anti_air, *fighter));

    AddEnemy(GUNTURRT, 3, 14, 11);
    EXPECT_EQ(StopDanger_GetDamage(fighter.Get(), Point(12, 10)), anti_air->shots * GetShotDamage(*anti_air, *fighter));
    EXPECT_GT(StopDanger_GetDamage(tank.Get(), Point(12, 10)), 0);
}

/* what the player does not know must not show, not even by an answer that is missing or different */
TEST_F(StopDangerTest, WhatThePlayerCannotKnowChangesNothing) {
    const auto turret = AddEnemy(GUNTURRT, 2, 15, 10);
    const int32_t damage = StopDanger_GetDamage(tank.Get(), Point(12, 10));

    ASSERT_GT(damage, 0);

    const auto hidden = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 3, 15, 11);

    EXPECT_FALSE(hidden->IsVisibleToTeam(PLAYER_TEAM_RED));
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), damage);

    turret->ammo = 0;
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), damage);

    turret->hits = 0;
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), 0);
}

TEST_F(StopDangerTest, RememberedTurretsCountWithWhatWasSeen) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 15, 10);
    const int32_t damage = turret->GetBaseValues()->GetAttribute(ATTRIB_ROUNDS) * GetShotDamage(*turret, *tank);

    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), 0);

    FogMemory_Remember(PLAYER_TEAM_RED, GetMark(*turret));
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), damage);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(8, 10)), 0);

    /* an upgrade that nobody saw does not show */
    Improve(GUNTURRT, PLAYER_TEAM_GREEN, ATTRIB_ATTACK, 99);
    turret->SetBaseValues(ResourceManager_TeamUnits[PLAYER_TEAM_GREEN].GetCurrentUnitValues(GUNTURRT));
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), damage);

    /* in view again without its square, it does not count twice */
    turret->shots = 1;
    Show(*turret);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), GetShotDamage(*turret, *tank));
    turret->SetVisibleToTeam(PLAYER_TEAM_RED, false);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), damage);

    /* a remembered building without a weapon */
    FogMark radar = GetMark(*turret);

    radar.unit_type = RADAR;
    radar.attack = 0;
    FogMemory_Clear();
    FogMemory_Remember(PLAYER_TEAM_RED, radar);
    EXPECT_EQ(StopDanger_GetDamage(tank.Get(), Point(12, 10)), 0);
}

TEST_F(StopDangerTest, AnInfiltratorThatNobodyDetected) {
    const auto infiltrator = AddReal(COMMANDO, PLAYER_TEAM_RED, 4, 10, 12);

    AddEnemy(GUNTURRT, 2, 15, 12);
    EXPECT_EQ(StopDanger_GetDamage(infiltrator.Get(), Point(12, 12)), 0);

    infiltrator->SpotByTeam(PLAYER_TEAM_GREEN);
    EXPECT_GT(StopDanger_GetDamage(infiltrator.Get(), Point(12, 12)), 0);
}

TEST_F(StopDangerTest, AnAircraftFliesStraight) {
    const auto fighter = AddReal(FIGHTER, PLAYER_TEAM_RED, 4, 10, 10);

    fighter->speed = 5;
    EXPECT_EQ(StopDanger_FindStop(fighter.Get(), Point(15, 10)), Point(15, 10));
    EXPECT_EQ(StopDanger_FindStop(fighter.Get(), Point(30, 10)), Point(15, 10));
    EXPECT_EQ(StopDanger_FindStop(fighter.Get(), Point(10, 40)), Point(10, 15));

    AddEnemy(ANTIAIR, 2, 15, 14);

    const StopDangerInfo info = StopDanger_Get(fighter.Get(), Point(30, 10));

    EXPECT_TRUE(info.is_on_way);
    EXPECT_EQ(info.stop, Point(15, 10));
    EXPECT_GT(info.damage, 0);

    /* no move this turn */
    fighter->speed = 0;
    EXPECT_FALSE(StopDanger_FindStop(fighter.Get(), Point(30, 10)).has_value());
    EXPECT_EQ(StopDanger_Get(fighter.Get(), Point(30, 10)).damage, 0);
}

TEST_F(StopDangerTest, AWayThatNeedsMoreTurnsStopsWhereTheSpeedEnds) {
    AccessMap map = MakeMap(4);

    tank->speed = 6;
    tank->move_fraction = 0;
    EXPECT_EQ(StopDanger_FindStopOnMap(tank.Get(), map, Point(14, 10)), Point(14, 10));
    EXPECT_EQ(StopDanger_FindStopOnMap(tank.Get(), map, Point(30, 10)), Point(16, 10));
    /* a diagonal step costs half as much again */
    EXPECT_EQ(StopDanger_FindStopOnMap(tank.Get(), map, Point(30, 30)), Point(14, 14));

    /* paved ground costs half */
    EXPECT_EQ(StopDanger_FindStopOnMap(tank.Get(), MakeMap(2), Point(40, 10)), Point(22, 10));

    /* a wall with a gap: the way goes round it */
    for (int32_t y = 0; y < 64; ++y) {
        if (y != 13) {
            map(12, y) = 0;
        }
    }

    const auto stop = StopDanger_FindStopOnMap(tank.Get(), map, Point(30, 10));

    ASSERT_TRUE(stop.has_value());
    EXPECT_GE(stop->x, 12);
    EXPECT_GE(stop->y, 11);

    /* no way at all */
    map(12, 13) = 0;
    EXPECT_FALSE(StopDanger_FindStopOnMap(tank.Get(), map, Point(30, 10)).has_value());
}

TEST_F(StopDangerTest, TheTexts) {
    StopDangerInfo info;

    tank->hits = 24;
    info.stop = Point(40, 64);
    EXPECT_EQ(StopDanger_GetText(tank.Get(), info), "");

    info.damage = 14;
    EXPECT_EQ(StopDanger_GetText(tank.Get(), info), "Known fire: up to -14 of 24 hits");

    info.is_on_way = true;
    EXPECT_EQ(StopDanger_GetText(tank.Get(), info), "Stops at [41,65]: up to -14 of 24 hits");

    info.damage = 24;
    EXPECT_EQ(StopDanger_GetText(tank.Get(), info), "Stops at [41,65]: up to -24, may be destroyed");

    info.is_on_way = false;
    EXPECT_EQ(StopDanger_GetText(tank.Get(), info), "Known fire: up to -24, may be destroyed");
}

}  // namespace
