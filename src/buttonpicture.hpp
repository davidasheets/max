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

#ifndef BUTTONPICTURE_HPP
#define BUTTONPICTURE_HPP

#include <cstdint>
#include <vector>

/* The picture \p source of a button in another size: the frame at its four edges stays as it is, the face between them
 * is repeated or cut off. Both sizes are at least two frames wide and high. The lines of the source are \p source_pitch
 * pixels long, more than its width when the button does not fill its picture.
 */
[[nodiscard]] std::vector<uint8_t> ButtonPicture_Stretch(const uint8_t* source, int32_t source_pitch,
                                                         int32_t source_width, int32_t source_height, int32_t width,
                                                         int32_t height);

/* the pixels at each edge that belong to the frame */
constexpr int32_t BUTTONPICTURE_FRAME{3};

#endif /* BUTTONPICTURE_HPP */
