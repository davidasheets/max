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

#include "behaviordefaults.hpp"

#include <algorithm>
#include <vector>

#include "gametest.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"

namespace {

class BehaviorDefaultsTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        BehaviorDefaults_Init();
    }

    static bool HasMode(BehaviorKind kind, BehaviorMode mode) {
        BehaviorMode modes[BEHAVIOR_MODE_COUNT]{};
        const int32_t count = BehaviorDefaults_GetModes(kind, modes);

        return std::find(modes, modes + count, mode) != modes + count;
    }
};

TEST_F(BehaviorDefaultsTest, TurretsStartOnSentryTheOthersWait) {
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_GUN_TURRET), BEHAVIOR_MODE_SENTRY_UNITS);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_ANTI_AIR), BEHAVIOR_MODE_SENTRY_UNITS);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_SCOUT), BEHAVIOR_MODE_WAIT);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_ATTACK_PLANE), BEHAVIOR_MODE_WAIT);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_MAX, BEHAVIOR_GUN_TURRET), BEHAVIOR_MODE_WAIT);
}

TEST_F(BehaviorDefaultsTest, TheLastChoiceIsUsedInTheNextGame) {
    BehaviorDefaults_SetMode(PLAYER_TEAM_RED, BEHAVIOR_SCOUT, BEHAVIOR_MODE_AUTO);
    BehaviorDefaults_Init();

    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_SCOUT), BEHAVIOR_MODE_AUTO);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_GUN_TURRET), BEHAVIOR_MODE_SENTRY_UNITS);
}

TEST_F(BehaviorDefaultsTest, ModesFollowTheRules) {
    EXPECT_TRUE(HasMode(BEHAVIOR_SCOUT, BEHAVIOR_MODE_AUTO));
    AutoScouting_SetOn(false);
    EXPECT_FALSE(HasMode(BEHAVIOR_SCOUT, BEHAVIOR_MODE_AUTO));

    EXPECT_TRUE(HasMode(BEHAVIOR_REPAIR, BEHAVIOR_MODE_REPAIR));
    EXPECT_FALSE(HasMode(BEHAVIOR_REPAIR, BEHAVIOR_MODE_UPGRADE));
    RepairUpgrade_SetOn(true);
    EXPECT_TRUE(HasMode(BEHAVIOR_REPAIR, BEHAVIOR_MODE_UPGRADE));

    EXPECT_FALSE(HasMode(BEHAVIOR_GUN_TURRET, BEHAVIOR_MODE_SENTRY_BUILDINGS));
    TurretsTargetBuildings_SetOn(true);
    BuildingAttackButton_SetOn(true);
    EXPECT_TRUE(HasMode(BEHAVIOR_GUN_TURRET, BEHAVIOR_MODE_SENTRY_BUILDINGS));
    EXPECT_FALSE(HasMode(BEHAVIOR_ANTI_AIR, BEHAVIOR_MODE_SENTRY_BUILDINGS));
    EXPECT_FALSE(HasMode(BEHAVIOR_ATTACK_PLANE, BEHAVIOR_MODE_SENTRY_BUILDINGS));
}

TEST_F(BehaviorDefaultsTest, NewUnitsOfThePlayerWaitForTheirDefault) {
    const auto scout = MakeUnit(SCOUT, PLAYER_TEAM_RED, 1);
    const auto tank = MakeUnit(TANK, PLAYER_TEAM_RED, 2);
    const auto enemy = MakeUnit(SCOUT, PLAYER_TEAM_GREEN, 3);

    BehaviorDefaults_MarkNew(scout.Get());
    BehaviorDefaults_MarkNew(tank.Get());
    BehaviorDefaults_MarkNew(enemy.Get());

    EXPECT_TRUE(BehaviorDefaults_IsPending(scout.Get()));
    EXPECT_FALSE(BehaviorDefaults_IsPending(tank.Get()));
    EXPECT_FALSE(BehaviorDefaults_IsPending(enemy.Get()));

    BehaviorDefaults_Unmark(scout.Get());
    EXPECT_FALSE(BehaviorDefaults_IsPending(scout.Get()));

    Remote_IsNetworkGame = true;
    BehaviorDefaults_MarkNew(scout.Get());
    EXPECT_FALSE(BehaviorDefaults_IsPending(scout.Get()));
}

TEST_F(BehaviorDefaultsTest, SaveAndLoad) {
    const auto scout = MakeUnit(SCOUT, PLAYER_TEAM_RED, 1);

    BehaviorDefaults_SetMode(PLAYER_TEAM_RED, BEHAVIOR_BULLDOZER, BEHAVIOR_MODE_AUTO);
    BehaviorDefaults_MarkNew(scout.Get());

    const std::string state = BehaviorDefaults_SaveState();

    BehaviorDefaults_SetMode(PLAYER_TEAM_RED, BEHAVIOR_BULLDOZER, BEHAVIOR_MODE_WAIT);
    BehaviorDefaults_Unmark(scout.Get());
    BehaviorDefaults_LoadState(state);

    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_BULLDOZER), BEHAVIOR_MODE_AUTO);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_GREEN, BEHAVIOR_BULLDOZER), BEHAVIOR_MODE_WAIT);
    EXPECT_TRUE(BehaviorDefaults_IsPending(scout.Get()));
}

TEST_F(BehaviorDefaultsTest, ValuesThatDoNotExistAreLeftOut) {
    BehaviorDefaults_LoadState(R"({"teams": [{"scout": 99, "gun_turret": -1, "bulldozer": "x"}]})");

    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_SCOUT), BEHAVIOR_MODE_WAIT);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_GUN_TURRET), BEHAVIOR_MODE_SENTRY_UNITS);
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_BULLDOZER), BEHAVIOR_MODE_WAIT);

    BehaviorDefaults_LoadState("{broken");
    EXPECT_EQ(BehaviorDefaults_GetMode(PLAYER_TEAM_RED, BEHAVIOR_GUN_TURRET), BEHAVIOR_MODE_SENTRY_UNITS);
}

}  // namespace
