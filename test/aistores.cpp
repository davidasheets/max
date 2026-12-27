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

#include "aistores.hpp"

#include <gtest/gtest.h>

TEST(AiStores, FirstMineGetsAStoreAtOnce) {
    /* the 25 units of room of the mine take the 12 a turn for two turns */
    EXPECT_EQ(AiStores_GetOrders(12, 12, AI_STORES_MATERIAL_TURNS, 25, 500, 50), 1);
    EXPECT_EQ(AiStores_GetOrders(12, 12, AI_STORES_MATERIAL_TURNS, 75, 500, 50), 0);
}

TEST(AiStores, NoMoreThanTwoInATurn) {
    EXPECT_EQ(AiStores_GetOrders(200, 100, AI_STORES_MATERIAL_TURNS, 200, 500, 50), AI_STORES_ORDERS);
}

TEST(AiStores, NoneBeyondTheLimit) {
    EXPECT_EQ(AiStores_GetOrders(500, 100, AI_STORES_MATERIAL_TURNS, 500, 500, 50), 0);
    EXPECT_EQ(AiStores_GetOrders(475, 100, AI_STORES_MATERIAL_TURNS, 475, 500, 50), 1);
}

TEST(AiStores, NoneWithoutIncome) {
    EXPECT_EQ(AiStores_GetOrders(50, 0, AI_STORES_GOLD_TURNS, 50, 500, 50), 0);
    EXPECT_EQ(AiStores_GetOrders(50, -5, AI_STORES_GOLD_TURNS, 50, 500, 50), 0);
    EXPECT_EQ(AiStores_GetOrders(50, 10, AI_STORES_GOLD_TURNS, 50, 500, 0), 0);
}

TEST(AiStores, OverflowsWhenTheNextTurnHasNoRoom) {
    EXPECT_FALSE(AiStores_IsOverflowing(13, 12, 25));
    EXPECT_TRUE(AiStores_IsOverflowing(14, 12, 25));
}

TEST(AiStores, FullerStoresAskForMoreSpeed) {
    const auto rate = [](int32_t stored) {
        return AiStores_GetSpendRate(stored, 200, AI_STORES_SPEND_X2, AI_STORES_SPEND_X4);
    };

    EXPECT_EQ(rate(0), 1);
    EXPECT_EQ(rate(100), 1);
    EXPECT_EQ(rate(101), 2);
    EXPECT_EQ(rate(150), 2);
    EXPECT_EQ(rate(151), 4);
}

TEST(AiStores, LowerCutoffsAskForSpeedEarlier) {
    EXPECT_EQ(AiStores_GetSpendRate(66, 200, 33, 50), 1);
    EXPECT_EQ(AiStores_GetSpendRate(67, 200, 33, 50), 2);
    EXPECT_EQ(AiStores_GetSpendRate(100, 200, 33, 50), 2);
    EXPECT_EQ(AiStores_GetSpendRate(101, 200, 33, 50), 4);
}

TEST(AiStores, NoSpeedWithoutStores) { EXPECT_EQ(AiStores_GetSpendRate(50, 0, 33, 50), 1); }

TEST(AiStores, RulesAddUp) {
    EXPECT_EQ(AI_STORES_SPEND | AI_STORES_MATERIAL | AI_STORES_GOLD, AI_STORES_ALL);
}
