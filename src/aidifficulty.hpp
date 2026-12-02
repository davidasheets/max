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

#ifndef AIDIFFICULTY_HPP
#define AIDIFFICULTY_HPP

#include <cstdint>
#include <string>

#include "enums.hpp"

/* The level (OPPONENT_TYPE_CLUELESS .. OPPONENT_TYPE_GOD) and the cheating (COMPUTER_CHEATING_LEVEL_NONE ..
 * COMPUTER_CHEATING_LEVEL_INSUFFERABLE, or AI_DIFFICULTY_CHEATING_BY_LEVEL) of every computer player.
 *
 * A game has one level, the setting "opponent" (chosen in the Options Menu, saved in the header of the save file), and
 * one cheating choice, which is the setting "computer_cheating" at the start of the game (the Cheating choice of the
 * Options Menu) and is kept in the save file from then on.
 *
 * The cheating choices None .. Insufferable are independent of the level: a cheat is on when the cheating level has
 * reached the one the cheat needs. "By level" is the cheating of the original game: the cheats of Insufferable that
 * the level of the computer player allows (an Average has none, an Expert knows the mines and greenhouses and keeps one
 * target, a Master or God also sees all defenses). Each computer team can have a level and a cheating level of
 * its own, or AI_DIFFICULTY_GAME for "the game's". Everything that decides what a computer team does or gets asks for
 * the values of that team here, not for the settings.
 *
 * The values of a game are kept in its save files. New custom and hot seat games take them from the settings (the
 * choices of the Choose Player screen), every other game, and every network game, uses the game's values for all teams.
 */

/* "the game's value": the team uses the level or cheating level of the game */
constexpr int32_t AI_DIFFICULTY_GAME{-1};

/* Cheating levels were removed from gameplay upstream (computers no longer cheat); kept as constants for save/UI/test
 * compatibility.
 */
enum : int32_t {
    COMPUTER_CHEATING_LEVEL_NONE = 0,
    COMPUTER_CHEATING_LEVEL_TOLERABLE = 1,
    COMPUTER_CHEATING_LEVEL_SHAMELESS = 2,
    COMPUTER_CHEATING_LEVEL_INSUFFERABLE = 3
};

constexpr int32_t AI_DIFFICULTY_LEVEL_COUNT{OPPONENT_TYPE_GOD + 1};
/* the cheating choice that follows the level, the default of the game and of every team */
constexpr int32_t AI_DIFFICULTY_CHEATING_BY_LEVEL{COMPUTER_CHEATING_LEVEL_INSUFFERABLE + 1};
/* the number of cheating choices (without "Game") */
constexpr int32_t AI_DIFFICULTY_CHEATING_COUNT{AI_DIFFICULTY_CHEATING_BY_LEVEL + 1};

/* The cheats of the computer players: the cheating level they need and, for "By level", the level of the computer
 * player they need (what the original game decided). Used with AiDifficulty_HasCheat.
 */
struct AiCheat {
    int32_t cheating;
    int32_t level;
};

/* every enemy unit that can attack is on the threat map the computer attacks with */
constexpr AiCheat AI_CHEAT_THREAT_MAP{COMPUTER_CHEATING_LEVEL_SHAMELESS, OPPONENT_TYPE_MASTER};
/* the computer keeps one target team */
constexpr AiCheat AI_CHEAT_ONE_TARGET{COMPUTER_CHEATING_LEVEL_INSUFFERABLE, OPPONENT_TYPE_CLUELESS};
/* the computer picks its target team by the buildings of the teams */
constexpr AiCheat AI_CHEAT_TARGET_BY_BUILDINGS{COMPUTER_CHEATING_LEVEL_SHAMELESS, OPPONENT_TYPE_CLUELESS};
/* the computer knows the enemy mines and greenhouses */
constexpr AiCheat AI_CHEAT_KNOWN_MINES{COMPUTER_CHEATING_LEVEL_TOLERABLE, OPPONENT_TYPE_EXPERT};

/* Is a cheat on for a computer player with the cheating choice \p cheating and the level \p level: by level, when the
 * level is high enough for the cheat; with a cheating level, when the level has reached the one the cheat needs,
 * whatever the level of the computer player is.
 */
[[nodiscard]] constexpr bool AiDifficulty_IsCheatOn(int32_t cheating, int32_t level, const AiCheat& cheat) {
    return cheating == AI_DIFFICULTY_CHEATING_BY_LEVEL
               ? level >= cheat.level && COMPUTER_CHEATING_LEVEL_INSUFFERABLE >= cheat.cheating
               : cheating >= cheat.cheating;
}

/* The values of a team as the screens choose them: 0 is "Game", 1 the first level or cheating level and so on. The
 * settings and the selectors of the screens use these, the code uses AI_DIFFICULTY_GAME and the levels.
 */
[[nodiscard]] constexpr int32_t AiDifficulty_FromChoice(int32_t choice) { return choice - 1; }
[[nodiscard]] constexpr int32_t AiDifficulty_ToChoice(int32_t value) { return value + 1; }

/* What the game provides, defined in aidifficultygame.cpp (the unit tests define their own). */

/* the level of the game, the setting "opponent" within its range */
[[nodiscard]] int32_t AiDifficulty_GetGameLevel();
/* changes the level of the game (the setting "opponent") */
void AiDifficulty_SetGameLevel(int32_t level);
/* the setting "computer_cheating" within its range (AI_DIFFICULTY_CHEATING_BY_LEVEL by default) */
[[nodiscard]] int32_t AiDifficulty_GetSettingsGameCheating();
/* changes the setting "computer_cheating", the cheating of the next game (not of the game being played) */
void AiDifficulty_SetSettingsGameCheating(int32_t cheating);
/* false in network games: all computer players play with the values of the game there, as the game state has to be the
 * same on every machine
 */
[[nodiscard]] bool AiDifficulty_IsPerTeamAllowed();

/* The level of computer team \p team: its own, or the level of the game. Teams that are not computer players (and teams
 * outside the range) have the level of the game.
 */
[[nodiscard]] int32_t AiDifficulty_GetLevel(int32_t team);
/* the cheating choice of computer team \p team: its own, or the cheating of the game (0 .. 3 or
 * AI_DIFFICULTY_CHEATING_BY_LEVEL)
 */
[[nodiscard]] int32_t AiDifficulty_GetCheating(int32_t team);
/* does computer team \p team have the cheat \p cheat: its cheating choice and level decide */
[[nodiscard]] bool AiDifficulty_HasCheat(int32_t team, const AiCheat& cheat);

/* The next cheating choice in the order the screens show them: Game (only when \p with_game), By level, None,
 * Tolerable, Shameless, Insufferable, and around; \p direction is 1 or -1.
 */
[[nodiscard]] int32_t AiDifficulty_StepCheating(int32_t value, int32_t direction, bool with_game);

/* the cheating of the game, which is what the teams without a value of their own use */
[[nodiscard]] int32_t AiDifficulty_GetGameCheating();
void AiDifficulty_SetGameCheating(int32_t cheating);

/* what is set for \p team: AI_DIFFICULTY_GAME or a level, whatever the network state is */
[[nodiscard]] int32_t AiDifficulty_GetTeamLevel(int32_t team);
[[nodiscard]] int32_t AiDifficulty_GetTeamCheating(int32_t team);
/* AI_DIFFICULTY_GAME or a value within the range, anything else is dropped to AI_DIFFICULTY_GAME */
void AiDifficulty_SetTeamLevel(int32_t team, int32_t level);
void AiDifficulty_SetTeamCheating(int32_t team, int32_t cheating);

/* Starts a new game: custom and hot seat games take the values of the teams from the settings, every other game gives
 * all teams the values of the game. The cheating level of the game is the setting.
 */
void AiDifficulty_Init();

/* Called for games saved before the option existed (and for games that do not keep it): all teams have the values of
 * the game, the cheating of the game is the setting as it is now.
 */
void AiDifficulty_InitDefaults();

/* The values a new custom game starts with, kept in the settings (one pair per computer team of the Choose Player
 * screen), as AI_DIFFICULTY_GAME or a value.
 */
[[nodiscard]] int32_t AiDifficulty_GetSettingsLevel(int32_t team);
[[nodiscard]] int32_t AiDifficulty_GetSettingsCheating(int32_t team);
void AiDifficulty_SetSettingsLevel(int32_t team, int32_t level);
void AiDifficulty_SetSettingsCheating(int32_t team, int32_t cheating);

/* the names of a level and of a cheating level, and of "Game" for AI_DIFFICULTY_GAME */
[[nodiscard]] const char* AiDifficulty_GetLevelName(int32_t level);
[[nodiscard]] const char* AiDifficulty_GetCheatingName(int32_t cheating);

/* Game state for save files, a JSON text. */
[[nodiscard]] std::string AiDifficulty_SaveState();
[[nodiscard]] bool AiDifficulty_LoadState(const std::string& text);

#endif /* AIDIFFICULTY_HPP */
