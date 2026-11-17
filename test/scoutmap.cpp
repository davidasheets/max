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

#include "scoutmap.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace {

/* a map where everything was seen in \p turn */
ScoutMap MakeSeenMap(int32_t width, int32_t height, int32_t turn) {
    ScoutMap map(width, height);

    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            map.MarkSeen(x, y, turn);
        }
    }

    return map;
}

/* forgets the squares of the block, they count as never seen */
void ForgetBlock(ScoutMap& map, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    ScoutMap fresh(map.GetWidth(), map.GetHeight());

    for (int32_t y = 0; y < map.GetHeight(); ++y) {
        for (int32_t x = 0; x < map.GetWidth(); ++x) {
            if (!(x >= x0 && x <= x1 && y >= y0 && y <= y1)) {
                fresh.MarkSeen(x, y, map.GetLastSeen(x, y));
            }
        }
    }

    map = fresh;
}

}  // namespace

TEST(ScoutMapTest, Weight) {
    EXPECT_EQ(ScoutMap::GetWeight(0, 30), 40);
    EXPECT_EQ(ScoutMap::GetWeight(0, 0), 10);
    EXPECT_EQ(ScoutMap::GetWeight(10, 30), 20);
    EXPECT_EQ(ScoutMap::GetWeight(30, 30), 0);
    /* a turn that is not reached yet counts as seen now */
    EXPECT_EQ(ScoutMap::GetWeight(40, 30), 0);
}

TEST(ScoutMapTest, MarkSeen) {
    ScoutMap map(10, 10);

    EXPECT_EQ(map.GetLastSeen(3, 4), 0);

    map.MarkSeen(3, 4, 7);
    EXPECT_EQ(map.GetLastSeen(3, 4), 7);

    /* turn 0 is "never", a seen square is turn 1 at least; far turns are clamped; outside the map is ignored */
    map.MarkSeen(1, 1, 0);
    EXPECT_EQ(map.GetLastSeen(1, 1), 1);
    map.MarkSeen(2, 2, 100000);
    EXPECT_EQ(map.GetLastSeen(2, 2), 65535);
    map.MarkSeen(-1, 5, 5);
    map.MarkSeen(10, 5, 5);
    EXPECT_EQ(map.GetLastSeen(-1, 5), 0);

    map.Clear();
    EXPECT_EQ(map.GetLastSeen(3, 4), 0);
}

TEST(ScoutMapTest, RankedGainsMatchTheStraightSum) {
    ScoutMap map(60, 50);

    for (int32_t y = 0; y < 50; ++y) {
        for (int32_t x = 0; x < 60; ++x) {
            if ((x * 7 + y * 13) % 5 != 0) {
                map.MarkSeen(x, y, 1 + (x * 3 + y * 5) % 40);
            }
        }
    }

    const ScoutArea area{5, 4, 52, 44};
    const auto ranked = map.RankCandidates(Point(0, 0), 6, 50, 4, {}, area);

    ASSERT_FALSE(ranked.empty());

    for (const auto& candidate : ranked) {
        EXPECT_EQ(candidate.gain, map.GetGain(candidate.square, 6, 50, area));
        EXPECT_GE(candidate.square.x, area.x0);
        EXPECT_LE(candidate.square.x, area.x1);
        EXPECT_GE(candidate.square.y, area.y0);
        EXPECT_LE(candidate.square.y, area.y1);
    }

    for (size_t i = 1; i < ranked.size(); ++i) {
        EXPECT_GE(ranked[i - 1].score, ranked[i].score);
    }
}

TEST(ScoutMapTest, EverythingSeenThisTurnHasNoGain) {
    const ScoutMap map = MakeSeenMap(40, 40, 12);

    EXPECT_TRUE(map.RankCandidates(Point(5, 5), 5, 12, 4, {}, map.GetFullArea()).empty());
    EXPECT_EQ(map.GetGain(Point(20, 20), 5, 12, map.GetFullArea()), 0);
}

TEST(ScoutMapTest, PicksTheUnseenPart) {
    ScoutMap map = MakeSeenMap(80, 80, 20);

    ForgetBlock(map, 60, 60, 72, 72);

    const auto ranked = map.RankCandidates(Point(5, 5), 6, 20, 4, {}, map.GetFullArea());

    ASSERT_FALSE(ranked.empty());
    /* the destination is in or next to the forgotten block, it sees a part of it */
    EXPECT_GE(ranked[0].square.x, 54);
    EXPECT_LE(ranked[0].square.x, 78);
    EXPECT_GE(ranked[0].square.y, 54);
    EXPECT_LE(ranked[0].square.y, 78);

    /* every candidate with a gain sees the block */
    for (const auto& candidate : ranked) {
        EXPECT_GT(candidate.gain, 0);
    }
}

TEST(ScoutMapTest, NearbyGainsWin) {
    /* two never seen blocks of the same size, one near the scout and one far away */
    ScoutMap map(100, 40);

    for (int32_t y = 0; y < 40; ++y) {
        for (int32_t x = 0; x < 100; ++x) {
            const bool near_block = x >= 20 && x <= 30 && y >= 18 && y <= 28;
            const bool far_block = x >= 80 && x <= 90 && y >= 18 && y <= 28;

            if (!near_block && !far_block) {
                map.MarkSeen(x, y, 20);
            }
        }
    }

    const auto ranked = map.RankCandidates(Point(10, 23), 6, 20, 4, {}, map.GetFullArea());

    ASSERT_FALSE(ranked.empty());
    EXPECT_GE(ranked[0].square.x, 14);
    EXPECT_LE(ranked[0].square.x, 36);

    /* from the far side the other block is the nearer one */
    const auto from_far = map.RankCandidates(Point(95, 23), 6, 20, 4, {}, map.GetFullArea());

    ASSERT_FALSE(from_far.empty());
    EXPECT_GE(from_far[0].square.x, 74);

    /* a block that was not seen for long outweighs a nearby one that was seen recently */
    ScoutMap aged(100, 40);

    for (int32_t y = 0; y < 40; ++y) {
        for (int32_t x = 0; x < 100; ++x) {
            const bool near_block = x >= 20 && x <= 30 && y >= 18 && y <= 28;

            aged.MarkSeen(x, y, near_block ? 190 : 20);
        }
    }

    const auto far_pick = aged.RankCandidates(Point(10, 23), 6, 200, 4, {}, aged.GetFullArea());

    ASSERT_FALSE(far_pick.empty());
    EXPECT_FALSE(far_pick[0].square.x >= 22 && far_pick[0].square.x <= 28 && far_pick[0].square.y >= 20 &&
                 far_pick[0].square.y <= 26);
}

TEST(ScoutMapTest, OverlapOfCircles) {
    EXPECT_TRUE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 9, Point(10, 10), 9));
    EXPECT_TRUE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 9, Point(13, 10), 9));
    /* equal circles overlap by half their area at a distance of about 0.8 radius */
    EXPECT_TRUE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 10, Point(17, 10), 10));
    EXPECT_FALSE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 10, Point(19, 10), 10));
    EXPECT_FALSE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 9, Point(40, 10), 9));
    /* a small circle inside a large one */
    EXPECT_TRUE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 3, Point(11, 10), 12));
    EXPECT_FALSE(ScoutMap_OverlapsMoreThanHalf(Point(10, 10), 0, Point(10, 10), 5));
}

TEST(ScoutMapTest, ClaimedAreasAreLeftOut) {
    ScoutMap map = MakeSeenMap(80, 80, 20);

    ForgetBlock(map, 30, 30, 40, 40);
    ForgetBlock(map, 60, 10, 70, 20);

    const auto free_ranked = map.RankCandidates(Point(35, 35), 6, 20, 4, {}, map.GetFullArea());

    ASSERT_FALSE(free_ranked.empty());
    EXPECT_GE(free_ranked[0].square.x, 28);
    EXPECT_LE(free_ranked[0].square.x, 42);

    /* another scout goes there: the first scout takes the other block */
    const std::vector<ScoutClaim> claims{{free_ranked[0].square, 6}};
    const auto ranked = map.RankCandidates(Point(35, 35), 6, 20, 4, claims, map.GetFullArea());

    ASSERT_FALSE(ranked.empty());

    /* the other block is still a destination, and nothing that overlaps the claim by more than half is left */
    EXPECT_TRUE(std::any_of(ranked.begin(), ranked.end(), [](const ScoutCandidate& c) { return c.square.x >= 54; }));
    EXPECT_LT(ranked.size(), free_ranked.size());

    for (const auto& candidate : ranked) {
        EXPECT_FALSE(ScoutMap_OverlapsMoreThanHalf(candidate.square, 6, free_ranked[0].square, 6));
    }
}

TEST(ScoutMapTest, WorkAreaLimitsTheSearch) {
    ScoutMap map(80, 80);

    /* nothing was seen, the whole map is a gain, but the scout may only work inside its area */
    const ScoutArea area{10, 10, 24, 20};
    const auto ranked = map.RankCandidates(Point(12, 12), 6, 5, 4, {}, area);

    ASSERT_FALSE(ranked.empty());

    for (const auto& candidate : ranked) {
        EXPECT_GE(candidate.square.x, 10);
        EXPECT_LE(candidate.square.x, 24);
        EXPECT_GE(candidate.square.y, 10);
        EXPECT_LE(candidate.square.y, 20);
    }

    /* an area that is smaller than the grid has a destination at its center */
    const auto small = map.RankCandidates(Point(0, 0), 6, 5, 4, {}, ScoutArea{30, 30, 31, 31});

    ASSERT_EQ(small.size(), 1u);
    EXPECT_EQ(small[0].square, Point(30, 30));

    EXPECT_TRUE(map.RankCandidates(Point(0, 0), 6, 5, 4, {}, ScoutArea{20, 20, 10, 10}).empty());
}

TEST(ScoutMapTest, LargeMapPickIsCheap) {
    ScoutMap map(255, 255);

    for (int32_t y = 0; y < 255; ++y) {
        for (int32_t x = 0; x < 255; ++x) {
            if ((x * 31 + y * 17) % 7 != 0) {
                map.MarkSeen(x, y, 1 + (x + y * 3) % 300);
            }
        }
    }

    const std::vector<ScoutClaim> claims{{Point(100, 100), 9}, {Point(30, 200), 9}};
    const auto start = std::chrono::steady_clock::now();
    const auto ranked = map.RankCandidates(Point(128, 128), 9, 300, 4, claims, map.GetFullArea());
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();

    std::printf("scout pick on 255x255 with %zu candidates: %lld us\n", ranked.size(), static_cast<long long>(elapsed));

    ASSERT_FALSE(ranked.empty());
    EXPECT_LT(elapsed, 50000);
}
