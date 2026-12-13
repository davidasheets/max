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

#include "factorystate.hpp"

#include <gtest/gtest.h>

namespace {

TEST(FactoryStateTest, FactoryTypes) {
    for (const ResourceID type : {SHIPYARD, LIGHTPLT, LANDPLT, AIRPLT, TRAINHAL}) {
        EXPECT_TRUE(FactoryState_IsFactoryType(type));
    }

    for (const ResourceID type : {COMMTWR, POWGEN, DEPOT, HANGAR, RESEARCH, GREENHSE, CONSTRCT, TANK}) {
        EXPECT_FALSE(FactoryState_IsFactoryType(type));
    }
}

TEST(FactoryStateTest, AFactoryThatAwaitsOrWasHaltedIsIdle) {
    EXPECT_TRUE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER));
    EXPECT_TRUE(FactoryState_IsIdle(LANDPLT, 10, ORDER_HALT_BUILDING, ORDER_STATE_EXECUTING_ORDER));
    EXPECT_TRUE(FactoryState_IsIdle(AIRPLT, 10, ORDER_HALT_BUILDING_2, ORDER_STATE_EXECUTING_ORDER));
}

TEST(FactoryStateTest, AFactoryAtWorkOrNotUsableIsNotIdle) {
    EXPECT_FALSE(FactoryState_IsIdle(SHIPYARD, 10, ORDER_IDLE, ORDER_STATE_BUILDING_READY));
    EXPECT_FALSE(FactoryState_IsIdle(AIRPLT, 10, ORDER_IDLE, ORDER_STATE_BUILDING_READY));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_BUILD, ORDER_STATE_BUILD_IN_PROGRESS));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_BUILD, ORDER_STATE_UNIT_READY));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_POWER_OFF, ORDER_STATE_EXECUTING_ORDER));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_DISABLE, ORDER_STATE_EXECUTING_ORDER));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_EXPLODE, ORDER_STATE_EXPLODE));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 10, ORDER_AWAIT, ORDER_STATE_DESTROY));
    EXPECT_FALSE(FactoryState_IsIdle(LIGHTPLT, 0, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER));
}

TEST(FactoryStateTest, OtherBuildingsAreNeverIdleFactories) {
    EXPECT_FALSE(FactoryState_IsIdle(POWGEN, 10, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER));
    EXPECT_FALSE(FactoryState_IsIdle(DEPOT, 10, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER));
}

}  // namespace
