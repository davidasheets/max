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

#ifndef AUTOMOVETIME_HPP
#define AUTOMOVETIME_HPP

#include <cstdint>

/* When the auto units of a human player move (item 78): at the start of the turn, as soon as they have movement points,
 * or at the end of the turn, when the player ends it. One preference per kind of auto unit, 0 = start, 1 = end. This
 * file knows nothing of the game state, see autounits.hpp for what the game does with it.
 */

enum AutoMoveKind : uint8_t {
    AUTO_MOVE_KIND_NONE,
    AUTO_MOVE_KIND_SCOUT,
    AUTO_MOVE_KIND_SURVEYOR,
    AUTO_MOVE_KIND_REPAIR,
    AUTO_MOVE_KIND_SUPPLY,
    AUTO_MOVE_KIND_BULLDOZER,
    AUTO_MOVE_KIND_COUNT
};

/* the kind of an auto unit from its flags (a repair unit is on Auto repair or Auto upgrade), none if no flag is set */
[[nodiscard]] AutoMoveKind AutoMoveTime_GetKind(bool survey, bool bulldozer, bool repair_or_upgrade, bool supply,
                                                bool scout);

/* the name of the preference of the kind in the PREFERENCES section, nullptr for none */
[[nodiscard]] const char* AutoMoveTime_GetSettingKey(AutoMoveKind kind);

/* the value of the preference that means the end of the turn */
[[nodiscard]] bool AutoMoveTime_IsEndOfTurn(int32_t value);

#endif /* AUTOMOVETIME_HPP */
