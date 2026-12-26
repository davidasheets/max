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

#ifndef BUILDINGSETLAYOUT_HPP
#define BUILDINGSETLAYOUT_HPP

#include <cstdint>
#include <vector>

/* Item 337: turning and mirroring a building set before it is placed. A piece is the upper left square of a building,
 * relative to the builder, and its width in squares (1 or 2). A 2x2 building has another upper left square after the
 * turn, and the first piece keeps its place, the builder stands on it.
 */
struct BuildingSetPiece {
    int32_t dx;
    int32_t dy;
    int32_t size;

    bool operator==(const BuildingSetPiece&) const = default;
};

/* turns the set by 90 degrees clockwise around its first piece */
void BuildingSetLayout_Turn(std::vector<BuildingSetPiece>& pieces);

/* swaps left and right around the first piece */
void BuildingSetLayout_Mirror(std::vector<BuildingSetPiece>& pieces);

/* the squares the set covers, relative to the builder: the upper left one, and the width and height */
struct BuildingSetBounds {
    int32_t ulx{0};
    int32_t uly{0};
    int32_t width{0};
    int32_t height{0};
};

[[nodiscard]] BuildingSetBounds BuildingSetLayout_GetBounds(const std::vector<BuildingSetPiece>& pieces);

#endif /* BUILDINGSETLAYOUT_HPP */
