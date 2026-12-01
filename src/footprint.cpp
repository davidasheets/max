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

bool Footprint_Contains(const Footprint& footprint, int32_t grid_x, int32_t grid_y) {
    return grid_x >= footprint.ulx && grid_x < footprint.ulx + footprint.size && grid_y >= footprint.uly &&
           grid_y < footprint.uly + footprint.size;
}

bool Footprint_IsNextToSquare(const Footprint& footprint, int32_t grid_x, int32_t grid_y) {
    return grid_x >= footprint.ulx - 1 && grid_x <= footprint.ulx + footprint.size && grid_y >= footprint.uly - 1 &&
           grid_y <= footprint.uly + footprint.size;
}

bool Footprint_AreNext(const Footprint& footprint1, const Footprint& footprint2) {
    return footprint1.ulx - 1 <= footprint2.ulx + footprint2.size - 1 &&
           footprint2.ulx - 1 <= footprint1.ulx + footprint1.size - 1 &&
           footprint1.uly - 1 <= footprint2.uly + footprint2.size - 1 &&
           footprint2.uly - 1 <= footprint1.uly + footprint1.size - 1;
}
