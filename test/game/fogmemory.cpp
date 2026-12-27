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


#include "fogmemory.hpp"

#include <array>
#include <vector>

#include "access.hpp"
#include "color.h"
#include "drawmap.hpp"
#include "game_manager.hpp"
#include "gametest.hpp"
#include "hash.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"

/* What a player remembers when squares go out of sight and come back, through the sight of the game itself. */

namespace {

class FogMemoryGameTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        FogMemory_Clear();
        GameManager_TurnCounter = 42;
        /* the other player is at the screen: what the red one finds is reported with a window and a sound otherwise,
         * and the tests have neither
         */
        GameManager_PlayerTeam = PLAYER_TEAM_BLUE;

        old_fov = ResourceManager_MinimapFov;
        old_minimap = ResourceManager_Minimap;
        old_table = ResourceManager_DarkeningColorIndexTable;
        fov.assign(64 * 64, 0);
        minimap.assign(64 * 64, 0);
        table.fill(0);
        ResourceManager_MinimapFov = fov.data();
        ResourceManager_Minimap = minimap.data();
        ResourceManager_DarkeningColorIndexTable = table.data();

        for (const uint16_t team : {PLAYER_TEAM_RED, PLAYER_TEAM_GREEN}) {
            ResourceManager_InitHeatMaps(team);
        }

        scout = AddReal(SCOUT, PLAYER_TEAM_RED, 1, 10, 10);
    }

    void TearDown() override {
        Set("fog_memory", 0);
        Set("fog_memory_mines", 0);
        FogMemory_Clear();
        DrawMap_UpdateFogMarks();
        scout = nullptr;
        ResourceManager_MinimapFov = old_fov;
        ResourceManager_Minimap = old_minimap;
        ResourceManager_DarkeningColorIndexTable = old_table;
        RealUnitsTest::TearDown();
    }

    void See(int32_t grid_x, int32_t grid_y) { (void)Access_UpdateMapStatusAddUnit(scout.Get(), grid_x, grid_y); }

    void Lose(int32_t grid_x, int32_t grid_y) { Access_UpdateMapStatusRemoveUnit(scout.Get(), grid_x, grid_y); }

    static const FogMark* Find(int32_t grid_x, int32_t grid_y) {
        return FogMemory_Find(PLAYER_TEAM_RED, Point(grid_x, grid_y));
    }

    SmartPointer<UnitInfo> scout;
    uint8_t* old_fov{nullptr};
    uint8_t* old_minimap{nullptr};
    ColorIndex* old_table{nullptr};
    std::vector<uint8_t> fov;
    std::vector<uint8_t> minimap;
    std::array<ColorIndex, 256> table;
};

TEST_F(FogMemoryGameTest, ABuildingThatGoesOutOfSight) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 20, 20);

    See(20, 20);
    ASSERT_TRUE(turret->IsVisibleToTeam(PLAYER_TEAM_RED));
    EXPECT_EQ(Find(20, 20), nullptr);

    Lose(20, 20);
    EXPECT_FALSE(turret->IsVisibleToTeam(PLAYER_TEAM_RED));

    const FogMark* const mark = Find(20, 20);

    ASSERT_NE(mark, nullptr);
    EXPECT_EQ(mark->unit_type, GUNTURRT);
    EXPECT_EQ(mark->team, PLAYER_TEAM_GREEN);
    EXPECT_EQ(mark->turn, 42);
    EXPECT_EQ(mark->size, 1);
    EXPECT_EQ(mark->attack, turret->GetBaseValues()->GetAttribute(ATTRIB_ATTACK));
    EXPECT_EQ(mark->range, turret->GetBaseValues()->GetAttribute(ATTRIB_RANGE));
    EXPECT_EQ(mark->shots, turret->GetBaseValues()->GetAttribute(ATTRIB_ROUNDS));

    /* seen again it is on the map itself */
    See(20, 20);
    EXPECT_EQ(Find(20, 20), nullptr);
    EXPECT_TRUE(turret->IsVisibleToTeam(PLAYER_TEAM_RED));
}

/* the memory is what was seen: upgraded or destroyed out of sight changes nothing until the place is seen again */
TEST_F(FogMemoryGameTest, WhatHappensOutOfSightStaysUnknown) {
    const auto turret = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 20, 20);

    See(20, 20);
    Lose(20, 20);

    const FogMark seen = *Find(20, 20);

    Improve(GUNTURRT, PLAYER_TEAM_GREEN, ATTRIB_ATTACK, 99);
    turret->SetBaseValues(ResourceManager_TeamUnits[PLAYER_TEAM_GREEN].GetCurrentUnitValues(GUNTURRT));
    EXPECT_EQ(*Find(20, 20), seen);

    turret->hits = 0;
    Hash_MapHash.Remove(turret.Get());
    UnitsManager_StationaryUnits.Remove(*turret);
    EXPECT_EQ(*Find(20, 20), seen);

    See(20, 20);
    EXPECT_EQ(Find(20, 20), nullptr);
    Lose(20, 20);
    EXPECT_EQ(Find(20, 20), nullptr);
}

TEST_F(FogMemoryGameTest, ALargeBuildingIsInSightWithOneSquare) {
    AddReal(MININGST, PLAYER_TEAM_GREEN, 2, 20, 20);

    See(20, 20);
    See(21, 21);
    Lose(20, 20);
    EXPECT_EQ(Find(20, 20), nullptr);

    Lose(21, 21);
    ASSERT_NE(Find(20, 20), nullptr);
    EXPECT_EQ(Find(20, 20)->size, 2);
    EXPECT_EQ(Find(21, 20), Find(20, 20));

    See(21, 20);
    EXPECT_EQ(Find(20, 20), nullptr);
}

TEST_F(FogMemoryGameTest, OnlyWhatStandsStill) {
    AddReal(TANK, PLAYER_TEAM_GREEN, 2, 20, 20);
    AddReal(ROAD, PLAYER_TEAM_GREEN, 3, 21, 20);
    AddReal(SMLSLAB, PLAYER_TEAM_GREEN, 4, 22, 20);
    AddReal(CNCT_4W, PLAYER_TEAM_GREEN, 5, 23, 20);
    AddReal(RADAR, PLAYER_TEAM_RED, 6, 24, 20);
    AddReal(SMLTAPE, PLAYER_TEAM_GREEN, 7, 25, 20);
    AddReal(RADAR, PLAYER_TEAM_ALIEN, 8, 26, 20);

    for (int32_t grid_x = 20; grid_x <= 26; ++grid_x) {
        See(grid_x, 20);
        Lose(grid_x, 20);
    }

    ASSERT_EQ(FogMemory_Get(PLAYER_TEAM_RED).size(), 1u);
    EXPECT_EQ(FogMemory_Get(PLAYER_TEAM_RED)[0].unit_type, CNCT_4W);
}

TEST_F(FogMemoryGameTest, NothingThatIsGoneOrStoredWhenTheSightEnds) {
    const auto dead = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 20, 20);
    const auto exploding = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 3, 21, 20);
    const auto unfinished = AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 4, 22, 20);

    for (int32_t grid_x = 20; grid_x <= 22; ++grid_x) {
        See(grid_x, 20);
    }

    dead->hits = 0;
    exploding->SetOrder(ORDER_EXPLODE);
    unfinished->SetOrder(ORDER_IDLE);

    for (int32_t grid_x = 20; grid_x <= 22; ++grid_x) {
        Lose(grid_x, 20);
    }

    EXPECT_TRUE(FogMemory_Get(PLAYER_TEAM_RED).empty());
}

/* a mine is known once it is detected; one that was never detected must not give itself away */
TEST_F(FogMemoryGameTest, OnlyDetectedMines) {
    const auto known = AddReal(LANDMINE, PLAYER_TEAM_GREEN, 2, 20, 20);

    AddReal(LANDMINE, PLAYER_TEAM_GREEN, 3, 21, 20);
    known->SpotByTeam(PLAYER_TEAM_RED);

    for (int32_t round = 0; round < 2; ++round) {
        See(20, 20);
        See(21, 20);
        EXPECT_TRUE(FogMemory_Get(PLAYER_TEAM_RED).empty());
        EXPECT_TRUE(known->IsVisibleToTeam(PLAYER_TEAM_RED));

        Lose(20, 20);
        Lose(21, 20);
        ASSERT_EQ(FogMemory_Get(PLAYER_TEAM_RED).size(), 1u);
        ASSERT_NE(Find(20, 20), nullptr);
        EXPECT_EQ(Find(20, 20)->unit_type, LANDMINE);
        /* a mine fires at nobody */
        EXPECT_EQ(Find(20, 20)->attack, 0);
    }
}

TEST_F(FogMemoryGameTest, OnlyPlayersOfThisComputer) {
    AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 20, 20);

    for (const uint8_t team_type : {TEAM_TYPE_COMPUTER, TEAM_TYPE_REMOTE}) {
        UnitsManager_TeamInfo[PLAYER_TEAM_RED].team_type = team_type;

        Show(*UnitsManager_StationaryUnits.Begin()->Get());
        /* the sight of a computer player goes to its own maps, which the test has not */
        if (team_type == TEAM_TYPE_REMOTE) {
            See(20, 20);
            Lose(20, 20);
        }

        EXPECT_TRUE(FogMemory_Get(PLAYER_TEAM_RED).empty());
    }
}

/* the switches decide what is drawn, the lists are kept without them */
TEST_F(FogMemoryGameTest, TheSwitchesOnlyDecideWhatIsDrawn) {
    const auto mine = AddReal(LANDMINE, PLAYER_TEAM_GREEN, 3, 21, 20);

    AddReal(GUNTURRT, PLAYER_TEAM_GREEN, 2, 20, 20);
    mine->SpotByTeam(PLAYER_TEAM_RED);

    See(20, 20);
    See(21, 20);
    Lose(20, 20);
    Lose(21, 20);
    ASSERT_EQ(FogMemory_Get(PLAYER_TEAM_RED).size(), 2u);

    GameManager_PlayerTeam = PLAYER_TEAM_RED;
    DrawMap_UpdateFogMarks();
    EXPECT_EQ(DrawMap_FindFogMark(Point(20, 20)), nullptr);
    EXPECT_EQ(DrawMap_FindFogMark(Point(21, 20)), nullptr);

    Set("fog_memory", 1);
    DrawMap_UpdateFogMarks();
    EXPECT_NE(DrawMap_FindFogMark(Point(20, 20)), nullptr);
    EXPECT_EQ(DrawMap_FindFogMark(Point(21, 20)), nullptr);

    Set("fog_memory", 0);
    Set("fog_memory_mines", 1);
    DrawMap_UpdateFogMarks();
    EXPECT_EQ(DrawMap_FindFogMark(Point(20, 20)), nullptr);
    EXPECT_NE(DrawMap_FindFogMark(Point(21, 20)), nullptr);

    /* with everything in sight there is nothing to remember */
    GameManager_MaxSpy = true;
    DrawMap_UpdateFogMarks();
    GameManager_MaxSpy = false;
    EXPECT_EQ(DrawMap_FindFogMark(Point(21, 20)), nullptr);

    /* the other player at this computer sees only the own list */
    Set("fog_memory", 1);
    GameManager_PlayerTeam = PLAYER_TEAM_BLUE;
    DrawMap_UpdateFogMarks();
    GameManager_PlayerTeam = PLAYER_TEAM_RED;
    EXPECT_EQ(DrawMap_FindFogMark(Point(20, 20)), nullptr);
}

}  // namespace
