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

#ifndef UNITMENULAYOUT_HPP
#define UNITMENULAYOUT_HPP

#include <cstdint>
#include <vector>

/* The layout of the menu of a unit: which button stands where and in which color, for the three styles of the setting
 * "unit_menu_style". The buttons themselves come from units_manager.cpp, game_manager.cpp draws them.
 */

enum UnitMenuStyle : int32_t {
    UNITMENU_STYLE_PLAIN,    /* one column in one color, sorted by the number key, as in the original game */
    UNITMENU_STYLE_COLORS,   /* one column, the buttons in groups with a gap between them and a color each */
    UNITMENU_STYLE_SUBMENUS, /* like the groups, with the buttons that belong together in a sub-menu to the side */
    UNITMENU_STYLE_COUNT
};

/* the groups in the order of the menu */
enum UnitMenuGroup : int32_t {
    UNITMENU_GROUP_WORK,    /* what the unit is for: build, attack, repair, ... */
    UNITMENU_GROUP_CARGO,   /* fill, transfer, empty */
    UNITMENU_GROUP_JOIN,    /* enter and follow, and the ways: stop, rally point */
    UNITMENU_GROUP_UPGRADE, /* upgrade, upgrade all */
    UNITMENU_GROUP_STATE,   /* power, sentry, done, remove */
    UNITMENU_GROUP_COUNT
};

/* a button of a unit */
struct UnitMenuEntry {
    UnitMenuGroup group;
    /* it goes to the sub-menu of its group when that has at least two such buttons */
    bool folds;
    /* a click on it opens a sub-menu of its own, as Auto and Sentry do */
    bool opens_menu;
};

/* a button of a column */
struct UnitMenuItem {
    /* the index of the button, -1 for the one that opens the sub-menu of the group */
    int32_t entry;
    UnitMenuGroup group;
    /* from the top of the column to the top of the button */
    int32_t offset;

    [[nodiscard]] bool operator==(const UnitMenuItem& other) const = default;
};

/* the room around and between the buttons, and what a gap between two groups adds to it */
constexpr int32_t UNITMENU_SPACE{3};
constexpr int32_t UNITMENU_GROUP_GAP{5};

/* The column of the menu from top to bottom. The buttons are given in the order of their keys. */
[[nodiscard]] std::vector<UnitMenuItem> UnitMenu_GetItems(const std::vector<UnitMenuEntry>& entries,
                                                            UnitMenuStyle style, int32_t button_height);

/* The column of the sub-menu of \p group, empty when the group has none. */
[[nodiscard]] std::vector<UnitMenuItem> UnitMenu_GetSubMenu(const std::vector<UnitMenuEntry>& entries,
                                                              UnitMenuGroup group, int32_t button_height);

/* the height of a column */
[[nodiscard]] int32_t UnitMenu_GetHeight(const std::vector<UnitMenuItem>& items, int32_t button_height);

/* The left edge of a sub-menu as wide as the menu at \p menu_ulx: right of the menu, or left of it when there is no
 * room up to \p area_lrx or when \p prefers_left (the menu itself is left of its unit) and there is room there.
 */
[[nodiscard]] int32_t UnitMenu_GetSubMenuUlx(int32_t menu_ulx, int32_t width, int32_t area_ulx, int32_t area_lrx,
                                              bool prefers_left);

/* The top edge of a sub-menu: its first button is beside the one that opens it, which has its top at \p opener_uly,
 * unless the sub-menu would not end inside of the area.
 */
[[nodiscard]] int32_t UnitMenu_GetSubMenuUly(int32_t opener_uly, int32_t height, int32_t area_uly, int32_t area_lry);

/* the palette index \p color of the picture of the red button in the color of the group */
[[nodiscard]] uint8_t UnitMenu_GetColor(UnitMenuGroup group, uint8_t color);

#endif /* UNITMENULAYOUT_HPP */
