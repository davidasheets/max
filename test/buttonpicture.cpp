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

#include <gtest/gtest.h>

namespace {

/* a picture whose pixels are all different: the row times 16 plus the column */
std::vector<uint8_t> MakePicture(int32_t width, int32_t height) {
    std::vector<uint8_t> result;

    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            result.push_back(static_cast<uint8_t>(y * 16 + x));
        }
    }

    return result;
}

TEST(ButtonPictureTest, TheSameSizeGivesTheSamePicture) {
    const auto source = MakePicture(10, 8);

    EXPECT_EQ(ButtonPicture_Stretch(source.data(), 10, 10, 8, 10, 8), source);
}

TEST(ButtonPictureTest, TheFrameStaysAsItIs) {
    const auto source = MakePicture(10, 8);

    for (const auto& [width, height] : {std::pair{25, 17}, std::pair{7, 6}, std::pair{6, 30}}) {
        const auto image = ButtonPicture_Stretch(source.data(), 10, 10, 8, width, height);

        ASSERT_EQ(image.size(), static_cast<size_t>(width * height));

        for (int32_t y = 0; y < BUTTONPICTURE_FRAME; ++y) {
            for (int32_t x = 0; x < BUTTONPICTURE_FRAME; ++x) {
                EXPECT_EQ(image[y * width + x], source[y * 10 + x]);
                EXPECT_EQ(image[y * width + width - 1 - x], source[y * 10 + 9 - x]);
                EXPECT_EQ(image[(height - 1 - y) * width + x], source[(7 - y) * 10 + x]);
                EXPECT_EQ(image[(height - 1 - y) * width + width - 1 - x], source[(7 - y) * 10 + 9 - x]);
            }
        }
    }
}

TEST(ButtonPictureTest, TheFaceIsRepeated) {
    const auto source = MakePicture(10, 8);
    const auto image = ButtonPicture_Stretch(source.data(), 10, 10, 8, 16, 11);

    for (int32_t y = 3; y < 8; ++y) {
        for (int32_t x = 3; x < 13; ++x) {
            EXPECT_EQ(image[y * 16 + x], source[(3 + (y - 3) % 2) * 10 + 3 + (x - 3) % 4]);
        }
    }
}

/* what lies beside the button in its picture is left out */
TEST(ButtonPictureTest, TheButtonNeedNotFillItsPicture) {
    const auto source = MakePicture(14, 12);
    const auto button = MakePicture(10, 8);

    EXPECT_EQ(ButtonPicture_Stretch(source.data(), 14, 10, 8, 10, 8), button);
    EXPECT_EQ(ButtonPicture_Stretch(source.data(), 14, 10, 8, 25, 17),
              ButtonPicture_Stretch(button.data(), 10, 10, 8, 25, 17));
}

}  // namespace
