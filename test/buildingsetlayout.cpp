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

#include "buildingsetlayout.hpp"

#include <gtest/gtest.h>

using Pieces = std::vector<BuildingSetPiece>;

/* no two pieces of the set share a square */
static bool HasOverlap(const Pieces& pieces) {
    for (size_t i = 0; i < pieces.size(); ++i) {
        for (size_t j = i + 1; j < pieces.size(); ++j) {
            const BuildingSetPiece& a = pieces[i];
            const BuildingSetPiece& b = pieces[j];

            if (a.dx < b.dx + b.size && b.dx < a.dx + a.size && a.dy < b.dy + b.size && b.dy < a.dy + a.size) {
                return true;
            }
        }
    }

    return false;
}

TEST(BuildingSetLayoutTest, SmallPiecesTurnClockwise) {
    Pieces pieces{{0, 0, 1}, {1, 0, 1}, {2, 1, 1}};

    BuildingSetLayout_Turn(pieces);

    EXPECT_EQ(pieces, (Pieces{{0, 0, 1}, {0, 1, 1}, {-1, 2, 1}}));
}

TEST(BuildingSetLayoutTest, ALargeBuildingKeepsItsNeighbors) {
    /* a 2x2 building, a connector right of its lower half, and a 2x2 building behind the connector */
    Pieces pieces{{0, 0, 2}, {2, 1, 1}, {3, 1, 2}};

    BuildingSetLayout_Turn(pieces);

    /* the connector is under the left half, the second building under the connector */
    EXPECT_EQ(pieces, (Pieces{{0, 0, 2}, {0, 2, 1}, {-1, 3, 2}}));
    EXPECT_FALSE(HasOverlap(pieces));
}

TEST(BuildingSetLayoutTest, ASmallFirstPieceStaysUnderTheBuilder) {
    Pieces pieces{{0, 0, 1}, {1, 0, 2}};

    BuildingSetLayout_Turn(pieces);

    EXPECT_EQ(pieces, (Pieces{{0, 0, 1}, {-1, 1, 2}}));

    BuildingSetLayout_Mirror(pieces);

    EXPECT_EQ(pieces, (Pieces{{0, 0, 1}, {0, 1, 2}}));
}

TEST(BuildingSetLayoutTest, FourTurnsAndTwoMirrorsAreTheSetAgain) {
    const Pieces original{{0, 0, 2}, {2, 0, 1}, {2, 1, 1}, {3, 0, 2}, {-1, -3, 2}, {0, 2, 1}};
    Pieces pieces = original;

    for (int32_t i = 0; i < 4; ++i) {
        BuildingSetLayout_Turn(pieces);

        EXPECT_FALSE(HasOverlap(pieces));
        EXPECT_EQ(pieces.front(), original.front());
    }

    EXPECT_EQ(pieces, original);

    BuildingSetLayout_Mirror(pieces);

    EXPECT_NE(pieces, original);
    EXPECT_FALSE(HasOverlap(pieces));

    BuildingSetLayout_Mirror(pieces);

    EXPECT_EQ(pieces, original);
}

TEST(BuildingSetLayoutTest, BoundsCoverLargeBuildings) {
    const BuildingSetBounds bounds = BuildingSetLayout_GetBounds({{0, 0, 2}, {2, 1, 1}, {-2, -1, 1}});

    EXPECT_EQ(bounds.ulx, -2);
    EXPECT_EQ(bounds.uly, -1);
    EXPECT_EQ(bounds.width, 5);
    EXPECT_EQ(bounds.height, 3);
    EXPECT_EQ(BuildingSetLayout_GetBounds({}).width, 0);
}

TEST(BuildingSetLayoutTest, AnEmptySetStaysEmpty) {
    Pieces pieces;

    BuildingSetLayout_Turn(pieces);
    BuildingSetLayout_Mirror(pieces);

    EXPECT_TRUE(pieces.empty());
}
