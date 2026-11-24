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

#ifndef MOUSEWHEEL_HPP
#define MOUSEWHEEL_HPP

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "rect.h"

/* The mouse wheel in the menus (item 87). Every menu has its own input loop: it calls MouseWheel_Reset() on entry and
 * on exit (a wheel turn in a menu never zooms the map after it closes), and in every pass of its loop
 * MouseWheel_TakeNotches(). Wheel up is positive. The switch `wheel_scrolls_lists` (Controls) turns it off: the notches
 * are then always 0, as in the original game.
 */

/* whole notches from the delta that mouse_get_wheel_delta returns (notches times the sensitivity): at least one notch
 * in either direction when the delta is not 0, the sign of the delta */
[[nodiscard]] inline int32_t MouseWheel_DeltaToNotches(int32_t delta, int32_t sensitivity) {
    int32_t notches = delta / std::max(1, sensitivity);

    if (notches == 0 && delta != 0) {
        notches = delta > 0 ? 1 : -1;
    }

    return notches;
}

/* the wheel notches since the last call (positive = wheel up); 0 when the switch is off, the delta is taken anyway */
[[nodiscard]] int32_t MouseWheel_TakeNotches();

/* true if the pointer is inside the rectangle (screen coordinates, the corners are inside) */
[[nodiscard]] bool MouseWheel_IsOver(const Rect& rect);
[[nodiscard]] bool MouseWheel_IsOver(int32_t ulx, int32_t uly, int32_t width, int32_t height);

/* forgets the wheel turns that nobody has read */
void MouseWheel_Reset();

#endif /* MOUSEWHEEL_HPP */
