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


#include "turnevents.hpp"

#include <gtest/gtest.h>

namespace {

class TurnEventsTest : public ::testing::Test {
protected:
    void SetUp() override { TurnEvents_Clear(); }
    void TearDown() override { TurnEvents_Clear(); }

    static TurnEvent Make(TurnEventKind kind, int32_t unit_id, int32_t grid_x = 10, int32_t grid_y = 12) {
        TurnEvent event;

        event.kind = kind;
        event.unit_type = SCOUT;
        event.unit_id = unit_id;
        event.number = 3;
        event.owner = 1;
        event.grid_x = grid_x;
        event.grid_y = grid_y;

        return event;
    }
};

TEST_F(TurnEventsTest, TheListRunsFromOneEndOfTurnToTheNext) {
    TurnEvents_StartTurn(0, 7);
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 1));
    TurnEvents_EndTurn(0);

    EXPECT_TRUE(TurnEvents_Get(0).empty());
    EXPECT_EQ(TurnEvents_GetTurn(0), 0);
    EXPECT_TRUE(TurnEvents_GetLines(0, TURN_EVENT_MASK_ALL).empty());

    /* the turns of the others, then the own one: the line of the turn is between them, the newest on top */
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 2));
    TurnEvents_Add(0, Make(TURN_EVENT_LOST, 2));
    TurnEvents_StartTurn(0, 8);
    EXPECT_EQ(TurnEvents_GetLines(0, TURN_EVENT_MASK_ALL), (std::vector<int32_t>{TURNEVENTS_TURN_LINE, 1, 0}));

    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 3));
    EXPECT_EQ(TurnEvents_GetTurn(0), 8);
    EXPECT_EQ(TurnEvents_GetLines(0, TURN_EVENT_MASK_ALL), (std::vector<int32_t>{2, TURNEVENTS_TURN_LINE, 1, 0}));

    /* the second end of the same turn keeps what came after the first */
    TurnEvents_EndTurn(0);
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 4));
    TurnEvents_EndTurn(0);
    EXPECT_EQ(TurnEvents_Get(0).size(), 1u);
}

TEST_F(TurnEventsTest, ATurnThatWasNotEndedGoesWithTheNext) {
    TurnEvents_StartTurn(0, 7);
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 1));
    TurnEvents_StartTurn(0, 8);

    EXPECT_TRUE(TurnEvents_Get(0).empty());
    EXPECT_EQ(TurnEvents_GetTurn(0), 8);
}

TEST_F(TurnEventsTest, TheChecksHideKindsAndNotTheLineOfTheTurn) {
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 1));
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKER, 2));
    TurnEvents_StartTurn(0, 8);
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 3));

    EXPECT_EQ(TurnEvents_GetLines(0, 1 << TURN_EVENT_ATTACKED), (std::vector<int32_t>{TURNEVENTS_TURN_LINE, 0}));
    EXPECT_EQ(TurnEvents_GetLines(0, 0), (std::vector<int32_t>{TURNEVENTS_TURN_LINE}));
    EXPECT_EQ(TurnEvents_Count(0, TURN_EVENT_ATTACKED), 1);
    EXPECT_EQ(TurnEvents_Count(0, TURN_EVENT_LOST), 0);
}

TEST_F(TurnEventsTest, AUnitHasOneLinePerKindOnEachSideOfTheStartOfTheTurn) {
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 1, 4, 5));
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 2));
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 1, 6, 7));

    ASSERT_EQ(TurnEvents_Get(0).size(), 2u);
    EXPECT_EQ(TurnEvents_Get(0)[1].unit_id, 1);
    EXPECT_EQ(TurnEvents_Get(0)[1].count, 2);
    EXPECT_EQ(TurnEvents_Get(0)[1].grid_x, 6);
    EXPECT_EQ(TurnEvents_Get(0)[1].grid_y, 7);

    TurnEvents_StartTurn(0, 8);
    TurnEvents_Add(0, Make(TURN_EVENT_ATTACKED, 1));
    ASSERT_EQ(TurnEvents_Get(0).size(), 3u);
    EXPECT_EQ(TurnEvents_Get(0)[2].count, 1);
}

TEST_F(TurnEventsTest, EachTeamHasItsOwnList) {
    TurnEvents_Add(0, Make(TURN_EVENT_LOST, 1));
    TurnEvents_Add(3, Make(TURN_EVENT_LOST, 2));
    TurnEvents_StartTurn(3, 5);
    TurnEvents_EndTurn(3);

    EXPECT_EQ(TurnEvents_Get(0).size(), 1u);
    EXPECT_TRUE(TurnEvents_Get(3).empty());

    TurnEvents_Add(TURNEVENTS_TEAM_COUNT, Make(TURN_EVENT_LOST, 1));
    TurnEvents_StartTurn(-1, 5);
    EXPECT_TRUE(TurnEvents_Get(TURNEVENTS_TEAM_COUNT).empty());
    EXPECT_EQ(TurnEvents_GetTurn(-1), 0);
}

TEST_F(TurnEventsTest, TheOldestGoWhenThereAreTooMany) {
    for (int32_t id = 0; id < static_cast<int32_t>(TURNEVENTS_MAX_COUNT) + 2; ++id) {
        TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, id));
    }

    ASSERT_EQ(TurnEvents_Get(0).size(), TURNEVENTS_MAX_COUNT);
    EXPECT_EQ(TurnEvents_Get(0).front().unit_id, 2);
}

TEST_F(TurnEventsTest, ASaveBringsEverythingBack) {
    TurnEvent named = Make(TURN_EVENT_ATTACKED, 1);

    named.name = "Глаз \"1\"";
    TurnEvents_Add(0, named);
    TurnEvents_Add(0, named);
    TurnEvents_StartTurn(0, 8);
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 3));
    TurnEvents_Add(0, Make(TURN_EVENT_DESTROYED, 4));
    TurnEvents_Add(4, Make(TURN_EVENT_LOST, 5));

    const std::string text = TurnEvents_SaveState();
    const auto events = TurnEvents_Get(0);
    const auto lines = TurnEvents_GetLines(0, TURN_EVENT_MASK_ALL);

    TurnEvents_Clear();
    EXPECT_TRUE(TurnEvents_Get(0).empty());
    TurnEvents_LoadState(text);

    EXPECT_EQ(TurnEvents_Get(0), events);
    EXPECT_EQ(TurnEvents_GetLines(0, TURN_EVENT_MASK_ALL), lines);
    EXPECT_EQ(TurnEvents_GetTurn(0), 8);
    EXPECT_EQ(TurnEvents_Get(4).size(), 1u);
    EXPECT_EQ(TurnEvents_SaveState(), text);
}

TEST_F(TurnEventsTest, DamagedEntriesAreLeftOut) {
    TurnEvents_Add(0, Make(TURN_EVENT_LOST, 1));
    TurnEvents_LoadState("not json");
    EXPECT_TRUE(TurnEvents_Get(0).empty());

    TurnEvents_LoadState("{\"team\":0}");
    TurnEvents_LoadState("[1,{\"team\":99,\"turn\":1,\"events\":[]},{\"team\":1,\"turn\":-1,\"events\":[]}]");

    /* the first event is right, then a kind, a type and an owner that do not exist, a count of 0, a text, no name */
    TurnEvents_LoadState(
        "[{\"team\":0,\"turn\":4,\"events\":[[0,5,1,1,1,2,3,1,1,\"\"],[9,5,1,1,1,2,3,1,1,\"\"],"
        "[0,99999,1,1,1,2,3,1,1,\"\"],[0,5,1,1,12,2,3,1,1,\"\"],[0,5,1,1,1,2,3,0,1,\"\"],"
        "[0,5,\"1\",1,1,2,3,1,1,\"\"],[0,5,1,1,1,2,3,1,1]]}]");

    ASSERT_EQ(TurnEvents_Get(0).size(), 1u);
    EXPECT_EQ(TurnEvents_Get(0)[0].grid_y, 3);
    EXPECT_EQ(TurnEvents_GetTurn(0), 4);
}

TEST_F(TurnEventsTest, NoEventsWhileAGameIsLoaded) {
    TurnEvents_StartTurn(0, 7);
    TurnEvents_Add(0, Make(TURN_EVENT_LOST, 1));

    const std::string text = TurnEvents_SaveState();

    TurnEvents_BeginLoad();
    EXPECT_TRUE(TurnEvents_Get(0).empty());
    EXPECT_EQ(TurnEvents_GetTurn(0), 0);

    TurnEvents_LoadState(text);
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 2));
    EXPECT_EQ(TurnEvents_SaveState(), text);

    TurnEvents_EndLoad();
    TurnEvents_Add(0, Make(TURN_EVENT_SPOTTED, 2));
    EXPECT_EQ(TurnEvents_Get(0).size(), 2u);

    /* a load that failed, then a new game */
    TurnEvents_BeginLoad();
    TurnEvents_StartTurn(0, 1);
    TurnEvents_Add(0, Make(TURN_EVENT_LOST, 3));
    EXPECT_EQ(TurnEvents_Get(0).size(), 1u);
}

}  // namespace
