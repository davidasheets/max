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

class BugReportFolderTest : public ::testing::Test {
protected:
    void SetUp() override {
        folder = std::filesystem::temp_directory_path() / "max_bugreportfolder_test";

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

TEST_F(BugReportFolderTest, TakesTheFirstFreeNumber) {
    std::filesystem::path created;
    std::string error;

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 1);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 2);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 3);

    /* a gap is filled before the numbers go on */
    std::filesystem::remove(folder / "002");

    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 2);
    EXPECT_EQ(BugReportFolder_Create(folder, created, error), 4);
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
