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

#include <algorithm>

/* moves the set so that its first piece is where it was */
static void BuildingSetLayout_KeepFirst(std::vector<BuildingSetPiece>& pieces, const BuildingSetPiece& first) {
    const int32_t shift_x = first.dx - pieces.front().dx;
    const int32_t shift_y = first.dy - pieces.front().dy;

    for (BuildingSetPiece& piece : pieces) {
        piece.dx += shift_x;
        piece.dy += shift_y;
    }
}

void BuildingSetLayout_Turn(std::vector<BuildingSetPiece>& pieces) {
    if (pieces.empty()) {
        return;
    }

    const BuildingSetPiece first = pieces.front();

    for (BuildingSetPiece& piece : pieces) {
        /* the lower left square of the building is its upper left one after the turn */
        const int32_t dx = -(piece.dy + piece.size - 1);

        piece.dy = piece.dx;
        piece.dx = dx;
    }

    BuildingSetLayout_KeepFirst(pieces, first);
}

void BuildingSetLayout_Mirror(std::vector<BuildingSetPiece>& pieces) {
    if (pieces.empty()) {
        return;
    }

    const BuildingSetPiece first = pieces.front();

    for (BuildingSetPiece& piece : pieces) {
        piece.dx = -(piece.dx + piece.size - 1);
    }

    BuildingSetLayout_KeepFirst(pieces, first);
}

BuildingSetBounds BuildingSetLayout_GetBounds(const std::vector<BuildingSetPiece>& pieces) {
    BuildingSetBounds bounds;

    if (pieces.empty()) {
        return bounds;
    }

    int32_t lrx = pieces.front().dx;
    int32_t lry = pieces.front().dy;

    bounds.ulx = lrx;
    bounds.uly = lry;

    for (const BuildingSetPiece& piece : pieces) {
        bounds.ulx = std::min(bounds.ulx, piece.dx);
        bounds.uly = std::min(bounds.uly, piece.dy);
        lrx = std::max(lrx, piece.dx + piece.size);
        lry = std::max(lry, piece.dy + piece.size);
    }

    bounds.width = lrx - bounds.ulx;
    bounds.height = lry - bounds.uly;

    return bounds;
}
