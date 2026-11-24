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

#include "mousewheel.hpp"

#include "gnw.h"
#include "resource_manager.hpp"
#include "settings.hpp"

int32_t MouseWheel_TakeNotches() {
    int32_t delta_x;
    int32_t delta_y;

    mouse_get_wheel_delta(&delta_x, &delta_y);

    if (!ResourceManager_GetSettings()->GetNumericValue("wheel_scrolls_lists", 1)) {
        return 0;
    }

    return MouseWheel_DeltaToNotches(delta_y, mouse_get_wheel_sensitivity());
}

bool MouseWheel_IsOver(const Rect& rect) {
    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    return x >= rect.ulx && x <= rect.lrx && y >= rect.uly && y <= rect.lry;
}

bool MouseWheel_IsOver(int32_t ulx, int32_t uly, int32_t width, int32_t height) {
    const Rect rect{ulx, uly, ulx + width - 1, uly + height - 1};

    return MouseWheel_IsOver(rect);
}

void MouseWheel_Reset() { mouse_reset_wheel_events(); }
