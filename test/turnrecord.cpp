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

#include "turnrecord.hpp"

#include <gtest/gtest.h>

static TurnRecordUnit TurnRecordTest_GetUnit(int32_t type, int32_t team, int32_t x, int32_t y) {
    TurnRecordUnit result;

    result.values[TURNRECORD_TYPE] = type;
    result.values[TURNRECORD_TEAM] = team;
    result.values[TURNRECORD_X] = x;
    result.values[TURNRECORD_Y] = y;

    return result;
}

TEST(TurnRecord, ATurnWithoutChangesIsShort) {
    TurnRecordState state;

    state.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    state.teams = {{1, 5}, {2, 0}};

    EXPECT_EQ(TurnRecord_GetLine("t", 12, state, state, {}, {}), "{\"t\":12}\n");
}

TEST(TurnRecord, AnEmptyStateBeforeGivesEverything) {
    TurnRecordState state;

    state.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    state.teams = {{}, {2, 0, 30}};

    EXPECT_EQ(TurnRecord_GetLine("start", 1, TurnRecordState(), state, {}, {}),
              "{\"start\":1,\"new\":[[7,\"t\",3,\"o\",1,\"x\",10,\"y\",20]],\"team\":[[1,0,2,2,30]]}\n");
}

TEST(TurnRecord, OnlyChangesAreWritten) {
    TurnRecordState before;
    TurnRecordState after;

    before.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    before.units[8] = TurnRecordTest_GetUnit(4, 1, 11, 20);
    before.teams = {{1, 5}};
    after.units[7] = TurnRecordTest_GetUnit(3, 1, 12, 20);
    after.teams = {{1, 9}};

    EXPECT_EQ(TurnRecord_GetLine("t", 2, before, after, {}, {{0, 3, 1, 14}}),
              "{\"t\":2,\"mv\":[7,12,20],\"gone\":[8],\"team\":[[0,1,9]],\"up\":[[0,3,1,14]]}\n");
}

TEST(TurnRecord, TurnsLeftAreWrittenWhenAJobOrItsSpeedChanges) {
    TurnRecordState before;
    TurnRecordState after;

    before.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    after = before;
    after.units[7].values[TURNRECORD_BUILD] = 40;
    after.units[7].values[TURNRECORD_RATE] = 1;
    after.units[7].queue = {40};
    after.units[7].turns_left = 6;

    EXPECT_EQ(TurnRecord_GetLine("t", 2, before, after, {}, {}),
              "{\"t\":2,\"chg\":[[7,\"b\",40,\"r\",1,\"n\",6]]}\n");

    before = after;
    after.units[7].turns_left = 5;

    EXPECT_EQ(TurnRecord_GetLine("t", 3, before, after, {}, {}), "{\"t\":3}\n");

    after.units[7].values[TURNRECORD_RATE] = 4;
    after.units[7].turns_left = 2;

    EXPECT_EQ(TurnRecord_GetLine("t", 3, before, after, {}, {}), "{\"t\":3,\"chg\":[[7,\"r\",4,\"n\",2]]}\n");
}

TEST(TurnRecord, AQueueIsWrittenWhenItChangesButNotWhenItMovesUp) {
    TurnRecordState before;
    TurnRecordState after;

    before.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    before.units[7].values[TURNRECORD_BUILD] = 40;
    before.units[7].queue = {40, 41, 42};
    after = before;
    after.units[7].values[TURNRECORD_BUILD] = 41;
    after.units[7].queue = {41, 42};

    EXPECT_EQ(TurnRecord_GetLine("t", 2, before, after, {}, {}),
              "{\"t\":2,\"chg\":[[7,\"b\",41,\"n\",0]]}\n");

    after.units[7].queue = {41, 50};

    EXPECT_EQ(TurnRecord_GetLine("t", 2, before, after, {}, {}),
              "{\"t\":2,\"chg\":[[7,\"b\",41,\"n\",0,\"q\",[41,50]]]}\n");
}

TEST(TurnRecord, HitsOfAPairAreOneRow) {
    std::vector<TurnRecordHit> hits;

    /* the first shot counts for whether the attacker was seen */
    TurnRecord_AddHit(hits, {7, 3, 1, 9, 5, 2, 4, false, false});
    TurnRecord_AddHit(hits, {8, 3, 1, 9, 5, 2, 6, false, true});
    TurnRecord_AddHit(hits, {7, 3, 1, 9, 5, 2, 2, true, true});

    ASSERT_EQ(hits.size(), 2u);
    EXPECT_EQ(TurnRecord_GetLine("t", 2, TurnRecordState(), TurnRecordState(), hits, {}),
              "{\"t\":2,\"hit\":[[7,3,1,9,5,2,6,1,0],[8,3,1,9,5,2,6,0,1]]}\n");
}

TEST(TurnRecord, ReadsWhatItWrites) {
    TurnRecordState before;
    TurnRecordState after;
    TurnRecordState state;
    TurnRecordLine line;

    before.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    before.units[8] = TurnRecordTest_GetUnit(0, 0, 0, 0);
    before.units[9] = TurnRecordTest_GetUnit(4, 1, 1, 1);
    before.units[9].values[TURNRECORD_BUILD] = 11;
    before.units[9].values[TURNRECORD_RATE] = 2;
    before.units[9].turns_left = 6;
    before.units[9].queue = {11, 12, 13};
    before.teams = {{}, {2, 0, 30}};

    ASSERT_TRUE(TurnRecord_ReadLine(TurnRecord_GetLine("start", 4, TurnRecordState(), before, {}, {}), state, line));
    EXPECT_EQ(line.kind, "start");
    EXPECT_EQ(line.turn, 4);
    EXPECT_FALSE(line.is_over);

    after = before;
    after.units.erase(8);
    after.units[7].values[TURNRECORD_X] = 12;
    after.units[7].values[TURNRECORD_HITS] = 5;
    after.units[9].values[TURNRECORD_BUILD] = 12;
    after.units[9].turns_left = 4;
    after.units[9].queue = {12, 13};
    after.units[10] = TurnRecordTest_GetUnit(5, 1, 3, 4);
    after.teams[1][1] = 9;

    const TurnRecordResult result{true, {2, 1}};
    const TurnRecordHit hit{7, 3, 1, 8, 0, 0, 14, true};

    ASSERT_TRUE(TurnRecord_ReadLine(TurnRecord_GetLine("end", 5, before, after, {hit}, {}, &result), state, line));

    ASSERT_EQ(state.units.size(), 3u);

    for (const auto& [id, unit] : after.units) {
        ASSERT_TRUE(state.units.contains(id));
        EXPECT_EQ(state.units[id].values, unit.values);
        EXPECT_EQ(state.units[id].queue, unit.queue);
    }

    EXPECT_EQ(state.units[9].turns_left, 4);
    EXPECT_EQ(state.teams[1], after.teams[1]);
    ASSERT_EQ(line.hits.size(), 1u);
    EXPECT_EQ(line.hits[0].target, 8u);
    EXPECT_TRUE(line.hits[0].destroyed);
    EXPECT_TRUE(line.is_over);
    EXPECT_TRUE(line.result.won);
    EXPECT_EQ(line.result.places, result.places);
}

TEST(TurnRecord, KeepsWhatTheTeamsSaw) {
    TurnRecordState before;
    TurnRecordState after;
    TurnRecordState state;
    TurnRecordLine line;

    before.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);
    before.units[7].values[TURNRECORD_SCAN] = 9;
    after = before;
    after.units[7].values[TURNRECORD_SCAN] = 10;
    after.units[7].values[TURNRECORD_SEEN] = 0x05;

    const TurnRecordTrace trace{{{2, 7, 9, 18}}, {"", "CB", ""}};
    const std::string text = TurnRecord_GetLine("t", 2, before, after, {}, {}, nullptr, &trace);

    EXPECT_EQ(text, "{\"t\":2,\"chg\":[[7,\"c\",10,\"s\",5]],\"saw\":[[2,7,9,18]],\"pass\":[[1,\"CB\"]]}\n");

    state = before;

    ASSERT_TRUE(TurnRecord_ReadLine(text, state, line));
    EXPECT_EQ(state.units[7].values, after.units[7].values);
    ASSERT_EQ(line.trace.sightings.size(), 1u);
    EXPECT_EQ(line.trace.sightings[0].team, 2);
    EXPECT_EQ(line.trace.sightings[0].unit, 7u);
    EXPECT_EQ(line.trace.sightings[0].x, 9);
    EXPECT_EQ(line.trace.sightings[0].y, 18);
    ASSERT_EQ(line.trace.passed.size(), 2u);
    EXPECT_EQ(line.trace.passed[1], "CB");

    /* a turn in which nobody lost anything out of sight */
    const TurnRecordTrace nothing{{}, {"", ""}};

    EXPECT_EQ(TurnRecord_GetLine("t", 3, after, after, {}, {}, nullptr, &nothing), "{\"t\":3}\n");
}

TEST(TurnRecord, KeepsTheOrderOfThings) {
    TurnRecordTrace trace;
    TurnRecordState state;
    TurnRecordLine line;

    trace.surveyed = {"", "", "CB"};
    trace.acts.push_back({TURNRECORD_ACT_MOVE, 5, {7, 24, 10, 20}, "aab"});
    trace.acts.push_back({TURNRECORD_ACT_HIT, 31, {7, 9, 12, 0}, ""});
    trace.acts.push_back({TURNRECORD_ACT_MOVE, 40, {8, 0, 3, 4}, ""});
    trace.save = 0;

    const std::string text = TurnRecord_GetLine("t", 10, {}, {}, {}, {}, nullptr, &trace);

    EXPECT_NE(text.find("\"svy\":[[2,\"CB\"]]"), std::string::npos);
    EXPECT_NE(text.find("\"act\":[[\"m\",5,7,24,10,20,\"aab\"],[\"f\",31,7,9,12,0],[\"m\",40,8,0,3,4,\"\"]]"),
              std::string::npos);
    EXPECT_NE(text.find("\"save\":0"), std::string::npos);

    ASSERT_TRUE(TurnRecord_ReadLine(text, state, line));
    ASSERT_EQ(line.trace.surveyed.size(), 3u);
    EXPECT_EQ(line.trace.surveyed[2], "CB");
    ASSERT_EQ(line.trace.acts.size(), 3u);
    EXPECT_EQ(line.trace.acts[0].kind, TURNRECORD_ACT_MOVE);
    EXPECT_EQ(line.trace.acts[0].way, "aab");
    EXPECT_EQ(line.trace.acts[1].tick, 31);
    EXPECT_EQ(line.trace.acts[1].values, std::vector<int32_t>({7, 9, 12, 0}));
    EXPECT_EQ(line.trace.acts[2].way, "");
    EXPECT_EQ(line.trace.save, 0);

    /* a turn without a save */
    trace.save = -1;
    ASSERT_TRUE(TurnRecord_ReadLine(TurnRecord_GetLine("t", 11, {}, {}, {}, {}, nullptr, &trace), state, line));
    EXPECT_EQ(line.trace.save, -1);

    EXPECT_FALSE(TurnRecord_ReadLine("{\"act\":1}", state, line));
    ASSERT_TRUE(TurnRecord_ReadLine("{\"t\":1,\"act\":[1,[],[\"mm\",1],[\"m\",\"x\"]],"
                                    "\"svy\":[3],\"save\":\"a\"}",
                                    state, line));
    EXPECT_TRUE(line.trace.acts.empty());
    EXPECT_TRUE(line.trace.surveyed.empty());
    EXPECT_EQ(line.trace.save, -1);
}

TEST(TurnRecord, StepsGoClockwiseFromNorth) {
    const int32_t steps[8][2] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

    for (int32_t i = 0; i < 8; ++i) {
        EXPECT_EQ(TurnRecord_GetStep(steps[i][0], steps[i][1]), 'a' + i);
    }

    EXPECT_EQ(TurnRecord_GetStep(0, 0), 0);
    EXPECT_EQ(TurnRecord_GetStep(2, 0), 0);
    EXPECT_EQ(TurnRecord_GetStep(0, -2), 0);
}

TEST(TurnRecord, AmountsOfAMapAsText) {
    std::vector<uint8_t> cells(200, 0);

    EXPECT_EQ(TurnRecord_GetAmounts(cells), "");

    cells[0] = 16;
    cells[3] = 31;
    cells[100] = 1;

    /* nothing before 16, two empty cells before 31, 96 before 1; the rest of the map is not written */
    EXPECT_EQ(TurnRecord_GetAmounts(cells), "AQCfgDB");
}

TEST(TurnRecord, CellsOfAMapAsText) {
    std::vector<bool> cells(2000, false);

    EXPECT_EQ(TurnRecord_GetRuns(cells), "");
    EXPECT_EQ(TurnRecord_ReadRuns("", cells.size()), cells);

    cells[2] = true;

    EXPECT_EQ(TurnRecord_GetRuns(cells), "CB");
    EXPECT_EQ(TurnRecord_ReadRuns("CB", cells.size()), cells);

    /* numbers of one, two and three letters, a mark on the first and on the last cell */
    cells[0] = true;
    cells[100] = true;

    for (size_t i = 1500; i < cells.size(); ++i) {
        cells[i] = true;
    }

    EXPECT_EQ(TurnRecord_ReadRuns(TurnRecord_GetRuns(cells), cells.size()), cells);

    /* damaged texts do no harm */
    EXPECT_EQ(TurnRecord_ReadRuns("A////////////", 5), std::vector<bool>(5, false));
    EXPECT_EQ(TurnRecord_ReadRuns("Af//B", 5), std::vector<bool>({true, true, true, true, true}));
    EXPECT_EQ(TurnRecord_ReadRuns("AB\"B", 3), std::vector<bool>({true, false, false}));
}

TEST(TurnRecord, DamagedLinesAreNoLines) {
    TurnRecordState state;
    TurnRecordLine line;

    state.units[7] = TurnRecordTest_GetUnit(3, 1, 10, 20);

    EXPECT_FALSE(TurnRecord_ReadLine("", state, line));
    EXPECT_FALSE(TurnRecord_ReadLine("{\"maxrec\":1}", state, line));
    EXPECT_FALSE(TurnRecord_ReadLine("{\"load\":5,\"new\":[[1,", state, line));
    EXPECT_EQ(state.units.size(), 1u);

    /* wrong contents are skipped */
    EXPECT_TRUE(TurnRecord_ReadLine("{\"t\":5,\"mv\":[\"a\"],\"team\":[[-1,2,3],[5000000,1,1],7],\"chg\":[[7,1,2]],"
                                    "\"hit\":[[1,2]],\"gone\":7,\"over\":3,"
                                    "\"saw\":[[1,2],4],\"pass\":[[1],[-1,\"A\"],[1,2]]}",
                                    state, line));
    EXPECT_EQ(state.units.size(), 1u);
    EXPECT_TRUE(state.teams.empty());
    EXPECT_FALSE(line.is_over);
    EXPECT_TRUE(line.trace.sightings.empty());
    EXPECT_TRUE(line.trace.passed.empty());
}
