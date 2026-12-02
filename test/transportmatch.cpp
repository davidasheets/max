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

#include "transportmatch.hpp"

#include <gtest/gtest.h>

#include <climits>

TEST(TransportMatchTest, CarryCompatibility) {
    EXPECT_TRUE(TransportMatch_CanCarry(CLNTRANS, INFANTRY));
    EXPECT_TRUE(TransportMatch_CanCarry(CLNTRANS, COMMANDO));
    EXPECT_FALSE(TransportMatch_CanCarry(CLNTRANS, TANK));
    EXPECT_FALSE(TransportMatch_CanCarry(CLNTRANS, CONSTRCT));

    EXPECT_TRUE(TransportMatch_CanCarry(SEATRANS, TANK));
    EXPECT_TRUE(TransportMatch_CanCarry(AIRTRANS, CONSTRCT));
    EXPECT_FALSE(TransportMatch_CanCarry(TANK, INFANTRY));
}

TEST(TransportMatchTest, GroundBoardingRequiresSpeedAndRequest) {
    EXPECT_FALSE(TransportMatch_CanPickupNow(SEATRANS, 0, true));
    EXPECT_FALSE(TransportMatch_CanPickupNow(SEATRANS, 4, false));
    EXPECT_TRUE(TransportMatch_CanPickupNow(SEATRANS, 4, true));

    EXPECT_FALSE(TransportMatch_CanPickupNow(CLNTRANS, 0, true));
    EXPECT_TRUE(TransportMatch_CanPickupNow(CLNTRANS, 2, true));

    EXPECT_TRUE(TransportMatch_CanPickupNow(AIRTRANS, 0, false));
    EXPECT_TRUE(TransportMatch_CanPickupNow(AIRTRANS, 4, true));
    EXPECT_FALSE(TransportMatch_CanPickupNow(AIRTRANS, 4, false));
}

TEST(TransportMatchTest, CapacityAccountsForLoadedAndPending) {
    EXPECT_TRUE(TransportMatch_HasCapacity(6, 0, 5));
    EXPECT_FALSE(TransportMatch_HasCapacity(6, 0, 6));
    EXPECT_TRUE(TransportMatch_HasCapacity(6, 3, 2));
    EXPECT_FALSE(TransportMatch_HasCapacity(6, 3, 3));
    EXPECT_FALSE(TransportMatch_HasCapacity(2, 2, 0));
}

TEST(TransportMatchTest, LoadedPassengersPreferredOverEqualDistancePickup) {
    const int32_t dropoff = TransportMatch_Score(true, 100, 1, 6);
    const int32_t pickup = TransportMatch_Score(false, 100, 1, 6);

    EXPECT_LT(dropoff, pickup);
    EXPECT_EQ(TransportMatch_Score(false, 10, 6, 6), INT32_MAX);
}

TEST(TransportMatchTest, NeverInterruptsInProgressDelivery) {
    EXPECT_TRUE(TransportMatch_ShouldInterruptForNewClient(false, false));
    EXPECT_TRUE(TransportMatch_ShouldInterruptForNewClient(true, false));
    EXPECT_FALSE(TransportMatch_ShouldInterruptForNewClient(true, true));
}
