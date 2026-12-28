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

#include "unitmenulayout.hpp"

#include <gtest/gtest.h>

static constexpr int32_t HEIGHT{20};

/* the menu of an engineer in the order of the keys: build, fill, transfer, empty, enter, refill, park, done, follow */
static const std::vector<UnitMenuEntry> ENGINEER{
    {UNITMENU_GROUP_WORK, false, false}, {UNITMENU_GROUP_CARGO, true, false}, {UNITMENU_GROUP_CARGO, true, false},
    {UNITMENU_GROUP_CARGO, true, false}, {UNITMENU_GROUP_JOIN, true, false},  {UNITMENU_GROUP_CARGO, true, false},
    {UNITMENU_GROUP_STATE, false, true}, {UNITMENU_GROUP_STATE, false, false}, {UNITMENU_GROUP_JOIN, true, false}};

static std::vector<int32_t> GetEntries(const std::vector<UnitMenuItem>& items) {
    std::vector<int32_t> result;

    for (const auto& item : items) {
        result.push_back(item.entry);
    }

    return result;
}

TEST(UnitMenuTest, PlainStyleIsTheMenuOfTheOriginalGame) {
    const auto items = UnitMenu_GetItems(ENGINEER, UNITMENU_STYLE_PLAIN, HEIGHT);

    EXPECT_EQ(GetEntries(items), (std::vector<int32_t>{0, 1, 2, 3, 4, 5, 6, 7, 8}));
    EXPECT_EQ(items[0].offset, 3);
    EXPECT_EQ(items[8].offset, 3 + 8 * 23);
    /* nine buttons and ten spaces */
    EXPECT_EQ(UnitMenu_GetHeight(items, HEIGHT), 9 * HEIGHT + 10 * 3);
}

TEST(UnitMenuTest, GroupsStandTogetherWithAGapBetween) {
    const auto items = UnitMenu_GetItems(ENGINEER, UNITMENU_STYLE_COLORS, HEIGHT);

    EXPECT_EQ(GetEntries(items), (std::vector<int32_t>{0, 1, 2, 3, 5, 4, 8, 6, 7}));
    EXPECT_EQ(items[1].offset - items[0].offset, 28);
    EXPECT_EQ(items[2].offset - items[1].offset, 23);
    EXPECT_EQ(UnitMenu_GetHeight(items, HEIGHT), 9 * HEIGHT + 10 * 3 + 3 * 5);
}

TEST(UnitMenuTest, SubMenusHoldWhatBelongsTogether) {
    const auto items = UnitMenu_GetItems(ENGINEER, UNITMENU_STYLE_SUBMENUS, HEIGHT);

    EXPECT_EQ(items, (std::vector<UnitMenuItem>{{0, UNITMENU_GROUP_WORK, 3},
                                                 {-1, UNITMENU_GROUP_CARGO, 31},
                                                 {-1, UNITMENU_GROUP_JOIN, 59},
                                                 {6, UNITMENU_GROUP_STATE, 87},
                                                 {7, UNITMENU_GROUP_STATE, 110}}));

    EXPECT_EQ(GetEntries(UnitMenu_GetSubMenu(ENGINEER, UNITMENU_GROUP_CARGO, HEIGHT)),
              (std::vector<int32_t>{1, 2, 3, 5}));
    EXPECT_EQ(UnitMenu_GetSubMenu(ENGINEER, UNITMENU_GROUP_JOIN, HEIGHT),
              (std::vector<UnitMenuItem>{{4, UNITMENU_GROUP_JOIN, 3}, {8, UNITMENU_GROUP_JOIN, 26}}));
}

TEST(UnitMenuTest, SingleButtonNeedsNoSubMenu) {
    const std::vector<UnitMenuEntry> entries{{UNITMENU_GROUP_CARGO, true, false},
                                              {UNITMENU_GROUP_JOIN, true, false},
                                              {UNITMENU_GROUP_JOIN, false, false}};

    EXPECT_EQ(GetEntries(UnitMenu_GetItems(entries, UNITMENU_STYLE_SUBMENUS, HEIGHT)),
              (std::vector<int32_t>{0, 1, 2}));
    EXPECT_TRUE(UnitMenu_GetSubMenu(entries, UNITMENU_GROUP_CARGO, HEIGHT).empty());
    EXPECT_TRUE(UnitMenu_GetSubMenu(entries, UNITMENU_GROUP_JOIN, HEIGHT).empty());
    EXPECT_EQ(UnitMenu_GetHeight({}, HEIGHT), 0);
}

TEST(UnitMenuTest, SubMenuStaysInsideTheMap) {
    /* to the right, to the left at the right edge or beside a menu left of its unit, right again without room */
    EXPECT_EQ(UnitMenu_GetSubMenuUlx(300, 48, 180, 620, false), 348);
    EXPECT_EQ(UnitMenu_GetSubMenuUlx(560, 48, 180, 620, false), 512);
    EXPECT_EQ(UnitMenu_GetSubMenuUlx(500, 48, 180, 620, true), 452);
    EXPECT_EQ(UnitMenu_GetSubMenuUlx(200, 48, 180, 620, true), 248);

    EXPECT_EQ(UnitMenu_GetSubMenuUly(100, 95, 20, 460), 97);
    EXPECT_EQ(UnitMenu_GetSubMenuUly(440, 95, 20, 460), 365);
    EXPECT_EQ(UnitMenu_GetSubMenuUly(21, 95, 20, 460), 20);
}

TEST(UnitMenuTest, ColorsAreTheSameOnEveryPlanet) {
    for (int32_t group = 0; group < UNITMENU_GROUP_COUNT; ++group) {
        for (const int32_t color : {63, 230, 227, 228}) {
            const int32_t result = UnitMenu_GetColor(static_cast<UnitMenuGroup>(group), static_cast<uint8_t>(color));

            /* 0 is transparent, 9 to 31 and 64 to 159 change with the planet or are animated */
            EXPECT_GT(result, 0);
            EXPECT_TRUE(result < 9 || (result > 31 && result < 64) || result > 159) << result;
        }

        EXPECT_EQ(UnitMenu_GetColor(static_cast<UnitMenuGroup>(group), 0), 0);
        EXPECT_EQ(UnitMenu_GetColor(static_cast<UnitMenuGroup>(group), 213), 213);
    }

    EXPECT_EQ(UnitMenu_GetColor(UNITMENU_GROUP_WORK, 63), 63);
}
