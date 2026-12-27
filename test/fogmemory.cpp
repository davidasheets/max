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

#include <gtest/gtest.h>

namespace {

class FogMemoryTest : public ::testing::Test {
protected:
    void SetUp() override { FogMemory_Clear(); }
    void TearDown() override { FogMemory_Clear(); }

    static FogMark Make(ResourceID unit_type, int32_t grid_x, int32_t grid_y, int32_t size, int32_t turn = 5) {
        FogMark mark;

        mark.unit_type = unit_type;
        mark.team = 1;
        mark.grid_x = grid_x;
        mark.grid_y = grid_y;
        mark.size = size;
        mark.turn = turn;

        return mark;
    }
};

TEST_F(FogMemoryTest, EachTeamHasItsOwnList) {
    FogMemory_Remember(0, Make(GUNTURRT, 10, 12, 1));

    ASSERT_NE(FogMemory_Find(0, Point(10, 12)), nullptr);
    EXPECT_EQ(FogMemory_Find(0, Point(10, 12))->unit_type, GUNTURRT);
    EXPECT_EQ(FogMemory_Find(0, Point(11, 12)), nullptr);
    EXPECT_EQ(FogMemory_Find(2, Point(10, 12)), nullptr);

    FogMemory_Forget(2, Point(10, 12));
    EXPECT_EQ(FogMemory_Get(0).size(), 1u);

    FogMemory_Forget(0, Point(10, 12));
    EXPECT_TRUE(FogMemory_Get(0).empty());
}

/* a large building is seen again when any of its squares is */
TEST_F(FogMemoryTest, EachSquareOfALargeBuildingForgetsIt) {
    for (const Point square : {Point(20, 30), Point(21, 30), Point(20, 31), Point(21, 31)}) {
        FogMemory_Remember(0, Make(MININGST, 20, 30, 2));

        for (const Point outside : {Point(19, 30), Point(22, 31), Point(20, 29), Point(21, 32)}) {
            FogMemory_Forget(0, outside);
        }

        EXPECT_NE(FogMemory_Find(0, square), nullptr);

        FogMemory_Forget(0, square);
        EXPECT_TRUE(FogMemory_Get(0).empty());
    }
}

TEST_F(FogMemoryTest, WhatIsSeenLaterTakesThePlace) {
    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1, 5));
    FogMemory_Remember(0, Make(RADAR, 12, 10, 1, 5));
    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1, 8));

    ASSERT_EQ(FogMemory_Get(0).size(), 2u);
    EXPECT_EQ(FogMemory_Find(0, Point(10, 10))->turn, 8);

    /* a large building over the place of both */
    FogMemory_Remember(0, Make(MININGST, 11, 9, 2, 9));
    ASSERT_EQ(FogMemory_Get(0).size(), 2u);
    EXPECT_EQ(FogMemory_Find(0, Point(12, 10))->unit_type, MININGST);
    EXPECT_NE(FogMemory_Find(0, Point(10, 10)), nullptr);
}

/* connectors are built over mines */
TEST_F(FogMemoryTest, AMineAndAConnectorOnOneSquare) {
    FogMemory_Remember(0, Make(LANDMINE, 10, 10, 1));
    FogMemory_Remember(0, Make(CNCT_4W, 10, 10, 1));
    EXPECT_EQ(FogMemory_Get(0).size(), 2u);

    FogMemory_Remember(0, Make(LANDMINE, 10, 10, 1, 7));
    EXPECT_EQ(FogMemory_Get(0).size(), 2u);

    FogMemory_Forget(0, Point(10, 10));
    EXPECT_TRUE(FogMemory_Get(0).empty());
}

TEST_F(FogMemoryTest, TheVersionTellsOfChangesOnly) {
    uint32_t version = FogMemory_GetVersion();

    FogMemory_Forget(0, Point(1, 1));
    EXPECT_EQ(FogMemory_GetVersion(), version);

    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1));
    EXPECT_NE(FogMemory_GetVersion(), version);

    version = FogMemory_GetVersion();
    FogMemory_Forget(0, Point(9, 10));
    EXPECT_EQ(FogMemory_GetVersion(), version);

    FogMemory_Forget(0, Point(10, 10));
    EXPECT_NE(FogMemory_GetVersion(), version);
}

TEST_F(FogMemoryTest, AnEliminatedTeamIsForgotten) {
    FogMark other = Make(RADAR, 5, 5, 1);

    other.team = 3;
    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1));
    FogMemory_Remember(0, other);
    FogMemory_Remember(2, Make(GUNTURRT, 10, 10, 1));

    FogMemory_ForgetOwner(1);
    ASSERT_EQ(FogMemory_Get(0).size(), 1u);
    EXPECT_EQ(FogMemory_Get(0)[0].team, 3);
    EXPECT_TRUE(FogMemory_Get(2).empty());
}

TEST_F(FogMemoryTest, OldMinesGetGrayer) {
    EXPECT_EQ(FogMemory_GetShade(5, 5), 0);
    EXPECT_EQ(FogMemory_GetShade(5, 14), 0);
    EXPECT_EQ(FogMemory_GetShade(5, 15), 1);
    EXPECT_EQ(FogMemory_GetShade(5, 29), 1);
    EXPECT_EQ(FogMemory_GetShade(5, 30), 2);
}

TEST_F(FogMemoryTest, ASaveKeepsEverything) {
    const FogMark mark{GUNTURRT, 4, 10, 12, 1, 42, 3, 17, -2, 5, 8, 0x21, 16, 9, 2};

    FogMemory_Remember(0, mark);
    FogMemory_Remember(0, Make(LANDMINE, 7, 8, 1));
    FogMemory_Remember(3, Make(MININGST, 20, 30, 2));

    const std::string text = FogMemory_SaveState();

    FogMemory_Clear();
    EXPECT_TRUE(FogMemory_Get(0).empty());

    FogMemory_LoadState(text);
    ASSERT_EQ(FogMemory_Get(0).size(), 2u);
    EXPECT_EQ(FogMemory_Get(0)[0], mark);
    EXPECT_EQ(FogMemory_Get(0)[1], Make(LANDMINE, 7, 8, 1));
    ASSERT_EQ(FogMemory_Get(3).size(), 1u);
    EXPECT_EQ(FogMemory_Get(3)[0], Make(MININGST, 20, 30, 2));
}

TEST_F(FogMemoryTest, ADamagedSaveLeavesOutWhatIsWrong) {
    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1));
    FogMemory_LoadState("not a list");
    EXPECT_TRUE(FogMemory_Get(0).empty());

    FogMemory_LoadState("{}");
    EXPECT_TRUE(FogMemory_Get(0).empty());

    FogMemory_Remember(0, Make(GUNTURRT, 10, 10, 1));

    const std::string good = FogMemory_SaveState();
    const std::string entry = good.substr(1, good.size() - 2);

    /* too short, text, the team that remembers, the type, the size, a picture, a number that does not fit */
    FogMemory_LoadState("[[0,1,2],[\"a\"],7," + entry +
                        ",[9,1,1,5,5,1,5,0,-1,0,0,0,0,0,0,0],[0,9999,1,5,5,1,5,0,-1,0,0,0,0,0,0,0],"
                        "[0,1,1,5,5,7,5,0,-1,0,0,0,0,0,0,0],[0,1,1,5,5,1,5,-4,-1,0,0,0,0,0,0,0],"
                        "[0,1,1,5,5,1,99999999999,0,-1,0,0,0,0,0,0,0]]");
    ASSERT_EQ(FogMemory_Get(0).size(), 1u);
    EXPECT_EQ(FogMemory_Get(0)[0], Make(GUNTURRT, 10, 10, 1));
}

TEST_F(FogMemoryTest, WrongTeamsAreHarmless) {
    FogMemory_Remember(-1, Make(GUNTURRT, 10, 10, 1));
    FogMemory_Remember(FOGMEMORY_TEAM_COUNT, Make(GUNTURRT, 10, 10, 1));
    FogMemory_Forget(-1, Point(10, 10));
    EXPECT_EQ(FogMemory_Find(FOGMEMORY_TEAM_COUNT, Point(10, 10)), nullptr);
    EXPECT_EQ(FogMemory_SaveState(), "[]");
}

}  // namespace
