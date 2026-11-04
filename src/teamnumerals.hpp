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

#ifndef TEAMNUMERALS_HPP
#define TEAMNUMERALS_HPP

#include <cstdint>

/* the area of one of the beveled team numbers 1 to 4 that the menu backgrounds have */
#define TEAM_NUMERALS_WIDTH 48
#define TEAM_NUMERALS_HEIGHT 40

/* Draws the number of \p team (4 to 7, the teams 5 to 8) over the background number \p numeral (0 to 3, the 1 to 4)
 * in the style of the background: a muted team color, a light top and left edge, a darker inner edge and a shadow on
 * the texture. \p buffer is the upper left pixel of the 48x40 area of the background number. The old number is
 * covered with the background \p source_dx, \p source_dy pixels away, which must be plain texture.
 */
void TeamNumerals_Draw(uint8_t* buffer, int32_t pitch, int32_t numeral, int32_t team, int32_t source_dx,
                       int32_t source_dy);

#endif /* TEAMNUMERALS_HPP */
