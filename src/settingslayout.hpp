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

#ifndef SETTINGSLAYOUT_HPP
#define SETTINGSLAYOUT_HPP

#include <cstdint>
#include <vector>

#include "rect.h"

/* Where everything stands in the settings dialogs (aisettingsmenu.cpp): a title, tabs, groups of rows with headings in
 * one or two columns, a field with the help of a row, and the buttons. All places are relative to the dialog.
 */

/* rows that belong together, one below the other */
struct SettingsLayoutGroup {
    bool has_heading;
    int32_t column;
    int32_t row_count;
};

struct SettingsLayout {
    int32_t width;
    int32_t height;
    Rect title;
    std::vector<Rect> tabs;
    /* a rectangle for every group of the open tab, empty for a group without a heading */
    std::vector<Rect> headings;
    /* the rows of all groups of the open tab in order */
    std::vector<Rect> rows;
    Rect help;
    int32_t buttons_uly;
};

constexpr int32_t SETTINGSLAYOUT_WIDTH{600};
/* the height of the frame picture, no dialog is lower, and of the smallest screen */
constexpr int32_t SETTINGSLAYOUT_MIN_HEIGHT{422};
constexpr int32_t SETTINGSLAYOUT_MAX_HEIGHT{480};
constexpr int32_t SETTINGSLAYOUT_BUTTON_WIDTH{112};
constexpr int32_t SETTINGSLAYOUT_BUTTON_HEIGHT{24};
constexpr int32_t SETTINGSLAYOUT_INDENT{12};

/* The layout of a dialog whose tabs have the groups \p tabs. A dialog without tabs has one entry and \p has_tabs is
 * false. All tabs get the height of the one with the most rows, so that nothing jumps when the tab changes. The help
 * has a line for the name of the row and \p help_lines lines of text, each \p text_height high.
 */
[[nodiscard]] SettingsLayout SettingsLayout_Make(const std::vector<std::vector<SettingsLayoutGroup>>& tabs,
                                                 int32_t open_tab, bool has_tabs, int32_t column_count,
                                                 int32_t help_lines, int32_t text_height);

/* the left edges of \p count buttons side by side in the middle of the dialog */
[[nodiscard]] std::vector<int32_t> SettingsLayout_GetButtons(int32_t count);

/* what the parts of a row need, in pixels */
struct SettingsLayoutField {
    int32_t label_width;
    /* the value field with its arrows, 0 for a row without one */
    int32_t field_width;
    /* what a row has besides label and field: indent, buttons and gaps */
    int32_t other_width;
};

/* The widths of the value fields of the rows of a column that is \p row_width wide. They are all as wide as the widest
 * one needs, so that they line up, or narrower when a label leaves less room; then only the fields that need more are
 * wider.
 */
[[nodiscard]] std::vector<int32_t> SettingsLayout_GetFieldWidths(const std::vector<SettingsLayoutField>& rows,
                                                                 int32_t row_width);

/* A picture of \p source pixels is drawn \p size pixels wide (or high): the pixel of the picture for \p position. A
 * larger one goes back and forth over the middle of the picture once more, which leaves no seam, a smaller one lacks
 * the middle.
 */
[[nodiscard]] int32_t SettingsLayout_Stretch(int32_t position, int32_t source, int32_t size);

#endif /* SETTINGSLAYOUT_HPP */
