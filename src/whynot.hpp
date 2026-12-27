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
#ifndef WHYNOT_HPP
#define WHYNOT_HPP

#include <cstdint>
#include <string>

#include "point.hpp"

class UnitInfo;

/* Item 340: why the cursor says no over a square of the map: the reason why the selected unit of the player can do
 * nothing there, as a short text next to the cursor (setting "cursor_reasons"). The reasons only use what the player
 * sees: a unit that is hidden from the team never changes the answer.
 */

enum WhyNotReason : int32_t {
    WHY_NOT_NONE,
    WHY_NOT_DISABLED,
    WHY_NOT_NO_SHOTS,
    WHY_NOT_NO_AMMO,
    WHY_NOT_OUT_OF_RANGE,
    WHY_NOT_CANNOT_HIT_AIR,
    WHY_NOT_CANNOT_HIT_SUBMARINE,
    WHY_NOT_CANNOT_HIT_SHIP,
    WHY_NOT_CANNOT_HIT_LAND,
    WHY_NOT_UNARMED,
    WHY_NOT_WATER,
    WHY_NOT_LAND,
    WHY_NOT_BLOCKED,
    WHY_NOT_OCCUPIED,
    WHY_NOT_CLEARING,
    WHY_NOT_NOTHING_TO_ENTER,
    WHY_NOT_NEXT_TO_BUILDER,
    WHY_NOT_STRAIGHT_LINE,
    WHY_NOT_CANNOT_BUILD,
    WHY_NOT_NEXT_TO_BUILDING,
    WHY_NOT_REASON_COUNT
};

struct WhyNotInfo {
    WhyNotReason reason{WHY_NOT_NONE};
    /* the squares missing to the range (WHY_NOT_OUT_OF_RANGE) */
    int32_t amount{0};
};

/* The reason for the no-go cursor of \p unit over the square, WHY_NOT_NONE when there is nothing to explain (no unit,
 * a unit of another team, an empty square under a building, a busy unit). Only asked when the cursor is the no-go one.
 * \p line_start is the square the next line of a builder starts at.
 */
[[nodiscard]] WhyNotInfo WhyNot_Get(UnitInfo* unit, uint16_t team, Point square, Point line_start);

/* the text of the reason in the language of the game, empty for WHY_NOT_NONE */
[[nodiscard]] std::string WhyNot_GetText(const WhyNotInfo& info);

/* why a unit that can use the surfaces \p wanted (SURFACE_TYPE_ bits) cannot go onto \p surface; WHY_NOT_OCCUPIED if
 * the surface suits it, so that something on the square must be in its way
 */
[[nodiscard]] WhyNotReason WhyNot_GetSurfaceReason(uint8_t wanted, uint8_t surface);

/* how many squares \p range must grow by to reach the square from where \p unit stands, 0 if it reaches it */
[[nodiscard]] int32_t WhyNot_GetMissingRange(UnitInfo* unit, Point square, int32_t range);

#endif /* WHYNOT_HPP */
