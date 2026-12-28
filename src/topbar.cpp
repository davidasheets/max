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

#include "topbar.hpp"

#include <algorithm>
#include <numeric>

#include "resource_manager.hpp"
#include "text.hpp"
#include "window_manager.hpp"

namespace {

/* the widths of the buttons in a window with enough room and the gaps between them, at 640 x 480 */
constexpr TopBarWidths TopBar_Widths{36, 36, 36, 36, 52, 44};
constexpr int32_t TopBar_Gap{3};
/* the gap in a window without */
constexpr int32_t TopBar_NarrowGap{2};
/* the pixels of a button beside its caption in a window with enough room */
constexpr int32_t TopBar_WideMargin{10};
/* the first column of the buttons at 640 x 480 and the gap left of End Turn */
constexpr int32_t TopBar_Left{182};
constexpr int32_t TopBar_EndTurnGap{4};

bool TopBar_IsShort{false};

int32_t TopBar_Sum(const TopBarWidths& widths) { return std::accumulate(widths.begin(), widths.end(), 0); }

const char* TopBar_GetText(int32_t slot, bool is_short) {
    switch (slot) {
        case TOP_BAR_WATCH:
            return _(df29);

        case TOP_BAR_FAST:
            return _(df2a);

        case TOP_BAR_MOVE:
            return is_short ? _(e309) : _(dddf);

        case TOP_BAR_TASKS:
            return is_short ? _(e30a) : _(dde6);

        case TOP_BAR_BEHAVIOR:
            return is_short ? _(e30b) : _(df3c);

        default:
            return is_short ? _(e30c) : _(e2fc);
    }
}

TopBarWidths TopBar_GetCaptionWidths(bool is_short) {
    const auto font = Text_GetFont();
    TopBarWidths result;

    /* the font of GameManager_CreateTopBarButton */
    Text_SetFont(GNW_TEXT_FONT_2);

    for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
        result[slot] = Text_GetWidth(TopBar_GetText(slot, is_short));
    }

    Text_SetFont(font);

    return result;
}

}  // namespace

bool TopBar_IsFitting(int32_t left, int32_t right, const TopBarWidths& captions) {
    return TopBar_Sum(captions) + TOP_BAR_SLOT_COUNT * TOP_BAR_CAPTION_MARGIN +
               (TOP_BAR_SLOT_COUNT - 1) * TopBar_NarrowGap <=
           right - left + 1;
}

TopBarPlaces TopBar_GetPlaces(int32_t left, int32_t right, double scale, const TopBarWidths& captions) {
    const int32_t room = right - left + 1;
    const int32_t wide_gap = static_cast<int32_t>(TopBar_Gap * scale);
    TopBarPlaces places;
    TopBarWidths widths;

    for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
        widths[slot] = std::max(static_cast<int32_t>(TopBar_Widths[slot] * scale), captions[slot] + TopBar_WideMargin);
    }

    const bool is_wide = TopBar_Sum(widths) + (TOP_BAR_SLOT_COUNT - 1) * wide_gap <= room;
    const int32_t gap = is_wide ? wide_gap : TopBar_NarrowGap;

    if (!is_wide) {
        /* what the captions leave is the same for all, the first ones get the pixels that are left over */
        const int32_t rest = std::max(room - (TOP_BAR_SLOT_COUNT - 1) * gap - TopBar_Sum(captions), 0);

        for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
            widths[slot] = captions[slot] + rest / TOP_BAR_SLOT_COUNT + (slot < rest % TOP_BAR_SLOT_COUNT ? 1 : 0);
        }
    }

    int32_t ulx = left;

    for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
        places[slot] = {ulx, ulx + widths[slot] - 1};
        ulx += widths[slot] + gap;
    }

    if (is_wide) {
        places[TOP_BAR_EVENTS] = {right - widths[TOP_BAR_EVENTS] + 1, right};
    }

    return places;
}

void TopBar_PlaceButtons() {
    const WindowInfo* const screen = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    const double scale = WindowManager_GetScale();
    const int32_t left = static_cast<int32_t>(TopBar_Left * scale);
    const int32_t end_turn = WindowManager_GetWindow(WINDOW_ENDTURN_BUTTON)->window.ulx;
    const int32_t right = end_turn - 1 - static_cast<int32_t>(TopBar_EndTurnGap * scale);
    TopBarWidths captions = TopBar_GetCaptionWidths(false);

    TopBar_IsShort = !TopBar_IsFitting(left, right, captions);

    if (TopBar_IsShort) {
        captions = TopBar_GetCaptionWidths(true);
    }

    const TopBarPlaces places = TopBar_GetPlaces(left, right, scale, captions);

    for (int32_t slot = 0; slot < TOP_BAR_SLOT_COUNT; ++slot) {
        WindowInfo* const window = WindowManager_GetWindow(TopBar_GetWindowId(slot));

        window->window.ulx = places[slot].ulx;
        window->window.lrx = places[slot].lrx;
        window->buffer = &screen->buffer[window->window.uly * window->width + window->window.ulx];
    }
}

const char* TopBar_GetCaption(int32_t slot) { return TopBar_GetText(slot, TopBar_IsShort); }

uint8_t TopBar_GetWindowId(int32_t slot) {
    constexpr std::array<uint8_t, TOP_BAR_SLOT_COUNT> windows{WINDOW_WATCH_AI_BUTTON,  WINDOW_FAST_AI_BUTTON,
                                                              WINDOW_MOVE_UNITS_BUTTON, WINDOW_CHECKLIST_BUTTON,
                                                              WINDOW_BEHAVIOR_BUTTON,  WINDOW_EVENTS_BUTTON};

    return windows[slot];
}
