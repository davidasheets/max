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

#ifndef FOOTPRINT_HPP
#define FOOTPRINT_HPP

#include <cstdint>

/* The squares a unit occupies for the purpose of reaching it (item 148): a 1x1 unit, a 2x2 building, and a builder or
 * bulldozer at work on a 2x2 site, which is drawn over four squares but stands on one of them. Pure functions of the
 * values, Access_GetUnitFootprint() (access.hpp) reads the units.
 */
struct Footprint {
    /* the upper left square */
    int32_t ulx;
    int32_t uly;
    /* 1 or 2 squares wide and high */
    int32_t size;
};

/* the square is one of the squares of the footprint */
[[nodiscard]] bool Footprint_Contains(const Footprint& footprint, int32_t grid_x, int32_t grid_y);

/* the square is next to the footprint, or inside it */
[[nodiscard]] bool Footprint_IsNextToSquare(const Footprint& footprint, int32_t grid_x, int32_t grid_y);

/* some square of the first footprint is next to a square of the second one, or the two share squares */
[[nodiscard]] bool Footprint_AreNext(const Footprint& footprint1, const Footprint& footprint2);

#endif /* FOOTPRINT_HPP */
