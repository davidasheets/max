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

#include "ai.hpp"
#include "aidifficulty.hpp"
#include "menu.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"

/* the settings of the levels and cheating levels of the computer teams of a new custom game, 0 is "Game" */
static const char* const AiDifficulty_LevelSettings[PLAYER_TEAM_ALIEN] = {
    "red_team_computer_level",    "green_team_computer_level",  "blue_team_computer_level",
    "gray_team_computer_level",   "yellow_team_computer_level", "orange_team_computer_level",
    "purple_team_computer_level", "indigo_team_computer_level"};

static const char* const AiDifficulty_CheatingSettings[PLAYER_TEAM_ALIEN] = {
    "red_team_computer_cheating",    "green_team_computer_cheating",  "blue_team_computer_cheating",
    "gray_team_computer_cheating",   "yellow_team_computer_cheating", "orange_team_computer_cheating",
    "purple_team_computer_cheating", "indigo_team_computer_cheating"};

int32_t AiDifficulty_GetGameLevel() {
    return std::clamp(ResourceManager_GetSettings()->GetNumericValue("opponent"),
                      static_cast<int32_t>(OPPONENT_TYPE_CLUELESS), static_cast<int32_t>(OPPONENT_TYPE_GOD));
}

void AiDifficulty_SetGameLevel(int32_t level) {
    ResourceManager_GetSettings()->SetNumericValue(
        "opponent",
        std::clamp(level, static_cast<int32_t>(OPPONENT_TYPE_CLUELESS), static_cast<int32_t>(OPPONENT_TYPE_GOD)));
}

int32_t AiDifficulty_GetSettingsGameCheating() {
    return std::clamp(ResourceManager_GetSettings()->GetNumericValue("computer_cheating"),
                      static_cast<int32_t>(COMPUTER_CHEATING_LEVEL_NONE),
                      static_cast<int32_t>(AI_DIFFICULTY_CHEATING_BY_LEVEL));
}

void AiDifficulty_SetSettingsGameCheating(int32_t cheating) {
    ResourceManager_GetSettings()->SetNumericValue(
        "computer_cheating", std::clamp(cheating, static_cast<int32_t>(COMPUTER_CHEATING_LEVEL_NONE),
                                        static_cast<int32_t>(AI_DIFFICULTY_CHEATING_BY_LEVEL)));
}

bool AiDifficulty_IsPerTeamAllowed() { return !Remote_IsNetworkGame; }

int32_t AiDifficulty_GetSettingsLevel(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return AI_DIFFICULTY_GAME;
    }

    const int32_t level =
        AiDifficulty_FromChoice(ResourceManager_GetSettings()->GetNumericValue(AiDifficulty_LevelSettings[team]));

    return level >= OPPONENT_TYPE_CLUELESS && level <= OPPONENT_TYPE_GOD ? level : AI_DIFFICULTY_GAME;
}

int32_t AiDifficulty_GetSettingsCheating(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return AI_DIFFICULTY_GAME;
    }

    const int32_t cheating =
        AiDifficulty_FromChoice(ResourceManager_GetSettings()->GetNumericValue(AiDifficulty_CheatingSettings[team]));

    return cheating >= COMPUTER_CHEATING_LEVEL_NONE && cheating <= AI_DIFFICULTY_CHEATING_BY_LEVEL ? cheating
                                                                                                   : AI_DIFFICULTY_GAME;
}

void AiDifficulty_SetSettingsLevel(int32_t team, int32_t level) {
    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
        ResourceManager_GetSettings()->SetNumericValue(
            AiDifficulty_LevelSettings[team],
            level >= OPPONENT_TYPE_CLUELESS && level <= OPPONENT_TYPE_GOD ? AiDifficulty_ToChoice(level) : 0);
    }
}

void AiDifficulty_SetSettingsCheating(int32_t team, int32_t cheating) {
    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
        ResourceManager_GetSettings()->SetNumericValue(
            AiDifficulty_CheatingSettings[team],
            cheating >= COMPUTER_CHEATING_LEVEL_NONE && cheating <= AI_DIFFICULTY_CHEATING_BY_LEVEL
                ? AiDifficulty_ToChoice(cheating)
                : 0);
    }
}

void AiDifficulty_Init() {
    AiDifficulty_InitDefaults();

    if (Ai_IsCustomGameSetup()) {
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            /* the choices of a team that is not a computer player (any more) are not used */
            if (ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[team]) == TEAM_TYPE_COMPUTER) {
                AiDifficulty_SetTeamLevel(team, AiDifficulty_GetSettingsLevel(team));
                AiDifficulty_SetTeamCheating(team, AiDifficulty_GetSettingsCheating(team));
            }
        }
    }
}

const char* AiDifficulty_GetLevelName(int32_t level) {
    switch (level) {
        case OPPONENT_TYPE_CLUELESS:
            return _(a24d);
        case OPPONENT_TYPE_APPRENTICE:
            return _(37b7);
        case OPPONENT_TYPE_AVERAGE:
            return _(bb85);
        case OPPONENT_TYPE_EXPERT:
            return _(b663);
        case OPPONENT_TYPE_MASTER:
            return _(ab89);
        case OPPONENT_TYPE_GOD:
            return _(c7e3);
        default:
            return _(dee8);
    }
}

const char* AiDifficulty_GetCheatingName(int32_t cheating) {
    switch (cheating) {
        case COMPUTER_CHEATING_LEVEL_NONE:
            return _(dee9);
        case COMPUTER_CHEATING_LEVEL_TOLERABLE:
            return _(deea);
        case COMPUTER_CHEATING_LEVEL_SHAMELESS:
            return _(deeb);
        case COMPUTER_CHEATING_LEVEL_INSUFFERABLE:
            return _(deec);
        case AI_DIFFICULTY_CHEATING_BY_LEVEL:
            return _(def9);
        default:
            return _(dee8);
    }
}
