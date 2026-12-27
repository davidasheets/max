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

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "gametest.hpp"
#include "mission.hpp"
#include "resource_manager.hpp"

/* The mission files of the original game are found in upper or lower case, and only with the right content. */

namespace {

class MissionFileTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        root = std::filesystem::temp_directory_path() /
               ("max_mission_" + std::string(testing::UnitTest::GetInstance()->current_test_info()->name()));
        std::filesystem::remove_all(root);

        for (const char* name : {"data", "base", "pref"}) {
            std::filesystem::create_directories(root / name);
        }

        old_data = ResourceManager_FilePathGameData;
        old_base = ResourceManager_FilePathGameBase;
        old_pref = ResourceManager_FilePathGamePref;
        ResourceManager_FilePathGameData = root / "data";
        ResourceManager_FilePathGameBase = root / "base";
        ResourceManager_FilePathGamePref = root / "pref";
        hashes = {Mission::Mission_Sha256(Write("pref/sample.bin", "mission"))};
    }

    void TearDown() override {
        ResourceManager_FilePathGameData = old_data;
        ResourceManager_FilePathGameBase = old_base;
        ResourceManager_FilePathGamePref = old_pref;
        std::filesystem::remove_all(root);
        GameTest::TearDown();
    }

    std::filesystem::path Write(const std::string& name, const std::string& text) {
        const auto path = root / name;

        std::ofstream(path, std::ios::binary) << text;

        return path;
    }

    /* the file systems of Windows give a file under any case of its name */
    void ExpectFound(const std::string& file, const std::filesystem::path& expected) {
        const auto path = Mission::FindMissionFile(file, hashes);

        ASSERT_FALSE(path.empty()) << file;
        EXPECT_TRUE(std::filesystem::equivalent(path, expected)) << path;
    }

    std::filesystem::path root;
    std::filesystem::path old_data;
    std::filesystem::path old_base;
    std::filesystem::path old_pref;
    std::vector<std::string> hashes;
};

TEST_F(MissionFileTest, FindsUpperCaseNames) {
    const auto path = Write("data/SAVE1.SCE", "mission");

    ExpectFound("SAVE1.SCE", path);
    ExpectFound("save1.sce", path);
}

TEST_F(MissionFileTest, FindsLowerCaseNames) { ExpectFound("SAVE1.SCE", Write("data/save1.sce", "mission")); }

TEST_F(MissionFileTest, FindsTheNameAsItIsWritten) { ExpectFound("Save1.sce", Write("data/Save1.sce", "mission")); }

TEST_F(MissionFileTest, LooksInAllFolders) {
    ExpectFound("SAVE1.SCE", Write("pref/SAVE1.SCE", "mission"));
    ExpectFound("SAVE1.SCE", Write("base/SAVE1.SCE", "mission"));
    ExpectFound("SAVE1.SCE", Write("data/SAVE1.SCE", "mission"));
}

/* a file with other content does not hide the right one */
TEST_F(MissionFileTest, RefusesOtherContent) {
    Write("data/SAVE1.SCE", "something else");
    EXPECT_TRUE(Mission::FindMissionFile("SAVE1.SCE", hashes).empty());

    ExpectFound("SAVE1.SCE", Write("base/SAVE1.SCE", "mission"));
}

TEST_F(MissionFileTest, StaysInTheFolders) {
    Write("save1.sce", "mission");
    EXPECT_TRUE(Mission::FindMissionFile("../save1.sce", hashes).empty());
    EXPECT_TRUE(Mission::FindMissionFile("save2.sce", hashes).empty());
}

}  // namespace
