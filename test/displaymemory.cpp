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
#include "displaymemory.hpp"

#include <gtest/gtest.h>

TEST(DisplayMemory, ClampDropsUnknownBitsAndBadZoom) {
    EXPECT_EQ(DisplayMemory_Clamp({0xFFFF, 32}).buttons, DISPLAY_MEMORY_ALL);
    EXPECT_EQ(DisplayMemory_Clamp({5, 32}).zoom, 32);
    EXPECT_EQ(DisplayMemory_Clamp({5, 3}).zoom, 0);
    EXPECT_EQ(DisplayMemory_Clamp({5, 65}).zoom, 0);
    EXPECT_EQ(DisplayMemory_Clamp({5, -1}).zoom, 0);
    EXPECT_EQ(DisplayMemory_Clamp({0, 4}).zoom, 4);
    EXPECT_EQ(DisplayMemory_Clamp({0, 64}).zoom, 64);
}

TEST(DisplayMemory, SaveStateRoundTrip) {
    const DisplayMemoryState state{DISPLAY_MEMORY_GRID | DISPLAY_MEMORY_SCAN | DISPLAY_MEMORY_LOCK, 16};
    const auto parsed = DisplayMemory_ParseState(DisplayMemory_SaveState(state));

    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(*parsed, state);
}

TEST(DisplayMemory, DamagedStateIsRefused) {
    EXPECT_FALSE(DisplayMemory_ParseState("").has_value());
    EXPECT_FALSE(DisplayMemory_ParseState("{\"buttons\":1}").has_value());
    EXPECT_FALSE(DisplayMemory_ParseState("[1,2]").has_value());
    EXPECT_FALSE(DisplayMemory_ParseState("{\"buttons\":\"a\",\"zoom\":1}").has_value());
}

TEST(DisplayMemory, PendingIsTakenOnce) {
    DisplayMemory_ClearPending();
    EXPECT_FALSE(DisplayMemory_TakePending().has_value());

    DisplayMemory_SetPending({DISPLAY_MEMORY_NAMES, 8});

    const auto first = DisplayMemory_TakePending();

    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->buttons, DISPLAY_MEMORY_NAMES);
    EXPECT_EQ(first->zoom, 8);
    EXPECT_FALSE(DisplayMemory_TakePending().has_value());

    DisplayMemory_SetPending({1, 8});
    DisplayMemory_ClearPending();
    EXPECT_FALSE(DisplayMemory_TakePending().has_value());
}
