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

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "custommaps.hpp"
#include "gamerecord.hpp"
#include "gamerecordfolder.hpp"
#include "gamerecordmenu.hpp"
#include "gametest.hpp"
#include "resource_manager.hpp"

/* A map that did not come with the game is kept with the record, and added to the maps when a game is restarted from
 * the record where it is missing.
 */

namespace {

class RecordMapTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        old_folder = ResourceManager_FilePathGamePref;
        maps = folder / "maps";
        records = folder / "game_records";
        ResourceManager_FilePathGamePref = folder;
        CustomMaps_Refresh();
        /* a record tells of the deposits */
        old_cargo = ResourceManager_CargoMap;
        cargo.assign(64 * 64, 0);
        ResourceManager_CargoMap = cargo.data();
    }

    void TearDown() override {
        ResourceManager_CargoMap = old_cargo;
        GameRecord_Init();
        std::filesystem::remove_all(maps);
        CustomMaps_Refresh();
        ResourceManager_FilePathGamePref = old_folder;
        RealUnitsTest::TearDown();
    }

    /* a WRL file of 64 x 64 squares with one tile of the color */
    static std::string GetMap(char color) {
        std::string result("WRL\x01\x00\x40\x00\x40\x00", 9);

        result += std::string(64 * 64, color);
        result += std::string(64 * 64 * 2, '\0');
        result += std::string("\x01\x00", 2);
        result += std::string(64 * 64, color);
        result += std::string(256 * 3, '\x20');
        result += '\0';

        return result;
    }

    static std::string GetKey(const std::string& map, const std::string& file_name) {
        return CustomMaps_GetHash(map) + "/" + file_name;
    }

    static std::string Read(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);

        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    uint32_t* old_cargo{nullptr};
    std::vector<uint32_t> cargo;
    std::filesystem::path old_folder;
    std::filesystem::path maps;
    std::filesystem::path records;
};

TEST_F(RecordMapTest, AddsAMap) {
    const std::string map = GetMap(5);
    const std::string key = GetKey(map, "ISLES.WRL");

    EXPECT_EQ(CustomMaps_FindWorldByKey(key), -1);

    const int32_t world = CustomMaps_Install(map, key, "Two Isles", CUSTOM_MAP_WORLD_DESERT);

    ASSERT_TRUE(CustomMaps_IsCustomWorld(world));
    EXPECT_EQ(CustomMaps_FindWorldByKey(key), world);
    EXPECT_EQ(CustomMaps_GetWorldKey(world), key);
    EXPECT_EQ(CustomMaps_GetWorldTitle(world), "Two Isles");
    EXPECT_EQ(CustomMaps_GetWorldType(world), CUSTOM_MAP_WORLD_DESERT);
    EXPECT_TRUE(Read(maps / "ISLES.WRL") == map);
}

TEST_F(RecordMapTest, LeavesAnotherMapOfTheSameNameAlone) {
    const std::string map = GetMap(5);
    const std::string other = GetMap(6);

    ASSERT_GE(CustomMaps_Install(map, GetKey(map, "ISLES.WRL"), "Isles", CUSTOM_MAP_WORLD_GREEN), 0);

    const int32_t world =
        CustomMaps_Install(other, GetKey(other, "isles.wrl"), "Isles changed", CUSTOM_MAP_WORLD_GREEN);
    bool name_match_only = true;

    ASSERT_GE(world, 0);
    EXPECT_EQ(CustomMaps_FindWorldByKey(GetKey(other, "isles.wrl"), &name_match_only), world);
    EXPECT_FALSE(name_match_only);
    EXPECT_TRUE(Read(maps / "ISLES.WRL") == map);
    EXPECT_EQ(CustomMaps_GetCount(), 2u);
}

/* a record may come from anybody */
TEST_F(RecordMapTest, StaysInTheFolderOfTheMaps) {
    const std::string map = GetMap(7);

    ASSERT_GE(CustomMaps_Install(map, GetKey(map, "../..\\a:b.WRL"), "Isles", CUSTOM_MAP_WORLD_SNOW), 0);

    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(maps), std::filesystem::directory_iterator()), 2);
    EXPECT_EQ(CustomMaps_GetMap(0)->path.parent_path().filename(), "maps");
}

TEST_F(RecordMapTest, RefusesWhatIsNotTheMap) {
    const std::string map = GetMap(5);
    const std::string broken = map.substr(0, 1000);

    EXPECT_EQ(CustomMaps_Install(map, GetKey(GetMap(6), "ISLES.WRL"), "Isles", CUSTOM_MAP_WORLD_GREEN), -1);
    EXPECT_EQ(CustomMaps_Install(broken, GetKey(broken, "ISLES.WRL"), "Isles", CUSTOM_MAP_WORLD_GREEN), -1);
    EXPECT_EQ(CustomMaps_GetCount(), 0u);
    EXPECT_TRUE(std::filesystem::is_empty(maps));
}

TEST_F(RecordMapTest, ARecordKeepsItsMap) {
    const std::string map = GetMap(5);

    CustomMaps_SelectWorld(
        CustomMaps_Install(map, GetKey(map, "ISLES.WRL"), "Two Isles", CUSTOM_MAP_WORLD_DESERT));
    Set("game_record", 1);
    GameRecord_Init();
    GameRecord_GameStart();
    GameRecord_EndTurn(1);
    GameRecord_EndTurn(2);
    GameRecord_GameEnd();

    const auto list = GameRecordFolder_List(records);
    std::string data;

    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list[0].map, "Two Isles");
    EXPECT_EQ(list[0].map_place, 0);
    EXPECT_EQ(list[0].map_type, CUSTOM_MAP_WORLD_DESERT);

    /* the installed one is taken */
    EXPECT_FALSE(GameRecordMenu_ReadMap(list[0], data));
    EXPECT_EQ(GameRecordMenu_GetMapPath(list[0]).filename(), "ISLES.WRL");

    std::filesystem::remove_all(maps);
    CustomMaps_Refresh();

    EXPECT_TRUE(GameRecordMenu_ReadMap(list[0], data));
    EXPECT_TRUE(data == map);
    EXPECT_TRUE(Read(GameRecordMenu_GetMapPath(list[0])) == map);

    /* the same name, but another map */
    std::ofstream(maps / "ISLES.WRL", std::ios::binary) << GetMap(6);
    CustomMaps_Refresh();
    ASSERT_GE(CustomMaps_FindWorldByKey(list[0].map_key), 0);
    EXPECT_TRUE(GameRecordMenu_ReadMap(list[0], data));

    /* damaged */
    std::ofstream(std::filesystem::path(list[0].path).replace_extension(".maxsaves"), std::ios::binary) << "x";
    EXPECT_FALSE(GameRecordMenu_ReadMap(list[0], data));
}

TEST_F(RecordMapTest, ARecordOnAnOriginalMapHasNone) {
    CustomMaps_SelectWorld(3);
    Set("game_record", 1);
    GameRecord_Init();
    GameRecord_GameStart();
    GameRecord_EndTurn(1);
    GameRecord_GameEnd();

    const auto list = GameRecordFolder_List(records);
    std::string data;

    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list[0].map_place, -1);
    EXPECT_FALSE(GameRecordMenu_ReadMap(list[0], data));
    EXPECT_FALSE(std::filesystem::exists(std::filesystem::path(list[0].path).replace_extension(".maxsaves")));
}

}  // namespace
