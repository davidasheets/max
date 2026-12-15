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

#include "messagekinds.hpp"

MessageKind MessageKinds_Derive(bool chat_icon, bool complex_icon, bool is_alert, bool unit_is_hostile,
                                bool unit_is_destroyed) {
    if (is_alert) {
        if (unit_is_destroyed) {
            return MESSAGE_KIND_COMBAT;
        }

        return unit_is_hostile ? MESSAGE_KIND_RADAR : MESSAGE_KIND_OTHER;
    }

    if (chat_icon) {
        return MESSAGE_KIND_CHAT;
    }

    if (complex_icon) {
        return MESSAGE_KIND_PRODUCTION;
    }

    return MESSAGE_KIND_OTHER;
}

uint32_t MessageKinds_Sanitize(int64_t setting_value, int64_t kinds_known) {
    if (setting_value < 0) {
        return MESSAGE_KIND_MASK_ALL;
    }

    uint32_t mask = static_cast<uint32_t>(setting_value & MESSAGE_KIND_MASK_ALL);

    if (kinds_known <= MESSAGE_KIND_RADAR) {
        mask &= ~(1u << MESSAGE_KIND_RADAR);

        if (mask & (1u << MESSAGE_KIND_COMBAT)) {
            mask |= 1u << MESSAGE_KIND_RADAR;
        }
    }

    return mask;
}

bool MessageKinds_IsShown(uint32_t mask, MessageKind kind) {
    return kind < MESSAGE_KIND_COUNT && (mask & (1u << kind)) != 0;
}

uint32_t MessageKinds_Toggle(uint32_t mask, MessageKind kind) {
    return kind < MESSAGE_KIND_COUNT ? (mask ^ (1u << kind)) & MESSAGE_KIND_MASK_ALL : mask;
}
