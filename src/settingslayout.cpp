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

#include <algorithm>
#include <array>

static constexpr int32_t SettingsLayout_Left{24};
static constexpr int32_t SettingsLayout_Right{SETTINGSLAYOUT_WIDTH - SettingsLayout_Left};
static constexpr int32_t SettingsLayout_ColumnGap{14};
/* the only column of a dialog with one is narrower, so that the values are not far from their names */
static constexpr int32_t SettingsLayout_SingleColumnWidth{420};
/* the black plate in the picture of the frame */
static constexpr Rect SettingsLayout_Title{108, 12, SETTINGSLAYOUT_WIDTH - 108, 29};
static constexpr int32_t SettingsLayout_TabsUly{34};
static constexpr int32_t SettingsLayout_TabHeight{19};
static constexpr int32_t SettingsLayout_TabGap{3};
static constexpr int32_t SettingsLayout_RowsUly{57};
static constexpr int32_t SettingsLayout_RowsUlyWithoutTabs{44};
/* the check boxes and arrows need 16 pixels, they are cut off a little in lower rows */
static constexpr int32_t SettingsLayout_RowHeight{16};
static constexpr int32_t SettingsLayout_MinRowHeight{15};
static constexpr int32_t SettingsLayout_HeadingHeight{13};
/* below a heading, and above the heading of a group that is not the first one */
static constexpr int32_t SettingsLayout_HeadingGap{2};
static constexpr int32_t SettingsLayout_GroupGap{5};
static constexpr int32_t SettingsLayout_HelpGap{5};
static constexpr int32_t SettingsLayout_HelpMargin{4};
static constexpr int32_t SettingsLayout_ButtonsGap{5};
static constexpr int32_t SettingsLayout_ButtonStep{SETTINGSLAYOUT_BUTTON_WIDTH + 12};
static constexpr int32_t SettingsLayout_Bottom{11};

/* places the groups, if \p layout is given, and returns the height of the highest column */
static int32_t SettingsLayout_PlaceGroups(const std::vector<SettingsLayoutGroup>& groups, int32_t column_count,
                                          int32_t rows_uly, int32_t row_height, SettingsLayout* layout) {
    std::array<int32_t, 2> heights{};
    int32_t column_ulx{SettingsLayout_Left};
    int32_t column_width{(SettingsLayout_Right - SettingsLayout_Left - SettingsLayout_ColumnGap) / 2};

    if (column_count < 2) {
        column_ulx = (SETTINGSLAYOUT_WIDTH - SettingsLayout_SingleColumnWidth) / 2;
        column_width = SettingsLayout_SingleColumnWidth;
    }

    for (const auto& group : groups) {
        const int32_t column = column_count < 2 ? 0 : std::clamp(group.column, 0, 1);
        const int32_t ulx = column_ulx + column * (column_width + SettingsLayout_ColumnGap);
        int32_t& height = heights[column];
        Rect heading{0, 0, 0, 0};

        if (height > 0) {
            height += SettingsLayout_GroupGap;
        }

        if (group.has_heading) {
            heading = {ulx, rows_uly + height, ulx + column_width, rows_uly + height + SettingsLayout_HeadingHeight};
            height += SettingsLayout_HeadingHeight + SettingsLayout_HeadingGap;
        }

        if (layout) {
            layout->headings.push_back(heading);
        }

        for (int32_t row = 0; row < group.row_count; ++row) {
            if (layout) {
                layout->rows.push_back(
                    {ulx, rows_uly + height, ulx + column_width, rows_uly + height + row_height});
            }

            height += row_height;
        }
    }

    return std::max(heights[0], heights[1]);
}

SettingsLayout SettingsLayout_Make(const std::vector<std::vector<SettingsLayoutGroup>>& tabs, int32_t open_tab,
                                   bool has_tabs, int32_t column_count, int32_t help_lines, int32_t text_height) {
    const int32_t rows_uly = has_tabs ? SettingsLayout_RowsUly : SettingsLayout_RowsUlyWithoutTabs;
    const int32_t help_height = (help_lines + 1) * text_height + 2 * SettingsLayout_HelpMargin + 1;
    SettingsLayout layout{};
    int32_t row_height{SettingsLayout_RowHeight + 1};
    int32_t height;

    do {
        --row_height;
        height = 0;

        for (const auto& groups : tabs) {
            height =
                std::max(height, SettingsLayout_PlaceGroups(groups, column_count, rows_uly, row_height, nullptr));
        }

        height += rows_uly + SettingsLayout_HelpGap + help_height + SettingsLayout_ButtonsGap +
                  SETTINGSLAYOUT_BUTTON_HEIGHT + SettingsLayout_Bottom;
    } while (height > SETTINGSLAYOUT_MAX_HEIGHT && row_height > SettingsLayout_MinRowHeight);

    layout.width = SETTINGSLAYOUT_WIDTH;
    layout.height = std::max(height, SETTINGSLAYOUT_MIN_HEIGHT);
    layout.title = SettingsLayout_Title;
    layout.buttons_uly = layout.height - SettingsLayout_Bottom - SETTINGSLAYOUT_BUTTON_HEIGHT;
    layout.help = {SettingsLayout_Left, layout.buttons_uly - SettingsLayout_ButtonsGap - help_height,
                   SettingsLayout_Right, layout.buttons_uly - SettingsLayout_ButtonsGap};

    if (has_tabs) {
        const int32_t count = static_cast<int32_t>(tabs.size());
        const int32_t room = SettingsLayout_Right - SettingsLayout_Left + SettingsLayout_TabGap;

        for (int32_t tab = 0; tab < count; ++tab) {
            layout.tabs.push_back({SettingsLayout_Left + room * tab / count, SettingsLayout_TabsUly,
                                   SettingsLayout_Left + room * (tab + 1) / count - SettingsLayout_TabGap,
                                   SettingsLayout_TabsUly + SettingsLayout_TabHeight});
        }
    }

    if (open_tab >= 0 && open_tab < static_cast<int32_t>(tabs.size())) {
        (void)SettingsLayout_PlaceGroups(tabs[open_tab], column_count, rows_uly, row_height, &layout);
    }

    return layout;
}

std::vector<int32_t> SettingsLayout_GetButtons(int32_t count) {
    const int32_t width = (count - 1) * SettingsLayout_ButtonStep + SETTINGSLAYOUT_BUTTON_WIDTH;
    std::vector<int32_t> result;

    for (int32_t button = 0; button < count; ++button) {
        result.push_back((SETTINGSLAYOUT_WIDTH - width) / 2 + button * SettingsLayout_ButtonStep);
    }

    return result;
}

std::vector<int32_t> SettingsLayout_GetFieldWidths(const std::vector<SettingsLayoutField>& rows, int32_t row_width) {
    std::vector<int32_t> result;
    int32_t common{0};

    for (const auto& row : rows) {
        common = std::max(common, row.field_width);
    }

    for (const auto& row : rows) {
        if (row.field_width > 0) {
            common = std::min(common, std::max(row.field_width, row_width - row.label_width - row.other_width));
        }
    }

    for (const auto& row : rows) {
        result.push_back(row.field_width == 0 ? 0 : std::max(row.field_width, common));
    }

    return result;
}

int32_t SettingsLayout_Stretch(int32_t position, int32_t source, int32_t size) {
    if (size <= source) {
        return position < size / 2 ? position : position + source - size;
    }

    /* forward to the first turn, back to the second one and forward to the end; one pixel more when it is uneven */
    const int32_t extra = size - source;
    const int32_t back = std::min(extra / 2, source);
    const int32_t turn = (source + back) / 2;

    if (position < turn) {
        return position;
    }

    if (position < turn + back) {
        return 2 * turn - 1 - position;
    }

    return std::clamp(position - extra, 0, source - 1);
}
