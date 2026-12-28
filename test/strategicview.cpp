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

#include "strategicview.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <vector>

static constexpr uint8_t COLOR{7};
static constexpr uint8_t EDGE{9};

static StrategicSymbol GetUnit(StrategicKind kind, int32_t team, int32_t grid_x, int32_t grid_y) {
    return {kind, team, grid_x * 64 + 32, grid_y * 64 + 32, 1, 1};
}

TEST(StrategicViewTest, UnitsStandAloneWhereThereIsRoom) {
    const std::vector<StrategicSymbol> units{GetUnit(STRATEGIC_KIND_ARMY, 0, 3, 3),
                                             GetUnit(STRATEGIC_KIND_ARMY, 0, 4, 3),
                                             GetUnit(STRATEGIC_KIND_BUILDING, 0, 5, 3)};
    const auto symbols = StrategicView_GetSymbols(units, 12);

    ASSERT_EQ(symbols.size(), 3u);
    /* buildings are drawn first */
    EXPECT_EQ(symbols[0].kind, STRATEGIC_KIND_BUILDING);
    EXPECT_EQ(symbols[1].count, 1);
}

TEST(StrategicViewTest, FarOutUnitsCloseTogetherAreCounted) {
    /* 4 pixels a square: a symbol covers a little more than 2 squares */
    const auto symbols = StrategicView_GetSymbols(
        {GetUnit(STRATEGIC_KIND_ARMY, 0, 0, 0), GetUnit(STRATEGIC_KIND_ARMY, 0, 2, 0),
         GetUnit(STRATEGIC_KIND_ARMY, 0, 4, 0), GetUnit(STRATEGIC_KIND_ARMY, 1, 1, 0),
         GetUnit(STRATEGIC_KIND_BUILDER, 0, 1, 1), GetUnit(STRATEGIC_KIND_BUILDING, 0, 0, 1),
         GetUnit(STRATEGIC_KIND_BUILDING, 0, 1, 2)},
        4);

    ASSERT_EQ(symbols.size(), 6u);

    /* a building never joins others, each team and each kind has its own symbol */
    const auto pair = std::find_if(symbols.begin(), symbols.end(), [](const auto& symbol) { return symbol.count > 1; });

    ASSERT_NE(pair, symbols.end());
    EXPECT_EQ(pair->kind, STRATEGIC_KIND_ARMY);
    EXPECT_EQ(pair->team, 0);
    EXPECT_EQ(pair->count, 2);
    /* in the middle of its units */
    EXPECT_EQ(pair->x, 64 + 32);
    EXPECT_EQ(pair->y, 32);
}

TEST(StrategicViewTest, OnlyChangedSymbolsAreDrawnAgain) {
    std::vector<StrategicSymbol> units{GetUnit(STRATEGIC_KIND_ARMY, 0, 3, 3), GetUnit(STRATEGIC_KIND_AIR, 1, 9, 9)};
    const auto before = StrategicView_GetSymbols(units, 12);

    EXPECT_TRUE(StrategicView_GetChanges(before, before).empty());

    units[0].x += 8;

    /* the old place and the new one */
    const auto changes = StrategicView_GetChanges(before, StrategicView_GetSymbols(units, 12));

    ASSERT_EQ(changes.size(), 2u);
    EXPECT_EQ(changes[0].kind, STRATEGIC_KIND_ARMY);
    EXPECT_EQ(changes[1].kind, STRATEGIC_KIND_ARMY);
}

/* farther out a building is a filled square, turrets and units are always symbols */
TEST(StrategicViewTest, OnlyUnarmedBuildingsKeepTheirPictures) {
    EXPECT_TRUE(StrategicView_HasPicture(STRATEGIC_KIND_BUILDING, 12));
    EXPECT_TRUE(StrategicView_HasPicture(STRATEGIC_KIND_BUILDING, 8));
    EXPECT_TRUE(StrategicView_HasPicture(STRATEGIC_KIND_MINE, 8));
    EXPECT_FALSE(StrategicView_HasPicture(STRATEGIC_KIND_BUILDING, 7));
    EXPECT_FALSE(StrategicView_HasPicture(STRATEGIC_KIND_TURRET, 12));
    EXPECT_FALSE(StrategicView_HasPicture(STRATEGIC_KIND_ARMY, 12));
}

/* buildings side by side share a line, every other pixel of their pictures is tinted once, also when the map is drawn
 * in parts
 */
TEST(StrategicViewTest, FramesShareALineAndTintOnce) {
    constexpr int32_t SIZE{32};
    constexpr uint8_t GROUND{20};
    std::vector<uint8_t> tint(256);

    for (int32_t i = 0; i < 256; ++i) {
        tint[i] = static_cast<uint8_t>(i + 1);
    }

    const Rect left{2, 3, 15, 16};
    const Rect right{14, 3, 27, 16};
    std::vector<uint8_t> whole(SIZE * SIZE, GROUND);
    std::vector<uint8_t> parts(SIZE * SIZE, GROUND);

    StrategicView_DrawFrame(left, whole.data(), SIZE, {0, 0, SIZE, SIZE}, COLOR, tint.data());
    StrategicView_DrawFrame(right, whole.data(), SIZE, {0, 0, SIZE, SIZE}, COLOR, tint.data());

    for (int32_t y = 0; y < SIZE; ++y) {
        for (int32_t x = 0; x < SIZE; ++x) {
            const bool is_inside = x >= 2 && x <= 26 && y >= 3 && y <= 15;
            const bool is_line = x == 2 || x == 14 || x == 26 || y == 3 || y == 15;

            EXPECT_EQ(whole[y * SIZE + x], !is_inside ? GROUND : is_line ? COLOR : GROUND + 1) << x << "," << y;
        }
    }

    for (const Rect& clip : {Rect{0, 0, 14, SIZE}, Rect{14, 0, SIZE, 9}, Rect{14, 9, SIZE, SIZE}}) {
        StrategicView_DrawFrame(left, parts.data(), SIZE, clip, COLOR, tint.data());
        StrategicView_DrawFrame(right, parts.data(), SIZE, clip, COLOR, tint.data());
    }

    EXPECT_EQ(whole, parts);
}

/* what is drawn stays inside the bounds and the clip: the map is only drawn again there */
TEST(StrategicViewTest, DrawsInsideItsBounds) {
    constexpr int32_t SIZE{64};

    for (int32_t tile_size = 1; tile_size <= STRATEGICVIEW_TILE_SIZE; ++tile_size) {
        for (int32_t kind = STRATEGIC_KIND_BUILDING; kind <= STRATEGIC_KIND_AIR; ++kind) {
            for (const int32_t count : {1, 2, 17, 123}) {
                const bool is_building = kind <= STRATEGIC_KIND_MINE;
                const StrategicSymbol symbol{static_cast<StrategicKind>(kind), 0, 0, 0, is_building ? 2 : 1, count};
                const Rect bounds = StrategicView_GetBounds(symbol, tile_size);
                std::vector<uint8_t> whole(SIZE * SIZE);
                std::vector<uint8_t> parts(SIZE * SIZE);

                StrategicView_Draw(symbol, tile_size, whole.data(), SIZE, {0, 0, SIZE, SIZE}, 30, 30, COLOR, EDGE);

                int32_t drawn = 0;

                for (int32_t y = 0; y < SIZE; ++y) {
                    for (int32_t x = 0; x < SIZE; ++x) {
                        if (whole[y * SIZE + x]) {
                            ++drawn;
                            EXPECT_TRUE(x - 30 >= bounds.ulx && x - 30 < bounds.lrx && y - 30 >= bounds.uly &&
                                        y - 30 < bounds.lry)
                                << kind << " " << tile_size << " " << count << ": " << x << "," << y;
                        }
                    }
                }

                EXPECT_GT(drawn, 0);
                EXPECT_NE(std::find(whole.begin(), whole.end(), COLOR), whole.end()) << kind << " " << tile_size;

                /* drawn in two parts it is the same */
                StrategicView_Draw(symbol, tile_size, parts.data(), SIZE, {0, 0, 31, SIZE}, 30, 30, COLOR, EDGE);
                StrategicView_Draw(symbol, tile_size, parts.data(), SIZE, {31, 0, SIZE, SIZE}, 30, 30, COLOR, EDGE);

                EXPECT_EQ(whole, parts);
            }
        }
    }
}
