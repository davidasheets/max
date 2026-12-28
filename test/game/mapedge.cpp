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

#include <string>

#include "access.hpp"
#include "airpath.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "hash.hpp"
#include "paths.hpp"
#include "resource_manager.hpp"
#include "smartfile.hpp"
#include "units_manager.hpp"
#include "waypoints.hpp"

/* Units stay on the squares of the map: a bomber flew to a waypoint two squares below the map, and the save written
 * after that was refused as damaged.
 */

namespace {

class MapEdgeTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        Waypoints_ClearAll();

        /* there is no minimap, which shows what the player's own team sees */
        GameManager_PlayerTeam = PLAYER_TEAM_BLUE;

        for (const auto team : {PLAYER_TEAM_RED, PLAYER_TEAM_GREEN}) {
            ResourceManager_InitHeatMaps(team);
        }

        bomber = AddReal(BOMBER, PLAYER_TEAM_RED, 1, 42, 60);
        bomber->flags |= HOVERING;
    }

    void TearDown() override {
        Waypoints_ClearAll();
        RealUnitsTest::TearDown();
    }

    /* the unit as a save holds it that was written on a larger map, null if the save would be refused */
    SmartPointer<UnitInfo> SaveAndLoad(UnitInfo& unit) const {
        const std::string path = (folder / "unit.dta").string();
        const Point map_size = ResourceManager_MapSize;
        SmartFileWriter writer;

        EXPECT_TRUE(writer.Open(path));
        writer.SetFormat(SmartFileFormat::OWN);
        EXPECT_TRUE(writer.WriteHeader());
        ResourceManager_MapSize = Point(100, 100);
        writer.WriteObject(&unit);
        ResourceManager_MapSize = map_size;
        EXPECT_TRUE(writer.Close());

        SmartFileReader reader;

        EXPECT_TRUE(reader.Open(path));
        reader.ReadHeader();

        SmartPointer<UnitInfo> loaded(dynamic_cast<UnitInfo*>(reader.ReadObject()));

        return reader.HasFailed() ? SmartPointer<UnitInfo>() : loaded;
    }

    /* the unit and its sight are on the square */
    static void Place(UnitInfo& unit, int32_t grid_x, int32_t grid_y) {
        Hash_MapHash.Remove(&unit);
        unit.grid_x = grid_x;
        unit.grid_y = grid_y;
        unit.x = grid_x * 64 + 32;
        unit.y = grid_y * 64 + 32;
        Hash_MapHash.Add(&unit);
        Access_UpdateMapStatus(&unit, true);
    }

    static bool IsOnMap(const UnitInfo& unit) {
        return unit.grid_x >= 0 && unit.grid_x < ResourceManager_MapSize.x && unit.grid_y >= 0 &&
               unit.grid_y < ResourceManager_MapSize.y;
    }

    static bool IsListedAt(const UnitInfo& unit, Point square) {
        const auto units = Hash_MapHash[square];

        if (units) {
            for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                if (it->Get() == &unit) {
                    return true;
                }
            }
        }

        return false;
    }

    SmartPointer<UnitInfo> bomber;
};

TEST_F(MapEdgeTest, WaypointsAreOnTheMap) {
    for (const Point square : {Point(42, 64), Point(64, 42), Point(-1, 42), Point(42, -1)}) {
        Waypoints_Add(bomber.Get(), square);
        EXPECT_FALSE(Waypoints_Toggle(bomber.Get(), square));
        EXPECT_FALSE(Waypoints_Has(bomber.Get())) << square.x << "," << square.y;
    }

    Waypoints_Add(bomber.Get(), Point(63, 63));
    Waypoints_Add(bomber.Get(), Point(0, 0));
    EXPECT_EQ(Waypoints_Get(bomber.Get()).size(), 2u);
}

TEST_F(MapEdgeTest, ASaveGivesNoWaypointsOutsideTheMap) {
    EXPECT_TRUE(Waypoints_LoadState(
        R"([{"unit": 1, "points": [{"x": 42, "y": 64}, {"x": 42, "y": 63}, {"x": -1, "y": 5}]},
            {"unit": 2, "points": [{"x": 64, "y": 5}]}])"));

    ASSERT_EQ(Waypoints_Get(bomber.Get()).size(), 1u);
    EXPECT_EQ(Waypoints_Get(bomber.Get())[0], Point(42, 63));
    EXPECT_EQ(Waypoints_SaveState().find("\"unit\":2"), std::string::npos);
}

TEST_F(MapEdgeTest, AircraftGetNoWayOffTheMap) {
    for (const Point square : {Point(42, 64), Point(64, 42), Point(-1, 42), Point(42, -1)}) {
        bomber->move_to_grid_x = square.x;
        bomber->move_to_grid_y = square.y;
        EXPECT_EQ(SmartPointer<AirPath>(Paths_GetAirPath(bomber.Get())).Get(), nullptr) << square.x << "," << square.y;
    }

    bomber->move_to_grid_x = 42;
    bomber->move_to_grid_y = 63;

    const SmartPointer<AirPath> path(Paths_GetAirPath(bomber.Get()));

    ASSERT_NE(path.Get(), nullptr);
    EXPECT_EQ(path->GetEndY(), 63);
}

TEST_F(MapEdgeTest, AnAircraftOutsideTheMapComesBack) {
    Place(*bomber, 42, 65);
    EXPECT_TRUE(bomber->ReturnToMap());

    EXPECT_EQ(Point(bomber->grid_x, bomber->grid_y), Point(42, 63));
    EXPECT_EQ(bomber->x, bomber->grid_x * 64 + 32);
    EXPECT_EQ(bomber->y, bomber->grid_y * 64 + 32);
    EXPECT_EQ(bomber->GetOrder(), ORDER_AWAIT);
    EXPECT_TRUE(IsListedAt(*bomber, Point(bomber->grid_x, bomber->grid_y)));
    EXPECT_FALSE(IsListedAt(*bomber, Point(42, 65)));

    /* it sees from the new square only */
    Access_UpdateMapStatus(bomber.Get(), false);

    for (int32_t y = 0; y < ResourceManager_MapSize.y; ++y) {
        for (int32_t x = 0; x < ResourceManager_MapSize.x; ++x) {
            EXPECT_EQ(UnitsManager_TeamInfo[PLAYER_TEAM_RED].heat_map->GetComplete(x, y), 0u) << x << "," << y;
        }
    }

    /* once is enough */
    EXPECT_FALSE(bomber->ReturnToMap());
}

TEST_F(MapEdgeTest, ItComesBackToASquareWithoutAnotherAircraft) {
    const auto fighter = AddReal(FIGHTER, PLAYER_TEAM_GREEN, 2, 0, 0);

    fighter->flags |= HOVERING;
    Place(*bomber, -2, -1);
    EXPECT_TRUE(bomber->ReturnToMap());

    EXPECT_TRUE(IsOnMap(*bomber));
    EXPECT_FALSE(bomber->grid_x == 0 && bomber->grid_y == 0);
    EXPECT_LE(bomber->grid_x, 1);
    EXPECT_LE(bomber->grid_y, 1);
}

TEST_F(MapEdgeTest, AnAircraftOnItsWayOffTheMapStops) {
    Access_UpdateMapStatus(bomber.Get(), true);
    bomber->SetOrder(ORDER_MOVE);
    bomber->SetOrderState(ORDER_STATE_IN_PROGRESS);
    bomber->path = new (std::nothrow) AirPath(bomber.Get(), 0, 5, 20, 42, 65);
    EXPECT_TRUE(bomber->ReturnToMap());

    EXPECT_EQ(bomber->path.Get(), nullptr);
    EXPECT_EQ(bomber->GetOrder(), ORDER_AWAIT);
    EXPECT_EQ(Point(bomber->grid_x, bomber->grid_y), Point(42, 60));

    /* a way that ends on the map goes on */
    bomber->path = new (std::nothrow) AirPath(bomber.Get(), 0, 3, 12, 42, 63);
    EXPECT_FALSE(bomber->ReturnToMap());
    EXPECT_NE(bomber->path.Get(), nullptr);
}

TEST_F(MapEdgeTest, ASaveWithAnAircraftOutsideTheMapIsNotDamaged) {
    Hash_MapHash.Remove(bomber.Get());
    bomber->grid_y = 65;
    bomber->y = 65 * 64 + 31;

    const auto loaded = SaveAndLoad(*bomber);

    ASSERT_NE(loaded.Get(), nullptr);
    EXPECT_EQ(loaded->grid_y, 65);

    /* a square that does not fit the place of the unit is damage */
    bomber->y = 60 * 64 + 32;
    EXPECT_EQ(SaveAndLoad(*bomber).Get(), nullptr);
}

TEST_F(MapEdgeTest, ASaveWithAnotherUnitOutsideTheMapIsDamaged) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 2, 10, 10);

    EXPECT_NE(SaveAndLoad(*tank).Get(), nullptr);

    Hash_MapHash.Remove(tank.Get());
    tank->grid_y = 65;
    tank->y = 65 * 64 + 32;
    EXPECT_EQ(SaveAndLoad(*tank).Get(), nullptr);
}

}  // namespace
