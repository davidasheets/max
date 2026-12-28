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

#include "pathlines.hpp"

#include <gtest/gtest.h>

#include <vector>

/* two squares to the right this turn, one more and one down next turn, one down in the turn after that */
static const std::vector<PathMark> MARKS{{32, 32, 2, false, 0},  {96, 32, 2, false, 0},  {160, 32, 2, true, 0},
                                         {224, 32, 4, false, 0}, {224, 96, 4, true, 0},  {224, 160, 4, true, 0}};

TEST(PathLinesTest, TrianglesHaveNoLines) {
    EXPECT_TRUE(PathLines_GetLegs(MARKS, PathPixel{32, 32}, PathPixel{224, 160}, PATH_STYLE_TRIANGLES).empty());
}

TEST(PathLinesTest, OneStraightLineToTheEnd) {
    const auto legs = PathLines_GetLegs(MARKS, PathPixel{32, 32}, PathPixel{224, 160}, PATH_STYLE_STRAIGHT);

    ASSERT_EQ(legs.size(), 1u);
    EXPECT_EQ(legs[0], (PathLeg{32, 32, 224, 160, true}));
}

TEST(PathLinesTest, LinesFollowThePath) {
    const auto legs = PathLines_GetLegs(MARKS, PathPixel{32, 32}, PathPixel{224, 160}, PATH_STYLE_LINES);

    ASSERT_EQ(legs.size(), 2u);
    EXPECT_EQ(legs[0], (PathLeg{32, 32, 224, 32, false}));
    EXPECT_EQ(legs[1], (PathLeg{224, 32, 224, 160, true}));
}

TEST(PathLinesTest, AnAircraftGoesOnToItsEnd) {
    const auto legs = PathLines_GetLegs({{0, 0, 2, false, 0}, {50, 0, 2, false, 0}}, PathPixel{0, 0}, PathPixel{70, 0},
                                        PATH_STYLE_LINES);

    ASSERT_EQ(legs.size(), 1u);
    EXPECT_EQ(legs[0], (PathLeg{0, 0, 70, 0, true}));

    ASSERT_EQ(PathLines_GetLegs({}, PathPixel{0, 0}, PathPixel{9, 0}, PATH_STYLE_STRAIGHT).size(), 1u);
}

TEST(PathLinesTest, AUnitThatHasArrivedHasNoLine) {
    for (const int32_t style : {PATH_STYLE_STRAIGHT, PATH_STYLE_LINES}) {
        EXPECT_TRUE(PathLines_GetLegs({}, PathPixel{32, 32}, PathPixel{32, 32}, style).empty());
        EXPECT_TRUE(PathLines_GetLegs({{32, 32, 0, true, 0}}, PathPixel{32, 32}, PathPixel{32, 32}, style).empty());
    }
}

TEST(PathLinesTest, TheArrowPointsAlongTheLine) {
    const PathArrow right = PathLines_GetArrow({0, 0, 100, 0, true}, 20);

    EXPECT_EQ(right.left, (PathPixel{80, -10}));
    EXPECT_EQ(right.right, (PathPixel{80, 10}));

    const PathArrow up = PathLines_GetArrow({0, 100, 0, 0, true}, 20);

    EXPECT_EQ(up.left, (PathPixel{-10, 20}));
    EXPECT_EQ(up.right, (PathPixel{10, 20}));

    const PathArrow none = PathLines_GetArrow({5, 5, 5, 5, true}, 20);

    EXPECT_EQ(none.left, (PathPixel{5, 5}));
}

TEST(PathLinesTest, LinesOfSitesEndWhereTheyTurn) {
    EXPECT_TRUE(PathLines_GetLineEnds({}).empty());
    EXPECT_EQ(PathLines_GetLineEnds({Point(3, 3)}), std::vector<Point>{Point(3, 3)});
    EXPECT_EQ(PathLines_GetLineEnds({Point(0, 0), Point(2, 0), Point(4, 0)}), std::vector<Point>{Point(4, 0)});
    EXPECT_EQ(PathLines_GetLineEnds({Point(0, 0), Point(2, 0), Point(4, 0), Point(4, 2), Point(4, 4)}),
              (std::vector<Point>{Point(4, 0), Point(4, 4)}));
}
