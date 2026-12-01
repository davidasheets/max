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

#include "aidifficulty.hpp"

#include <gtest/gtest.h>

/* the game's side of the module, replaced by values the tests set */
namespace {

int32_t TestGameLevel{OPPONENT_TYPE_EXPERT};
int32_t TestSettingsCheating{COMPUTER_CHEATING_LEVEL_INSUFFERABLE};
bool TestPerTeamAllowed{true};

}  // namespace

int32_t AiDifficulty_GetGameLevel() { return TestGameLevel; }
void AiDifficulty_SetGameLevel(int32_t level) { TestGameLevel = level; }
int32_t AiDifficulty_GetSettingsGameCheating() { return TestSettingsCheating; }
bool AiDifficulty_IsPerTeamAllowed() { return TestPerTeamAllowed; }

class AiDifficultyTest : public ::testing::Test {
protected:
    void SetUp() override {
        TestGameLevel = OPPONENT_TYPE_EXPERT;
        TestSettingsCheating = COMPUTER_CHEATING_LEVEL_INSUFFERABLE;
        TestPerTeamAllowed = true;

        AiDifficulty_InitDefaults();
    }
};

TEST_F(AiDifficultyTest, TeamsFollowTheGameByDefault) {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        EXPECT_EQ(AiDifficulty_GetLevel(team), OPPONENT_TYPE_EXPERT);
        EXPECT_EQ(AiDifficulty_GetCheating(team), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);
        EXPECT_EQ(AiDifficulty_GetTeamLevel(team), AI_DIFFICULTY_GAME);
        EXPECT_EQ(AiDifficulty_GetTeamCheating(team), AI_DIFFICULTY_GAME);
    }
}

TEST_F(AiDifficultyTest, TheGameValueIsLive) {
    TestGameLevel = OPPONENT_TYPE_GOD;

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_GREEN), OPPONENT_TYPE_GOD);

    AiDifficulty_SetTeamLevel(PLAYER_TEAM_GREEN, OPPONENT_TYPE_AVERAGE);
    TestGameLevel = OPPONENT_TYPE_CLUELESS;

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_GREEN), OPPONENT_TYPE_AVERAGE);
    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_RED), OPPONENT_TYPE_CLUELESS);
}

TEST_F(AiDifficultyTest, OwnValuesReplaceTheGameValues) {
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_BLUE, OPPONENT_TYPE_GOD);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_BLUE, COMPUTER_CHEATING_LEVEL_NONE);

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_BLUE), OPPONENT_TYPE_GOD);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_BLUE), COMPUTER_CHEATING_LEVEL_NONE);
    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_RED), OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_RED), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    /* a level of none is a real value: Clueless is 0 */
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_BLUE, OPPONENT_TYPE_CLUELESS);

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_BLUE), OPPONENT_TYPE_CLUELESS);

    AiDifficulty_SetTeamLevel(PLAYER_TEAM_BLUE, AI_DIFFICULTY_GAME);

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_BLUE), OPPONENT_TYPE_EXPERT);
}

TEST_F(AiDifficultyTest, ValuesOutOfRangeFallBackToTheGame) {
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_RED, 17);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_RED, -5);

    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_RED), AI_DIFFICULTY_GAME);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_RED), AI_DIFFICULTY_GAME);

    /* teams that are not computer teams of the game have the game's values */
    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_ALIEN), OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(AiDifficulty_GetLevel(-1), OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_MAX + 3), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    AiDifficulty_SetTeamLevel(PLAYER_TEAM_ALIEN, OPPONENT_TYPE_GOD);

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_ALIEN), OPPONENT_TYPE_EXPERT);
}

TEST_F(AiDifficultyTest, NetworkGamesUseTheGameValues) {
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_GRAY, OPPONENT_TYPE_GOD);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_GRAY, COMPUTER_CHEATING_LEVEL_NONE);

    TestPerTeamAllowed = false;

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_GRAY), OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_GRAY), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    /* the choice is kept for the save file */
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_GRAY), OPPONENT_TYPE_GOD);
}

TEST_F(AiDifficultyTest, OlderSavesTakeTheCheatingLevelOfTheSettings) {
    TestSettingsCheating = COMPUTER_CHEATING_LEVEL_SHAMELESS;

    AiDifficulty_InitDefaults();

    EXPECT_EQ(AiDifficulty_GetGameCheating(), COMPUTER_CHEATING_LEVEL_SHAMELESS);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_RED), COMPUTER_CHEATING_LEVEL_SHAMELESS);

    /* and the game keeps it when the settings change */
    TestSettingsCheating = COMPUTER_CHEATING_LEVEL_NONE;

    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_RED), COMPUTER_CHEATING_LEVEL_SHAMELESS);
}

TEST_F(AiDifficultyTest, SaveAndLoadKeepEverything) {
    AiDifficulty_SetGameCheating(COMPUTER_CHEATING_LEVEL_TOLERABLE);
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_GREEN, OPPONENT_TYPE_GOD);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_INDIGO, COMPUTER_CHEATING_LEVEL_NONE);
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_YELLOW, OPPONENT_TYPE_CLUELESS);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_YELLOW, COMPUTER_CHEATING_LEVEL_SHAMELESS);

    const std::string text = AiDifficulty_SaveState();

    TestSettingsCheating = COMPUTER_CHEATING_LEVEL_NONE;
    AiDifficulty_InitDefaults();

    ASSERT_TRUE(AiDifficulty_LoadState(text));

    EXPECT_EQ(AiDifficulty_GetGameCheating(), COMPUTER_CHEATING_LEVEL_TOLERABLE);
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_GREEN), OPPONENT_TYPE_GOD);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_GREEN), AI_DIFFICULTY_GAME);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_INDIGO), COMPUTER_CHEATING_LEVEL_NONE);
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_YELLOW), OPPONENT_TYPE_CLUELESS);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_YELLOW), COMPUTER_CHEATING_LEVEL_SHAMELESS);
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_RED), AI_DIFFICULTY_GAME);
}

TEST_F(AiDifficultyTest, DamagedStateGivesTheDefaults) {
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_RED, OPPONENT_TYPE_GOD);

    EXPECT_FALSE(AiDifficulty_LoadState("{not json"));
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_RED), AI_DIFFICULTY_GAME);

    /* unknown or wrong values are skipped, the others are kept */
    ASSERT_TRUE(AiDifficulty_LoadState(
        R"({"game_cheating": 1, "teams": {"2": {"level": 99, "cheating": 2}, "3": "x", "9": {"level": 1}}})"));

    EXPECT_EQ(AiDifficulty_GetGameCheating(), COMPUTER_CHEATING_LEVEL_TOLERABLE);
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_GREEN), AI_DIFFICULTY_GAME);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_GREEN), COMPUTER_CHEATING_LEVEL_SHAMELESS);
    EXPECT_EQ(AiDifficulty_GetTeamLevel(PLAYER_TEAM_BLUE), AI_DIFFICULTY_GAME);

    /* a text of an older game without the cheating level takes the setting */
    TestSettingsCheating = COMPUTER_CHEATING_LEVEL_SHAMELESS;

    ASSERT_TRUE(AiDifficulty_LoadState("{}"));
    EXPECT_EQ(AiDifficulty_GetGameCheating(), COMPUTER_CHEATING_LEVEL_SHAMELESS);
}

TEST_F(AiDifficultyTest, ChoicesStartAtGame) {
    EXPECT_EQ(AiDifficulty_ToChoice(AI_DIFFICULTY_GAME), 0);
    EXPECT_EQ(AiDifficulty_ToChoice(OPPONENT_TYPE_GOD), 6);
    EXPECT_EQ(AiDifficulty_FromChoice(0), AI_DIFFICULTY_GAME);
    EXPECT_EQ(AiDifficulty_FromChoice(1), OPPONENT_TYPE_CLUELESS);
}
