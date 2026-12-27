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

#include "cyclebuttons.hpp"

#include "gametest.hpp"
#include "hash.hpp"
#include "units_manager.hpp"

/* Which units the categories of the unit cycle buttons, the Tasks panel and the end turn question count.
 */

namespace {

using CycleButtonsTest = RealUnitsTest;

/* issue 6 on GitHub: a unit that waits for orders without any moves was counted, as the Next button stops there */
TEST_F(CycleButtonsTest, MovesLeftNeedsMoves) {
    const auto surveyor = AddReal(SURVEYOR, PLAYER_TEAM_RED, 1, 10, 10);
    const auto layer = AddReal(MINELAYR, PLAYER_TEAM_RED, 2, 14, 10);

    /* the test of the popup menu says yes for a unit that waits for orders */
    PopupFunctions ready{nullptr, [](UnitInfo*) { return true; }};

    surveyor->popup = &ready;
    layer->popup = &ready;

    EXPECT_EQ(CycleButtons_Count(CYCLE_CATEGORY_MOVES_LEFT, PLAYER_TEAM_RED), 2);

    surveyor->speed = 0;
    EXPECT_EQ(CycleButtons_Count(CYCLE_CATEGORY_MOVES_LEFT, PLAYER_TEAM_RED), 1);
    EXPECT_FALSE(CycleButtons_IsInCategory(surveyor.Get(), CYCLE_CATEGORY_MOVES_LEFT, PLAYER_TEAM_RED));
    EXPECT_TRUE(CycleButtons_IsInCategory(layer.Get(), CYCLE_CATEGORY_MOVES_LEFT, PLAYER_TEAM_RED));

    layer->SetSentry(true);
    EXPECT_EQ(CycleButtons_Count(CYCLE_CATEGORY_MOVES_LEFT, PLAYER_TEAM_RED), 0);
}

}  // namespace
