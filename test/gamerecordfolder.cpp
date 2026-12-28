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
#include <iterator>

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

TEST_F(GameRecordFolderTest, CutsWhereASaveWasMade) {
    const std::string head = GetHeader() + "{\"start\":3}\n{\"t\":3,\"save\":0}\n{\"t\":4}\n";
    const std::string rest = "{\"t\":5,\"save\":10}\n{\"t\":6}\n{\"end\":7}\n";
    const auto path = m_base / "a.maxrec";
    GameRecordCut cut;

    Write("a.maxrec", head + rest);
    Write("a.maxsaves", "0123456789abcdefghij");

    ASSERT_TRUE(GameRecordFolder_FindCut(path, 5, 0, cut));
    EXPECT_EQ(cut.size, head.size());
    EXPECT_EQ(cut.saves_size, 10u);
    EXPECT_EQ(cut.last_lost_turn, 6);

    /* the game was left in the turn of the save: no turn is lost */
    ASSERT_TRUE(GameRecordFolder_FindCut(path, 7, 0, cut));
    EXPECT_EQ(cut.last_lost_turn, -1);
    EXPECT_EQ(cut.saves_size, 20u);

    /* the first turn of the record */
    ASSERT_TRUE(GameRecordFolder_FindCut(path, 3, 0, cut));
    EXPECT_EQ(cut.size, GetHeader().size() + 12);
    EXPECT_EQ(cut.saves_size, 0u);

    /* before the record, no record */
    EXPECT_FALSE(GameRecordFolder_FindCut(path, 2, 0, cut));
    EXPECT_FALSE(GameRecordFolder_FindCut(path, -1, 0, cut));
    EXPECT_FALSE(GameRecordFolder_FindCut(m_base / "missing.maxrec", 5, 0, cut));
    Write("b.maxrec", "nothing\n{\"t\":4}\n");
    EXPECT_FALSE(GameRecordFolder_FindCut(m_base / "b.maxrec", 5, 0, cut));

    /* the game was over with the last line */
    Write("c.maxrec", GetHeader() + "{\"start\":1}\n{\"t\":1}\n{\"end\":2,\"over\":{\"won\":1,\"places\":[1]}}\n");
    ASSERT_TRUE(GameRecordFolder_FindCut(m_base / "c.maxrec", 2, 0, cut));
    EXPECT_EQ(cut.last_lost_turn, 2);
}

TEST_F(GameRecordFolderTest, FindsTheRightOneOfSeveralAttempts) {
    const std::string first = GetHeader() + "{\"start\":1}\n{\"t\":1}\n{\"t\":2}\n";
    const std::string second = first + "{\"t\":3}\n{\"load\":2}\n{\"t\":2}\n";
    const auto path = m_base / "a.maxrec";
    GameRecordCut cut;

    Write("a.maxrec", second + "{\"t\":3}\n{\"t\":4,\"mv\":[1,");

    /* the size tells which one, else it is the last */
    ASSERT_TRUE(GameRecordFolder_FindCut(path, 3, first.size(), cut));
    EXPECT_EQ(cut.size, first.size());
    ASSERT_TRUE(GameRecordFolder_FindCut(path, 3, 0, cut));
    EXPECT_EQ(cut.size, second.size());
    EXPECT_EQ(cut.last_lost_turn, 3);

    /* not the end of a line, the end of a later turn, more than there is */
    for (const size_t size : {first.size() - 3, second.size() + 8, size_t{100000}}) {
        ASSERT_TRUE(GameRecordFolder_FindCut(path, 3, size, cut));
        EXPECT_EQ(cut.size, second.size()) << size;
    }
}

TEST_F(GameRecordFolderTest, CopiesAndCutsARecord) {
    const auto read = [this](const char* name) {
        std::ifstream file(m_base / name, std::ios::binary);

        return std::string{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    };
    GameRecordCut cut{6, 4, 9};
    std::string error;

    Write("a.maxrec", "line1\nline2\n");
    Write("a.maxsaves", "saves");

    ASSERT_TRUE(GameRecordFolder_Copy(m_base / "a.maxrec", cut, m_base / "b.maxrec", error)) << error;
    EXPECT_EQ(read("b.maxrec"), "line1\n");
    EXPECT_EQ(read("b.maxsaves"), "save");
    EXPECT_EQ(read("a.maxrec"), "line1\nline2\n");
    EXPECT_EQ(read("a.maxsaves"), "saves");

    /* never over another record, and nothing stays of a copy that failed */
    EXPECT_FALSE(GameRecordFolder_Copy(m_base / "a.maxrec", cut, m_base / "b.maxrec", error));
    EXPECT_FALSE(error.empty());
    EXPECT_FALSE(GameRecordFolder_Copy(m_base / "a.maxrec", {100, 4, 9}, m_base / "c.maxrec", error));
    EXPECT_FALSE(std::filesystem::exists(m_base / "c.maxrec"));
    EXPECT_FALSE(std::filesystem::exists(m_base / "c.maxsaves"));

    ASSERT_TRUE(GameRecordFolder_Cut(m_base / "a.maxrec", cut, error));
    EXPECT_EQ(read("a.maxrec"), "line1\n");
    EXPECT_EQ(read("a.maxsaves"), "save");
    EXPECT_FALSE(GameRecordFolder_Cut(m_base / "a.maxrec", {100, 4, 9}, error));
    EXPECT_EQ(read("a.maxrec"), "line1\n");

    /* a record without saves */
    Write("d.maxrec", "line1\nline2\n");
    EXPECT_TRUE(GameRecordFolder_Copy(m_base / "d.maxrec", {6, 0, 9}, m_base / "e.maxrec", error));
    EXPECT_FALSE(std::filesystem::exists(m_base / "e.maxsaves"));
    EXPECT_TRUE(GameRecordFolder_Cut(m_base / "d.maxrec", {6, 0, 9}, error));
}
