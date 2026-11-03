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

#ifndef AITARGETING_HPP
#define AITARGETING_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "enums.hpp"
#include "point.hpp"

/* How computer opponents choose whom to fight.
 *
 * Classic is the original game: every computer player attacks every human player, and only fights another computer
 * player that is its main target or has made it its main target. The main target is the team with the most victory
 * points, ties going to the lowest team number, so at the start of a game all computer players pick on team 1.
 *
 * Balanced and free-for-all treat human and computer players alike and choose the main target by a score built from
 * the weights below. In balanced games a computer player fights its main target, any team that damaged it recently and
 * any computer player that targets it. In free-for-all games it fights anybody it meets; the main target only steers
 * the big attacks and what it builds.
 *
 * The mode and weights of a game are kept in its save files. New custom and hot seat games take them from the
 * settings ("ai_targeting" in OPTIONS, the weights in AI_TARGETING). Each computer player can have a mode and weights
 * of its own instead, see aiteams.hpp.
 */

enum AiTargetingMode : int32_t {
    AI_TARGETING_CLASSIC,
    AI_TARGETING_BALANCED,
    AI_TARGETING_FREE_FOR_ALL,
    AI_TARGETING_MODE_COUNT
};

enum AiTargetingWeight : int32_t {
    /* score per percent of the goal (the victory points, or the highest score in turn limit games) the team leads the
     * computer player by, a team behind counts negative */
    AI_WEIGHT_POINTS,
    /* leads smaller than this percent of the goal count 0 */
    AI_WEIGHT_POINTS_THRESHOLD,
    /* score for the nearest known enemy, falling to 0 at the far end of the map */
    AI_WEIGHT_PROXIMITY,
    /* score per 10 material worth of damage the team did to the computer player */
    AI_WEIGHT_RETALIATION,
    /* percent of that damage still remembered after each turn */
    AI_WEIGHT_MEMORY,
    /* penalty per other computer player that already targets the team */
    AI_WEIGHT_CROWDING,
    /* extra score for human players, negative to spare them */
    AI_WEIGHT_HUMAN_BIAS,
    /* turns a computer player keeps a new main target before it considers another one */
    AI_WEIGHT_LOCK_TURNS,
    /* extra score the current main target gets, so that a switch needs a clear lead */
    AI_WEIGHT_SWITCH_MARGIN,
    /* turns until a victory by points within which the computer player attacks the winner at all costs, 0 is off */
    AI_WEIGHT_RUSH_TURNS,
    AI_WEIGHT_COUNT
};

struct AiTargetingWeightInfo {
    const char* key;
    int32_t default_value;
    int32_t minimum;
    int32_t maximum;
    int32_t step;
};

struct AiTargetingConfig {
    int32_t mode{AI_TARGETING_CLASSIC};
    std::array<int32_t, AI_WEIGHT_COUNT> weights{};

    bool operator==(const AiTargetingConfig&) const = default;
};

/* the values of all computer players and those of the teams that have values of their own */
struct AiTargetingTeamConfigs {
    AiTargetingConfig all;
    std::array<std::optional<AiTargetingConfig>, PLAYER_TEAM_MAX> teams;
};

[[nodiscard]] const AiTargetingWeightInfo& AiTargeting_GetWeightInfo(int32_t weight);
[[nodiscard]] const char* AiTargeting_GetWeightName(int32_t weight);
[[nodiscard]] const char* AiTargeting_GetWeightDescription(int32_t weight);
[[nodiscard]] const char* AiTargeting_GetModeName(int32_t mode);
[[nodiscard]] AiTargetingConfig AiTargeting_Clamp(const AiTargetingConfig& config);

/* the built-in defaults, Classic mode */
[[nodiscard]] AiTargetingConfig AiTargeting_GetDefaultConfig();

/* The mode and weights new custom games start with, from the settings. \p team is a team that may have values of its
 * own, or AI_TEAMS_ALL for the values of all computer players. A team without values of its own gets those of all.
 */
[[nodiscard]] AiTargetingConfig AiTargeting_GetSettingsConfig(int32_t team = -1);
[[nodiscard]] bool AiTargeting_HasSettingsTeamConfig(int32_t team);
/* setting the values of a team gives it values of its own */
void AiTargeting_SetSettingsConfig(const AiTargetingConfig& config, int32_t team = -1);
/* the team goes back to the values of all computer players */
void AiTargeting_ClearSettingsTeamConfig(int32_t team);

/* the mode and weights of the game being played, \p team as above */
[[nodiscard]] const AiTargetingConfig& AiTargeting_GetConfig(int32_t team = -1);

/* all values at once, of the settings and of the game being played */
[[nodiscard]] AiTargetingTeamConfigs AiTargeting_GetSettingsTeamConfigs();
void AiTargeting_SetSettingsTeamConfigs(const AiTargetingTeamConfigs& configs);
[[nodiscard]] AiTargetingTeamConfigs AiTargeting_GetTeamConfigs();
void AiTargeting_SetTeamConfigs(const AiTargetingTeamConfigs& configs);

/* Starts a new game: custom and hot seat games use the settings, every other game the classic rules. */
void AiTargeting_Init();

/* Called for games saved before the option existed, they keep the classic rules. */
void AiTargeting_InitClassic();

/* Remembers that \p attacker damaged units of \p victim worth \p value material. */
void AiTargeting_RecordDamage(uint16_t victim, uint16_t attacker, int32_t value);

/* Fades the remembered damage at the start of the turn of computer player \p team. */
void AiTargeting_BeginTurn(uint16_t team);

/* The main target of computer player \p team located around \p position, \p current_target is its present one. */
[[nodiscard]] int16_t AiTargeting_ChooseTarget(uint16_t team, int16_t current_target, Point position);

/* The team that computer player \p team rushes because it is about to win by points, or -1. */
[[nodiscard]] int32_t AiTargeting_GetRushTarget(uint16_t team);

/* The teams whose units computer player \p team may attack in the balanced and free-for-all modes. */
void AiTargeting_GetTargetTeams(uint16_t team, bool* teams);

/* Game state for save files, a JSON text. */
[[nodiscard]] std::string AiTargeting_SaveState();
[[nodiscard]] bool AiTargeting_LoadState(const std::string& text);

#endif /* AITARGETING_HPP */
