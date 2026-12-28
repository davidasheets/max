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

#include <algorithm>
#include <array>

/* the colors of the picture of the button: the face, its dots, the frame and the corners of the frame */
static constexpr std::array<uint8_t, 4> UnitMenu_SourceColors{63, 230, 227, 228};

/* the same for each group, from the part of the palette that is the same on every planet */
static constexpr std::array<std::array<uint8_t, 4>, UNITMENU_GROUP_COUNT> UnitMenu_GroupColors{{
    {63, 230, 227, 228},  /* red, the picture as it is */
    {55, 53, 49, 51},     /* blue */
    {240, 254, 41, 223},  /* olive with a gold frame */
    {248, 245, 241, 242}, /* violet */
    {206, 212, 178, 214}, /* grey */
}};

static bool UnitMenu_HasSubMenu(const std::vector<UnitMenuEntry>& entries, UnitMenuGroup group) {
    return std::count_if(entries.begin(), entries.end(), [group](const UnitMenuEntry& entry) {
               return entry.group == group && entry.folds;
           }) >= 2;
}

std::vector<UnitMenuItem> UnitMenu_GetItems(const std::vector<UnitMenuEntry>& entries, UnitMenuStyle style,
                                              int32_t button_height) {
    std::vector<UnitMenuItem> result;
    int32_t offset{UNITMENU_SPACE};

    const auto add = [&](int32_t entry, UnitMenuGroup group) {
        if (style != UNITMENU_STYLE_PLAIN && !result.empty() && result.back().group != group) {
            offset += UNITMENU_GROUP_GAP;
        }

        result.push_back({entry, group, offset});
        offset += button_height + UNITMENU_SPACE;
    };

    if (style == UNITMENU_STYLE_PLAIN) {
        for (size_t i = 0; i < entries.size(); ++i) {
            add(static_cast<int32_t>(i), entries[i].group);
        }

        return result;
    }

    for (int32_t index = 0; index < UNITMENU_GROUP_COUNT; ++index) {
        const auto group = static_cast<UnitMenuGroup>(index);
        const bool has_sub_menu = style == UNITMENU_STYLE_SUBMENUS && UnitMenu_HasSubMenu(entries, group);

        if (has_sub_menu) {
            add(-1, group);
        }

        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].group == group && !(has_sub_menu && entries[i].folds)) {
                add(static_cast<int32_t>(i), group);
            }
        }
    }

    return result;
}

std::vector<UnitMenuItem> UnitMenu_GetSubMenu(const std::vector<UnitMenuEntry>& entries, UnitMenuGroup group,
                                                int32_t button_height) {
    std::vector<UnitMenuItem> result;

    if (UnitMenu_HasSubMenu(entries, group)) {
        int32_t offset{UNITMENU_SPACE};

        for (size_t i = 0; i < entries.size(); ++i) {
            if (entries[i].group == group && entries[i].folds) {
                result.push_back({static_cast<int32_t>(i), group, offset});
                offset += button_height + UNITMENU_SPACE;
            }
        }
    }

    return result;
}

int32_t UnitMenu_GetHeight(const std::vector<UnitMenuItem>& items, int32_t button_height) {
    return items.empty() ? 0 : items.back().offset + button_height + UNITMENU_SPACE;
}

int32_t UnitMenu_GetSubMenuUlx(int32_t menu_ulx, int32_t width, int32_t area_ulx, int32_t area_lrx,
                                bool prefers_left) {
    const bool has_room_left = menu_ulx - width >= area_ulx;
    const bool has_room_right = menu_ulx + 2 * width <= area_lrx;

    return has_room_left && (prefers_left || !has_room_right) ? menu_ulx - width : menu_ulx + width;
}

int32_t UnitMenu_GetSubMenuUly(int32_t opener_uly, int32_t height, int32_t area_uly, int32_t area_lry) {
    return std::max(area_uly, std::min(opener_uly - UNITMENU_SPACE, area_lry - height));
}

uint8_t UnitMenu_GetColor(UnitMenuGroup group, uint8_t color) {
    const auto it = std::find(UnitMenu_SourceColors.begin(), UnitMenu_SourceColors.end(), color);

    return it != UnitMenu_SourceColors.end() ? UnitMenu_GroupColors[group][it - UnitMenu_SourceColors.begin()]
                                              : color;
}
