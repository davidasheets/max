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

#include "settingslayout.hpp"

#include <gtest/gtest.h>

#include <cstdlib>

namespace {

using Groups = std::vector<SettingsLayoutGroup>;

bool AreApart(const Rect& first, const Rect& second) {
    return first.lrx <= second.ulx || second.lrx <= first.ulx || first.lry <= second.uly || second.lry <= first.uly;
}

/* a tab as high as the highest one and a low one */
const std::vector<Groups> TwoTabs{{{true, 0, 5}, {true, 0, 6}, {true, 1, 8}, {true, 1, 5}},
                                  {{true, 0, 3}, {true, 1, 2}}};

TEST(SettingsLayoutTest, NothingOverlapsAndAllIsInside) {
    for (int32_t tab = 0; tab < 2; ++tab) {
        const SettingsLayout layout = SettingsLayout_Make(TwoTabs, tab, true, 2, 7, 10);
        std::vector<Rect> all{layout.title, layout.help, {24, layout.buttons_uly, 576, layout.buttons_uly + 24}};

        ASSERT_EQ(layout.tabs.size(), 2u);
        ASSERT_EQ(layout.headings.size(), TwoTabs[tab].size());
        EXPECT_EQ(layout.rows.size(), tab == 0 ? 24u : 5u);

        all.insert(all.end(), layout.tabs.begin(), layout.tabs.end());
        all.insert(all.end(), layout.headings.begin(), layout.headings.end());
        all.insert(all.end(), layout.rows.begin(), layout.rows.end());

        for (size_t i = 0; i < all.size(); ++i) {
            EXPECT_LT(all[i].ulx, all[i].lrx);
            EXPECT_LT(all[i].uly, all[i].lry);
            EXPECT_GE(all[i].ulx, 10);
            EXPECT_GE(all[i].uly, 10);
            EXPECT_LE(all[i].lrx, layout.width - 10);
            EXPECT_LE(all[i].lry, layout.height - 10);

            for (size_t k = i + 1; k < all.size(); ++k) {
                EXPECT_TRUE(AreApart(all[i], all[k])) << i << " and " << k;
            }
        }
    }
}

TEST(SettingsLayoutTest, NothingJumpsWhenTheTabChanges) {
    const SettingsLayout first = SettingsLayout_Make(TwoTabs, 0, true, 2, 7, 10);
    const SettingsLayout second = SettingsLayout_Make(TwoTabs, 1, true, 2, 7, 10);

    EXPECT_EQ(first.height, second.height);
    EXPECT_EQ(first.help.uly, second.help.uly);
    EXPECT_EQ(first.buttons_uly, second.buttons_uly);
    EXPECT_EQ(first.rows[0].uly, second.rows[0].uly);
    EXPECT_EQ(first.rows[0].lry - first.rows[0].uly, second.rows[0].lry - second.rows[0].uly);
}

/* rows without a heading get no place for one, a dialog without tabs has no room for them */
TEST(SettingsLayoutTest, PlainListOfRows) {
    const SettingsLayout layout = SettingsLayout_Make({{{false, 0, 4}}}, 0, false, 1, 4, 10);

    EXPECT_TRUE(layout.tabs.empty());
    ASSERT_EQ(layout.headings.size(), 1u);
    EXPECT_EQ(layout.headings[0].lrx, layout.headings[0].ulx);
    ASSERT_EQ(layout.rows.size(), 4u);
    EXPECT_LT(layout.rows[0].uly, 50);
    EXPECT_EQ(layout.rows[1].uly, layout.rows[0].lry);
    EXPECT_EQ(layout.rows[0].ulx + layout.rows[0].lrx, layout.width);
    EXPECT_EQ(layout.height, SETTINGSLAYOUT_MIN_HEIGHT);
}

TEST(SettingsLayoutTest, ButtonsAreCentered) {
    for (int32_t count = 1; count <= 4; ++count) {
        const auto buttons = SettingsLayout_GetButtons(count);

        ASSERT_EQ(buttons.size(), static_cast<size_t>(count));
        EXPECT_EQ(buttons.front() + buttons.back() + SETTINGSLAYOUT_BUTTON_WIDTH, SETTINGSLAYOUT_WIDTH);
        EXPECT_GE(buttons.front(), 24);

        for (int32_t button = 1; button < count; ++button) {
            EXPECT_GT(buttons[button], buttons[button - 1] + SETTINGSLAYOUT_BUTTON_WIDTH);
        }
    }
}

/* the fields are as narrow as the row with the long label needs them, only wider values stick out */
TEST(SettingsLayoutTest, FieldsLineUpWhereTheLabelsLetThem) {
    const auto widths = SettingsLayout_GetFieldWidths({{50, 80, 0}, {60, 100, 10}, {180, 40, 0}, {90, 0, 0}}, 250);

    EXPECT_EQ(widths, (std::vector<int32_t>{80, 100, 70, 0}));

    /* there is room for the widest value beside all labels */
    EXPECT_EQ(SettingsLayout_GetFieldWidths({{50, 80, 0}, {60, 100, 10}, {90, 0, 0}}, 250),
              (std::vector<int32_t>{100, 100, 0}));

    /* a value is never cut off for the label */
    EXPECT_EQ(SettingsLayout_GetFieldWidths({{240, 40, 0}}, 250), (std::vector<int32_t>{40}));
}

TEST(SettingsLayoutTest, StretchHasNoSeam) {
    for (const int32_t size : {400, 401, 500, 600, 601}) {
        EXPECT_EQ(SettingsLayout_Stretch(0, 400, size), 0);
        EXPECT_EQ(SettingsLayout_Stretch(size - 1, 400, size), 399);

        for (int32_t position = 1; position < size; ++position) {
            EXPECT_LE(std::abs(SettingsLayout_Stretch(position, 400, size) -
                               SettingsLayout_Stretch(position - 1, 400, size)),
                      1)
                << position << " of " << size;
        }
    }

    /* a smaller picture keeps both edges */
    EXPECT_EQ(SettingsLayout_Stretch(0, 30, 19), 0);
    EXPECT_EQ(SettingsLayout_Stretch(8, 30, 19), 8);
    EXPECT_EQ(SettingsLayout_Stretch(9, 30, 19), 20);
    EXPECT_EQ(SettingsLayout_Stretch(18, 30, 19), 29);
}

}  // namespace
