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


#include "sentryfire.hpp"

#include "gametest.hpp"
#include "taskfollow.hpp"
#include "units_manager.hpp"

namespace {

class SentryModesTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        SentryFire_Clear();
        unit = AddUnit(TANK, PLAYER_TEAM_RED, 1);
    }

    void TearDown() override {
        SentryFire_Clear();
        GameTest::TearDown();
    }

    SmartPointer<UnitInfo> unit;
};

TEST_F(SentryModesTest, TheThreeModes) {
    unit->SetSentry(true);
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_UNITS);

    SentryFire_SetMode(unit.Get(), SENTRY_MODE_BUILDINGS, false);
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_BUILDINGS);
    EXPECT_TRUE(SentryFire_IsBuildingsOnly(unit.Get()));

    SentryFire_SetMode(unit.Get(), SENTRY_MODE_BOTH, false);
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_BOTH);
    EXPECT_FALSE(SentryFire_IsBuildingsOnly(unit.Get()));

    SentryFire_SetMode(unit.Get(), SENTRY_MODE_UNITS, false);
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_UNITS);
    EXPECT_FALSE(unit->sentry_buildings);
}

TEST_F(SentryModesTest, AUnitThatIsNotOnSentryHasNoMode) {
    unit->SetSentry(true);
    SentryFire_SetMode(unit.Get(), SENTRY_MODE_BUILDINGS, false);

    unit->SetSentry(false);
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_UNITS);
    EXPECT_FALSE(SentryFire_IsBuildingsOnly(unit.Get()));
    EXPECT_EQ(SentryFire_GetMode(nullptr), SENTRY_MODE_UNITS);
}

TEST_F(SentryModesTest, AModePutsTheUnitOnSentry) {
    SentryFire_SetMode(unit.Get(), SENTRY_MODE_BOTH, false);
    EXPECT_EQ(unit->GetOrder(), ORDER_SENTRY);
    EXPECT_TRUE(unit->sentry_buildings);
}

TEST_F(SentryModesTest, SaveAndLoad) {
    const auto both = AddUnit(TANK, PLAYER_TEAM_RED, 2);

    unit->SetSentry(true);
    both->SetSentry(true);
    SentryFire_SetMode(unit.Get(), SENTRY_MODE_BUILDINGS, false);
    SentryFire_SetMode(both.Get(), SENTRY_MODE_BOTH, false);

    const std::string state = SentryFire_SaveState();

    SentryFire_Clear();
    unit->sentry_buildings = false;
    both->sentry_buildings = false;

    EXPECT_TRUE(SentryFire_LoadState(state));
    EXPECT_EQ(SentryFire_GetMode(unit.Get()), SENTRY_MODE_BUILDINGS);
    EXPECT_EQ(SentryFire_GetMode(both.Get()), SENTRY_MODE_BOTH);
}

/* a unit on Auto that was put on sentry drove off again */
TEST_F(SentryModesTest, SentryEndsEveryAutoMode) {
    unit->auto_survey = true;
    unit->auto_bulldozer = true;
    unit->auto_repair = true;
    unit->auto_upgrade = true;
    unit->auto_supply = true;
    unit->auto_scout = true;

    UnitsManager_StopAutoModes(unit.Get());

    EXPECT_FALSE(unit->auto_survey);
    EXPECT_FALSE(unit->auto_bulldozer);
    EXPECT_FALSE(unit->auto_repair);
    EXPECT_FALSE(unit->auto_upgrade);
    EXPECT_FALSE(unit->auto_supply);
    EXPECT_FALSE(unit->auto_scout);
}

TEST_F(SentryModesTest, SentryEndsFollowing) {
    LoadGameData();

    unit->follow_target_id = 7;
    unit->follow_dx = 1;

    UnitsManager_StopAutoModes(unit.Get());

    EXPECT_EQ(unit->follow_target_id, Follow_NoTarget);
    EXPECT_EQ(unit->follow_dx, 0);
}

}  // namespace
