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


#include "constructorblocks.hpp"

#include "gametest.hpp"
#include "repairupgrade.hpp"

/* Constructors build roads, bridges and water platforms as blocks of 2x2 squares (rules "constructor_roads",
 * "constructor_platforms" and "constructor_bridges"). Whether a site can be built on needs terrain, and is not here.
 */

namespace {

class ConstructorBlocksTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        AutoRoadBridge_Clear();
        constructor = AddReal(CONSTRCT, PLAYER_TEAM_RED, 1, 10, 10);
        engineer = AddReal(ENGINEER, PLAYER_TEAM_RED, 2, 15, 15);
    }

    void TearDown() override {
        constructor->SetParent(nullptr);
        AutoRoadBridge_Clear();
        RealUnitsTest::TearDown();
    }

    /* the constructor waits in the block of roads it has finished on 10,10 to 11,11 */
    void FinishBlock() {
        SmartPointer<UnitInfo> first;

        for (uint32_t i = 0; i < 4; ++i) {
            const auto road = AddReal(ROAD, PLAYER_TEAM_RED, 10 + i, 10 + (i & 1), 10 + (i >> 1));

            if (i == 0) {
                first = road;
            }
        }

        constructor->SetOrder(ORDER_BUILD);
        constructor->SetOrderState(ORDER_STATE_UNIT_READY);
        constructor->SetParent(first.Get());
    }

    SmartPointer<UnitInfo> constructor;
    SmartPointer<UnitInfo> engineer;
};

TEST_F(ConstructorBlocksTest, EachTypeHasItsRule) {
    for (const auto unit_type : {ROAD, WTRPLTFM, BRIDGE}) {
        ConstructorRoads_SetOn(unit_type == ROAD);
        ConstructorPlatforms_SetOn(unit_type == WTRPLTFM);
        ConstructorBridges_SetOn(unit_type == BRIDGE);

        for (const auto other : {ROAD, WTRPLTFM, BRIDGE, CNCT_4W}) {
            EXPECT_EQ(ConstructorBlocks_IsBlock(constructor.Get(), other), other == unit_type) << other;
        }

        EXPECT_FALSE(ConstructorBlocks_IsBlock(engineer.Get(), unit_type));
    }
}

TEST_F(ConstructorBlocksTest, ABlockTakesTheTurnsOfFourSquares) {
    EXPECT_EQ(ConstructorBlocks_GetTurnsFactor(CONSTRCT, ROAD, PLAYER_TEAM_RED), 1);

    ConstructorRoads_SetOn(true);
    EXPECT_EQ(ConstructorBlocks_GetTurnsFactor(CONSTRCT, ROAD, PLAYER_TEAM_RED), 4);
    EXPECT_EQ(ConstructorBlocks_GetTurnsFactor(CONSTRCT, BRIDGE, PLAYER_TEAM_RED), 1);
    EXPECT_EQ(ConstructorBlocks_GetTurnsFactor(ENGINEER, ROAD, PLAYER_TEAM_RED), 1);
    EXPECT_EQ(ConstructorBlocks_GetTurnsFactor(CONSTRCT, ROAD, PLAYER_TEAM_GREEN), 1) << "computer player";
}

TEST_F(ConstructorBlocksTest, TheSiteOfABlockIsLarge) {
    EXPECT_TRUE(ConstructorBlocks_IsLargeSite(constructor.Get(), MININGST));
    EXPECT_FALSE(ConstructorBlocks_IsLargeSite(constructor.Get(), ROAD));

    ConstructorRoads_SetOn(true);
    EXPECT_TRUE(ConstructorBlocks_IsLargeSite(constructor.Get(), ROAD));
    EXPECT_FALSE(ConstructorBlocks_IsLargeSite(engineer.Get(), ROAD));
}

TEST_F(ConstructorBlocksTest, TheFourSquaresAreClosedWhileTheConstructorWaits) {
    FinishBlock();
    ASSERT_TRUE(ConstructorBlocks_IsWaitingInBlock(constructor.Get()));

    for (int32_t x = 9; x <= 12; ++x) {
        for (int32_t y = 9; y <= 12; ++y) {
            const bool is_inside = x >= 10 && x <= 11 && y >= 10 && y <= 11;

            EXPECT_EQ(ConstructorBlocks_GetWaitingBuilder(x, y), is_inside ? constructor.Get() : nullptr)
                << x << "," << y;
        }
    }

    EXPECT_EQ(ConstructorBlocks_GetWaitingBuilder(10, 10, PLAYER_TEAM_GREEN), nullptr);
    EXPECT_EQ(ConstructorBlocks_GetClosedSquares(engineer.Get()).size(), 4u);
    EXPECT_TRUE(ConstructorBlocks_GetClosedSquares(constructor.Get()).empty()) << "its own block";

    /* a player who does not see the constructor learns nothing */
    const auto tank = AddReal(TANK, PLAYER_TEAM_GREEN, 3, 14, 10);

    EXPECT_TRUE(ConstructorBlocks_GetClosedSquares(tank.Get()).empty());

    /* it has left */
    constructor->SetOrder(ORDER_AWAIT);
    constructor->SetParent(nullptr);
    EXPECT_EQ(ConstructorBlocks_GetWaitingBuilder(10, 10), nullptr);
    EXPECT_TRUE(ConstructorBlocks_GetClosedSquares(engineer.Get()).empty());
}

TEST_F(ConstructorBlocksTest, ALineSkipsWhatThePlayerHasThere) {
    AddReal(ROAD, PLAYER_TEAM_RED, 10, 20, 20);
    AddReal(ROAD, PLAYER_TEAM_GREEN, 11, 22, 20);

    EXPECT_TRUE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, ROAD, false, 20, 20));
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, ROAD, false, 21, 20));
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, ROAD, false, 22, 20)) << "road of another team";
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, CNCT_4W, false, 20, 20)) << "a road is no connector";
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, GUNTURRT, false, 20, 20)) << "not built in lines";
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_GREEN, ROAD, false, 22, 20)) << "computer player";
    EXPECT_FALSE(TerrainSkip_IsSkippable(PLAYER_TEAM_RED, ROAD, false, -1, 20));

    EXPECT_NE(ConstructorBlocks_GetOwnBlockUnit(PLAYER_TEAM_RED, 20, 20), nullptr);
    EXPECT_EQ(ConstructorBlocks_GetOwnBlockUnit(PLAYER_TEAM_RED, 22, 20), nullptr);
}

TEST_F(ConstructorBlocksTest, RoadsAndBridgesByTheGround) {
    EXPECT_TRUE(AutoRoadBridge_IsAvailable(engineer.Get()));
    EXPECT_FALSE(AutoRoadBridge_IsAvailable(constructor.Get()));

    ConstructorRoads_SetOn(true);
    EXPECT_FALSE(AutoRoadBridge_IsAvailable(constructor.Get())) << "it needs both rules";

    ConstructorBridges_SetOn(true);
    EXPECT_TRUE(AutoRoadBridge_IsAvailable(constructor.Get()));
    EXPECT_FALSE(AutoRoadBridge_IsAvailable(AddReal(ENGINEER, PLAYER_TEAM_GREEN, 3, 30, 30).Get()));
}

}  // namespace
