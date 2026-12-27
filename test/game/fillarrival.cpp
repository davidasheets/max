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

#include "fillarrival.hpp"

#include "gametest.hpp"
#include "remote.hpp"

namespace {

class FillArrivalTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        FillOnArrival_Clear();
        builder = MakeUnit(ENGINEER, PLAYER_TEAM_RED, 1);
    }

    SmartPointer<UnitInfo> builder;
};

TEST_F(FillArrivalTest, OnlyTheBuildersOfThePlayer) {
    Set("fill_on_arrival", FILL_ON_ARRIVAL_CHOSEN);

    EXPECT_TRUE(FillOnArrival_IsAvailable(builder.Get()));
    EXPECT_FALSE(FillOnArrival_IsAvailable(MakeUnit(TANK, PLAYER_TEAM_RED, 2).Get()));
    EXPECT_FALSE(FillOnArrival_IsAvailable(MakeUnit(ENGINEER, PLAYER_TEAM_GREEN, 3).Get()));
    EXPECT_FALSE(FillOnArrival_IsAvailable(nullptr));

    Remote_IsNetworkGame = true;
    EXPECT_FALSE(FillOnArrival_IsAvailable(builder.Get()));
}

TEST_F(FillArrivalTest, TheSettingIsTheDefaultOfABuilder) {
    Set("fill_on_arrival", FILL_ON_ARRIVAL_OFF);
    EXPECT_FALSE(FillOnArrival_IsOn(builder.Get()));

    Set("fill_on_arrival", FILL_ON_ARRIVAL_CHOSEN);
    EXPECT_FALSE(FillOnArrival_IsOn(builder.Get()));
    FillOnArrival_Toggle(builder.Get());
    EXPECT_TRUE(FillOnArrival_IsOn(builder.Get()));

    FillOnArrival_Clear();
    Set("fill_on_arrival", FILL_ON_ARRIVAL_ALL);
    EXPECT_TRUE(FillOnArrival_IsOn(builder.Get()));
    FillOnArrival_Toggle(builder.Get());
    EXPECT_FALSE(FillOnArrival_IsOn(builder.Get()));
}

TEST_F(FillArrivalTest, SaveAndLoad) {
    Set("fill_on_arrival", FILL_ON_ARRIVAL_CHOSEN);
    FillOnArrival_Toggle(builder.Get());

    const std::string state = FillOnArrival_SaveState();

    FillOnArrival_Clear();
    EXPECT_FALSE(FillOnArrival_IsOn(builder.Get()));
    FillOnArrival_LoadState(state);
    EXPECT_TRUE(FillOnArrival_IsOn(builder.Get()));

    FillOnArrival_LoadState("[[1]]");
    EXPECT_FALSE(FillOnArrival_IsOn(builder.Get()));
}

}  // namespace
