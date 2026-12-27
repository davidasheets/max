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

#include "ignoredunits.hpp"

#include "gametest.hpp"

namespace {

class IgnoredUnitsTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        IgnoredUnits_Clear();
    }
};

TEST_F(IgnoredUnitsTest, ToggleSaveAndLoad) {
    const auto first = MakeUnit(TANK, PLAYER_TEAM_RED, 1);
    const auto second = MakeUnit(TANK, PLAYER_TEAM_RED, 2);

    EXPECT_TRUE(IgnoredUnits_Toggle(first.Get()));
    EXPECT_TRUE(IgnoredUnits_Toggle(second.Get()));
    EXPECT_FALSE(IgnoredUnits_Toggle(second.Get()));

    const std::string state = IgnoredUnits_SaveState();

    IgnoredUnits_Clear();
    EXPECT_FALSE(IgnoredUnits_IsIgnored(first.Get()));

    IgnoredUnits_LoadState(state);
    EXPECT_TRUE(IgnoredUnits_IsIgnored(first.Get()));
    EXPECT_FALSE(IgnoredUnits_IsIgnored(second.Get()));
    EXPECT_FALSE(IgnoredUnits_IsIgnored(nullptr));

    IgnoredUnits_LoadState("{broken");
    EXPECT_FALSE(IgnoredUnits_IsIgnored(first.Get()));
}

}  // namespace
