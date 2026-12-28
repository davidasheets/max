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

#ifndef TOPBAR_HPP
#define TOPBAR_HPP

#include <array>
#include <cstdint>

/* The places and captions of the buttons that the game adds to the top bar, between the left panel and End Turn: Watch,
 * Fast, Move, Tasks and Behavior from the left, Events left of End Turn. A wide window has room for all of them, one
 * with the sides 4:3 is so narrow that they share the room by the width of their captions.
 */
enum TopBarSlot : int32_t {
    TOP_BAR_WATCH,
    TOP_BAR_FAST,
    TOP_BAR_MOVE,
    TOP_BAR_TASKS,
    TOP_BAR_BEHAVIOR,
    TOP_BAR_EVENTS,
    TOP_BAR_SLOT_COUNT,
};

/* the least pixels of a button beside its caption, both sides together */
constexpr int32_t TOP_BAR_CAPTION_MARGIN = 6;

using TopBarWidths = std::array<int32_t, TOP_BAR_SLOT_COUNT>;

struct TopBarPlace {
    int32_t ulx;
    int32_t lrx;
};

using TopBarPlaces = std::array<TopBarPlace, TOP_BAR_SLOT_COUNT>;

/* whether buttons with captions of these widths fit between \p left and \p right */
[[nodiscard]] bool TopBar_IsFitting(int32_t left, int32_t right, const TopBarWidths& captions);

/* the columns of the buttons between \p left and \p right, which are the first and the last pixel they may use */
[[nodiscard]] TopBarPlaces TopBar_GetPlaces(int32_t left, int32_t right, double scale, const TopBarWidths& captions);

/* gives the windows of the buttons their places for the window size and the language of now */
void TopBar_PlaceButtons();

/* the text on the button: a shorter one while the captions would not fit (see TopBar_PlaceButtons) */
[[nodiscard]] const char* TopBar_GetCaption(int32_t slot);

/* the window of the button, see WindowManager_GetWindow */
[[nodiscard]] uint8_t TopBar_GetWindowId(int32_t slot);

#endif /* TOPBAR_HPP */
