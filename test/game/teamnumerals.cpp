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


#include "teamnumerals.hpp"

#include <algorithm>
#include <vector>

#include "color.h"
#include "gametest.hpp"

namespace {

constexpr int32_t Pitch{TEAM_NUMERALS_WIDTH * 3};
constexpr int32_t Rows{TEAM_NUMERALS_HEIGHT + 2};
/* the number is drawn in the right third, the texture that covers the old one is in the left third */
constexpr int32_t Left{TEAM_NUMERALS_WIDTH * 2};

class TeamNumeralsTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();

        uint8_t* const palette = Color_GetSystemPalette();

        old_palette.assign(palette, palette + PALETTE_SIZE * PALETTE_STRIDE);

        /* 256 colors that are all different */
        for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
            palette[i * PALETTE_STRIDE] = static_cast<uint8_t>((i >> 5) * 9);
            palette[i * PALETTE_STRIDE + 1] = static_cast<uint8_t>(((i >> 2) & 7) * 9);
            palette[i * PALETTE_STRIDE + 2] = static_cast<uint8_t>((i & 3) * 21);
        }
    }

    void TearDown() override {
        std::copy(old_palette.begin(), old_palette.end(), Color_GetSystemPalette());
        GameTest::TearDown();
    }

    static std::vector<uint8_t> Draw(int32_t numeral, int32_t team) {
        std::vector<uint8_t> picture(Pitch * Rows, 146);

        TeamNumerals_Draw(&picture[Pitch + Left], Pitch, numeral, team, -Left, 0);

        return picture;
    }

    std::vector<uint8_t> old_palette;
};

TEST_F(TeamNumeralsTest, EveryNewTeamHasANumberOfItsOwn) {
    const std::vector<uint8_t> empty(Pitch * Rows, 146);
    std::vector<std::vector<uint8_t>> pictures;

    for (int32_t team = 4; team < 8; ++team) {
        const auto picture = Draw(0, team);

        EXPECT_NE(picture, empty) << team;
        EXPECT_EQ(std::count(pictures.begin(), pictures.end(), picture), 0) << team;
        pictures.push_back(picture);

        /* on plain texture it does not matter which number was there */
        EXPECT_EQ(Draw(3, team), picture) << team;
    }
}

TEST_F(TeamNumeralsTest, NothingOutsideOfTheAreaChanges) {
    const auto picture = Draw(1, 5);

    for (int32_t y = 0; y < Rows; ++y) {
        for (int32_t x = 0; x < Pitch; ++x) {
            if (y == 0 || y > TEAM_NUMERALS_HEIGHT || x < Left) {
                ASSERT_EQ(picture[y * Pitch + x], 146) << x << "," << y;
            }
        }
    }
}

TEST_F(TeamNumeralsTest, TheFirstFourTeamsKeepTheBackground) {
    const std::vector<uint8_t> empty(Pitch * Rows, 146);

    for (const int32_t team : {-1, 0, 3, 8}) {
        EXPECT_EQ(Draw(0, team), empty) << team;
    }

    EXPECT_EQ(Draw(-1, 5), empty);
    EXPECT_EQ(Draw(4, 5), empty);
}

}  // namespace
