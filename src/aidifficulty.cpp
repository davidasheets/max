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

/* the cheating of the game */
int32_t AiDifficulty_GameCheating{AI_DIFFICULTY_CHEATING_BY_LEVEL};

/* the value "cheating_mode" of the save block: the cheating levels are independent of the level of the computer player
 * and "By level" is a choice of its own. A block without it (saved before) has the cheating levels that depended on
 * the level, which is only the default Insufferable (3) in the games of the original rules.
 */
constexpr int32_t AiDifficulty_CheatingMode{2};

[[nodiscard]] bool AiDifficulty_IsTeam(int32_t team) { return team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN; }

[[nodiscard]] int32_t AiDifficulty_ClampLevel(int32_t level) {
    return level >= OPPONENT_TYPE_CLUELESS && level <= OPPONENT_TYPE_GOD ? level : AI_DIFFICULTY_GAME;
}

[[nodiscard]] int32_t AiDifficulty_ClampCheating(int32_t cheating) {
    return cheating >= COMPUTER_CHEATING_LEVEL_NONE && cheating <= AI_DIFFICULTY_CHEATING_BY_LEVEL ? cheating
                                                                                                   : AI_DIFFICULTY_GAME;
}

/* a cheating value of a block without "cheating_mode": Insufferable was what the game did by level */
[[nodiscard]] int32_t AiDifficulty_ConvertOldCheating(int32_t cheating) {
    return cheating == COMPUTER_CHEATING_LEVEL_INSUFFERABLE ? AI_DIFFICULTY_CHEATING_BY_LEVEL : cheating;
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

bool AiDifficulty_HasCheat(int32_t team, const AiCheat& cheat) {
    return AiDifficulty_IsCheatOn(AiDifficulty_GetCheating(team), AiDifficulty_GetLevel(team), cheat);
}

int32_t AiDifficulty_StepCheating(int32_t value, int32_t direction, bool with_game) {
    const std::array<int32_t, 6> order{AI_DIFFICULTY_GAME,
                                       AI_DIFFICULTY_CHEATING_BY_LEVEL,
                                       COMPUTER_CHEATING_LEVEL_NONE,
                                       COMPUTER_CHEATING_LEVEL_TOLERABLE,
                                       COMPUTER_CHEATING_LEVEL_SHAMELESS,
                                       COMPUTER_CHEATING_LEVEL_INSUFFERABLE};
    const int32_t first = with_game ? 0 : 1;
    const int32_t count = static_cast<int32_t>(order.size()) - first;

    int32_t index = first;

    for (int32_t i = first; i < static_cast<int32_t>(order.size()); ++i) {
        if (order[i] == value) {
            index = i;
        }
    }

    return order[first + ((index - first) + (direction < 0 ? count - 1 : 1)) % count];
}

int32_t AiDifficulty_GetGameCheating() { return AiDifficulty_GameCheating; }

void AiDifficulty_SetGameCheating(int32_t cheating) {
    AiDifficulty_GameCheating = std::clamp(cheating, static_cast<int32_t>(COMPUTER_CHEATING_LEVEL_NONE),
                                           static_cast<int32_t>(AI_DIFFICULTY_CHEATING_BY_LEVEL));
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

    data["cheating_mode"] = AiDifficulty_CheatingMode;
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
            const bool is_old = !(data.contains("cheating_mode") && data["cheating_mode"].is_number_integer() &&
                                  data["cheating_mode"].get<int32_t>() >= AiDifficulty_CheatingMode);

            if (data.contains("game_cheating") && data["game_cheating"].is_number_integer()) {
                const int32_t cheating = data["game_cheating"].get<int32_t>();

                AiDifficulty_SetGameCheating(is_old ? AiDifficulty_ConvertOldCheating(cheating) : cheating);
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
                        const int32_t cheating = entry["cheating"].get<int32_t>();

                        AiDifficulty_SetTeamCheating(team,
                                                     is_old ? AiDifficulty_ConvertOldCheating(cheating) : cheating);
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
