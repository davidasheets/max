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

#ifndef AITEAMS_HPP
#define AITEAMS_HPP

#include <cstdint>
#include <format>
#include <string>

#include "enums.hpp"

/* The computer player settings (AI targeting, AI economy and AI research) come as one set for all computer players, and
 * each team can have a set of its own that replaces it. In settings.json the sets of the teams live in the sections
 * AI_TEAM_1 to AI_TEAM_8, under the names of the shared settings with a "team<number>_" prefix, and a
 * "team<number>_<kind>_custom" switch tells whether the team uses them.
 */

/* the team argument that stands for all computer players */
constexpr int32_t AI_TEAMS_ALL{-1};

[[nodiscard]] inline bool AiTeams_IsTeam(int32_t team) { return team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN; }

/* the setting \p key of the set of \p team, or \p key itself for all computer players */
[[nodiscard]] inline std::string AiTeams_GetSettingKey(int32_t team, const std::string& key) {
    return AiTeams_IsTeam(team) ? std::format("team{}_{}", team + 1, key) : key;
}

/* the switch that tells whether \p team uses its own set of \p kind ("ai_targeting", "ai_economy" or "ai_research") */
[[nodiscard]] inline std::string AiTeams_GetCustomKey(int32_t team, const std::string& kind) {
    return std::format("team{}_{}_custom", team + 1, kind);
}

/* the settings section of the sets of \p team */
[[nodiscard]] inline std::string AiTeams_GetSection(int32_t team) { return std::format("AI_TEAM_{}", team + 1); }

#endif /* AITEAMS_HPP */
