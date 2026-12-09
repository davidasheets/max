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

#include "airescout.hpp"

#include <algorithm>
#include <array>
#include <vector>

#include "game_manager.hpp"
#include "heatmap.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

namespace {

struct AiRescoutTeam {
    int32_t turns{0};
    /* the turns autoplay set for the team (key "rescout"), -1 for the setting; Ai_Init keeps them, like the styles */
    int32_t configured{-1};
    /* the turn each square was last seen in (column major), 0 = not seen since the game started or was loaded */
    std::vector<uint16_t> last_seen;
};

std::array<AiRescoutTeam, PLAYER_TEAM_MAX> AiRescout_Teams;

}  // namespace

void AiRescout_Init() {
    const int32_t turns = std::max(0, ResourceManager_GetSettings()->GetNumericValue("ai_rescout_turns", 0));

    for (auto& team : AiRescout_Teams) {
        team.turns = team.configured >= 0 ? team.configured : turns;
        team.last_seen.clear();
    }
}

void AiRescout_ClearConfigured() {
    for (auto& team : AiRescout_Teams) {
        team.configured = -1;
    }
}

void AiRescout_SetTurns(uint16_t team, int32_t turns) {
    if (team < PLAYER_TEAM_MAX) {
        AiRescout_Teams[team].configured = std::max(0, turns);
        AiRescout_Teams[team].turns = AiRescout_Teams[team].configured;
    }
}

int32_t AiRescout_GetTurns(uint16_t team) { return team < PLAYER_TEAM_MAX ? AiRescout_Teams[team].turns : 0; }

void AiRescout_Update(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX || AiRescout_Teams[team].turns <= 0 || !UnitsManager_TeamInfo[team].heat_map) {
        return;
    }

    const int32_t width = ResourceManager_MapSize.x;
    const int32_t height = ResourceManager_MapSize.y;
    std::vector<uint16_t>& last_seen = AiRescout_Teams[team].last_seen;
    const HeatMap& heat_map = *UnitsManager_TeamInfo[team].heat_map;
    const uint16_t turn = static_cast<uint16_t>(std::clamp(static_cast<int32_t>(GameManager_TurnCounter), 1, 65535));

    if (last_seen.size() != static_cast<size_t>(width) * height) {
        last_seen.assign(static_cast<size_t>(width) * height, 0);
    }

    for (int32_t x = 0; x < width; ++x) {
        for (int32_t y = 0; y < height; ++y) {
            if (heat_map.GetComplete(x, y) > 0) {
                last_seen[static_cast<size_t>(x) * height + y] = turn;
            }
        }
    }
}

bool AiRescout_IsStale(uint16_t team, Point square) {
    if (team >= PLAYER_TEAM_MAX || AiRescout_Teams[team].turns <= 0) {
        return false;
    }

    const std::vector<uint16_t>& last_seen = AiRescout_Teams[team].last_seen;
    const size_t index = static_cast<size_t>(square.x) * ResourceManager_MapSize.y + square.y;

    if (index >= last_seen.size() || last_seen[index] == 0) {
        return true;
    }

    return static_cast<int32_t>(GameManager_TurnCounter) - last_seen[index] >= AiRescout_Teams[team].turns;
}
