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

#include "supplyrules.hpp"

#include <gtest/gtest.h>

TEST(SupplyRules, StoreGivesInTheLastTurns) {
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 6, 60, 3}, 200, false), 0);
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 6, 60, 2}, 200, false), 50);
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 0, 60, 1}, 200, false), 50);
}

TEST(SupplyRules, StoreKeepsHalfUnlessItIsFull) {
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 0, 60, 1}, 40, false), 20);
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 0, 60, 1}, 40, true), 40);
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 0, 60, 1}, 0, true), 0);
}

TEST(SupplyRules, SmallAmountsAreLeft) {
    EXPECT_EQ(SupplyRules_GetFillAmount({56, 0, 60, 1}, 200, false), 0);
    EXPECT_EQ(SupplyRules_GetFillAmount({60, 0, 60, 1}, 200, false), 0);
    EXPECT_EQ(SupplyRules_GetFillAmount({10, 0, 60, 1}, 8, false), 0);
}

TEST(SupplyRules, TruckGoesToBuildersThatRunLow) {
    /* what the item still takes does not count for the next one */
    EXPECT_TRUE(SupplyRules_NeedsTruck({40, 20, 60, 5}, 2));
    EXPECT_FALSE(SupplyRules_NeedsTruck({40, 10, 60, 5}, 2));
    /* it is ready before the truck is there */
    EXPECT_FALSE(SupplyRules_NeedsTruck({10, 5, 60, 1}, 2));
    EXPECT_TRUE(SupplyRules_NeedsTruck({10, 5, 60, 2}, 2));
}

TEST(SupplyRules, WantedTrucks) {
    EXPECT_EQ(SupplyRules_GetWantedTrucks(0), 0);
    EXPECT_EQ(SupplyRules_GetWantedTrucks(5), 0);
    EXPECT_EQ(SupplyRules_GetWantedTrucks(6), 1);
    EXPECT_EQ(SupplyRules_GetWantedTrucks(15), 2);
    EXPECT_EQ(SupplyRules_GetWantedTrucks(100), 4);
}
