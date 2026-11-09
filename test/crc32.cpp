/* Copyright (c) 2025 M.A.X. Port Team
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

#include "crc32.hpp"

#include <gtest/gtest.h>

#include <cstring>

TEST(Crc32Test, KnownValue) {
    const char* const text = "123456789";

    EXPECT_EQ(Crc32_Compute(text, strlen(text)), 0xCBF43926uL);
}

TEST(Crc32Test, Empty) { EXPECT_EQ(Crc32_Compute("", 0), 0uL); }

TEST(Crc32Test, PiecewiseMatchesWhole) {
    const char* const text = "123456789";
    uint32_t crc = Crc32_Init();

    crc = Crc32_Update(crc, text, 4);
    crc = Crc32_Update(crc, text + 4, 5);

    EXPECT_EQ(Crc32_Final(crc), Crc32_Compute(text, 9));
}
