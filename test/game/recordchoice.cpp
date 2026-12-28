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

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "gamerecordfolder.hpp"
#include "gametest.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "turnrecord.hpp"

/* What becomes of the record of a game that is played on from one of its earlier turns. */

namespace {

class RecordChoiceTest : public RealUnitsTest {
protected:
    void SetUp() override {
        RealUnitsTest::SetUp();
        old_folder = ResourceManager_FilePathGamePref;
        old_turn = GameManager_TurnCounter;
        ResourceManager_FilePathGamePref = folder;
        records = folder / "game_records";
        save = folder / "save1.dta";
        std::ofstream(save) << "a save";
        old_cargo = ResourceManager_CargoMap;
        cargo.assign(64 * 64, 0);
        ResourceManager_CargoMap = cargo.data();
        Set("game_record", 1);

        /* a game of the turns 1 to 6, saved in the turns 1 and 4 */
        GameRecord_Init();
        GameManager_TurnCounter = 1;
        GameRecord_GameStart();
        first_state = GameRecord_SaveState();
        Play(1, 3);
        state = GameRecord_SaveState();
        Play(4, 6);
        GameRecord_GameEnd();
        record = GameRecordFolder_List(records).at(0).path;
    }

    void TearDown() override {
        GameRecord_ClearChoice();
        GameRecord_Init();
        ResourceManager_CargoMap = old_cargo;
        GameManager_TurnCounter = old_turn;
        ResourceManager_FilePathGamePref = old_folder;
        RealUnitsTest::TearDown();
    }

    static void Play(int32_t first, int32_t last) {
        for (int32_t turn = first; turn <= last; ++turn) {
            GameManager_TurnCounter = turn;
            GameRecord_EndTurn(turn);
            GameManager_TurnCounter = turn + 1;
        }
    }

    /* what the load of the save does after the player has chosen */
    void Load(const std::string& text, int32_t turn, GameRecordChoice choice) {
        std::filesystem::path found;
        GameRecordCut cut;

        ASSERT_TRUE(GameRecord_FindRecord(text, turn, found, cut));
        EXPECT_EQ(found, record);
        EXPECT_EQ(cut.last_lost_turn, 6);

        GameRecord_SetChoice(save, found, cut, choice);
        ASSERT_TRUE(GameRecord_LoadState(text));
        GameManager_TurnCounter = turn;
        GameRecord_LoadedFrom(save);
        GameRecord_GameStart();
    }

    /* the lines of a record: "start 1 t 1 t 2 ..." */
    static std::string GetLines(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        std::string text;
        std::string result;

        while (std::getline(file, text)) {
            std::string kind;
            int32_t turn;

            if (TurnRecord_ReadKind(text, kind, turn)) {
                result += (result.empty() ? "" : " ") + kind + " " + std::to_string(turn);
            }
        }

        return result;
    }

    static constexpr const char* AllLines{"start 1 t 1 t 2 t 3 t 4 t 5 t 6 end 7"};

    uint32_t* old_cargo{nullptr};
    std::vector<uint32_t> cargo;
    int32_t old_turn{0};
    std::filesystem::path old_folder;
    std::filesystem::path records;
    std::filesystem::path record;
    std::filesystem::path save;
    std::string first_state;
    std::string state;
};

TEST_F(RecordChoiceTest, OverwriteKeepsOneRecord) {
    ASSERT_EQ(GetLines(record), AllLines);

    Load(state, 4, GAME_RECORD_CHOICE_OVERWRITE);

    /* the later turns go at once */
    EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3");

    Play(4, 5);
    EXPECT_EQ(GameRecordFolder_List(records).size(), 1u);
    EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3 load 4 t 4 t 5");
}

/* the same save loaded again and again before a turn has ended: one question is enough */
TEST_F(RecordChoiceTest, OverwriteAsksOnce) {
    Load(state, 4, GAME_RECORD_CHOICE_OVERWRITE);

    const std::string again = GameRecord_SaveState();

    for (const std::string& text : {state, again, state}) {
        std::filesystem::path found;
        GameRecordCut cut;

        GameRecord_GameEnd();
        ASSERT_TRUE(GameRecord_FindRecord(text, 4, found, cut));
        EXPECT_EQ(found, record);
        EXPECT_LT(cut.last_lost_turn, 0);

        GameRecord_ClearChoice();
        ASSERT_TRUE(GameRecord_LoadState(text));
        GameManager_TurnCounter = 4;
        GameRecord_LoadedFrom(save);
        GameRecord_GameStart();
        EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3");
    }

    Play(4, 4);
    EXPECT_EQ(GameRecordFolder_List(records).size(), 1u);
    EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3 load 4 t 4");
}

/* a restarted game is only in its record: nothing goes before a turn has ended */
TEST_F(RecordChoiceTest, ARestartOverwritesWithTheFirstTurn) {
    save = GameRecord_GetRestartPath();
    std::ofstream(save) << "a save";

    Load(state, 4, GAME_RECORD_CHOICE_OVERWRITE);
    EXPECT_EQ(GetLines(record), AllLines);

    Play(4, 4);
    EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3 load 4 t 4");
}

TEST_F(RecordChoiceTest, ACopyHasTheTurnsBeforeTheSave) {
    Load(state, 4, GAME_RECORD_CHOICE_COPY);
    EXPECT_EQ(GameRecordFolder_List(records).size(), 1u);

    Play(4, 5);

    const auto list = GameRecordFolder_List(records);

    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(GetLines(record), AllLines);

    const auto copy = list[0].path == record ? list[1].path : list[0].path;

    EXPECT_EQ(GetLines(copy), "start 1 t 1 t 2 t 3 load 4 t 4 t 5");

    /* a save of the new game goes on in the copy */
    EXPECT_EQ(nlohmann::json::parse(GameRecord_SaveState())["name"].get<std::string>(), copy.filename().string());
}

TEST_F(RecordChoiceTest, OffLeavesTheRecordAlone) {
    Load(state, 4, GAME_RECORD_CHOICE_OFF);
    EXPECT_FALSE(GameRecord_IsOn());

    Play(4, 5);
    EXPECT_EQ(GameRecordFolder_List(records).size(), 1u);
    EXPECT_EQ(GetLines(record), AllLines);
}

/* a save made before the first turn had ended did not know its record */
TEST_F(RecordChoiceTest, TheFirstTurnBelongsToTheRecordToo) {
    Load(first_state, 1, GAME_RECORD_CHOICE_COPY);
    Play(1, 2);

    const auto list = GameRecordFolder_List(records);

    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(GetLines(list[0].path == record ? list[1].path : list[0].path), "start 1 load 1 t 1 t 2");
}

/* saved again before a turn has ended: the choice was not carried out, the save has the same later turns */
TEST_F(RecordChoiceTest, ASaveBeforeTheFirstTurnAsksAgain) {
    Load(state, 4, GAME_RECORD_CHOICE_COPY);

    const std::string again = GameRecord_SaveState();

    GameRecord_GameEnd();
    Load(again, 4, GAME_RECORD_CHOICE_OVERWRITE);
    Play(4, 4);
    EXPECT_EQ(GetLines(record), "start 1 t 1 t 2 t 3 load 4 t 4");
}

/* the choice was made for a save that could not be loaded */
TEST_F(RecordChoiceTest, TheChoiceIsForItsSaveOnly) {
    std::filesystem::path found;
    GameRecordCut cut;
    const std::filesystem::path other = folder / "save2.dta";

    std::ofstream(other) << "another";
    ASSERT_TRUE(GameRecord_FindRecord(state, 4, found, cut));
    GameRecord_SetChoice(save, found, cut, GAME_RECORD_CHOICE_OFF);

    ASSERT_TRUE(GameRecord_LoadState(state));
    GameRecord_LoadedFrom(other);
    EXPECT_TRUE(GameRecord_IsOn());
}

TEST_F(RecordChoiceTest, ThereIsNothingToAskWithoutTheRecord) {
    std::filesystem::path found;
    GameRecordCut cut;

    for (const char* const text : {"", "5", "{}", "{\"on\": 1}", "{\"on\": 1, \"name\": \"\"}",
                                   "{\"on\": 1, \"name\": \"missing.maxrec\", \"size\": -5}"}) {
        EXPECT_FALSE(GameRecord_FindRecord(text, 4, found, cut)) << text;
    }

    auto off = nlohmann::json::parse(state);

    off["on"] = 0;
    EXPECT_FALSE(GameRecord_FindRecord(off.dump(), 4, found, cut));
}

/* the record is on when the restarted game was unpacked from it, whatever its save knows */
TEST_F(RecordChoiceTest, TheStateIsReadFromTheSave) {
    const nlohmann::json extensions = {{"game_record", nlohmann::json::parse(state)}, {"other", 1}};
    const std::string text = extensions.dump();
    const auto length = static_cast<uint32_t>(text.size());
    std::string data = "MXPE header that looks like it ";

    data += std::string("MXPE\x01\0\0\0", 8);
    data += std::string(reinterpret_cast<const char*>(&length), sizeof(length)) + text;

    std::ofstream(save, std::ios::binary) << data << "MXCK1234";
    EXPECT_EQ(nlohmann::json::parse(SaveLoad_GetGameRecordState(save)), nlohmann::json::parse(state));

    /* cut short, not a save, missing */
    std::ofstream(save, std::ios::binary) << data.substr(0, data.size() - 5);
    EXPECT_EQ(SaveLoad_GetGameRecordState(save), "");
    std::ofstream(save, std::ios::binary) << "nothing";
    EXPECT_EQ(SaveLoad_GetGameRecordState(save), "");
    EXPECT_EQ(SaveLoad_GetGameRecordState(folder / "missing.dta"), "");
}

}  // namespace
