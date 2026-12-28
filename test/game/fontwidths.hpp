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

#ifndef FONTWIDTHS_HPP
#define FONTWIDTHS_HPP

#include <cstdint>

/* The widths of texts in the fonts of the game, for tests without a screen. FontWidths_Load() reads the glyphs of a font
 * of src/assets/fonts for its height in pixels, the way the game scales them; it fails the test when it can not.
 */
void FontWidths_Load(const char* font, int32_t pixels);

[[nodiscard]] int32_t FontWidths_GetGlyphWidth(uint32_t glyph);

/* takes the place of Text_GetWidth */
[[nodiscard]] int32_t FontWidths_GetWidth(const char* str);

#endif /* FONTWIDTHS_HPP */
