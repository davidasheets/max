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


#include <set>

#include "access.hpp"
#include "enums.hpp"
#include "gametest.hpp"

/* Item 356: repeated clicks on a square go through everything on it, also the units under an aircraft. */

namespace {

class CellSelectionTest : public RealUnitsTest {
protected:
    static UnitInfo* Click(UnitInfo* selected) {
        return Access_GetCellSelection(selected, 10, 10, PLAYER_TEAM_RED);
    }

    static SmartPointer<UnitInfo> AddFlying(ResourceID unit_type, uint16_t team, uint32_t id) {
        auto unit = AddReal(unit_type, team, id, 10, 10);

        unit->flags |= HOVERING;
        Show(*unit);

        return unit;
    }
};

TEST_F(CellSelectionTest, AnEmptySquare) {
    EXPECT_EQ(Click(nullptr), nullptr);
    EXPECT_EQ(Access_GetCellSelectionCount(10, 10, PLAYER_TEAM_RED), 0);
    EXPECT_EQ(Access_GetCellSelectionCount(-1, 10, PLAYER_TEAM_RED), 0);
}

TEST_F(CellSelectionTest, TheTankUnderTheTransport) {
    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 1, 10, 10);
    const auto transport = AddFlying(AIRTRANS, PLAYER_TEAM_RED, 2);

    EXPECT_EQ(Access_GetCellSelectionCount(10, 10, PLAYER_TEAM_RED), 2);

    UnitInfo* const first = Click(nullptr);
    UnitInfo* const second = Click(first);

    EXPECT_EQ((std::set<UnitInfo*>{first, second}), (std::set<UnitInfo*>{tank.Get(), transport.Get()}));
    EXPECT_EQ(Click(second), first);
}

/* clicks also reach the units of others that the player sees, never the hidden ones */
TEST_F(CellSelectionTest, EnemiesUnderAnAircraft) {
    AddFlying(AIRTRANS, PLAYER_TEAM_GREEN, 1);

    const auto tank = AddReal(TANK, PLAYER_TEAM_GREEN, 2, 10, 10);

    EXPECT_EQ(Access_GetCellSelectionCount(10, 10, PLAYER_TEAM_RED), 1);

    Show(*tank);
    EXPECT_EQ(Access_GetCellSelectionCount(10, 10, PLAYER_TEAM_RED), 2);

    UnitInfo* const first = Click(nullptr);

    EXPECT_NE(Click(first), first);
    EXPECT_EQ(Click(Click(first)), first);
}

TEST_F(CellSelectionTest, OwnUnitsFirst) {
    AddFlying(AIRTRANS, PLAYER_TEAM_GREEN, 1);

    const auto tank = AddReal(TANK, PLAYER_TEAM_RED, 2, 10, 10);

    EXPECT_EQ(Click(nullptr), tank.Get());
    EXPECT_EQ(Access_GetCellTeamUnit(nullptr, 10, 10, PLAYER_TEAM_RED), tank.Get());
}

}  // namespace
