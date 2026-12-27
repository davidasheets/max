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

#include "autotransfer.hpp"

#include "gametest.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"

namespace {

class AutoTransferTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        AutoTransfer_Clear();
        AutoTransfer_SetOn(true);
    }
};

TEST_F(AutoTransferTest, OnlyTheBuildersOfThePlayer) {
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1).Get()));
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(MakeUnit(CONSTRCT, PLAYER_TEAM_RED, 2).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(MakeUnit(TANK, PLAYER_TEAM_RED, 3).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(MakeUnit(ENGINEER, PLAYER_TEAM_GREEN, 4).Get()));
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(nullptr));
}

TEST_F(AutoTransferTest, NotInNetworkGamesOrWithTheRuleOff) {
    const auto builder = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));

    Remote_IsNetworkGame = false;
    AutoTransfer_SetOn(false);
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));
}

TEST_F(AutoTransferTest, TheSwitchOfABuilderCountsWithTheButtonOnly) {
    const auto builder = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);

    AutoTransfer_SetUnitSwitch(builder.Get(), false);
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(builder.Get()));

    AutoTransferButton_SetOn(true);
    EXPECT_FALSE(AutoTransfer_IsEnabledFor(builder.Get()));

    AutoTransfer_SetUnitSwitch(builder.Get(), true);
    EXPECT_TRUE(AutoTransfer_IsEnabledFor(builder.Get()));
}

TEST_F(AutoTransferTest, SaveAndLoad) {
    const auto off = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);
    const auto on = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 2);

    AutoTransfer_SetUnitSwitch(off.Get(), false);

    const std::string state = AutoTransfer_SaveState();

    AutoTransfer_Clear();
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(off.Get()));

    EXPECT_TRUE(AutoTransfer_LoadState(state));
    EXPECT_FALSE(AutoTransfer_GetUnitSwitch(off.Get()));
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(on.Get()));

    EXPECT_FALSE(AutoTransfer_LoadState("[1, \"x\"]"));
    EXPECT_TRUE(AutoTransfer_GetUnitSwitch(off.Get()));
}

}  // namespace
