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

#include "automovetime.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>

TEST(AutoMoveTime, KindFromFlags) {
    EXPECT_EQ(AutoMoveTime_GetKind(false, false, false, false, false), AUTO_MOVE_KIND_NONE);
    EXPECT_EQ(AutoMoveTime_GetKind(false, false, false, false, true), AUTO_MOVE_KIND_SCOUT);
    EXPECT_EQ(AutoMoveTime_GetKind(true, false, false, false, false), AUTO_MOVE_KIND_SURVEYOR);
    EXPECT_EQ(AutoMoveTime_GetKind(false, true, false, false, false), AUTO_MOVE_KIND_BULLDOZER);
    EXPECT_EQ(AutoMoveTime_GetKind(false, false, true, false, false), AUTO_MOVE_KIND_REPAIR);
    EXPECT_EQ(AutoMoveTime_GetKind(false, false, false, true, false), AUTO_MOVE_KIND_SUPPLY);
}

TEST(AutoMoveTime, EveryKindHasItsOwnKey) {
    std::set<std::string> keys;

    EXPECT_EQ(AutoMoveTime_GetSettingKey(AUTO_MOVE_KIND_NONE), nullptr);

    for (int32_t kind = AUTO_MOVE_KIND_NONE + 1; kind < AUTO_MOVE_KIND_COUNT; ++kind) {
        const char* key = AutoMoveTime_GetSettingKey(static_cast<AutoMoveKind>(kind));

        ASSERT_NE(key, nullptr);
        EXPECT_TRUE(keys.insert(key).second) << key;
    }

    EXPECT_EQ(keys.size(), 5u);
}

TEST(AutoMoveTime, ValueMeansStartOrEnd) {
    EXPECT_FALSE(AutoMoveTime_IsEndOfTurn(0));
    EXPECT_TRUE(AutoMoveTime_IsEndOfTurn(1));
}
