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

#include "attackhistory.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

bool AttackHistory::Record(const AttackHistoryEntry& attack) {
    AttackHistoryEntry added = attack;
    size_t found = entries.size();

    for (size_t i = 0; i < entries.size(); ++i) {
        const AttackHistoryEntry& entry = entries[i];

        if (attack.known) {
            if (entry.known && entry.attacker_id == attack.attacker_id && entry.key_x == attack.key_x &&
                entry.key_y == attack.key_y) {
                found = i;
                break;
            }

        } else if (!entry.known && std::abs(entry.key_x - attack.key_x) <= ATTACK_HISTORY_UNKNOWN_HALF_WIDTH &&
                   std::abs(entry.key_y - attack.key_y) <= ATTACK_HISTORY_UNKNOWN_HALF_WIDTH) {
            found = i;
            break;
        }
    }

    const bool is_new = found == entries.size();

    if (!is_new) {
        /* the entry keeps its area, only the time is new; a hit means that the key square is in view */
        added = entries[found];
        added.turn = attack.turn;
        added.was_out_of_view = false;

        if (added.known) {
            added.radius = attack.radius;
            added.attacker_type = attack.attacker_type;
        }

        entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(found));
    }

    entries.push_back(added);

    if (entries.size() > static_cast<size_t>(ATTACK_HISTORY_MAX_ENTRIES)) {
        entries.erase(entries.begin());
    }

    ++version;

    return is_new;
}

size_t AttackHistory::Expire(int32_t turn, int32_t max_turns) {
    const size_t count = entries.size();

    entries.erase(std::remove_if(entries.begin(), entries.end(),
                                 [&](const AttackHistoryEntry& entry) { return turn - entry.turn >= max_turns; }),
                  entries.end());

    if (entries.size() != count) {
        ++version;
    }

    return count - entries.size();
}

size_t AttackHistory::DropAttacker(uint16_t attacker_id) {
    const size_t count = entries.size();

    entries.erase(std::remove_if(
                      entries.begin(), entries.end(),
                      [&](const AttackHistoryEntry& entry) { return entry.known && entry.attacker_id == attacker_id; }),
                  entries.end());

    if (entries.size() != count) {
        ++version;
    }

    return count - entries.size();
}

void AttackHistory::Set(std::vector<AttackHistoryEntry> new_entries) {
    new_entries.erase(std::remove_if(new_entries.begin(), new_entries.end(),
                                     [](const AttackHistoryEntry& entry) {
                                         return entry.key_x < 0 || entry.key_y < 0 || entry.radius < 0;
                                     }),
                      new_entries.end());

    if (new_entries.size() > static_cast<size_t>(ATTACK_HISTORY_MAX_ENTRIES)) {
        new_entries.erase(
            new_entries.begin(),
            new_entries.begin() + static_cast<std::ptrdiff_t>(new_entries.size() - ATTACK_HISTORY_MAX_ENTRIES));
    }

    entries = std::move(new_entries);
    ++version;
}
