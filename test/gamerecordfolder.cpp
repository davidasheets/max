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

#include "../src/gamerecordfolder.hpp"
#include "../src/gzip.hpp"

#include <gtest/gtest.h>

#include <fstream>

class GameRecordFolderTest : public ::testing::Test {
protected:
    std::filesystem::path m_base;

    void SetUp() override {
        m_base = std::filesystem::temp_directory_path() /
                 ("max_gamerecordfolder_" +
                  std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(m_base);
        std::filesystem::create_directories(m_base);
    }

    void TearDown() override { std::filesystem::remove_all(m_base); }

    void Write(const std::string& name, const std::string& text) {
        std::ofstream(m_base / name, std::ios::binary) << text;
    }

    /* unit types: 1 a building, 2 a road, all else units */
    static GameRecordUnitKind GetKind(int32_t type) {
        return type == 1   ? GAME_RECORD_UNIT_KIND_BUILDING
               : type == 2 ? GAME_RECORD_UNIT_KIND_NONE
                           : GAME_RECORD_UNIT_KIND_UNIT;
    }

    static std::string GetHeader() {
        return "{\"maxrec\":1,\"game\":\"0.8.0\",\"map\":\"Snowcrab\",\"map_key\":\"abc\",\"size\":[112,96],"
               "\"player\":0,\"network\":0,\"team_keys\":[\"type\",\"points\"],\"teams\":["
               "{\"team\":0,\"kind\":\"human\",\"name\":\"Ann\",\"clan\":3},"
               "{\"team\":2,\"kind\":\"computer\",\"clan\":4,\"strategy\":5}]}\n";
    }
};

static TurnRecordUnit GameRecordFolderTest_GetUnit(int32_t type, int32_t team, int32_t x, int32_t y) {
    TurnRecordUnit result;

    result.values[TURNRECORD_TYPE] = type;
    result.values[TURNRECORD_TEAM] = team;
    result.values[TURNRECORD_X] = x;
    result.values[TURNRECORD_Y] = y;

    return result;
}

TEST_F(GameRecordFolderTest, ListsTheNewestFirst) {
    Write("2026-12-25_102648.maxrec", GetHeader() + "{\"start\":1}\n{\"t\":1}\n{\"end\":2}\n");
    Write("2026-12-26_090000.maxrec", GetHeader() + "{\"start\":1}\n{\"t\":7}\n{\"t\":8,\"mv\":[1,");
    Write("broken.maxrec", "nothing\n");
    Write("notes.txt", "nothing\n");

    const auto records = GameRecordFolder_List(m_base);

    ASSERT_EQ(records.size(), 3u);
    EXPECT_EQ(records[0].name, "broken");
    EXPECT_FALSE(records[0].is_valid);
    EXPECT_EQ(records[0].date, "");
    /* the line cut short by a crash does not count */
    EXPECT_EQ(records[1].date, "2026-12-26 09:00");
    EXPECT_EQ(records[1].last_turn, 7);
    EXPECT_FALSE(records[1].is_over);
    EXPECT_EQ(records[2].last_turn, 2);
    EXPECT_TRUE(records[2].is_valid);
    EXPECT_EQ(records[2].map, "Snowcrab");
    EXPECT_EQ(records[2].map_key, "abc");
    EXPECT_EQ(records[2].map_height, 96);
    ASSERT_EQ(records[2].teams.size(), 2u);
    EXPECT_EQ(records[2].teams[0].name, "Ann");
    EXPECT_TRUE(records[2].teams[1].is_computer);
    EXPECT_EQ(records[2].teams[1].strategy, 5);
}

TEST_F(GameRecordFolderTest, FindsALastLineLongerThanTheTail) {
    std::string line = "{\"end\":31,\"gone\":[1";

    for (int32_t i = 0; i < 30000; ++i) {
        line += ",12345";
    }

    Write("a.maxrec", GetHeader() + "{\"start\":1}\n" + line + "]}\n");

    const auto records = GameRecordFolder_List(m_base);

    ASSERT_EQ(records.size(), 1u);
    EXPECT_EQ(records[0].last_turn, 31);
}

TEST_F(GameRecordFolderTest, CountsWhatTheTeamsHaveAndLost) {
    TurnRecordState start;
    TurnRecordState later;

    start.units[1] = GameRecordFolderTest_GetUnit(1, 0, 5, 5);
    start.units[2] = GameRecordFolderTest_GetUnit(2, 0, 6, 5);
    start.units[3] = GameRecordFolderTest_GetUnit(7, 0, 7, 5);
    start.units[4] = GameRecordFolderTest_GetUnit(7, 2, 50, 50);
    start.teams = {{1, 0}, {}, {2, 0}};

    later = start;
    later.units.erase(4);
    later.teams[0][1] = 12;

    const TurnRecordHit hit{3, 7, 0, 4, 7, 2, 10, true};
    const TurnRecordResult result{true, {1, 0, 0}};

    /* turn 2 is played twice: the hit of the first time is taken back by the load */
    Write("a.maxrec", GetHeader() + TurnRecord_GetLine("start", 1, TurnRecordState(), start, {}, {}) +
                          TurnRecord_GetLine("t", 2, start, later, {hit}, {}) +
                          TurnRecord_GetLine("load", 2, TurnRecordState(), start, {}, {}) +
                          TurnRecord_GetLine("t", 2, start, start, {}, {}) +
                          TurnRecord_GetLine("end", 3, start, later, {hit}, {}, &result));

    auto records = GameRecordFolder_List(m_base);
    GameRecordContents contents;

    ASSERT_EQ(records.size(), 1u);
    EXPECT_TRUE(records[0].is_over);
    ASSERT_TRUE(GameRecordFolder_Read(records[0], contents, GetKind));
    EXPECT_EQ(contents.first_turn, 1);
    EXPECT_EQ(contents.state.units.size(), 3u);
    EXPECT_EQ(records[0].last_turn, 3);
    EXPECT_TRUE(records[0].is_over);
    EXPECT_TRUE(records[0].has_won);
    EXPECT_EQ(records[0].teams[0].units, 1);
    EXPECT_EQ(records[0].teams[0].buildings, 1);
    EXPECT_EQ(records[0].teams[0].destroyed, 1);
    EXPECT_EQ(records[0].teams[0].lost, 0);
    EXPECT_EQ(records[0].teams[1].units, 0);
    EXPECT_EQ(records[0].teams[1].lost, 1);
}

TEST_F(GameRecordFolderTest, HidesTheOthersUntilTheGameIsOver) {
    GameRecordSummary summary;

    summary.teams.resize(2);
    summary.teams[1].team = 2;
    summary.teams[1].is_computer = true;

    EXPECT_TRUE(GameRecordFolder_CanHide(summary));
    EXPECT_TRUE(GameRecordFolder_IsVisible(summary, 0, false));
    EXPECT_FALSE(GameRecordFolder_IsVisible(summary, 2, false));
    EXPECT_TRUE(GameRecordFolder_IsVisible(summary, 2, true));

    /* the record of a network game has nothing of the others */
    summary.is_network = true;
    EXPECT_FALSE(GameRecordFolder_CanHide(summary));
    EXPECT_TRUE(GameRecordFolder_IsVisible(summary, 0, false));
    EXPECT_FALSE(GameRecordFolder_IsVisible(summary, 2, true));

    /* two players at one computer */
    summary.is_network = false;
    summary.teams[1].is_computer = false;
    EXPECT_TRUE(GameRecordFolder_CanHide(summary));
    EXPECT_FALSE(GameRecordFolder_IsVisible(summary, 0, false));
    EXPECT_TRUE(GameRecordFolder_IsVisible(summary, 0, true));

    /* a game of the computer players */
    summary.teams[0].is_computer = true;
    summary.teams[1].is_computer = true;
    EXPECT_FALSE(GameRecordFolder_CanHide(summary));
    EXPECT_TRUE(GameRecordFolder_IsVisible(summary, 2, false));
}

TEST_F(GameRecordFolderTest, DeletesOnlyRecordsOfTheFolder) {
    std::string error;

    Write("a.maxrec", GetHeader());
    Write("save1.dta", "x");
    std::filesystem::create_directories(m_base / "sub");
    Write("sub/b.maxrec", GetHeader());

    EXPECT_FALSE(GameRecordFolder_Delete(m_base, m_base / "save1.dta", error));
    EXPECT_FALSE(GameRecordFolder_Delete(m_base, m_base / "sub" / "b.maxrec", error));
    EXPECT_FALSE(GameRecordFolder_Delete(m_base, m_base / "c.maxrec", error));
    EXPECT_FALSE(error.empty());
    EXPECT_TRUE(std::filesystem::exists(m_base / "save1.dta"));
    EXPECT_TRUE(std::filesystem::exists(m_base / "sub" / "b.maxrec"));

    EXPECT_TRUE(GameRecordFolder_Delete(m_base, m_base / "a.maxrec", error));
    EXPECT_FALSE(std::filesystem::exists(m_base / "a.maxrec"));
}

TEST_F(GameRecordFolderTest, TheSavesBelongToTheRecord) {
    std::string error;

    Write("a.maxrec", GetHeader() + "{\"start\":1}\n{\"t\":4}\n");
    Write("a.maxsaves", std::string(5000, 'x'));
    Write("b.maxrec", GetHeader() + "{\"start\":1}\n{\"t\":5}\n");
    Write("b.maxsaves", "y");

    const auto records = GameRecordFolder_List(m_base);

    ASSERT_EQ(records.size(), 2u);
    EXPECT_EQ(records[1].name, "a");
    EXPECT_EQ(records[1].size, std::filesystem::file_size(m_base / "a.maxrec") + 5000);
    EXPECT_EQ(records[1].last_turn, 4);

    EXPECT_FALSE(GameRecordFolder_Delete(m_base, m_base / "a.maxsaves", error));
    EXPECT_TRUE(GameRecordFolder_Delete(m_base, m_base / "a.maxrec", error));
    EXPECT_FALSE(std::filesystem::exists(m_base / "a.maxrec"));
    EXPECT_FALSE(std::filesystem::exists(m_base / "a.maxsaves"));
    EXPECT_TRUE(std::filesystem::exists(m_base / "b.maxsaves"));
}

TEST_F(GameRecordFolderTest, ReadsOneOfTheSaves) {
    const std::string first = Gzip_Pack("save of turn 1");
    std::string save;

    Write("a.maxrec", GetHeader() + "{\"start\":1}\n");
    Write("a.maxsaves", first + Gzip_Pack("save of turn 10"));
    Write("b.maxrec", GetHeader() + "{\"start\":1}\n");

    EXPECT_TRUE(GameRecordFolder_ReadSave(m_base / "a.maxrec", 0, save));
    EXPECT_EQ(save, "save of turn 1");
    EXPECT_TRUE(GameRecordFolder_ReadSave(m_base / "a.maxrec", static_cast<int64_t>(first.size()), save));
    EXPECT_EQ(save, "save of turn 10");

    EXPECT_FALSE(GameRecordFolder_ReadSave(m_base / "a.maxrec", 3, save));
    EXPECT_EQ(save, "");
    EXPECT_FALSE(GameRecordFolder_ReadSave(m_base / "a.maxrec", -1, save));
    EXPECT_FALSE(GameRecordFolder_ReadSave(m_base / "a.maxrec", 100000, save));
    /* no saves */
    EXPECT_FALSE(GameRecordFolder_ReadSave(m_base / "b.maxrec", 0, save));
}
