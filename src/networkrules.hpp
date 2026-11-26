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

#ifndef NETWORKRULES_HPP
#define NETWORKRULES_HPP

#include <cstdint>
#include <functional>
#include <vector>

class NetPacket;

/* The rules of the Rules dialog that the host of a network game chooses and every player of the game plays by (the
 * game settings packet carries them, see Remote_SendNetPacket_17()). This is the one list of them: the sender, the
 * receiver and the desync check all go through it, so a new rule is added here once (and to the Rules dialog and
 * repairupgrade.cpp).
 *
 * The two switches of the auto units that keep out of enemy fire and the Safety rows are not rules, they are the
 * player's own preferences and are not sent.
 */
struct NetworkRuleField {
    const char* key; /* the name of the setting */
    int32_t min;
    int32_t max;
};

[[nodiscard]] const std::vector<NetworkRuleField>& NetworkRules_GetFields();

/* Writes the value of every field, in the order of the list: the number of fields and then one byte per field. A value
 * outside the range of its field (a damaged settings file) is written as the nearest value in the range.
 */
void NetworkRules_Write(NetPacket& packet, const std::function<int32_t(const NetworkRuleField&)>& get_value);

/* Reads what NetworkRules_Write() wrote into \p values, one per field of the list. When the number of fields differs
 * or a value is outside the range of its field the packet is marked malformed, \p values is empty and false is
 * returned.
 */
[[nodiscard]] bool NetworkRules_Read(NetPacket& packet, std::vector<int32_t>& values);

#endif /* NETWORKRULES_HPP */
