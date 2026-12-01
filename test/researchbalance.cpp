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

#include "researchbalance.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <numeric>

namespace {

ResearchBalance_Allocation Make(std::initializer_list<std::pair<int32_t, int32_t>> topics) {
    ResearchBalance_Allocation result{};

    for (const auto& [topic, centers] : topics) {
        result[topic] = centers;
    }

    return result;
}

int32_t Sum(const ResearchBalance_Allocation& allocation) {
    return std::accumulate(allocation.begin(), allocation.end(), 0);
}

/* the turns of the latest and of the earliest topic of an allocation */
std::pair<int32_t, int32_t> GetRange(const ResearchBalance_Allocation& allocation,
                                     const ResearchBalance_Allocation& turns_left) {
    int32_t earliest = INT32_MAX;
    int32_t latest = 0;

    for (int32_t topic = 0; topic < RESEARCH_BALANCE_TOPIC_COUNT; ++topic) {
        if (allocation[topic] > 0) {
            const int32_t turns = ResearchBalance_GetTurns(turns_left[topic], allocation[topic]);

            earliest = std::min(earliest, turns);
            latest = std::max(latest, turns);
        }
    }

    return {earliest, latest};
}

/* every way to give \p left centers to the topics from \p index on, one center at least each */
void Enumerate(const std::vector<int32_t>& topics, size_t index, int32_t left, ResearchBalance_Allocation& allocation,
               const ResearchBalance_Allocation& turns_left, std::pair<int32_t, int32_t>& best) {
    if (index + 1 == topics.size()) {
        allocation[topics[index]] = left;

        const auto [earliest, latest] = GetRange(allocation, turns_left);
        const std::pair<int32_t, int32_t> score{latest - earliest, latest};

        if (score < best) {
            best = score;
        }

        return;
    }

    for (int32_t centers = 1; centers <= left - static_cast<int32_t>(topics.size() - index - 1); ++centers) {
        allocation[topics[index]] = centers;

        Enumerate(topics, index + 1, left - centers, allocation, turns_left, best);
    }
}

TEST(ResearchBalanceTest, TurnsAreTheScreensRoundedUpDivision) {
    EXPECT_EQ(ResearchBalance_GetTurns(20, 5), 4);
    EXPECT_EQ(ResearchBalance_GetTurns(50, 10), 5);
    EXPECT_EQ(ResearchBalance_GetTurns(21, 5), 5);
    EXPECT_EQ(ResearchBalance_GetTurns(1, 7), 1);
    EXPECT_EQ(ResearchBalance_GetTurns(20, 0), 0);
}

TEST(ResearchBalanceTest, PointsSpreadTwentyCentersOverTwoTopicsEvenly) {
    /* Armor (3) and Speed (5) with any split of 20 centers */
    for (const int32_t armor : {1, 4, 10, 19}) {
        EXPECT_EQ(ResearchBalance_Points(Make({{3, armor}, {5, 20 - armor}})), Make({{3, 10}, {5, 10}}));
    }
}

TEST(ResearchBalanceTest, PointsGiveTheRemainderToTheFirstTopicsOfTheScreen) {
    EXPECT_EQ(ResearchBalance_Points(Make({{1, 1}, {4, 5}, {6, 1}})), Make({{1, 3}, {4, 2}, {6, 2}}));
    EXPECT_EQ(ResearchBalance_Points(Make({{0, 9}, {7, 1}})), Make({{0, 5}, {7, 5}}));
    EXPECT_EQ(ResearchBalance_Points(Make({{2, 8}, {3, 1}, {5, 1}})), Make({{2, 4}, {3, 3}, {5, 3}}));
}

TEST(ResearchBalanceTest, PointsKeepTheTopicsThatAreResearched) {
    const auto result = ResearchBalance_Points(Make({{0, 1}, {2, 1}, {4, 1}, {6, 7}}));

    EXPECT_EQ(result, Make({{0, 3}, {2, 3}, {4, 2}, {6, 2}}));
    EXPECT_EQ(result[1], 0);
}

TEST(ResearchBalanceTest, NothingToSpreadChangesNothing) {
    const ResearchBalance_Allocation none{};
    const ResearchBalance_Allocation turns_left = Make({{0, 20}, {1, 20}, {2, 20}});

    EXPECT_EQ(ResearchBalance_Points(none), none);
    EXPECT_EQ(ResearchBalance_Turns(none, turns_left), none);
    EXPECT_EQ(ResearchBalance_Points(Make({{0, 1}})), Make({{0, 1}}));
    EXPECT_EQ(ResearchBalance_Turns(Make({{2, 6}}), turns_left), Make({{2, 6}}));
}

TEST(ResearchBalanceTest, TurnsBringTheExampleOfTheBatchTogether) {
    /* 5 centers on Attack need 4 turns for 20 turns of work, 10 on Speed need 5 turns for 50 */
    const auto turns_left = Make({{0, 20}, {5, 50}});
    const auto current = Make({{0, 5}, {5, 10}});
    const auto result = ResearchBalance_Turns(current, turns_left);

    EXPECT_EQ(Sum(result), 15);
    EXPECT_EQ(result, Make({{0, 4}, {5, 11}}));
    EXPECT_EQ(ResearchBalance_GetTurns(20, result[0]), 5);
    EXPECT_EQ(ResearchBalance_GetTurns(50, result[5]), 5);
}

TEST(ResearchBalanceTest, TurnsFinishTogetherWhenTheCentersAllowIt) {
    const auto turns_left = Make({{0, 30}, {1, 60}, {2, 90}});
    const auto result = ResearchBalance_Turns(Make({{0, 2}, {1, 2}, {2, 2}}), turns_left);

    /* 6 centers: 1, 2 and 3 of them finish all three topics on turn 30 */
    EXPECT_EQ(result, Make({{0, 1}, {1, 2}, {2, 3}}));
    EXPECT_EQ(GetRange(result, turns_left), (std::pair<int32_t, int32_t>{30, 30}));
}

TEST(ResearchBalanceTest, TurnsKeepTheTopicsAndTheNumberOfCenters) {
    const auto turns_left = Make({{1, 100}, {3, 7}, {6, 45}, {7, 300}});
    const auto result = ResearchBalance_Turns(Make({{1, 4}, {3, 1}, {6, 1}, {7, 14}}), turns_left);

    EXPECT_EQ(Sum(result), 20);

    for (int32_t topic = 0; topic < RESEARCH_BALANCE_TOPIC_COUNT; ++topic) {
        EXPECT_EQ(result[topic] > 0, topic == 1 || topic == 3 || topic == 6 || topic == 7);
    }
}

TEST(ResearchBalanceTest, TurnsFindTheBestSpreadAndThenTheEarliestEnd) {
    uint32_t seed = 12345;
    const auto next = [&seed](int32_t range) {
        seed = seed * 1664525u + 1013904223u;

        return static_cast<int32_t>((seed >> 8) % range);
    };

    for (int32_t round = 0; round < 300; ++round) {
        ResearchBalance_Allocation current{};
        ResearchBalance_Allocation turns_left{};
        std::vector<int32_t> topics;

        for (int32_t topic = 0; topic < RESEARCH_BALANCE_TOPIC_COUNT; ++topic) {
            if (next(3) == 0 || (topic == 7 && topics.empty())) {
                topics.push_back(topic);
                current[topic] = 1 + next(3);
                turns_left[topic] = 1 + next(120);
            }
        }

        int32_t total = Sum(current);

        /* some centers more than there are topics, up to 14 centers */
        while (total < static_cast<int32_t>(topics.size()) + next(8)) {
            ++current[topics[next(static_cast<int32_t>(topics.size()))]];
            ++total;
        }

        const auto result = ResearchBalance_Turns(current, turns_left);
        std::pair<int32_t, int32_t> best{INT32_MAX, INT32_MAX};
        ResearchBalance_Allocation scratch{};

        Enumerate(topics, 0, total, scratch, turns_left, best);

        ASSERT_EQ(Sum(result), total) << "round " << round;

        for (const int32_t topic : topics) {
            ASSERT_GE(result[topic], 1) << "round " << round;
        }

        const auto [earliest, latest] = GetRange(result, turns_left);

        /* the spread is the best there is; the end is the best one of the allocations found for that spread */
        EXPECT_EQ(latest - earliest, best.first) << "round " << round;
        EXPECT_EQ(latest, best.second) << "round " << round;
    }
}

TEST(ResearchBalanceTest, ChoicesOfTheTeamsAreSavedAndLoaded) {
    ResearchBalance_Clear();
    ResearchBalance_SetDefaultTopic(0, 5);
    ResearchBalance_SetMode(0, RESEARCH_BALANCE_TURNS);
    ResearchBalance_SetMode(2, RESEARCH_BALANCE_POINTS);
    ResearchBalance_MarkNew(0, 42);
    ResearchBalance_MarkNew(0, 77);
    ResearchBalance_MarkNew(2, 9);
    ResearchBalance_ForgetNew(0, 77);

    const std::string text = ResearchBalance_SaveState();

    ResearchBalance_Clear();

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(0), -1);
    EXPECT_EQ(ResearchBalance_GetMode(0), RESEARCH_BALANCE_OFF);
    EXPECT_FALSE(ResearchBalance_IsNew(0, 42));

    ResearchBalance_LoadState(text);

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(0), 5);
    EXPECT_EQ(ResearchBalance_GetMode(0), RESEARCH_BALANCE_TURNS);
    EXPECT_TRUE(ResearchBalance_IsNew(0, 42));
    EXPECT_FALSE(ResearchBalance_IsNew(0, 77));
    EXPECT_EQ(ResearchBalance_GetDefaultTopic(1), -1);
    EXPECT_EQ(ResearchBalance_GetMode(2), RESEARCH_BALANCE_POINTS);
    EXPECT_TRUE(ResearchBalance_IsNew(2, 9));
    EXPECT_FALSE(ResearchBalance_IsNew(1, 9));

    ResearchBalance_Clear();
}

TEST(ResearchBalanceTest, NoChoicesSaveAsAnEmptyList) {
    ResearchBalance_Clear();

    EXPECT_EQ(ResearchBalance_SaveState(), "[]");
}

TEST(ResearchBalanceTest, DamagedStateLeavesTheDefaults) {
    ResearchBalance_Clear();
    ResearchBalance_SetDefaultTopic(1, 3);
    ResearchBalance_LoadState("{not json");

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(1), -1);

    ResearchBalance_LoadState("[{\"team\": 1, \"default_topic\": 3}]");

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(1), -1);
    EXPECT_EQ(ResearchBalance_GetMode(1), RESEARCH_BALANCE_OFF);
}

TEST(ResearchBalanceTest, ValuesOutOfRangeAreIgnored) {
    ResearchBalance_Clear();
    ResearchBalance_SetDefaultTopic(0, 8);

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(0), -1);

    ResearchBalance_SetDefaultTopic(99, 1);
    ResearchBalance_SetMode(-1, RESEARCH_BALANCE_POINTS);

    EXPECT_EQ(ResearchBalance_GetDefaultTopic(99), -1);
    EXPECT_EQ(ResearchBalance_GetMode(-1), RESEARCH_BALANCE_OFF);
}

}  // namespace
