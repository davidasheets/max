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


#include "aiautostrategy.hpp"

#include <gtest/gtest.h>

#include "enums.hpp"

namespace {

/* a map of width x height with the given rectangles of land, everything else water */
struct Rect {
    int32_t x, y, w, h;
};

std::vector<bool> MakeMap(int32_t width, int32_t height, std::initializer_list<Rect> land) {
    std::vector<bool> map(static_cast<size_t>(width * height), false);

    for (const Rect& r : land) {
        for (int32_t y = r.y; y < r.y + r.h; ++y) {
            for (int32_t x = r.x; x < r.x + r.w; ++x) {
                map[x + y * width] = true;
            }
        }
    }

    return map;
}

}  // namespace

TEST(AiAutoStrategy, OneLandMassIsAContinent) {
    const auto map = MakeMap(112, 112, {{10, 10, 80, 80}, {100, 100, 5, 5}});
    const AiMapShape shape = AiAutoStrategy_MeasureMap(map, 112, 112);

    EXPECT_EQ(shape.land_squares, 80 * 80 + 25);
    EXPECT_EQ(shape.largest_region, 80 * 80);
    EXPECT_EQ(shape.regions, 1);
    EXPECT_EQ(AiAutoStrategy_GetMapKind(shape), AI_MAP_KIND_CONTINENT);
}

TEST(AiAutoStrategy, DiagonalSquaresConnect) {
    std::vector<bool> map(9, false);

    map[0] = map[4] = map[8] = true; /* (0,0) (1,1) (2,2) */

    const AiMapShape shape = AiAutoStrategy_MeasureMap(map, 3, 3);

    EXPECT_EQ(shape.largest_region, 3);
}

TEST(AiAutoStrategy, FourEqualIslands) {
    const auto map = MakeMap(112, 112, {{5, 5, 30, 30}, {60, 5, 30, 30}, {5, 60, 30, 30}, {60, 60, 30, 30}});
    const AiMapShape shape = AiAutoStrategy_MeasureMap(map, 112, 112);

    EXPECT_EQ(shape.regions, 4);
    EXPECT_EQ(AiAutoStrategy_GetMapKind(shape), AI_MAP_KIND_ISLANDS);
}

TEST(AiAutoStrategy, TwoUnequalMassesAreMixed) {
    /* 55% and 45% of the land */
    const auto map = MakeMap(100, 100, {{0, 0, 55, 20}, {0, 50, 45, 20}});

    EXPECT_EQ(AiAutoStrategy_GetMapKind(AiAutoStrategy_MeasureMap(map, 100, 100)), AI_MAP_KIND_MIXED);
}

TEST(AiAutoStrategy, ThresholdsAreInclusive) {
    EXPECT_EQ(AiAutoStrategy_GetMapKind({100, 65, 1}), AI_MAP_KIND_CONTINENT);
    EXPECT_EQ(AiAutoStrategy_GetMapKind({100, 64, 1}), AI_MAP_KIND_MIXED);
    EXPECT_EQ(AiAutoStrategy_GetMapKind({100, 45, 1}), AI_MAP_KIND_ISLANDS);
    EXPECT_EQ(AiAutoStrategy_GetMapKind({100, 46, 1}), AI_MAP_KIND_MIXED);
    EXPECT_EQ(AiAutoStrategy_GetMapKind({0, 0, 0}), AI_MAP_KIND_ISLANDS);
}

TEST(AiAutoStrategy, WeightsFavorTheStrongStrategies) {
    EXPECT_GT(AiAutoStrategy_GetWeight(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true),
              AiAutoStrategy_GetWeight(AI_MAP_KIND_CONTINENT, AI_STRATEGY_SCOUT_HORDE, true));
    EXPECT_GT(AiAutoStrategy_GetWeight(AI_MAP_KIND_ISLANDS, AI_STRATEGY_VANGUARD, true),
              AiAutoStrategy_GetWeight(AI_MAP_KIND_ISLANDS, AI_STRATEGY_SEA, true));
    EXPECT_EQ(AiAutoStrategy_GetWeight(AI_MAP_KIND_CONTINENT, AI_STRATEGY_SCOUT_HORDE, true), 0);
}

TEST(AiAutoStrategy, RuledOutStrategiesHaveNoWeight) {
    for (int32_t kind = AI_MAP_KIND_CONTINENT; kind <= AI_MAP_KIND_ISLANDS; ++kind) {
        for (int32_t strategy = 0; strategy < AI_STRATEGY_MAX; ++strategy) {
            EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), strategy, false), 0);
        }

        EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), AI_STRATEGY_RANDOM, true), 0);
        EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), AI_STRATEGY_EVOLVED_RANDOM, true), 0);
        EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), AI_STRATEGY_BUILDER, true), 0);
        EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), AI_STRATEGY_CREEPER, true), 0);
    }

    /* test plan 8: no Sovereign, no combined arms on islands */
    for (int32_t kind = AI_MAP_KIND_CONTINENT; kind <= AI_MAP_KIND_ISLANDS; ++kind) {
        EXPECT_EQ(AiAutoStrategy_GetWeight(static_cast<AiMapKind>(kind), AI_STRATEGY_SOVEREIGN, true), 0);
    }

    EXPECT_EQ(AiAutoStrategy_GetWeight(AI_MAP_KIND_ISLANDS, AI_STRATEGY_COMBINED_ARMS, true), 0);
    EXPECT_GT(AiAutoStrategy_GetWeight(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true), 0);

    /* fortress only where it did well */
    EXPECT_EQ(AiAutoStrategy_GetWeight(AI_MAP_KIND_CONTINENT, AI_STRATEGY_FORTRESS, true), 0);
    EXPECT_GT(AiAutoStrategy_GetWeight(AI_MAP_KIND_ISLANDS, AI_STRATEGY_FORTRESS, true), 0);
}

TEST(AiAutoStrategy, CreeperOnlyInEliminationAndNotOnSmallContinents) {
    constexpr int32_t small_map{112 * 112};
    constexpr int32_t large_map{144 * 144};

    for (const AiMapKind kind : {AI_MAP_KIND_CONTINENT, AI_MAP_KIND_MIXED, AI_MAP_KIND_ISLANDS}) {
        EXPECT_EQ(AiAutoStrategy_GetCreeperWeight(kind, large_map, VICTORY_TYPE_DURATION), 0);
        EXPECT_EQ(AiAutoStrategy_GetCreeperWeight(kind, large_map, VICTORY_TYPE_SCORE), 0);
        EXPECT_GT(AiAutoStrategy_GetCreeperWeight(kind, large_map, VICTORY_TYPE_ELIMINATION), 0);
    }

    EXPECT_EQ(AiAutoStrategy_GetCreeperWeight(AI_MAP_KIND_CONTINENT, small_map, VICTORY_TYPE_ELIMINATION), 0);
    EXPECT_GT(AiAutoStrategy_GetCreeperWeight(AI_MAP_KIND_CONTINENT, 128 * 128, VICTORY_TYPE_ELIMINATION), 0);
    EXPECT_GT(AiAutoStrategy_GetCreeperWeight(AI_MAP_KIND_MIXED, small_map, VICTORY_TYPE_ELIMINATION), 0);
    EXPECT_GT(AiAutoStrategy_GetCreeperWeight(AI_MAP_KIND_ISLANDS, small_map, VICTORY_TYPE_ELIMINATION), 0);
}

TEST(AiAutoStrategy, ApexIsRareOnlyInEliminationOnLargeContinents) {
    constexpr int32_t small_map{112 * 112};
    constexpr int32_t large_map{144 * 144};

    EXPECT_EQ(AiAutoStrategy_GetApexWeight(5, AI_MAP_KIND_CONTINENT, large_map, VICTORY_TYPE_ELIMINATION), 1);
    EXPECT_EQ(AiAutoStrategy_GetApexWeight(0, AI_MAP_KIND_CONTINENT, large_map, VICTORY_TYPE_ELIMINATION), 0);
    EXPECT_EQ(AiAutoStrategy_GetApexWeight(5, AI_MAP_KIND_CONTINENT, small_map, VICTORY_TYPE_ELIMINATION), 5);
    EXPECT_EQ(AiAutoStrategy_GetApexWeight(5, AI_MAP_KIND_CONTINENT, large_map, VICTORY_TYPE_DURATION), 5);
    EXPECT_EQ(AiAutoStrategy_GetApexWeight(5, AI_MAP_KIND_ISLANDS, large_map, VICTORY_TYPE_ELIMINATION), 5);
    EXPECT_EQ(AiAutoStrategy_GetApexWeight(6, AI_MAP_KIND_MIXED, large_map, VICTORY_TYPE_ELIMINATION), 6);
}

TEST(AiAutoStrategy, CreeperForPointsOnlyInLongGames) {
    constexpr int32_t small_map{112 * 112};
    constexpr int32_t large_map{144 * 144};

    for (const AiMapKind kind : {AI_MAP_KIND_CONTINENT, AI_MAP_KIND_MIXED, AI_MAP_KIND_ISLANDS}) {
        EXPECT_GT(AiAutoStrategy_GetCreeperPointsWeight(kind, large_map, VICTORY_TYPE_DURATION, 200), 0);
        EXPECT_EQ(AiAutoStrategy_GetCreeperPointsWeight(kind, large_map, VICTORY_TYPE_DURATION, 199), 0);
        EXPECT_GT(AiAutoStrategy_GetCreeperPointsWeight(kind, large_map, VICTORY_TYPE_SCORE, 400), 0);
        EXPECT_EQ(AiAutoStrategy_GetCreeperPointsWeight(kind, large_map, VICTORY_TYPE_SCORE, 200), 0);
        EXPECT_EQ(AiAutoStrategy_GetCreeperPointsWeight(kind, large_map, VICTORY_TYPE_ELIMINATION, 400), 0);
    }

    EXPECT_EQ(AiAutoStrategy_GetCreeperPointsWeight(AI_MAP_KIND_CONTINENT, small_map, VICTORY_TYPE_DURATION, 400), 0);
    EXPECT_GT(AiAutoStrategy_GetCreeperPointsWeight(AI_MAP_KIND_ISLANDS, small_map, VICTORY_TYPE_DURATION, 400), 0);
}

TEST(AiAutoStrategy, RichnessShiftsContinentFavorites) {
    const AiAutoStrategyContext poor{0, 150, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext std_ctx{1, 150, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext rich{2, 150, VICTORY_TYPE_DURATION};

    EXPECT_GT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_MISSILES, true, rich),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, rich));
    EXPECT_GT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_FAST_ATTACK, true, poor),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, poor));
    EXPECT_GE(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, std_ctx),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_MISSILES, true, std_ctx));
}

TEST(AiAutoStrategy, RichnessShiftsIslandFavorites) {
    const AiAutoStrategyContext poor{0, 150, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext std_ctx{1, 150, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext rich{2, 150, VICTORY_TYPE_DURATION};

    EXPECT_GT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_FORTRESS, true, poor),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_VANGUARD, true, poor));
    EXPECT_GT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_MISSILES, true, rich), 0);

    for (const AiAutoStrategyContext& ctx : {poor, std_ctx, rich}) {
        EXPECT_EQ(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_COMBINED_ARMS, true, ctx), 0);
        EXPECT_EQ(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_SOVEREIGN, true, ctx), 0);
    }
}

TEST(AiAutoStrategy, HighStartGoldAndEliminationAdjustWeights) {
    const AiAutoStrategyContext normal{1, 150, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext high_gold{1, 250, VICTORY_TYPE_DURATION};
    const AiAutoStrategyContext elim{1, 150, VICTORY_TYPE_ELIMINATION};

    EXPECT_EQ(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_MISSILES, true, high_gold),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_MISSILES, true, normal) + 2);
    EXPECT_EQ(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, high_gold),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, normal) + 2);
    EXPECT_EQ(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_COMBINED_ARMS, true, high_gold), 0);

    EXPECT_LT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_FORTRESS, true, elim),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_ISLANDS, AI_STRATEGY_FORTRESS, true, normal));
    EXPECT_LT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_APEX, true, elim),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_APEX, true, normal));
    EXPECT_GT(AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, elim),
              AiAutoStrategy_GetWeightForGame(AI_MAP_KIND_CONTINENT, AI_STRATEGY_COMBINED_ARMS, true, normal));
}
