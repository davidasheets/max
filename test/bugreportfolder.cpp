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

#include "bugreportfolder.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <string>

class BugReportFolderTest : public ::testing::Test {
protected:
    void SetUp() override {
        /* a folder of its own for every test, they may run at the same time */
        folder = std::filesystem::temp_directory_path() /
                 ("max_bugreportfolder_" +
                  std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));

        std::error_code ec;

        std::filesystem::remove_all(folder, ec);
    }

    void TearDown() override {
        std::error_code ec;

        std::filesystem::remove_all(folder, ec);
    }

    std::filesystem::path folder;
};

TEST_F(BugReportFolderTest, FormatsNumbers) {
    EXPECT_EQ(BugReportFolder_FormatNumber(1), "001");
    EXPECT_EQ(BugReportFolder_FormatNumber(42), "042");
    EXPECT_EQ(BugReportFolder_FormatNumber(999), "999");
    EXPECT_EQ(BugReportFolder_FormatNumber(1000), "1000");
}

TEST_F(BugReportFolderTest, CreatesTheBaseAndTheFirstNumber) {
    std::filesystem::path created;
    std::string error;

    EXPECT_EQ(BugReportFolder_Create(folder / "bugreports", created, error), 1);
    EXPECT_EQ(created, folder / "bugreports" / "001");
    EXPECT_TRUE(std::filesystem::is_directory(created));
    EXPECT_TRUE(error.empty());
}

TEST_F(BugReportFolderTest, TakesTheNumberAfterTheHighest) {
    std::filesystem::path created;
    std::string error;

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 1);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 2);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 3);

    /* a deleted report leaves its number unused (item 278) */
    std::filesystem::remove(folder / "002");

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 4);

    std::filesystem::remove(folder / "004");
    std::filesystem::remove(folder / "003");

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 2);
}

TEST_F(BugReportFolderTest, ReportsAnError) {
    std::filesystem::path created;
    std::string error;

    /* a file where the folder should be */
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "bugreports").put('x');

    EXPECT_EQ(BugReportFolder_Create(folder / "bugreports", created, error), 0);
    EXPECT_FALSE(error.empty());
}

TEST_F(BugReportFolderTest, ParsesInfo) {
    BugReportSummary summary;

    BugReportFolder_ParseInfo("Bug report 059\r\n"
                              "Game version: M.A.X. Port v0.8.0\r\n"
                              "Date and time: 2026-12-14 21:05:33\r\n"
                              "Turn: 139\r\n"
                              "Map: Random Green 7458 (world 31)\r\n"
                              "Units of interest:\r\n"
                              "  TANK id 26\r\n"
                              "  MININGST id 40\r\n"
                              "Points of interest:\r\n"
                              "  grid square 30,3\r\n"
                              "Game file: game.dta\r\n"
                              "Description:\r\n"
                              "The turret shoots the connector.\r\n"
                              "\r\n",
                              summary);

    EXPECT_FALSE(summary.is_crash);
    EXPECT_EQ(summary.date, "2026-12-14 21:05:33");
    EXPECT_EQ(summary.turn, 139);
    EXPECT_EQ(summary.map, "Random Green 7458");
    EXPECT_EQ(summary.units_of_interest, 2);
    EXPECT_EQ(summary.points_of_interest, 1);
    EXPECT_EQ(summary.description, "The turret shoots the connector.");
}

TEST_F(BugReportFolderTest, ParsesOldAndCrashInfo) {
    BugReportSummary summary;

    BugReportFolder_ParseInfo("Bug report 003 (from crash)\nDate and time: 2026-12-01 10:00:00\n"
                              "\nDescribe what went wrong here:\nIt crashed\non load\n",
                              summary);

    EXPECT_TRUE(summary.is_crash);
    EXPECT_EQ(summary.turn, -1);
    EXPECT_EQ(summary.description, "It crashed\non load");
}

TEST_F(BugReportFolderTest, ListsAndDeletes) {
    std::filesystem::path created;
    std::string error;

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 1);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 2);
    std::ofstream(folder / "002" / "info.txt") << "Bug report 002\nTurn: 7\n";
    std::ofstream(folder / "002" / "game.dta") << "x";
    std::filesystem::create_directories(folder / "notes");

    const auto list = BugReportFolder_List(folder);

    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0].name, "002");
    EXPECT_EQ(list[0].turn, 7);
    EXPECT_TRUE(list[0].has_info);
    EXPECT_TRUE(list[0].has_game);
    EXPECT_FALSE(list[0].has_screen);
    EXPECT_EQ(list[1].name, "001");
    EXPECT_FALSE(list[1].has_info);

    /* only numbered folders right under the base */
    EXPECT_FALSE(BugReportFolder_Delete(folder, folder / "notes", error));
    EXPECT_TRUE(std::filesystem::exists(folder / "notes"));

    EXPECT_TRUE(BugReportFolder_Delete(folder, list[0].folder, error));
    EXPECT_FALSE(std::filesystem::exists(folder / "002"));
    EXPECT_EQ(BugReportFolder_List(folder).size(), 1u);
}

TEST_F(BugReportFolderTest, ReadsTheEndOfAFile) {
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "log.txt", std::ios::binary) << "first line\r\nsecond line\r\nthird\r\n";

    EXPECT_EQ(BugReportFolder_ReadText(folder / "log.txt", 1000), "first line\nsecond line\nthird\n");
    /* a cut in the middle of a line starts with the next line */
    EXPECT_EQ(BugReportFolder_ReadText(folder / "log.txt", 16), "third\n");
    EXPECT_EQ(BugReportFolder_ReadText(folder / "missing.txt", 100), "");
}

TEST_F(BugReportFolderTest, WrapsText) {
    /* one unit per character */
    const auto measure = [](const std::string& text) { return static_cast<int32_t>(text.size()); };

    EXPECT_EQ(BugReportFolder_WrapText("short\nlines", 10, measure), (std::vector<std::string>{"short", "lines"}));
    EXPECT_EQ(BugReportFolder_WrapText("one two three four", 9, measure),
              (std::vector<std::string>{"one two", "three", "four"}));
    EXPECT_EQ(BugReportFolder_WrapText("  Teams: red blue green", 12, measure),
              (std::vector<std::string>{"  Teams: red", "  blue green"}));
    EXPECT_EQ(BugReportFolder_WrapText("abcdefghij", 4, measure), (std::vector<std::string>{"abcd", "efgh", "ij"}));
    EXPECT_EQ(BugReportFolder_WrapText("\n", 4, measure), (std::vector<std::string>{""}));
}
