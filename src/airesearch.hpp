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

#ifndef AIRESEARCH_HPP
#define AIRESEARCH_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "enums.hpp"

/* What computer opponents research and buy gold upgrades for.
 *
 * One weight per research topic (attack, shots, range, armor, hits, speed, scan and cost), in percent: 100 is the
 * preference of the original game, more favors the topic, less avoids it and 0 never picks it. The original computer
 * player never researches cost, so its default is 0. The weights steer both the research centres and the gold
 * upgrades. The built-in defaults reproduce the original game.
 *
 * The values of a game are kept in its save files. New custom and hot seat games take them from the settings (section
 * AI_RESEARCH), every other game uses the built-in defaults. Each computer player can have values of its own instead,
 * see aiteams.hpp.
 */

/* one weight per research topic, indexed like RESEARCH_TOPIC_ATTACK .. RESEARCH_TOPIC_COST */
constexpr int32_t AI_RESEARCH_COUNT{RESEARCH_TOPIC_COUNT};

struct AiResearchValueInfo {
    const char* key;
    int32_t default_value;
    int32_t minimum;
    int32_t maximum;
    int32_t step;
};

struct AiResearchConfig {
    std::array<int32_t, AI_RESEARCH_COUNT> values{};

    bool operator==(const AiResearchConfig&) const = default;
};

/* the values of all computer players and those of the teams that have values of their own */
struct AiResearchTeamConfigs {
    AiResearchConfig all;
    std::array<std::optional<AiResearchConfig>, PLAYER_TEAM_MAX> teams;
};

[[nodiscard]] const AiResearchValueInfo& AiResearch_GetValueInfo(int32_t value);
[[nodiscard]] const char* AiResearch_GetValueName(int32_t value);
[[nodiscard]] const char* AiResearch_GetValueDescription(int32_t value);
[[nodiscard]] std::string AiResearch_GetValueText(int32_t value, int32_t number);
[[nodiscard]] AiResearchConfig AiResearch_Clamp(const AiResearchConfig& config);

/* the built-in defaults, the original game */
[[nodiscard]] AiResearchConfig AiResearch_GetDefaultConfig();

/* Presets: sets of values for a style of play, applied to a computer player in the AI research dialog. The first one is
 * the built-in defaults. The values of the others are provisional, they are to be tuned with test games.
 */
enum AiResearchPreset : int32_t {
    AI_RESEARCH_PRESET_BALANCED,
    AI_RESEARCH_PRESET_FIREPOWER,
    AI_RESEARCH_PRESET_LONG_RANGE,
    AI_RESEARCH_PRESET_ARMOURED,
    AI_RESEARCH_PRESET_MOBILE,
    AI_RESEARCH_PRESET_CHEAP_UNITS,
    AI_RESEARCH_PRESET_COUNT
};

[[nodiscard]] const char* AiResearch_GetPresetName(int32_t preset);
[[nodiscard]] const char* AiResearch_GetPresetDescription(int32_t preset);
[[nodiscard]] AiResearchConfig AiResearch_GetPresetConfig(int32_t preset);
/* the preset that has exactly the values of \p config, -1 for none */
[[nodiscard]] int32_t AiResearch_FindPreset(const AiResearchConfig& config);

/* The values new custom games start with, from the settings. \p team is a team that may have values of its own, or
 * AI_TEAMS_ALL for the values of all computer players. A team without values of its own gets those of all.
 */
[[nodiscard]] AiResearchConfig AiResearch_GetSettingsConfig(int32_t team = -1);
[[nodiscard]] bool AiResearch_HasSettingsTeamConfig(int32_t team);
/* setting the values of a team gives it values of its own */
void AiResearch_SetSettingsConfig(const AiResearchConfig& config, int32_t team = -1);
/* the team goes back to the values of all computer players */
void AiResearch_ClearSettingsTeamConfig(int32_t team);

/* the values of the game being played, \p team as above */
[[nodiscard]] const AiResearchConfig& AiResearch_GetConfig(int32_t team = -1);
/* the weight of research topic \p topic (RESEARCH_TOPIC_ATTACK .. RESEARCH_TOPIC_COST) of computer player \p team */
[[nodiscard]] int32_t AiResearch_Get(int32_t team, int32_t topic);

/* all values at once, of the settings and of the game being played */
[[nodiscard]] AiResearchTeamConfigs AiResearch_GetSettingsTeamConfigs();
void AiResearch_SetSettingsTeamConfigs(const AiResearchTeamConfigs& configs);
[[nodiscard]] AiResearchTeamConfigs AiResearch_GetTeamConfigs();
void AiResearch_SetTeamConfigs(const AiResearchTeamConfigs& configs);

/* Starts a new game: custom and hot seat games use the settings, every other game the built-in defaults. */
void AiResearch_Init();

/* Called for games saved before the option existed, they keep the original rules. */
void AiResearch_InitDefaults();

/* Game state for save files, a JSON text. */
[[nodiscard]] std::string AiResearch_SaveState();
[[nodiscard]] bool AiResearch_LoadState(const std::string& text);

#endif /* AIRESEARCH_HPP */
