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

#include "sentrytargets.hpp"

#include <gtest/gtest.h>

namespace {

SentryCandidate Make(uint16_t id, SentryTargetClass target_class, bool can_destroy, int32_t hits, int32_t max_hits,
                     int32_t distance_squared) {
    return {id, target_class, can_destroy, hits, max_hits, distance_squared};
}

TEST(SentryTargetsTest, BuildingClasses) {
    EXPECT_EQ(SentryTargets_GetBuildingClass(GUNTURRT, true, true, false), SENTRY_TARGET_THREAT);
    EXPECT_EQ(SentryTargets_GetBuildingClass(ARTYTRRT, true, false, false), SENTRY_TARGET_ARMED);

    for (const ResourceID type : {LANDPLT, LIGHTPLT, SHIPYARD, AIRPLT, TRAINHAL}) {
        EXPECT_EQ(SentryTargets_GetBuildingClass(type, false, false, false), SENTRY_TARGET_FACTORY);
    }

    EXPECT_EQ(SentryTargets_GetBuildingClass(MININGST, false, false, false), SENTRY_TARGET_MINING);
    EXPECT_EQ(SentryTargets_GetBuildingClass(SMLMINE, false, false, false), SENTRY_TARGET_MINING);
    EXPECT_EQ(SentryTargets_GetBuildingClass(POWGEN, false, false, false), SENTRY_TARGET_POWER);
    EXPECT_EQ(SentryTargets_GetBuildingClass(POWERSTN, false, false, false), SENTRY_TARGET_POWER);

    /* item 275: the gold refinery is a production plant like the generators */
    EXPECT_EQ(SentryTargets_GetBuildingClass(COMMTWR, false, false, false), SENTRY_TARGET_POWER);

    for (const ResourceID type : {ADUMP, FDUMP, HABITAT, RESEARCH, GREENHSE, DEPOT, RADAR, HANGAR}) {
        EXPECT_EQ(SentryTargets_GetBuildingClass(type, false, false, false), SENTRY_TARGET_OTHER);
    }
}

TEST(SentryTargetsTest, ConnectorsAreLastExceptThoseThatSplitAComplex) {
    EXPECT_EQ(SentryTargets_GetBuildingClass(CNCT_4W, false, false, false), SENTRY_TARGET_CONNECTOR);
    EXPECT_EQ(SentryTargets_GetBuildingClass(CNCT_4W, false, false, true), SENTRY_TARGET_SPLIT);
}

TEST(SentryTargetsTest, ArmedUnitsInRangeOfThePlayerAreThreats) {
    EXPECT_EQ(SentryTargets_GetUnitClass(true, true), SENTRY_TARGET_THREAT);
    EXPECT_EQ(SentryTargets_GetUnitClass(true, false), SENTRY_TARGET_UNIT);
    EXPECT_EQ(SentryTargets_GetUnitClass(false, false), SENTRY_TARGET_UNIT);
}

TEST(SentryTargetsTest, PriorityOrderOfTheClasses) {
    /* one candidate of every class, listed in the wrong order, the choice always follows the class */
    /* item 275 (bug report 055): threats, the splitting connector, units, turrets, mines, factories, power, other
     * buildings, connectors
     */
    std::vector<SentryCandidate> candidates = {
        Make(9, SENTRY_TARGET_CONNECTOR, true, 1, 10, 1), Make(8, SENTRY_TARGET_OTHER, true, 1, 10, 1),
        Make(7, SENTRY_TARGET_POWER, true, 1, 10, 1),     Make(6, SENTRY_TARGET_FACTORY, true, 1, 10, 1),
        Make(5, SENTRY_TARGET_MINING, true, 1, 10, 1),    Make(4, SENTRY_TARGET_ARMED, true, 1, 10, 1),
        Make(3, SENTRY_TARGET_UNIT, true, 1, 10, 1),      Make(2, SENTRY_TARGET_SPLIT, true, 1, 10, 1),
        Make(1, SENTRY_TARGET_THREAT, false, 10, 10, 100)};

    for (size_t expected = 1; !candidates.empty(); ++expected) {
        const int32_t chosen = SentryTargets_Choose(candidates);

        ASSERT_GE(chosen, 0);
        EXPECT_EQ(candidates[static_cast<size_t>(chosen)].id, expected);

        candidates.erase(candidates.begin() + chosen);
    }
}

TEST(SentryTargetsTest, EmptyListHasNoTarget) { EXPECT_EQ(SentryTargets_Choose({}), -1); }

TEST(SentryTargetsTest, WithinAClassWhatTheShotsDestroyComesFirst) {
    const std::vector<SentryCandidate> candidates = {Make(1, SENTRY_TARGET_MINING, false, 5, 40, 1),
                                                     Make(2, SENTRY_TARGET_MINING, true, 40, 40, 100)};

    EXPECT_EQ(SentryTargets_Choose(candidates), 1);
}

TEST(SentryTargetsTest, ThenTheMostDamagedOne) {
    /* the share of the hits left counts, not the hits: 10 of 20 is more damaged than 30 of 40 */
    const std::vector<SentryCandidate> candidates = {Make(1, SENTRY_TARGET_FACTORY, true, 30, 40, 1),
                                                     Make(2, SENTRY_TARGET_FACTORY, true, 10, 20, 100)};

    EXPECT_EQ(SentryTargets_Choose(candidates), 1);
}

TEST(SentryTargetsTest, ThenTheNearestOne) {
    const std::vector<SentryCandidate> candidates = {Make(1, SENTRY_TARGET_POWER, false, 10, 10, 49),
                                                     Make(2, SENTRY_TARGET_POWER, false, 10, 10, 16),
                                                     Make(3, SENTRY_TARGET_POWER, false, 10, 10, 25)};

    EXPECT_EQ(SentryTargets_Choose(candidates), 1);
}

TEST(SentryTargetsTest, ThenTheLowestIdWhateverTheOrderOfTheList) {
    std::vector<SentryCandidate> candidates = {Make(9, SENTRY_TARGET_OTHER, false, 10, 10, 16),
                                               Make(4, SENTRY_TARGET_OTHER, false, 10, 10, 16)};

    EXPECT_EQ(candidates[static_cast<size_t>(SentryTargets_Choose(candidates))].id, 4);

    std::swap(candidates[0], candidates[1]);

    EXPECT_EQ(candidates[static_cast<size_t>(SentryTargets_Choose(candidates))].id, 4);
}

TEST(SentryTargetsTest, TheClassBeatsEverythingElse) {
    /* a healthy mine far away is shot before a nearly dead power station next to the shooter */
    const std::vector<SentryCandidate> candidates = {Make(1, SENTRY_TARGET_POWER, true, 1, 40, 1),
                                                     Make(2, SENTRY_TARGET_MINING, false, 40, 40, 400)};

    EXPECT_EQ(SentryTargets_Choose(candidates), 1);
}

TEST(SentryTargetsTest, MinesBeforeFactoriesAndConnectors) {
    /* bug report 055: a damaged connector next to the turret does not come before a healthy mine */
    const std::vector<SentryCandidate> candidates = {Make(1, SENTRY_TARGET_CONNECTOR, true, 1, 10, 1),
                                                     Make(2, SENTRY_TARGET_FACTORY, true, 1, 40, 1),
                                                     Make(3, SENTRY_TARGET_MINING, false, 40, 40, 400)};

    EXPECT_EQ(SentryTargets_Choose(candidates), 2);
}

/* the neighbours of a chain 0 - 1 - 2 - 3 */
std::vector<std::vector<size_t>> MakeChain() { return {{1}, {0, 2}, {1, 3}, {2}}; }

TEST(SentryTargetsTest, ALinkOfAChainSplitsIt) {
    const auto chain = MakeChain();

    EXPECT_TRUE(SentryTargets_SplitsGraph(chain, 1));
    EXPECT_TRUE(SentryTargets_SplitsGraph(chain, 2));
}

TEST(SentryTargetsTest, TheEndsOfAChainSplitNothing) {
    const auto chain = MakeChain();

    EXPECT_FALSE(SentryTargets_SplitsGraph(chain, 0));
    EXPECT_FALSE(SentryTargets_SplitsGraph(chain, 3));
}

TEST(SentryTargetsTest, ALoopHasNoLinkThatSplitsIt) {
    /* a square 0 - 1 - 2 - 3 - 0: every node has a way around */
    const std::vector<std::vector<size_t>> loop = {{1, 3}, {0, 2}, {1, 3}, {2, 0}};

    for (size_t node = 0; node < loop.size(); ++node) {
        EXPECT_FALSE(SentryTargets_SplitsGraph(loop, node)) << node;
    }
}

TEST(SentryTargetsTest, ANodeOutsideTheGraphSplitsNothing) {
    EXPECT_FALSE(SentryTargets_SplitsGraph({}, 0));
    EXPECT_FALSE(SentryTargets_SplitsGraph(MakeChain(), 17));
}

TEST(SentryTargetsTest, ALinkBetweenTwoLoopsSplitsThem) {
    /* two triangles 0-1-2 and 3-4-5 held together by the connector 6 that touches 2 and 3 */
    const std::vector<std::vector<size_t>> graph = {{1, 2}, {0, 2}, {0, 1, 6}, {4, 5, 6}, {3, 5}, {3, 4}, {2, 3}};

    EXPECT_TRUE(SentryTargets_SplitsGraph(graph, 6));
    EXPECT_TRUE(SentryTargets_SplitsGraph(graph, 2));
    EXPECT_FALSE(SentryTargets_SplitsGraph(graph, 0));
    EXPECT_FALSE(SentryTargets_SplitsGraph(graph, 4));
}

TEST(SentryTargetsTest, TheCutOffWeightIsAllButTheLargestPiece) {
    /* a chain of buildings 0 - 1 - 2 - 3 - 4 - 5 with the connector 6 between 2 and 3, all buildings weigh 1 */
    const std::vector<std::vector<size_t>> graph = {{1}, {0, 2}, {1, 6}, {6, 4}, {3, 5}, {4}, {2, 3}};
    const std::vector<int32_t> weights = {1, 1, 1, 1, 1, 1, 0};

    EXPECT_EQ(SentryTargets_GetCutOffWeight(graph, weights, 6), 3);
    /* the end of the chain cuts nothing off */
    EXPECT_EQ(SentryTargets_GetCutOffWeight(graph, weights, 0), 0);
    /* building 4 cuts building 5 off */
    EXPECT_EQ(SentryTargets_GetCutOffWeight(graph, weights, 4), 1);
}

TEST(SentryTargetsTest, ALargeSplitIsThreeBuildingsAndAFifth) {
    EXPECT_TRUE(SentryTargets_IsLargeSplit(3, 6));
    EXPECT_TRUE(SentryTargets_IsLargeSplit(3, 15));
    EXPECT_FALSE(SentryTargets_IsLargeSplit(3, 16));
    EXPECT_FALSE(SentryTargets_IsLargeSplit(2, 4));
}

}  // namespace
