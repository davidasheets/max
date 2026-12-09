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

#include "aistyle.hpp"

#include <SDL3/SDL.h>

#include <array>

#include "enums.hpp"
#include "game_manager.hpp"
#include "unitinfo.hpp"

static std::array<std::optional<AiStyleConfig>, PLAYER_TEAM_MAX> AiStyle_Teams;

static constexpr std::array<const char*, AI_STYLE_COUNT> AiStyle_Names{"none", "turtle", "rush", "air", "naval"};

int32_t AiStyle_Find(const std::string& name) {
    for (int32_t style = AI_STYLE_TURTLE; style < AI_STYLE_COUNT; ++style) {
        if (SDL_strcasecmp(name.c_str(), AiStyle_Names[style]) == 0) {
            return style;
        }
    }

    return AI_STYLE_NONE;
}

const char* AiStyle_GetName(int32_t style) {
    return (style >= 0 && style < AI_STYLE_COUNT) ? AiStyle_Names[style] : AiStyle_Names[AI_STYLE_NONE];
}

AiStyleConfig AiStyle_GetDefaultConfig(int32_t style) {
    AiStyleConfig config;

    config.style = style;
    config.hold_until = (style == AI_STYLE_TURTLE) ? 100 : 0;
    /* raiding is an option ("raid": true): as the default it made the Rush start 245-350 attacks a game, 6-7% of them
     * reaching their zone, against 66 and 21% without it, and it did not raise the losses of the other teams
     */
    config.raid = false;

    return config;
}

void AiStyle_SetTeam(int32_t team, const std::optional<AiStyleConfig>& config) {
    if (team >= 0 && team < PLAYER_TEAM_MAX) {
        AiStyle_Teams[team] = config;
    }
}

void AiStyle_ClearAll() { AiStyle_Teams.fill(std::nullopt); }

int32_t AiStyle_GetStyle(int32_t team) {
    if (team >= 0 && team < PLAYER_TEAM_MAX && AiStyle_Teams[team].has_value()) {
        return AiStyle_Teams[team]->style;
    }

    return AI_STYLE_NONE;
}

bool AiStyle_IsForcedStrategy(int32_t team, int32_t strategy) {
    /* the map check gives tank horde only to an Average or better player on one large continent: a Rush keeps it on
     * any map (its tanks still cannot cross water)
     */
    return (AiStyle_GetStyle(team) == AI_STYLE_AIR && strategy == AI_STRATEGY_AIR) ||
           (AiStyle_GetStyle(team) == AI_STYLE_RUSH && strategy == AI_STRATEGY_TANK_HORDE);
}

int32_t AiStyle_GetUnitWeightPercent(int32_t team, ResourceID unit_type) {
    const bool is_land_attacker = unit_type == TANK || unit_type == ARTILLRY || unit_type == ROCKTLCH ||
                                  unit_type == MISSLLCH || unit_type == SCOUT;
    const bool is_artillery = unit_type == ARTILLRY || unit_type == ROCKTLCH || unit_type == MISSLLCH;

    switch (AiStyle_GetStyle(team)) {
        case AI_STYLE_TURTLE:
            return is_artillery ? 300 : 100;

        case AI_STYLE_RUSH:
            return (unit_type == SCOUT || unit_type == TANK) ? 300 : (is_artillery ? 50 : 100);

        case AI_STYLE_AIR:
            return (unit_type == BOMBER || unit_type == FIGHTER) ? 500 : (is_land_attacker ? 25 : 100);

        case AI_STYLE_NAVAL:
            return (unit_type == CORVETTE || unit_type == BATTLSHP || unit_type == SUBMARNE || unit_type == MSSLBOAT ||
                    unit_type == FASTBOAT)
                       ? 500
                       : (is_land_attacker ? 25 : 100);

        default:
            return 100;
    }
}

ResourceID AiStyle_GetFirstFactory(int32_t team) {
    switch (AiStyle_GetStyle(team)) {
        case AI_STYLE_AIR:
            return AIRPLT;

        case AI_STYLE_NAVAL:
            return SHIPYARD;

        default:
            return INVALID_ID;
    }
}

bool AiStyle_IsAttackHeld(int32_t team) {
    if (team < 0 || team >= PLAYER_TEAM_MAX || !AiStyle_Teams[team].has_value()) {
        return false;
    }

    return GameManager_TurnCounter < AiStyle_Teams[team]->hold_until;
}

bool AiStyle_IsRaidTarget(int32_t team, UnitInfo* target) {
    if (team < 0 || team >= PLAYER_TEAM_MAX || !AiStyle_Teams[team].has_value() || !AiStyle_Teams[team]->raid ||
        !target) {
        return false;
    }

    switch (target->GetUnitType()) {
        case MININGST:
        case GREENHSE:
        case CONSTRCT:
        case ENGINEER:
        case SURVEYOR:
            return true;

        default:
            return false;
    }
}
