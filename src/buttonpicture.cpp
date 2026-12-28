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

#include "buttonpicture.hpp"

/* the pixel of the source that the pixel \p index of the new picture shows, along one axis */
static int32_t ButtonPicture_GetSourceIndex(int32_t index, int32_t source_size, int32_t size) {
    if (index < BUTTONPICTURE_FRAME) {
        return index;
    }

    if (index >= size - BUTTONPICTURE_FRAME) {
        return source_size - (size - index);
    }

    const int32_t face_size = source_size - 2 * BUTTONPICTURE_FRAME;

    /* a source without a face repeats the last pixel of its frame */
    return face_size > 0 ? BUTTONPICTURE_FRAME + (index - BUTTONPICTURE_FRAME) % face_size : BUTTONPICTURE_FRAME - 1;
}

std::vector<uint8_t> ButtonPicture_Stretch(const uint8_t* source, int32_t source_pitch, int32_t source_width,
                                           int32_t source_height, int32_t width, int32_t height) {
    std::vector<uint8_t> result;

    result.reserve(static_cast<size_t>(width) * height);

    for (int32_t y = 0; y < height; ++y) {
        const uint8_t* line = &source[ButtonPicture_GetSourceIndex(y, source_height, height) * source_pitch];

        for (int32_t x = 0; x < width; ++x) {
            result.push_back(line[ButtonPicture_GetSourceIndex(x, source_width, width)]);
        }
    }

    return result;
}
