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

#ifndef MESSAGEKINDS_HPP
#define MESSAGEKINDS_HPP

#include <cstdint>

/* The kinds of the entries of the message log (item 113). The Messages tab of the Reports screen can hide the kinds
 * the player is not interested in. This file knows nothing of the game state; message_manager.cpp tells it what an
 * entry holds.
 */

enum MessageKind : uint8_t {
    MESSAGE_KIND_COMBAT, /* under attack, destroyed, captured, disabled, units reacting to an enemy */
    MESSAGE_KIND_PRODUCTION, /* build orders and estimates, finished clearing, factories re-started */
    MESSAGE_KIND_CHAT,       /* chat texts of the players */
    MESSAGE_KIND_OTHER,      /* everything else */
    MESSAGE_KIND_RADAR,      /* enemy units spotted, that come into radar or scan range (item 264) */
    MESSAGE_KIND_COUNT,
    MESSAGE_KIND_DERIVE = MESSAGE_KIND_COUNT /* not a kind: let the entry derive it from what it holds */
};

/* every kind shown, the default of the filter */
inline constexpr uint32_t MESSAGE_KIND_MASK_ALL = (1u << MESSAGE_KIND_COUNT) - 1;

/* the order of the switches on the Messages tab */
inline constexpr MessageKind MESSAGE_KIND_DISPLAY_ORDER[MESSAGE_KIND_COUNT] = {
    MESSAGE_KIND_COMBAT, MESSAGE_KIND_RADAR, MESSAGE_KIND_PRODUCTION, MESSAGE_KIND_CHAT, MESSAGE_KIND_OTHER};

/* The kind of an entry from what it holds, which is all there is for an entry loaded from a save (the kind a message
 * had when it was written is only kept in memory). A chat text has the chat icon, the production messages without a
 * position the complex icon. An alert (an entry with a unit and a position) of an enemy unit that is still there is
 * radar (the enemy was spotted), of a unit that is gone combat; the other alerts are told apart only while the game
 * runs, here they are other.
 */
[[nodiscard]] MessageKind MessageKinds_Derive(bool chat_icon, bool complex_icon, bool is_alert, bool unit_is_hostile,
                                              bool unit_is_destroyed);

/* The mask as kept in the setting, bits that name no kind removed. \p kinds_known is the number of kinds when the
 * setting was written: a mask from before the Radar kind (4 kinds) shows radar messages when it shows combat ones,
 * which held them then.
 */
[[nodiscard]] uint32_t MessageKinds_Sanitize(int64_t setting_value, int64_t kinds_known = MESSAGE_KIND_COUNT);

[[nodiscard]] bool MessageKinds_IsShown(uint32_t mask, MessageKind kind);

/* the mask with the kind shown if it was hidden and the other way round */
[[nodiscard]] uint32_t MessageKinds_Toggle(uint32_t mask, MessageKind kind);

#endif /* MESSAGEKINDS_HPP */
