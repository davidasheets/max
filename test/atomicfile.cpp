/* Copyright (c) 2025 M.A.X. Port Team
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

#include "atomicfile.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <string>

class AtomicFileTest : public ::testing::Test {
protected:
    void SetUp() override {
        /* a folder of its own for every test, they may run at the same time */
        folder = std::filesystem::temp_directory_path() /
                 ("max_atomicfile_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));

        std::error_code ec;

        std::filesystem::remove_all(folder, ec);
        std::filesystem::create_directories(folder);
    }

    void TearDown() override {
        std::error_code ec;

        std::filesystem::permissions(folder, std::filesystem::perms::owner_all, std::filesystem::perm_options::add, ec);
        std::filesystem::remove_all(folder, ec);
    }

    static std::string ReadAll(const std::filesystem::path& path) {
        std::ifstream fs(path, std::ios::binary);

        return std::string((std::istreambuf_iterator<char>(fs)), std::istreambuf_iterator<char>());
    }

    static void WriteAll(const std::filesystem::path& path, const std::string& text) {
        std::ofstream fs(path, std::ios::binary);

        fs << text;
    }

    std::filesystem::path folder;
};

TEST_F(AtomicFileTest, TempPath) { EXPECT_EQ(AtomicFile_TempPath("a/save1.dta").string(), "a/save1.dta.tmp"); }

TEST_F(AtomicFileTest, WriteNew) {
    const auto target = folder / "sub" / "new.json";
    std::string error;

    EXPECT_TRUE(AtomicFile_WriteText(target, "hello", error));
    EXPECT_EQ(ReadAll(target), "hello");
    EXPECT_FALSE(std::filesystem::exists(AtomicFile_TempPath(target)));
}

TEST_F(AtomicFileTest, ReplaceExisting) {
    const auto target = folder / "old.json";
    std::string error;

    WriteAll(target, "old content");

    EXPECT_TRUE(AtomicFile_WriteText(target, "new content", error));
    EXPECT_EQ(ReadAll(target), "new content");
    EXPECT_FALSE(std::filesystem::exists(AtomicFile_TempPath(target)));
}

TEST_F(AtomicFileTest, TargetIsDirectory) {
    const auto target = folder / "dir";
    std::string error;

    std::filesystem::create_directories(target / "inner");

    EXPECT_FALSE(AtomicFile_WriteText(target, "text", error));
    EXPECT_FALSE(error.empty());
    EXPECT_TRUE(std::filesystem::is_directory(target));
    EXPECT_FALSE(std::filesystem::exists(AtomicFile_TempPath(target)));
}

TEST_F(AtomicFileTest, ReadOnlyFolder) {
    const auto locked = folder / "locked";
    const auto target = locked / "file.json";
    std::string error;

    std::filesystem::create_directories(locked);
    WriteAll(target, "old content");
    std::filesystem::permissions(locked, std::filesystem::perms::owner_write, std::filesystem::perm_options::remove);

    /* root ignores folder permissions, nothing to check then */
    {
        std::ofstream probe(locked / "probe", std::ios::binary);

        if (probe) {
            GTEST_SKIP() << "folder permissions are not enforced";
        }
    }

    EXPECT_FALSE(AtomicFile_WriteText(target, "new content", error));
    EXPECT_EQ(ReadAll(target), "old content");
    EXPECT_FALSE(std::filesystem::exists(AtomicFile_TempPath(target)));
}
