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

#include "combatcycle.hpp"

#include "gametest.hpp"

namespace {

class CombatCycleTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        CombatCycle_Clear();
        victim = MakeUnit(TANK, PLAYER_TEAM_RED, 1, 5, 6);
        attacker = MakeUnit(SCOUT, PLAYER_TEAM_GREEN, 2, 8, 9);
    }

    void TearDown() override {
        CombatCycle_Clear();
        GameTest::TearDown();
    }

    SmartPointer<UnitInfo> victim;
    SmartPointer<UnitInfo> attacker;
};

TEST_F(CombatCycleTest, AHiddenAttackerIsNotGivenAway) {
    CombatCycle_Record(victim.Get(), attacker.Get(), false);

    ASSERT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED).size(), 1u);
    EXPECT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED)[0].id, 1u);
    EXPECT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED)[0].x, 5);
    EXPECT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED)[0].y, 6);
    EXPECT_TRUE(CombatCycle_GetAttackers(PLAYER_TEAM_RED).empty());

    attacker->visible_to_team[PLAYER_TEAM_RED] = 1;
    CombatCycle_Record(victim.Get(), attacker.Get(), false);
    ASSERT_EQ(CombatCycle_GetAttackers(PLAYER_TEAM_RED).size(), 1u);
    EXPECT_EQ(CombatCycle_GetAttackers(PLAYER_TEAM_RED)[0].id, 2u);
    EXPECT_TRUE(CombatCycle_GetVictims(PLAYER_TEAM_GREEN).empty());
}

TEST_F(CombatCycleTest, AUnitIsListedOnceAndStaysDestroyed) {
    CombatCycle_Record(victim.Get(), attacker.Get(), true);
    CombatCycle_Record(victim.Get(), attacker.Get(), false);

    ASSERT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED).size(), 1u);
    EXPECT_TRUE(CombatCycle_GetVictims(PLAYER_TEAM_RED)[0].destroyed);
}

TEST_F(CombatCycleTest, EntriesLastOneTurnOfTheTeam) {
    CombatCycle_Record(victim.Get(), attacker.Get(), false);

    CombatCycle_StartTurn(PLAYER_TEAM_RED);
    EXPECT_EQ(CombatCycle_GetVictims(PLAYER_TEAM_RED).size(), 1u);
    CombatCycle_StartTurn(PLAYER_TEAM_RED);
    EXPECT_TRUE(CombatCycle_GetVictims(PLAYER_TEAM_RED).empty());
}

TEST_F(CombatCycleTest, OwnFireAndTeamsThatDoNotExist) {
    CombatCycle_Record(victim.Get(), victim.Get(), false);
    CombatCycle_Record(nullptr, attacker.Get(), false);
    CombatCycle_StartTurn(PLAYER_TEAM_MAX);

    EXPECT_TRUE(CombatCycle_GetVictims(PLAYER_TEAM_RED).empty());
    EXPECT_TRUE(CombatCycle_GetVictims(PLAYER_TEAM_MAX).empty());
}

}  // namespace
