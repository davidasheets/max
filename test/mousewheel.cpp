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

#include "mousewheel.hpp"

#include <gtest/gtest.h>

TEST(MouseWheel, NotchesFromDelta) {
    EXPECT_EQ(MouseWheel_DeltaToNotches(0, 3), 0);
    EXPECT_EQ(MouseWheel_DeltaToNotches(3, 3), 1);
    EXPECT_EQ(MouseWheel_DeltaToNotches(-3, 3), -1);
    EXPECT_EQ(MouseWheel_DeltaToNotches(9, 3), 3);
    EXPECT_EQ(MouseWheel_DeltaToNotches(-6, 3), -2);
}

TEST(MouseWheel, AtLeastOneNotch) {
    EXPECT_EQ(MouseWheel_DeltaToNotches(1, 3), 1);
    EXPECT_EQ(MouseWheel_DeltaToNotches(-1, 3), -1);
    EXPECT_EQ(MouseWheel_DeltaToNotches(2, 10), 1);
}

TEST(MouseWheel, SensitivityBelowOne) {
    EXPECT_EQ(MouseWheel_DeltaToNotches(2, 0), 2);
    EXPECT_EQ(MouseWheel_DeltaToNotches(-2, -5), -2);
}
