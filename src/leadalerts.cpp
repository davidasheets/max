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


#include "leadalerts.hpp"

#include <SDL3/SDL.h>

#include <array>

#include "autoplay.hpp"
#include "menu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

static std::array<LeadState, PLAYER_TEAM_MAX> LeadAlerts_EcoSpheres{};
static std::array<LeadState, PLAYER_TEAM_MAX> LeadAlerts_Score{};

/* the working eco-spheres of a team, as the Score tab counts them */
static int64_t LeadAlerts_GetEcoSpheres(uint16_t team) {
    int64_t result = 0;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && (*it).GetUnitType() == GREENHSE && (*it).GetOrder() == ORDER_POWER_ON) {
            ++result;
        }
    }

    return result;
}

/* one value: the state of \p team in \p states moves on, a line is added to \p text when the lead changed hands */
static void LeadAlerts_Check(std::array<LeadState, PLAYER_TEAM_MAX>& states, uint16_t team, int64_t player_value,
                             int64_t computer_value, uint16_t computer_team, const char* computer_ahead,
                             const char* player_ahead, std::string& text) {
    LeadEvent event;

    states[team] = LeadAlerts_Evaluate(states[team], player_value, computer_value, event);

    if (event == LEAD_EVENT_NONE) {
        return;
    }

    const auto names = menu_get_team_names();
    char line[300];

    if (event == LEAD_EVENT_COMPUTER_AHEAD) {
        SDL_snprintf(line, sizeof(line), computer_ahead, names[computer_team], static_cast<int32_t>(computer_value),
                     static_cast<int32_t>(player_value));

    } else {
        SDL_snprintf(line, sizeof(line), player_ahead, static_cast<int32_t>(player_value),
                     static_cast<int32_t>(computer_value), names[computer_team]);
    }

    text += line;
    text += "\n";
}

std::string LeadAlerts_CheckTurnStart(uint16_t team) {
    std::string text;

    if (Autoplay_IsOn() || team >= PLAYER_TEAM_MAX ||
        !ResourceManager_GetSettings()->GetNumericValue("lead_change_messages", 1)) {
        return text;
    }

    /* the best computer player in each value */
    int64_t best_eco = -1;
    int64_t best_score = -1;
    uint16_t best_eco_team = 0;
    uint16_t best_score_team = 0;

    for (uint16_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_MAX - 1; ++other) {
        if (UnitsManager_TeamInfo[other].team_type != TEAM_TYPE_COMPUTER) {
            continue;
        }

        const int64_t eco = LeadAlerts_GetEcoSpheres(other);
        const int64_t score = UnitsManager_TeamInfo[other].team_points;

        if (eco > best_eco) {
            best_eco = eco;
            best_eco_team = other;
        }

        if (score > best_score) {
            best_score = score;
            best_score_team = other;
        }
    }

    if (best_eco < 0) {
        return text;
    }

    LeadAlerts_Check(LeadAlerts_EcoSpheres, team, LeadAlerts_GetEcoSpheres(team), best_eco, best_eco_team, _(e294),
                     _(e296), text);
    LeadAlerts_Check(LeadAlerts_Score, team, UnitsManager_TeamInfo[team].team_points, best_score, best_score_team,
                     _(e295), _(e297), text);

    return text;
}

void LeadAlerts_Clear() {
    LeadAlerts_EcoSpheres.fill(LEAD_UNKNOWN);
    LeadAlerts_Score.fill(LEAD_UNKNOWN);
}
