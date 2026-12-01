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

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {

/* what is set for each computer team, AI_DIFFICULTY_GAME for the values of the game */
std::array<int32_t, PLAYER_TEAM_ALIEN> AiDifficulty_Levels;
std::array<int32_t, PLAYER_TEAM_ALIEN> AiDifficulty_Cheatings;

/* the cheating level of the game */
int32_t AiDifficulty_GameCheating{COMPUTER_CHEATING_LEVEL_INSUFFERABLE};

[[nodiscard]] bool AiDifficulty_IsTeam(int32_t team) { return team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN; }

[[nodiscard]] int32_t AiDifficulty_ClampLevel(int32_t level) {
    return level >= OPPONENT_TYPE_CLUELESS && level <= OPPONENT_TYPE_GOD ? level : AI_DIFFICULTY_GAME;
}

[[nodiscard]] int32_t AiDifficulty_ClampCheating(int32_t cheating) {
    return cheating >= COMPUTER_CHEATING_LEVEL_NONE && cheating <= COMPUTER_CHEATING_LEVEL_INSUFFERABLE
               ? cheating
               : AI_DIFFICULTY_GAME;
}

}  // namespace

int32_t AiDifficulty_GetLevel(int32_t team) {
    if (AiDifficulty_IsTeam(team) && AiDifficulty_Levels[team] != AI_DIFFICULTY_GAME &&
        AiDifficulty_IsPerTeamAllowed()) {
        return AiDifficulty_Levels[team];
    }

    return AiDifficulty_GetGameLevel();
}

int32_t AiDifficulty_GetCheating(int32_t team) {
    if (AiDifficulty_IsTeam(team) && AiDifficulty_Cheatings[team] != AI_DIFFICULTY_GAME &&
        AiDifficulty_IsPerTeamAllowed()) {
        return AiDifficulty_Cheatings[team];
    }

    return AiDifficulty_GameCheating;
}

int32_t AiDifficulty_GetGameCheating() { return AiDifficulty_GameCheating; }

void AiDifficulty_SetGameCheating(int32_t cheating) {
    AiDifficulty_GameCheating = std::clamp(cheating, static_cast<int32_t>(COMPUTER_CHEATING_LEVEL_NONE),
                                           static_cast<int32_t>(COMPUTER_CHEATING_LEVEL_INSUFFERABLE));
}

int32_t AiDifficulty_GetTeamLevel(int32_t team) {
    return AiDifficulty_IsTeam(team) ? AiDifficulty_Levels[team] : AI_DIFFICULTY_GAME;
}

int32_t AiDifficulty_GetTeamCheating(int32_t team) {
    return AiDifficulty_IsTeam(team) ? AiDifficulty_Cheatings[team] : AI_DIFFICULTY_GAME;
}

void AiDifficulty_SetTeamLevel(int32_t team, int32_t level) {
    if (AiDifficulty_IsTeam(team)) {
        AiDifficulty_Levels[team] = AiDifficulty_ClampLevel(level);
    }
}

void AiDifficulty_SetTeamCheating(int32_t team, int32_t cheating) {
    if (AiDifficulty_IsTeam(team)) {
        AiDifficulty_Cheatings[team] = AiDifficulty_ClampCheating(cheating);
    }
}

void AiDifficulty_InitDefaults() {
    AiDifficulty_Levels.fill(AI_DIFFICULTY_GAME);
    AiDifficulty_Cheatings.fill(AI_DIFFICULTY_GAME);

    AiDifficulty_SetGameCheating(AiDifficulty_GetSettingsGameCheating());
}

std::string AiDifficulty_SaveState() {
    json data;

    data["game_cheating"] = AiDifficulty_GameCheating;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiDifficulty_Levels[team] != AI_DIFFICULTY_GAME || AiDifficulty_Cheatings[team] != AI_DIFFICULTY_GAME) {
            json& entry = data["teams"][std::to_string(team + 1)];

            if (AiDifficulty_Levels[team] != AI_DIFFICULTY_GAME) {
                entry["level"] = AiDifficulty_Levels[team];
            }

            if (AiDifficulty_Cheatings[team] != AI_DIFFICULTY_GAME) {
                entry["cheating"] = AiDifficulty_Cheatings[team];
            }
        }
    }

    return data.dump();
}

bool AiDifficulty_LoadState(const std::string& text) {
    AiDifficulty_InitDefaults();

    try {
        const json data = json::parse(text);

        if (data.is_object()) {
            if (data.contains("game_cheating") && data["game_cheating"].is_number_integer()) {
                AiDifficulty_SetGameCheating(data["game_cheating"].get<int32_t>());
            }

            if (data.contains("teams") && data["teams"].is_object()) {
                for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
                    const std::string key = std::to_string(team + 1);

                    if (!data["teams"].contains(key) || !data["teams"][key].is_object()) {
                        continue;
                    }

                    const json& entry = data["teams"][key];

                    if (entry.contains("level") && entry["level"].is_number_integer()) {
                        AiDifficulty_SetTeamLevel(team, entry["level"].get<int32_t>());
                    }

                    if (entry.contains("cheating") && entry["cheating"].is_number_integer()) {
                        AiDifficulty_SetTeamCheating(team, entry["cheating"].get<int32_t>());
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("AI difficulty state is damaged (%s).", e.what());

        AiDifficulty_InitDefaults();

        return false;
    }

    return true;
}
