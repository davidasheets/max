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

#ifndef ATTACKHISTORY_HPP
#define ATTACKHISTORY_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

/* The places where the units of a human team were attacked, for auto units that keep out of enemy fire (item 165). A
 * team keeps an entry for each attack for a set number of turns; auto units do not pick targets in the area of an
 * entry and their paths go round it. This file knows nothing of the game state (the callers are in autohistory.cpp),
 * everything here is a pure function of its arguments and is unit tested.
 */

/* the attacker was not seen (or is a mine), the area is a square of this many squares to each side of the hit square */
inline constexpr int32_t ATTACK_HISTORY_UNKNOWN_HALF_WIDTH = 2;

/* at most this many entries are kept for a team */
inline constexpr int32_t ATTACK_HISTORY_MAX_ENTRIES = 128;

struct AttackHistoryEntry {
    /* the square of the attacker (known attacker) or of the unit that was hit (unknown attacker) */
    int16_t key_x{0};
    int16_t key_y{0};
    /* the team could see the attacker when it hit, and it is no mine */
    bool known{false};
    /* known attacker: its attack range at the time, the area is the circle of dx^2 + dy^2 <= radius^2 round its square
     * (the shape of AccessMap::ProcessSurface); unknown attacker: not used
     */
    int16_t radius{0};
    /* the unit type of a known attacker (a ResourceID), -1 for an unknown one */
    int32_t attacker_type{-1};
    /* the id of a known attacker, 0xFFFF for an unknown one */
    uint16_t attacker_id{0xFFFF};
    /* the turn the attack was recorded or last refreshed */
    int32_t turn{0};
    /* the key square has been out of the team's view at some check since the hit, the entry is dropped when it is in
     * view again with no enemy that can fire there */
    bool was_out_of_view{false};

    [[nodiscard]] bool operator==(const AttackHistoryEntry& other) const {
        return key_x == other.key_x && key_y == other.key_y && known == other.known && radius == other.radius &&
               attacker_type == other.attacker_type && attacker_id == other.attacker_id && turn == other.turn &&
               was_out_of_view == other.was_out_of_view;
    }
};

/* the square is in the area of the entry */
[[nodiscard]] inline bool AttackHistory_Contains(const AttackHistoryEntry& entry, int32_t x, int32_t y) {
    const int32_t dx = x - entry.key_x;
    const int32_t dy = y - entry.key_y;

    if (entry.known) {
        return dx * dx + dy * dy <= static_cast<int32_t>(entry.radius) * entry.radius;
    }

    return dx >= -ATTACK_HISTORY_UNKNOWN_HALF_WIDTH && dx <= ATTACK_HISTORY_UNKNOWN_HALF_WIDTH &&
           dy >= -ATTACK_HISTORY_UNKNOWN_HALF_WIDTH && dy <= ATTACK_HISTORY_UNKNOWN_HALF_WIDTH;
}

/* the half size of the bounding square of the area */
[[nodiscard]] inline int32_t AttackHistory_GetReach(const AttackHistoryEntry& entry) {
    return entry.known ? entry.radius : ATTACK_HISTORY_UNKNOWN_HALF_WIDTH;
}

/* Calls function(x, first_y, last_y) for each column of the area that lies on a map of width x height squares, the
 * squares first_y to last_y of the column x (both inclusive) are in the area, as AccessMap::ProcessSurface walks a
 * circle.
 */
template <typename Function>
void AttackHistory_ForEachColumn(const AttackHistoryEntry& entry, int32_t width, int32_t height, Function function) {
    const int32_t reach = AttackHistory_GetReach(entry);

    for (int32_t x = std::max<int32_t>(entry.key_x - reach, 0); x <= std::min<int32_t>(entry.key_x + reach, width - 1);
         ++x) {
        int32_t half = reach;

        if (entry.known) {
            const int32_t dx = x - entry.key_x;

            while (half >= 0 && half * half + dx * dx > static_cast<int32_t>(entry.radius) * entry.radius) {
                --half;
            }
        }

        const int32_t first_y = std::max<int32_t>(entry.key_y - half, 0);
        const int32_t last_y = std::min<int32_t>(entry.key_y + half, height - 1);

        if (half >= 0 && last_y >= first_y) {
            function(x, first_y, last_y);
        }
    }
}

/* The decision of the reveal of item 165: the entry is dropped when its area is seen again with no enemy there.
 * \p key_in_view the key square is in the view of the team now
 * \p was_out_of_view the key square was out of view at an earlier check since the hit
 * \p enemy_can_fire a visible armed enemy that can fire at the units the entry applies to can fire at the key square
 *
 * For both kinds of entry the area has to be "revealed again": out of view at some check after the hit, in view now.
 * The unit that was hit (unknown attacker) usually still stands on the key square, so being in view says nothing; and a
 * known attacker that steps back into the fog while its old square stays in view is not gone, so being in view says
 * nothing about it either. A known attacker that is seen being destroyed is dropped at once, see DropAttacker.
 */
[[nodiscard]] inline bool AttackHistory_ShouldDrop(bool key_in_view, bool was_out_of_view, bool enemy_can_fire) {
    return key_in_view && was_out_of_view && !enemy_can_fire;
}

/* Two unit types can both be targets of an attack of two unit types (the masks are the valid target classes of
 * Access_GetValidAttackTargetTypes): the enemy can fire at units the entry applies to.
 */
[[nodiscard]] inline bool AttackHistory_SharesTargets(uint32_t attacker_targets, uint32_t enemy_targets) {
    return (attacker_targets & enemy_targets) != 0;
}

class AttackHistory {
public:
    /* Records an attack. A known attacker that hit from the same square as an entry of the same attacker refreshes it
     * (the turn is the new one, the radius the new range). An unknown attack whose 5 x 5 squares round the hit square
     * hold the key square of an unknown entry refreshes that entry: its turn is the new one and it keeps its area (it
     * does not grow, the hit squares are 2 squares apart at most). Any other attack is a new entry; at most
     * ATTACK_HISTORY_MAX_ENTRIES are kept, the oldest go. A refreshed entry goes to the end, where the entries that go
     * last are. True if a new entry was added.
     */
    bool Record(const AttackHistoryEntry& attack);

    /* The turn \p turn is current: the entries recorded \p max_turns turns ago or more go. An attack of turn T is in
     * the history during T, T + 1, ..., T + max_turns - 1 and gone when the turn T + max_turns starts. Returns how many
     * went.
     */
    size_t Expire(int32_t turn, int32_t max_turns);

    /* The known attacker \p attacker_id was seen being destroyed: its entries go (it cannot fire from there any more).
     * Returns how many went.
     */
    size_t DropAttacker(uint16_t attacker_id);

    /* A check of what the team sees: \p in_view(x, y) tells if a square is in the view of the team, \p can_fire(entry)
     * if an enemy that can fire at the units the entry applies to can fire at its key square (only asked for an entry
     * whose key square is in view). The entries whose key square is out of view are marked, and those the decision
     * AttackHistory_ShouldDrop says go. Returns how many went.
     */
    template <typename InView, typename CanFire>
    size_t Revalidate(InView in_view, CanFire can_fire) {
        const size_t count = entries.size();
        bool changed = false;

        for (auto it = entries.begin(); it != entries.end();) {
            const bool key_in_view = in_view(it->key_x, it->key_y);

            if (!key_in_view) {
                if (!it->was_out_of_view) {
                    it->was_out_of_view = true;
                    changed = true;
                }

                ++it;

            } else if (it->was_out_of_view) {
                if (AttackHistory_ShouldDrop(true, true, can_fire(*it))) {
                    it = entries.erase(it);
                    changed = true;

                } else {
                    ++it;
                }

            } else {
                ++it;
            }
        }

        if (changed) {
            ++version;
        }

        return count - entries.size();
    }

    /* The square is in the area of an entry that \p applies says applies to the unit asked about, called with the
     * unit type of a known attacker (-1 never reaches it: an unknown attacker's entry applies to every unit).
     */
    template <typename Applies>
    [[nodiscard]] bool IsAvoided(int32_t x, int32_t y, Applies applies) const {
        for (const auto& entry : entries) {
            if (AttackHistory_Contains(entry, x, y) && (!entry.known || applies(entry.attacker_type))) {
                return true;
            }
        }

        return false;
    }

    /* The entries of known attackers that \p moved_away(entry) says are seen now where they cannot fire at the key
     * square any more go: the enemy fire of the attacker where it is now covers the units instead (item 256). Returns
     * how many went.
     */
    template <typename MovedAway>
    size_t DropMovedAttackers(MovedAway moved_away) {
        const size_t count = entries.size();

        entries.erase(std::remove_if(entries.begin(), entries.end(),
                                     [&](const AttackHistoryEntry& entry) { return entry.known && moved_away(entry); }),
                      entries.end());

        if (entries.size() != count) {
            ++version;
        }

        return count - entries.size();
    }

    void Clear() {
        if (!entries.empty()) {
            entries.clear();
            ++version;
        }
    }

    /* replaces the entries (a load), invalid ones are left out */
    void Set(std::vector<AttackHistoryEntry> new_entries);

    [[nodiscard]] const std::vector<AttackHistoryEntry>& GetEntries() const { return entries; }

    [[nodiscard]] bool IsEmpty() const { return entries.empty(); }

    /* changes whenever the entries change, for the code that redraws them */
    [[nodiscard]] uint32_t GetVersion() const { return version; }

private:
    std::vector<AttackHistoryEntry> entries;
    uint32_t version{0};
};

#endif /* ATTACKHISTORY_HPP */
