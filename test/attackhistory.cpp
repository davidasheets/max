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

#include <gtest/gtest.h>

#include <chrono>
#include <set>
#include <utility>
#include <vector>

namespace {

AttackHistoryEntry Known(int16_t x, int16_t y, int16_t radius, uint16_t id, int32_t turn, int32_t type = 7) {
    AttackHistoryEntry entry;

    entry.key_x = x;
    entry.key_y = y;
    entry.known = true;
    entry.radius = radius;
    entry.attacker_type = type;
    entry.attacker_id = id;
    entry.turn = turn;

    return entry;
}

AttackHistoryEntry Unknown(int16_t x, int16_t y, int32_t turn) {
    AttackHistoryEntry entry;

    entry.key_x = x;
    entry.key_y = y;
    entry.turn = turn;

    return entry;
}

std::set<std::pair<int32_t, int32_t>> Squares(const AttackHistoryEntry& entry, int32_t width = 100,
                                              int32_t height = 100) {
    std::set<std::pair<int32_t, int32_t>> squares;

    AttackHistory_ForEachColumn(entry, width, height, [&](int32_t x, int32_t first_y, int32_t last_y) {
        for (int32_t y = first_y; y <= last_y; ++y) {
            squares.insert({x, y});
        }
    });

    return squares;
}

}  // namespace

TEST(AttackHistory, KnownAreaIsTheCircleOfTheRange) {
    const auto entry = Known(20, 30, 4, 1, 1);

    EXPECT_TRUE(AttackHistory_Contains(entry, 20, 30));
    EXPECT_TRUE(AttackHistory_Contains(entry, 24, 30));
    EXPECT_TRUE(AttackHistory_Contains(entry, 20, 26));
    EXPECT_TRUE(AttackHistory_Contains(entry, 23, 32));  /* 9 + 4 <= 16 */
    EXPECT_FALSE(AttackHistory_Contains(entry, 24, 32)); /* 16 + 4 > 16 */
    EXPECT_FALSE(AttackHistory_Contains(entry, 25, 30));
    EXPECT_FALSE(AttackHistory_Contains(entry, 23, 33)); /* 9 + 9 > 16 */
}

TEST(AttackHistory, UnknownAreaIsFiveByFive) {
    const auto entry = Unknown(10, 10, 1);

    EXPECT_TRUE(AttackHistory_Contains(entry, 8, 8));
    EXPECT_TRUE(AttackHistory_Contains(entry, 12, 12));
    EXPECT_TRUE(AttackHistory_Contains(entry, 10, 10));
    EXPECT_FALSE(AttackHistory_Contains(entry, 13, 10));
    EXPECT_FALSE(AttackHistory_Contains(entry, 10, 7));
    EXPECT_EQ(Squares(entry).size(), 25u);
}

TEST(AttackHistory, ColumnsMatchTheContainsTestAndAreClippedToTheMap) {
    for (const int16_t radius : {0, 1, 2, 5, 9, 14}) {
        const auto entry = Known(30, 40, radius, 3, 1);
        const auto squares = Squares(entry);
        size_t expected = 0;

        for (int32_t x = 0; x < 100; ++x) {
            for (int32_t y = 0; y < 100; ++y) {
                const bool inside = AttackHistory_Contains(entry, x, y);

                EXPECT_EQ(inside, squares.contains({x, y})) << "radius " << radius << " at " << x << "," << y;
                expected += inside ? 1 : 0;
            }
        }

        EXPECT_EQ(squares.size(), expected);
    }

    /* at a corner of the map only what is on the map is walked */
    const auto corner = Known(1, 1, 3, 3, 1);

    for (const auto& square : Squares(corner, 50, 50)) {
        EXPECT_GE(square.first, 0);
        EXPECT_GE(square.second, 0);
        EXPECT_LT(square.first, 50);
    }

    EXPECT_TRUE(Squares(Unknown(0, 0, 1), 50, 50).contains({2, 2}));
    EXPECT_EQ(Squares(Unknown(0, 0, 1), 50, 50).size(), 9u);
    EXPECT_EQ(Squares(Unknown(49, 49, 1), 50, 50).size(), 9u);
    EXPECT_TRUE(Squares(Known(80, 80, 3, 1, 1), 50, 50).empty());
}

TEST(AttackHistory, SameAttackerFromTheSameSquareRefreshes) {
    AttackHistory history;

    EXPECT_TRUE(history.Record(Known(10, 10, 4, 5, 1)));
    EXPECT_FALSE(history.Record(Known(10, 10, 5, 5, 3))); /* its range grew (an upgrade) */
    ASSERT_EQ(history.GetEntries().size(), 1u);
    EXPECT_EQ(history.GetEntries()[0].turn, 3);
    EXPECT_EQ(history.GetEntries()[0].radius, 5);

    /* another square, or another attacker, is another entry */
    EXPECT_TRUE(history.Record(Known(11, 10, 4, 5, 3)));
    EXPECT_TRUE(history.Record(Known(10, 10, 4, 6, 3)));
    EXPECT_EQ(history.GetEntries().size(), 3u);
}

TEST(AttackHistory, UnknownHitsWithinTwoSquaresRefreshTheEntry) {
    AttackHistory history;

    EXPECT_TRUE(history.Record(Unknown(10, 10, 1)));
    EXPECT_FALSE(history.Record(Unknown(12, 8, 2))); /* the corner of the 5x5 square */
    ASSERT_EQ(history.GetEntries().size(), 1u);
    EXPECT_EQ(history.GetEntries()[0].turn, 2);
    EXPECT_EQ(history.GetEntries()[0].key_x, 10); /* it keeps its area */
    EXPECT_EQ(history.GetEntries()[0].key_y, 10);

    EXPECT_TRUE(history.Record(Unknown(13, 10, 2))); /* 3 squares away: another entry */
    EXPECT_EQ(history.GetEntries().size(), 2u);

    /* an unknown hit never refreshes the entry of a known attacker, nor the other way round */
    EXPECT_TRUE(history.Record(Known(10, 10, 4, 9, 2)));
    EXPECT_EQ(history.GetEntries().size(), 3u);
    EXPECT_FALSE(history.Record(Unknown(11, 11, 3)));
    EXPECT_EQ(history.GetEntries().size(), 3u);
}

TEST(AttackHistory, RefreshingResetsTheRevealStateAndMovesTheEntryToTheEnd) {
    AttackHistory history;

    history.Record(Unknown(10, 10, 1));
    history.Record(Unknown(30, 30, 1));
    (void)history.Revalidate([](int32_t, int32_t) { return false; }, [](const AttackHistoryEntry&) { return false; });
    EXPECT_TRUE(history.GetEntries()[0].was_out_of_view);

    history.Record(Unknown(11, 10, 2));
    EXPECT_EQ(history.GetEntries()[1].key_x, 10);
    EXPECT_FALSE(history.GetEntries()[1].was_out_of_view);
    EXPECT_TRUE(history.GetEntries()[0].was_out_of_view);
}

TEST(AttackHistory, AtMostTheLimitAndTheOldestGo) {
    AttackHistory history;

    for (int32_t i = 0; i < ATTACK_HISTORY_MAX_ENTRIES + 10; ++i) {
        history.Record(Known(static_cast<int16_t>(i), 0, 3, static_cast<uint16_t>(i), i));
    }

    ASSERT_EQ(history.GetEntries().size(), static_cast<size_t>(ATTACK_HISTORY_MAX_ENTRIES));
    EXPECT_EQ(history.GetEntries().front().attacker_id, 10);
    EXPECT_EQ(history.GetEntries().back().attacker_id, ATTACK_HISTORY_MAX_ENTRIES + 9);
}

TEST(AttackHistory, ExpiryTurn) {
    AttackHistory history;

    history.Record(Known(5, 5, 3, 1, 10));

    /* recorded on turn 10 with 2 turns: still there on turn 11, gone when turn 12 starts */
    EXPECT_EQ(history.Expire(10, 2), 0u);
    EXPECT_EQ(history.Expire(11, 2), 0u);
    EXPECT_EQ(history.GetEntries().size(), 1u);
    EXPECT_EQ(history.Expire(12, 2), 1u);
    EXPECT_TRUE(history.IsEmpty());

    /* a refresh starts the time again */
    history.Record(Unknown(5, 5, 20));
    history.Record(Unknown(5, 6, 29));
    EXPECT_EQ(history.Expire(29, 10), 0u);
    EXPECT_EQ(history.Expire(30, 10), 0u);
    EXPECT_EQ(history.Expire(38, 10), 0u);
    EXPECT_EQ(history.Expire(39, 10), 1u);

    /* the longest setting */
    history.Record(Unknown(50, 50, 1));
    EXPECT_EQ(history.Expire(100, 100), 0u);
    EXPECT_EQ(history.Expire(101, 100), 1u);
}

TEST(AttackHistory, RevealDecisions) {
    /* revealed again: out of view at some check, in view now, and no enemy can fire at the key square */
    EXPECT_TRUE(AttackHistory_ShouldDrop(true, true, false));
    EXPECT_FALSE(AttackHistory_ShouldDrop(true, true, true));   /* an enemy can fire there */
    EXPECT_FALSE(AttackHistory_ShouldDrop(true, false, false)); /* never out of view: the hit unit stands there */
    EXPECT_FALSE(AttackHistory_ShouldDrop(false, true, false)); /* still out of view */
    EXPECT_FALSE(AttackHistory_ShouldDrop(false, false, false));
}

TEST(AttackHistory, RevalidateMarksOutOfViewAndDropsWhenRevealed) {
    AttackHistory history;
    bool in_view = true;
    bool enemy = false;
    int32_t asked = 0;
    const auto view = [&](int32_t, int32_t) { return in_view; };
    const auto fire = [&](const AttackHistoryEntry&) {
        ++asked;

        return enemy;
    };

    history.Record(Unknown(10, 10, 1));
    history.Record(Known(30, 30, 4, 2, 1));

    /* both squares stay in view (the hit unit stands there, the attacker stepped back): nothing is dropped, and the
     * enemy test is not even asked
     */
    EXPECT_EQ(history.Revalidate(view, fire), 0u);
    EXPECT_EQ(history.GetEntries().size(), 2u);
    EXPECT_EQ(asked, 0);

    /* the squares go out of view, the entries stay and remember */
    in_view = false;
    EXPECT_EQ(history.Revalidate(view, fire), 0u);
    EXPECT_TRUE(history.GetEntries()[0].was_out_of_view);
    EXPECT_TRUE(history.GetEntries()[1].was_out_of_view);

    /* seen again, with an enemy that can fire there: they stay */
    in_view = true;
    enemy = true;
    EXPECT_EQ(history.Revalidate(view, fire), 0u);
    EXPECT_EQ(history.GetEntries().size(), 2u);

    /* the enemy is gone */
    enemy = false;
    EXPECT_EQ(history.Revalidate(view, fire), 2u);
    EXPECT_TRUE(history.IsEmpty());
}

TEST(AttackHistory, ADestroyedAttackerTakesItsEntriesWithIt) {
    AttackHistory history;

    history.Record(Known(10, 10, 4, 7, 1));
    history.Record(Known(15, 10, 4, 7, 1)); /* the same attacker from another square */
    history.Record(Known(30, 30, 4, 8, 1));
    history.Record(Unknown(50, 50, 1));

    EXPECT_EQ(history.DropAttacker(7), 2u);
    ASSERT_EQ(history.GetEntries().size(), 2u);
    EXPECT_EQ(history.GetEntries()[0].attacker_id, 8);
    EXPECT_FALSE(history.GetEntries()[1].known);
    EXPECT_EQ(history.DropAttacker(7), 0u);

    /* an unknown attacker has no id to drop (0xFFFF is no unit) */
    EXPECT_EQ(history.DropAttacker(0xFFFF), 0u);
}

TEST(AttackHistory, ClearAndSetChangeTheVersion) {
    AttackHistory history;
    const uint32_t start = history.GetVersion();

    history.Record(Unknown(1, 1, 1));
    EXPECT_NE(history.GetVersion(), start);

    const uint32_t recorded = history.GetVersion();

    history.Clear();
    EXPECT_NE(history.GetVersion(), recorded);
    EXPECT_TRUE(history.IsEmpty());

    history.Set({Unknown(1, 1, 1), Known(2, 2, 3, 1, 1), Known(-1, 2, 3, 1, 1)});
    EXPECT_EQ(history.GetEntries().size(), 2u); /* the invalid one is left out */
}

TEST(AttackHistory, TypeFilter) {
    AttackHistory history;

    history.Record(Known(10, 10, 4, 1, 1, /* an anti-air type */ 3));
    history.Record(Unknown(50, 50, 1));

    const auto only_ground_targets = [](int32_t attacker_type) { return attacker_type != 3; };
    const auto everything = [](int32_t) { return true; };

    /* a known attacker that cannot target the unit does not keep it out of the area */
    EXPECT_FALSE(history.IsAvoided(10, 10, only_ground_targets));
    EXPECT_TRUE(history.IsAvoided(10, 10, everything));
    EXPECT_FALSE(history.IsAvoided(30, 30, everything));

    /* an unknown attacker applies to every unit */
    EXPECT_TRUE(history.IsAvoided(51, 49, only_ground_targets));

    EXPECT_TRUE(AttackHistory_SharesTargets(0x3, 0x2));
    EXPECT_FALSE(AttackHistory_SharesTargets(0x4, 0x3));
}

TEST(AttackHistory, DropMovedAttackersKeepsUnknownAndStillNearEntries) {
    AttackHistory history;

    history.Record(Known(10, 10, 3, 1, 1));
    history.Record(Known(30, 30, 3, 2, 1));
    history.Record(Unknown(50, 50, 1));

    const uint32_t version = history.GetVersion();

    /* attacker 1 is seen far away, attacker 2 still where it reaches its square; the unknown entry is never asked */
    const size_t dropped = history.DropMovedAttackers([](const AttackHistoryEntry& entry) {
        EXPECT_TRUE(entry.known);

        return entry.attacker_id == 1;
    });

    EXPECT_EQ(dropped, 1u);
    ASSERT_EQ(history.GetEntries().size(), 2u);
    EXPECT_EQ(history.GetEntries()[0].attacker_id, 2);
    EXPECT_FALSE(history.GetEntries()[1].known);
    EXPECT_NE(history.GetVersion(), version);

    const uint32_t version2 = history.GetVersion();

    EXPECT_EQ(history.DropMovedAttackers([](const AttackHistoryEntry&) { return false; }), 0u);
    EXPECT_EQ(history.GetVersion(), version2);
}

TEST(AttackHistory, ManyEntriesAreCheapToWalk) {
    AttackHistory history;

    for (int32_t i = 0; i < ATTACK_HISTORY_MAX_ENTRIES; ++i) {
        history.Record(Known(static_cast<int16_t>(8 + (i % 12) * 8), static_cast<int16_t>(8 + (i / 12) * 8), 8,
                             static_cast<uint16_t>(i), 1));
    }

    ASSERT_EQ(history.GetEntries().size(), static_cast<size_t>(ATTACK_HISTORY_MAX_ENTRIES));

    const auto start = std::chrono::steady_clock::now();
    size_t columns = 0;

    for (int32_t round = 0; round < 1000; ++round) {
        for (const auto& entry : history.GetEntries()) {
            AttackHistory_ForEachColumn(entry, 112, 112, [&](int32_t, int32_t, int32_t) { ++columns; });
        }
    }

    const auto microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();

    /* printed for the batch report: the time of one walk of all 128 areas */
    RecordProperty("microseconds_per_walk", static_cast<int>(microseconds / 1000));
    printf("walk of %d areas: %.1f us\n", ATTACK_HISTORY_MAX_ENTRIES, static_cast<double>(microseconds) / 1000.0);

    EXPECT_GT(columns, 0u);
}
