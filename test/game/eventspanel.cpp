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


#include "eventspanel.hpp"

#include "gametest.hpp"
#include "turnevents.hpp"
#include "units_manager.hpp"

namespace {

class EventsPanelTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        TurnEvents_Clear();
        own = AddUnit(AIRTRANS, PLAYER_TEAM_RED, 1, 5, 6);
        enemy = AddUnit(SCOUT, PLAYER_TEAM_GREEN, 2, 8, 9);
    }

    void TearDown() override {
        TurnEvents_Clear();
        GameTest::TearDown();
    }

    static int32_t Count(TurnEventKind kind, int32_t team = PLAYER_TEAM_RED) { return TurnEvents_Count(team, kind); }

    SmartPointer<UnitInfo> own;
    SmartPointer<UnitInfo> enemy;
};

TEST_F(EventsPanelTest, AHiddenAttackerIsNotGivenAway) {
    EventsPanel_RecordHit(own.Get(), enemy.Get(), false);

    EXPECT_EQ(Count(TURN_EVENT_ATTACKED), 1);
    EXPECT_EQ(Count(TURN_EVENT_ATTACKER), 0);
    EXPECT_EQ(Count(TURN_EVENT_LOST), 0);

    enemy->visible_to_team[PLAYER_TEAM_RED] = 1;
    EventsPanel_RecordHit(own.Get(), enemy.Get(), false);

    ASSERT_EQ(TurnEvents_Get(PLAYER_TEAM_RED).size(), 2u);
    const TurnEvent& attacker = TurnEvents_Get(PLAYER_TEAM_RED)[0];
    const TurnEvent& attacked = TurnEvents_Get(PLAYER_TEAM_RED)[1];

    EXPECT_EQ(attacker.kind, TURN_EVENT_ATTACKER);
    EXPECT_EQ(attacker.unit_type, SCOUT);
    EXPECT_EQ(attacker.owner, PLAYER_TEAM_GREEN);
    EXPECT_EQ(attacker.grid_x, 8);
    EXPECT_EQ(attacker.grid_y, 9);
    EXPECT_EQ(attacked.kind, TURN_EVENT_ATTACKED);
    EXPECT_EQ(attacked.count, 2);
    EXPECT_EQ(attacked.grid_x, 5);
    EXPECT_EQ(attacked.grid_y, 6);
}

TEST_F(EventsPanelTest, TheUnitsInsideAreLostWithTheirTransport) {
    const auto inside = AddUnit(ENGINEER, PLAYER_TEAM_RED, 3, 1, 1);
    const auto outside = AddUnit(ENGINEER, PLAYER_TEAM_RED, 4, 1, 1);

    inside->SetOrder(ORDER_IDLE);
    inside->SetParent(own.Get());

    EventsPanel_RecordHit(own.Get(), enemy.Get(), true);

    ASSERT_EQ(Count(TURN_EVENT_LOST), 2);
    EXPECT_EQ(Count(TURN_EVENT_ATTACKED), 1);

    for (const TurnEvent& event : TurnEvents_Get(PLAYER_TEAM_RED)) {
        EXPECT_NE(event.unit_id, 4);
        EXPECT_EQ(event.grid_x, 5);
        EXPECT_EQ(event.grid_y, 6);
    }

    inside->SetParent(nullptr);
}

TEST_F(EventsPanelTest, AnEnemyThatWasSeenAndDestroyed) {
    const auto inside = AddUnit(ENGINEER, PLAYER_TEAM_GREEN, 3, 1, 1);

    inside->SetOrder(ORDER_IDLE);
    inside->SetParent(enemy.Get());

    /* a hidden one is not given away */
    EventsPanel_RecordHit(enemy.Get(), own.Get(), true);
    EXPECT_TRUE(TurnEvents_Get(PLAYER_TEAM_RED).empty());

    /* a hit is no event, and what the unit carried is not given away */
    enemy->visible_to_team[PLAYER_TEAM_RED] = 1;
    EventsPanel_RecordHit(enemy.Get(), own.Get(), false);
    EXPECT_TRUE(TurnEvents_Get(PLAYER_TEAM_RED).empty());
    EventsPanel_RecordHit(enemy.Get(), own.Get(), true);
    ASSERT_EQ(TurnEvents_Get(PLAYER_TEAM_RED).size(), 1u);

    const TurnEvent& event = TurnEvents_Get(PLAYER_TEAM_RED)[0];

    EXPECT_EQ(event.kind, TURN_EVENT_DESTROYED);
    EXPECT_EQ(event.unit_type, SCOUT);
    EXPECT_EQ(event.owner, PLAYER_TEAM_GREEN);
    EXPECT_EQ(event.grid_x, 8);
    EXPECT_EQ(event.grid_y, 9);
    EXPECT_TRUE(TurnEvents_Get(PLAYER_TEAM_GREEN).empty());

    inside->SetParent(nullptr);
}

TEST_F(EventsPanelTest, BothPlayersOfAHotSeatGameSeeTheLoss) {
    UnitsManager_TeamInfo[PLAYER_TEAM_GREEN].team_type = TEAM_TYPE_PLAYER;
    enemy->visible_to_team[PLAYER_TEAM_RED] = 1;
    EventsPanel_RecordHit(enemy.Get(), own.Get(), true);

    EXPECT_EQ(Count(TURN_EVENT_DESTROYED), 1);
    EXPECT_EQ(Count(TURN_EVENT_LOST), 0);
    EXPECT_EQ(Count(TURN_EVENT_LOST, PLAYER_TEAM_GREEN), 1);
    EXPECT_EQ(Count(TURN_EVENT_DESTROYED, PLAYER_TEAM_GREEN), 0);
}

TEST_F(EventsPanelTest, OnlyHumanPlayersHaveEvents) {
    own->visible_to_team[PLAYER_TEAM_GREEN] = 1;
    EventsPanel_RecordHit(enemy.Get(), own.Get(), true);
    EventsPanel_RecordSpotted(own.Get(), PLAYER_TEAM_GREEN);
    EventsPanel_RecordLost(enemy.Get());
    EventsPanel_RecordDisabled(enemy.Get());
    EventsPanel_RecordHit(own.Get(), own.Get(), true);
    EventsPanel_RecordSpotted(own.Get(), PLAYER_TEAM_RED);

    EXPECT_TRUE(TurnEvents_Get(PLAYER_TEAM_GREEN).empty());
    EXPECT_TRUE(TurnEvents_Get(PLAYER_TEAM_RED).empty());
}

TEST_F(EventsPanelTest, SpottedLostAndDisabledUnits) {
    EventsPanel_RecordSpotted(enemy.Get(), PLAYER_TEAM_RED);
    EXPECT_EQ(Count(TURN_EVENT_SPOTTED), 1);

    EventsPanel_RecordDisabled(own.Get());
    EventsPanel_RecordLost(own.Get());
    EXPECT_EQ(Count(TURN_EVENT_ATTACKED), 1);
    EXPECT_EQ(Count(TURN_EVENT_LOST), 1);
}

class EventsPanelSightTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        TurnEvents_Clear();
        /* a second human player, who does not sit at the screen: no sound and no notice */
        UnitsManager_TeamInfo[PLAYER_TEAM_BLUE].team_type = TEAM_TYPE_PLAYER;
    }

    void TearDown() override {
        TurnEvents_Clear();
        RealUnitsTest::TearDown();
    }
};

TEST_F(EventsPanelSightTest, UnitsThatComeIntoSightAreSpottedOnce) {
    const auto scout = AddReal(SCOUT, PLAYER_TEAM_GREEN, 1, 5, 6);
    const auto radar = AddReal(RADAR, PLAYER_TEAM_GREEN, 2, 9, 9);

    scout->SpotByTeam(PLAYER_TEAM_BLUE);
    /* it is in sight already */
    scout->SpotByTeam(PLAYER_TEAM_BLUE);
    /* a building is no event, as it gets no notice */
    radar->SpotByTeam(PLAYER_TEAM_BLUE);

    ASSERT_EQ(TurnEvents_Get(PLAYER_TEAM_BLUE).size(), 1u);

    const TurnEvent& event = TurnEvents_Get(PLAYER_TEAM_BLUE)[0];

    EXPECT_EQ(event.kind, TURN_EVENT_SPOTTED);
    EXPECT_EQ(event.unit_type, SCOUT);
    EXPECT_EQ(event.owner, PLAYER_TEAM_GREEN);
    EXPECT_EQ(event.count, 1);
    EXPECT_EQ(event.grid_x, 5);
}

TEST_F(EventsPanelTest, EveryKindHasAName) {
    LoadGameData();

    for (int32_t kind = 0; kind < TURN_EVENT_KIND_COUNT; ++kind) {
        EXPECT_STRNE(EventsPanel_GetKindName(kind), "");
    }
}

}  // namespace
