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

#include "automovetime.hpp"

AutoMoveKind AutoMoveTime_GetKind(bool survey, bool bulldozer, bool repair_or_upgrade, bool supply, bool scout) {
    if (scout) {
        return AUTO_MOVE_KIND_SCOUT;
    }

    if (survey) {
        return AUTO_MOVE_KIND_SURVEYOR;
    }

    if (bulldozer) {
        return AUTO_MOVE_KIND_BULLDOZER;
    }

    if (supply) {
        return AUTO_MOVE_KIND_SUPPLY;
    }

    if (repair_or_upgrade) {
        return AUTO_MOVE_KIND_REPAIR;
    }

    return AUTO_MOVE_KIND_NONE;
}

const char* AutoMoveTime_GetSettingKey(AutoMoveKind kind) {
    switch (kind) {
        case AUTO_MOVE_KIND_SCOUT:
            return "auto_move_time_scouts";
        case AUTO_MOVE_KIND_SURVEYOR:
            return "auto_move_time_surveyors";
        case AUTO_MOVE_KIND_REPAIR:
            return "auto_move_time_repair";
        case AUTO_MOVE_KIND_SUPPLY:
            return "auto_move_time_supply";
        case AUTO_MOVE_KIND_BULLDOZER:
            return "auto_move_time_bulldozers";
        default:
            return nullptr;
    }
}

bool AutoMoveTime_IsEndOfTurn(int32_t value) { return value != 0; }
