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

#include "gamereplay.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>

/* unit types of these tests */
static constexpr int32_t TYPE_TANK{1};
static constexpr int32_t TYPE_ROCKET{2};
static constexpr int32_t TYPE_MINE{3};
static constexpr int32_t TYPE_ROAD{4};

class GameReplayTest : public ::testing::Test {
protected:
    std::filesystem::path m_path;
    std::string m_text;
    TurnRecordState m_state;

    void SetUp() override {
        m_path = std::filesystem::temp_directory_path() /
                 ("max_gamereplay_" +
                  std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + ".maxrec");
        m_text = GetHeader(0);
    }

    void TearDown() override { std::filesystem::remove(m_path); }

    static std::string GetHeader(int32_t network) {
        return "{\"maxrec\":1,\"game\":\"0.8.0\",\"map\":\"Snowcrab\",\"size\":[20,10],\"player\":0,\"network\":" +
               std::to_string(network) +
               ",\"teams\":[{\"team\":0,\"kind\":\"human\",\"name\":\"Ann\"},{\"team\":2,\"kind\":\"computer\"}]}\n";
    }

    static GameReplayType GetType(int32_t type) {
        return {type == TYPE_ROAD   ? GAME_RECORD_UNIT_KIND_NONE
                : type == TYPE_MINE ? GAME_RECORD_UNIT_KIND_BUILDING
                                    : GAME_RECORD_UNIT_KIND_UNIT,
                type == TYPE_MINE, type == TYPE_ROCKET};
    }

    void AddUnit(uint32_t id, int32_t type, int32_t team, int32_t x, int32_t y, int32_t scan = 0, int32_t seen = 0) {
        TurnRecordUnit& unit = m_state.units[id];

        unit.values[TURNRECORD_TYPE] = type;
        unit.values[TURNRECORD_TEAM] = team;
        unit.values[TURNRECORD_X] = x;
        unit.values[TURNRECORD_Y] = y;
        unit.values[TURNRECORD_SCAN] = scan;
        unit.values[TURNRECORD_SEEN] = seen;
    }

    void Start(int32_t turn, const char* kind = "start") {
        m_text += TurnRecord_GetLine(kind, turn, TurnRecordState(), m_state, {}, {});
    }

    void EndTurn(int32_t turn, const TurnRecordState& before, const std::vector<TurnRecordHit>& hits = {},
                 const TurnRecordResult* result = nullptr, const TurnRecordTrace* trace = nullptr) {
        m_text += TurnRecord_GetLine(result ? "end" : "t", turn, before, m_state, hits, {}, result, trace);
    }

    /* the unit \p id is destroyed by \p attacker_team */
    TurnRecordHit Destroy(uint32_t id, int32_t attacker_team, bool was_seen = true) {
        const TurnRecordUnit unit = m_state.units[id];

        m_state.units.erase(id);

        return {99, TYPE_TANK, attacker_team, id, unit.values[TURNRECORD_TYPE], unit.values[TURNRECORD_TEAM],
                10, true, was_seen};
    }

    GameReplay Read() {
        std::ofstream(m_path, std::ios::binary) << m_text;

        GameReplay result;

        EXPECT_TRUE(GameReplay_Read(m_path, GetType, result));

        return result;
    }

    static std::vector<WarDiaryEvent> Select(const std::vector<WarDiaryEvent>& diary, WarDiaryKind kind) {
        std::vector<WarDiaryEvent> result;

        std::copy_if(diary.begin(), diary.end(), std::back_inserter(result),
                     [kind](const WarDiaryEvent& event) { return event.kind == kind; });

        return result;
    }
};

TEST_F(GameReplayTest, HasEveryTurnOnceAndNoneThatWasGivenUp) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(2, TYPE_ROAD, 0, 4, 3);
    AddUnit(3, TYPE_MINE, 2, 9, 3);
    Start(1);

    const TurnRecordState start = m_state;

    m_state.units[1].values[TURNRECORD_X] = 5;
    EndTurn(1, start);

    const TurnRecordState first = m_state;
    const TurnRecordHit hit = Destroy(3, 0);

    EndTurn(2, first, {hit});
    EndTurn(3, m_state);

    /* back to turn 2, now nothing is destroyed */
    m_state = first;
    Start(2, "load");
    m_state.units[1].values[TURNRECORD_X] = 6;
    EndTurn(2, first);

    const GameReplay replay = Read();

    ASSERT_EQ(replay.turns.size(), 2u);
    EXPECT_EQ(replay.turns[0].turn, 1);
    EXPECT_EQ(replay.turns[1].turn, 2);
    /* the road is not shown */
    ASSERT_EQ(replay.turns[1].units.size(), 2u);
    EXPECT_EQ(replay.turns[0].units[0].x, 5);
    EXPECT_EQ(replay.turns[1].units[0].x, 6);
    EXPECT_EQ(replay.turns[1].teams[2].buildings, 1);
    EXPECT_EQ(replay.turns[1].teams[2].lost, 0);

    EXPECT_EQ(GameReplay_Find(replay, 0), 0);
    EXPECT_EQ(GameReplay_Find(replay, 2), 1);
    EXPECT_EQ(GameReplay_Find(replay, 50), 1);
}

TEST_F(GameReplayTest, CountsWhatWasDestroyedUntilTheTurn) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(3, TYPE_TANK, 2, 9, 3);
    AddUnit(4, TYPE_TANK, 2, 8, 3);
    Start(1);

    TurnRecordState before = m_state;
    TurnRecordHit hit = Destroy(3, 0);

    EndTurn(2, before, {hit});
    before = m_state;
    hit = Destroy(4, 0);
    EndTurn(3, before, {hit});

    const GameReplay replay = Read();

    ASSERT_EQ(replay.turns.size(), 3u);
    EXPECT_EQ(replay.turns[1].teams[0].destroyed, 1);
    EXPECT_EQ(replay.turns[2].teams[0].destroyed, 2);
    ASSERT_EQ(replay.turns[1].losses.size(), 1u);
    EXPECT_EQ(replay.turns[1].losses[0].x, 9);

    /* a team that lost everything is out */
    const auto diary = GameReplay_GetDiary(replay, GetType, GAMEREPLAY_ALL);
    const auto out = Select(diary, WAR_DIARY_OUT);

    ASSERT_EQ(out.size(), 1u);
    EXPECT_EQ(out[0].turn, 3);
    EXPECT_EQ(out[0].team, 2);
}

TEST_F(GameReplayTest, ShowsWhatOneTeamSees) {
    AddUnit(1, TYPE_TANK, 0, 3, 3, 2);
    AddUnit(2, TYPE_TANK, 2, 5, 3, 1, 1 << 0);
    AddUnit(3, TYPE_TANK, 2, 15, 3);
    Start(1);

    GameReplay replay = Read();
    const auto sight = GameReplay_GetSight(replay, 0, 0);

    ASSERT_EQ(sight.size(), 200u);
    EXPECT_TRUE(sight[3 * 20 + 5]);
    EXPECT_FALSE(sight[3 * 20 + 6]);
    /* a circle, not a square */
    EXPECT_FALSE(sight[5 * 20 + 5]);
    EXPECT_EQ(std::count(sight.begin(), sight.end(), true), 13);

    const auto& units = replay.turns[0].units;

    EXPECT_TRUE(GameReplay_IsSeen(replay, units[0], 0));
    EXPECT_TRUE(GameReplay_IsSeen(replay, units[1], 0));
    EXPECT_FALSE(GameReplay_IsSeen(replay, units[2], 0));
    EXPECT_TRUE(GameReplay_IsSeen(replay, units[2], GAMEREPLAY_ALL));

    const auto all = GameReplay_GetSight(replay, 0, GAMEREPLAY_ALL);

    EXPECT_EQ(std::count(all.begin(), all.end(), true), 200);

    replay.summary.all_visible = true;
    EXPECT_TRUE(GameReplay_IsSeen(replay, units[2], 0));
}

TEST_F(GameReplayTest, TheDiaryTellsOfFirstThingsOnce) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(3, TYPE_MINE, 2, 9, 3);
    AddUnit(4, TYPE_TANK, 2, 8, 3);
    AddUnit(5, TYPE_MINE, 2, 7, 3);
    Start(1);

    TurnRecordState before = m_state;
    TurnRecordTrace trace;

    trace.acts.push_back({TURNRECORD_ACT_FINISHED, 5, {20, TYPE_ROCKET, 2, 6, 7}, ""});
    trace.acts.push_back({TURNRECORD_ACT_FINISHED, 9, {21, TYPE_ROCKET, 0, 1, 1}, ""});
    trace.acts.push_back({TURNRECORD_ACT_FINISHED, 9, {22, TYPE_TANK, 0, 1, 1}, ""});

    TurnRecordHit hit = Destroy(4, 0);

    EndTurn(2, before, {hit}, nullptr, &trace);
    before = m_state;
    hit = Destroy(3, 0);

    const TurnRecordResult result{true, {1, 0, 2}};

    EndTurn(3, before, {hit}, &result);

    const auto diary = GameReplay_GetDiary(Read(), GetType, GAMEREPLAY_ALL);

    ASSERT_EQ(diary.size(), 5u);
    EXPECT_EQ(diary[0].kind, WAR_DIARY_FIRST_SHOTS);
    EXPECT_EQ(diary[0].team, 0);
    EXPECT_EQ(diary[0].other_team, 2);
    EXPECT_EQ(diary[1].kind, WAR_DIARY_FIRST_LOSS);
    EXPECT_EQ(diary[1].type, TYPE_TANK);
    EXPECT_EQ(diary[1].x, 8);
    EXPECT_EQ(diary[2].kind, WAR_DIARY_FIRST_TYPE);
    EXPECT_EQ(diary[2].team, 2);
    EXPECT_EQ(diary[2].y, 7);
    EXPECT_EQ(diary[3].kind, WAR_DIARY_MINE_LOST);
    EXPECT_EQ(diary[3].turn, 3);
    EXPECT_EQ(diary[4].kind, WAR_DIARY_OVER);
    EXPECT_EQ(diary[4].team, 0);
}

TEST_F(GameReplayTest, LossesOfSeveralTurnsAreOneEntry) {
    for (uint32_t id = 10; id < 30; ++id) {
        AddUnit(id, TYPE_TANK, 2, 5, 5);
    }

    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(2, TYPE_TANK, 1, 3, 3);
    Start(1);

    const auto lose = [this](int32_t turn, std::vector<std::pair<uint32_t, int32_t>> losses) {
        const TurnRecordState before = m_state;
        std::vector<TurnRecordHit> hits;

        for (const auto& [id, team] : losses) {
            hits.push_back(Destroy(id, team));
        }

        EndTurn(turn, before, hits);
    };

    lose(2, {{10, 0}, {11, 1}});
    lose(3, {{12, 1}, {13, 1}});
    lose(4, {{14, 0}});
    lose(5, {});
    /* too few for an entry */
    lose(6, {{15, 0}});
    lose(7, {});

    const auto losses = Select(GameReplay_GetDiary(Read(), GetType, GAMEREPLAY_ALL), WAR_DIARY_LOSSES);

    ASSERT_EQ(losses.size(), 1u);
    EXPECT_EQ(losses[0].turn, 2);
    EXPECT_EQ(losses[0].last_turn, 4);
    EXPECT_EQ(losses[0].count, 5);
    EXPECT_EQ(losses[0].team, 2);
    EXPECT_EQ(losses[0].other_team, 1);
}

TEST_F(GameReplayTest, ALeaderHasToStayInFront) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(3, TYPE_TANK, 2, 9, 3);
    m_state.teams = {{1, 0}, {}, {2, 0}};
    Start(1);

    /* team 2 is in front for one turn only, team 0 from turn 5 on */
    const std::vector<std::pair<int32_t, int32_t>> points = {{0, 1}, {1, 1}, {2, 2}, {4, 3}, {6, 3},
                                                             {8, 3}, {9, 3}, {9, 4}, {9, 4}};
    int32_t turn = 2;

    for (const auto& [first, second] : points) {
        const TurnRecordState before = m_state;

        m_state.teams[0][1] = first;
        m_state.teams[2][1] = second;
        EndTurn(turn++, before);
    }

    const auto lead = Select(GameReplay_GetDiary(Read(), GetType, GAMEREPLAY_ALL), WAR_DIARY_LEAD);

    ASSERT_EQ(lead.size(), 1u);
    EXPECT_EQ(lead[0].turn, 5);
    EXPECT_EQ(lead[0].team, 0);
    EXPECT_EQ(lead[0].count, 4);
}

TEST_F(GameReplayTest, TheDiaryOfOneTeamHasOnlyWhatItKnows) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    AddUnit(2, TYPE_MINE, 0, 4, 3);
    AddUnit(3, TYPE_TANK, 1, 9, 3);
    AddUnit(4, TYPE_TANK, 2, 8, 3);
    AddUnit(5, TYPE_TANK, 2, 7, 3);
    Start(1);

    const TurnRecordState before = m_state;
    /* teams 1 and 2 fight each other, and somebody unseen takes the mine of team 0 */
    const std::vector<TurnRecordHit> hits = {Destroy(4, 1), Destroy(2, 2, false)};

    EndTurn(2, before, hits);

    const GameReplay replay = Read();
    const auto diary = GameReplay_GetDiary(replay, GetType, 0);

    ASSERT_EQ(diary.size(), 1u);
    EXPECT_EQ(diary[0].kind, WAR_DIARY_MINE_LOST);
    EXPECT_EQ(diary[0].other_team, -1);

    /* everything: two first shots, the first loss, the mine */
    EXPECT_EQ(GameReplay_GetDiary(replay, GetType, GAMEREPLAY_ALL).size(), 4u);
}

TEST_F(GameReplayTest, TheResultOfThePlayerGoesBeforeThePlaces) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    Start(1);

    const std::string start = m_text;
    const auto get_winner = [&](bool won, std::vector<int32_t> places) {
        const TurnRecordResult result{won, std::move(places)};

        m_text = start;
        EndTurn(1, m_state, {}, &result);

        return Read().winner;
    };

    EXPECT_EQ(get_winner(true, {1, 0, 2}), 0);
    EXPECT_EQ(get_winner(false, {2, 0, 1}), 2);

    /* a mission: its goal decides */
    EXPECT_EQ(get_winner(true, {2, 0, 1}), 0);
    EXPECT_EQ(get_winner(false, {1, 0, 2}), -1);
}

TEST_F(GameReplayTest, AGameThatGoesOnShowsOnlyTheOwnTeam) {
    GameRecordSummary summary;
    int32_t viewer = 5;

    summary.teams.resize(2);
    summary.teams[1].team = 2;
    summary.teams[1].is_computer = true;

    EXPECT_TRUE(GameReplay_GetView(summary, false, viewer));
    EXPECT_EQ(viewer, 0);
    EXPECT_TRUE(GameReplay_GetView(summary, true, viewer));
    EXPECT_EQ(viewer, GAMEREPLAY_ALL);

    summary.is_network = true;
    EXPECT_TRUE(GameReplay_GetView(summary, true, viewer));
    EXPECT_EQ(viewer, 0);

    /* two players at one computer */
    summary.is_network = false;
    summary.teams[1].is_computer = false;
    EXPECT_FALSE(GameReplay_GetView(summary, false, viewer));
}

TEST_F(GameReplayTest, AFileWithoutTurnsIsNoReplay) {
    std::ofstream(m_path, std::ios::binary) << m_text << "{\"start\":";

    GameReplay replay;

    EXPECT_FALSE(GameReplay_Read(m_path, GetType, replay));
    EXPECT_FALSE(GameReplay_Read(m_path.string() + "x", GetType, replay));
}

TEST_F(GameReplayTest, KnowsTheTurnsWhoseStartWasSaved) {
    TurnRecordTrace trace;

    AddUnit(1, TYPE_TANK, 0, 3, 3);
    Start(1);

    for (int32_t turn = 1; turn <= 21; ++turn) {
        trace.save = turn == 1 ? 0 : turn % 10 == 0 ? 100 * turn : -1;
        EndTurn(turn, m_state, {}, nullptr, &trace);
    }

    GameReplay replay = Read();

    EXPECT_EQ(replay.saves, (std::map<int32_t, int64_t>{{1, 0}, {10, 1000}, {20, 2000}}));
    EXPECT_EQ(GameReplay_FindSave(replay, 0), -1);
    EXPECT_EQ(GameReplay_FindSave(replay, 1), 1);
    EXPECT_EQ(GameReplay_FindSave(replay, 9), 1);
    EXPECT_EQ(GameReplay_FindSave(replay, 10), 10);
    EXPECT_EQ(GameReplay_FindSave(replay, 19), 10);
    EXPECT_EQ(GameReplay_FindSave(replay, 21), 20);

    /* back to turn 10: its save still counts, that of turn 20 belongs to what was given up */
    Start(10, "load");
    trace.save = -1;
    EndTurn(10, m_state, {}, nullptr, &trace);

    replay = Read();

    EXPECT_EQ(replay.saves, (std::map<int32_t, int64_t>{{1, 0}, {10, 1000}}));
    EXPECT_EQ(GameReplay_FindSave(replay, 25), 10);
}

TEST_F(GameReplayTest, HasNoSavesWithoutThem) {
    AddUnit(1, TYPE_TANK, 0, 3, 3);
    Start(1);
    EndTurn(1, m_state);

    const GameReplay replay = Read();

    EXPECT_TRUE(replay.saves.empty());
    EXPECT_EQ(GameReplay_FindSave(replay, 1), -1);
}
