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
int32_t TestSettingsCheating{AI_DIFFICULTY_CHEATING_BY_LEVEL};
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
        TestSettingsCheating = AI_DIFFICULTY_CHEATING_BY_LEVEL;
        TestPerTeamAllowed = true;

        AiDifficulty_InitDefaults();
    }
};

TEST_F(AiDifficultyTest, TeamsFollowTheGameByDefault) {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        EXPECT_EQ(AiDifficulty_GetLevel(team), OPPONENT_TYPE_EXPERT);
        EXPECT_EQ(AiDifficulty_GetCheating(team), AI_DIFFICULTY_CHEATING_BY_LEVEL);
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
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_RED), AI_DIFFICULTY_CHEATING_BY_LEVEL);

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
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_MAX + 3), AI_DIFFICULTY_CHEATING_BY_LEVEL);

    AiDifficulty_SetTeamLevel(PLAYER_TEAM_ALIEN, OPPONENT_TYPE_GOD);

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_ALIEN), OPPONENT_TYPE_EXPERT);
}

TEST_F(AiDifficultyTest, NetworkGamesUseTheGameValues) {
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_GRAY, OPPONENT_TYPE_GOD);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_GRAY, COMPUTER_CHEATING_LEVEL_NONE);

    TestPerTeamAllowed = false;

    EXPECT_EQ(AiDifficulty_GetLevel(PLAYER_TEAM_GRAY), OPPONENT_TYPE_EXPERT);
    EXPECT_EQ(AiDifficulty_GetCheating(PLAYER_TEAM_GRAY), AI_DIFFICULTY_CHEATING_BY_LEVEL);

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

/* the cheats as the original game decided them, with the cheating level Insufferable and the level of the computer */
static bool OriginalCheat(int32_t level, const AiCheat& cheat) {
    if (&cheat == &AI_CHEAT_THREAT_MAP) {
        return level >= OPPONENT_TYPE_MASTER;
    }

    if (&cheat == &AI_CHEAT_KNOWN_MINES) {
        return level >= OPPONENT_TYPE_EXPERT;
    }

    return true;
}

TEST_F(AiDifficultyTest, ByLevelIsTheOriginalGamesCheats) {
    for (int32_t level = OPPONENT_TYPE_CLUELESS; level <= OPPONENT_TYPE_GOD; ++level) {
        TestGameLevel = level;

        for (const AiCheat* cheat :
             {&AI_CHEAT_THREAT_MAP, &AI_CHEAT_ONE_TARGET, &AI_CHEAT_TARGET_BY_BUILDINGS, &AI_CHEAT_KNOWN_MINES}) {
            EXPECT_EQ(AiDifficulty_HasCheat(PLAYER_TEAM_RED, *cheat), OriginalCheat(level, *cheat))
                << "level " << level << " cheat " << cheat->cheating << "/" << cheat->level;
        }
    }

    /* an Average has none of the level gated ones, an Expert the mines, a Master the threat map as well */
    TestGameLevel = OPPONENT_TYPE_AVERAGE;

    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_RED, AI_CHEAT_THREAT_MAP));
    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_RED, AI_CHEAT_KNOWN_MINES));

    TestGameLevel = OPPONENT_TYPE_EXPERT;

    EXPECT_TRUE(AiDifficulty_HasCheat(PLAYER_TEAM_RED, AI_CHEAT_KNOWN_MINES));
    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_RED, AI_CHEAT_THREAT_MAP));
}

TEST_F(AiDifficultyTest, ExplicitCheatingIgnoresTheLevel) {
    for (int32_t level = OPPONENT_TYPE_CLUELESS; level <= OPPONENT_TYPE_GOD; ++level) {
        TestGameLevel = level;

        for (int32_t cheating = COMPUTER_CHEATING_LEVEL_NONE; cheating <= COMPUTER_CHEATING_LEVEL_INSUFFERABLE;
             ++cheating) {
            AiDifficulty_SetTeamCheating(PLAYER_TEAM_BLUE, cheating);

            EXPECT_EQ(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_THREAT_MAP),
                      cheating >= COMPUTER_CHEATING_LEVEL_SHAMELESS);
            EXPECT_EQ(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_ONE_TARGET),
                      cheating >= COMPUTER_CHEATING_LEVEL_INSUFFERABLE);
            EXPECT_EQ(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_TARGET_BY_BUILDINGS),
                      cheating >= COMPUTER_CHEATING_LEVEL_SHAMELESS);
            EXPECT_EQ(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_KNOWN_MINES),
                      cheating >= COMPUTER_CHEATING_LEVEL_TOLERABLE);
        }
    }

    /* an Average on Shameless has the threat map and the mines, an Expert on None nothing */
    TestGameLevel = OPPONENT_TYPE_AVERAGE;
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_BLUE, COMPUTER_CHEATING_LEVEL_SHAMELESS);

    EXPECT_TRUE(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_THREAT_MAP));
    EXPECT_TRUE(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_KNOWN_MINES));

    TestGameLevel = OPPONENT_TYPE_EXPERT;
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_BLUE, COMPUTER_CHEATING_LEVEL_NONE);

    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_KNOWN_MINES));
    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_BLUE, AI_CHEAT_ONE_TARGET));
}

TEST_F(AiDifficultyTest, ByLevelOfATeamUsesTheLevelOfTheTeam) {
    AiDifficulty_SetGameCheating(COMPUTER_CHEATING_LEVEL_NONE);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_GREEN, AI_DIFFICULTY_CHEATING_BY_LEVEL);
    AiDifficulty_SetTeamLevel(PLAYER_TEAM_GREEN, OPPONENT_TYPE_GOD);

    EXPECT_TRUE(AiDifficulty_HasCheat(PLAYER_TEAM_GREEN, AI_CHEAT_THREAT_MAP));
    EXPECT_FALSE(AiDifficulty_HasCheat(PLAYER_TEAM_RED, AI_CHEAT_KNOWN_MINES));
}

TEST_F(AiDifficultyTest, SavesBeforeByLevelKeepTheirDefault) {
    /* the old default 3 (the only value of the original game) becomes By level, other values keep their number */
    ASSERT_TRUE(
        AiDifficulty_LoadState(R"({"game_cheating": 3, "teams": {"2": {"cheating": 3}, "3": {"cheating": 2}}})"));

    EXPECT_EQ(AiDifficulty_GetGameCheating(), AI_DIFFICULTY_CHEATING_BY_LEVEL);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_GREEN), AI_DIFFICULTY_CHEATING_BY_LEVEL);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_BLUE), COMPUTER_CHEATING_LEVEL_SHAMELESS);

    /* with the marker a 3 is Insufferable, and the new saves have it */
    ASSERT_TRUE(AiDifficulty_LoadState(R"({"cheating_mode": 2, "game_cheating": 3, "teams": {"2": {"cheating": 4}}})"));

    EXPECT_EQ(AiDifficulty_GetGameCheating(), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_GREEN), AI_DIFFICULTY_CHEATING_BY_LEVEL);

    AiDifficulty_SetGameCheating(AI_DIFFICULTY_CHEATING_BY_LEVEL);
    AiDifficulty_SetTeamCheating(PLAYER_TEAM_RED, COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    const std::string text = AiDifficulty_SaveState();

    EXPECT_NE(text.find("\"cheating_mode\":2"), std::string::npos);

    ASSERT_TRUE(AiDifficulty_LoadState(text));

    EXPECT_EQ(AiDifficulty_GetGameCheating(), AI_DIFFICULTY_CHEATING_BY_LEVEL);
    EXPECT_EQ(AiDifficulty_GetTeamCheating(PLAYER_TEAM_RED), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    /* a block of an older save without the cheating of the game follows the setting, which is By level */
    ASSERT_TRUE(AiDifficulty_LoadState("{}"));
    EXPECT_EQ(AiDifficulty_GetGameCheating(), AI_DIFFICULTY_CHEATING_BY_LEVEL);
}

TEST_F(AiDifficultyTest, CheatingChoicesStepInTheOrderOfTheScreens) {
    /* the game: By level, None, Tolerable, Shameless, Insufferable, and around */
    int32_t value = AI_DIFFICULTY_CHEATING_BY_LEVEL;
    const int32_t order[]{COMPUTER_CHEATING_LEVEL_NONE, COMPUTER_CHEATING_LEVEL_TOLERABLE,
                          COMPUTER_CHEATING_LEVEL_SHAMELESS, COMPUTER_CHEATING_LEVEL_INSUFFERABLE,
                          AI_DIFFICULTY_CHEATING_BY_LEVEL};

    for (const int32_t expected : order) {
        value = AiDifficulty_StepCheating(value, 1, false);

        EXPECT_EQ(value, expected);
    }

    EXPECT_EQ(AiDifficulty_StepCheating(AI_DIFFICULTY_CHEATING_BY_LEVEL, -1, false),
              COMPUTER_CHEATING_LEVEL_INSUFFERABLE);

    /* a team has Game before By level */
    EXPECT_EQ(AiDifficulty_StepCheating(AI_DIFFICULTY_GAME, 1, true), AI_DIFFICULTY_CHEATING_BY_LEVEL);
    EXPECT_EQ(AiDifficulty_StepCheating(COMPUTER_CHEATING_LEVEL_INSUFFERABLE, 1, true), AI_DIFFICULTY_GAME);
    EXPECT_EQ(AiDifficulty_StepCheating(AI_DIFFICULTY_GAME, -1, true), COMPUTER_CHEATING_LEVEL_INSUFFERABLE);
    EXPECT_EQ(AiDifficulty_StepCheating(AI_DIFFICULTY_CHEATING_BY_LEVEL, -1, true), AI_DIFFICULTY_GAME);
}

TEST(AiDifficultyCheat, ByLevelRuleIsPure) {
    EXPECT_TRUE(AiDifficulty_IsCheatOn(AI_DIFFICULTY_CHEATING_BY_LEVEL, OPPONENT_TYPE_EXPERT, AI_CHEAT_KNOWN_MINES));
    EXPECT_FALSE(AiDifficulty_IsCheatOn(AI_DIFFICULTY_CHEATING_BY_LEVEL, OPPONENT_TYPE_AVERAGE, AI_CHEAT_KNOWN_MINES));
    EXPECT_TRUE(
        AiDifficulty_IsCheatOn(COMPUTER_CHEATING_LEVEL_TOLERABLE, OPPONENT_TYPE_CLUELESS, AI_CHEAT_KNOWN_MINES));
    EXPECT_FALSE(AiDifficulty_IsCheatOn(COMPUTER_CHEATING_LEVEL_NONE, OPPONENT_TYPE_GOD, AI_CHEAT_KNOWN_MINES));
}
