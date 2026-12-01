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

#include "footprint.hpp"

#include <gtest/gtest.h>

TEST(FootprintTest, Contains) {
    const Footprint pile{10, 20, 2};

    EXPECT_TRUE(Footprint_Contains(pile, 10, 20));
    EXPECT_TRUE(Footprint_Contains(pile, 11, 21));
    EXPECT_FALSE(Footprint_Contains(pile, 12, 20));
    EXPECT_FALSE(Footprint_Contains(pile, 9, 21));
}

TEST(FootprintTest, SquareNextToLargeFootprint) {
    /* a builder that stands on the upper left square of its 2x2 site is next to the far squares too (item 148) */
    const Footprint site{10, 20, 2};

    EXPECT_TRUE(Footprint_IsNextToSquare(site, 12, 22));
    EXPECT_TRUE(Footprint_IsNextToSquare(site, 9, 19));
    EXPECT_TRUE(Footprint_IsNextToSquare(site, 12, 21));
    EXPECT_TRUE(Footprint_IsNextToSquare(site, 11, 22));
    EXPECT_FALSE(Footprint_IsNextToSquare(site, 13, 20));
    EXPECT_FALSE(Footprint_IsNextToSquare(site, 10, 18));
}

TEST(FootprintTest, SmallFootprint) {
    const Footprint unit{5, 5, 1};

    EXPECT_TRUE(Footprint_IsNextToSquare(unit, 6, 6));
    EXPECT_TRUE(Footprint_IsNextToSquare(unit, 4, 5));
    EXPECT_FALSE(Footprint_IsNextToSquare(unit, 7, 5));
}

TEST(FootprintTest, AreNext) {
    const Footprint site{10, 20, 2};

    /* a repair unit on the far corner square of the site and the builder in the near one */
    EXPECT_TRUE(Footprint_AreNext(site, Footprint{12, 22, 1}));
    EXPECT_TRUE(Footprint_AreNext(Footprint{12, 22, 1}, site));
    EXPECT_TRUE(Footprint_AreNext(site, Footprint{12, 20, 2}));
    EXPECT_FALSE(Footprint_AreNext(site, Footprint{13, 20, 1}));
    EXPECT_FALSE(Footprint_AreNext(site, Footprint{14, 24, 2}));
    /* the same squares */
    EXPECT_TRUE(Footprint_AreNext(site, Footprint{11, 21, 2}));
}
