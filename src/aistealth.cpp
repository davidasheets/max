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

#include "aistealth.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdlib>

#include "aieconomy.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "units_manager.hpp"

struct AiStealthThreat {
    /* the turn the threat was last noted, -1 for none */
    int32_t turn{-1};
    Point position;
};

static std::array<std::array<AiStealthThreat, AI_STEALTH_KIND_COUNT>, PLAYER_TEAM_MAX> AiStealth_Threats;
static std::array<int32_t, PLAYER_TEAM_MAX> AiStealth_UpdateTurns = [] {
    std::array<int32_t, PLAYER_TEAM_MAX> turns;

    turns.fill(-1);

    return turns;
}();

void AiStealth_Clear() {
    AiStealth_Threats.fill({});
    AiStealth_UpdateTurns.fill(-1);
}

static bool AiStealth_IsEnabled(uint16_t team) {
    return team < PLAYER_TEAM_MAX - 1 && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER &&
           AiEconomy_Get(team, AI_ECONOMY_STEALTH_WATCH) != 0;
}

static bool AiStealth_GetKind(UnitInfo* unit, AiStealthKind& kind) {
    if (unit->GetUnitType() == SUBMARNE) {
        kind = AI_STEALTH_SEA;

    } else if (unit->GetUnitType() == COMMANDO) {
        kind = AI_STEALTH_LAND;

    } else {
        return false;
    }

    return unit->hits > 0;
}

static void AiStealth_Note(uint16_t team, AiStealthKind kind, UnitInfo* unit, const char* reason) {
    auto& threat = AiStealth_Threats[team][kind];

    if (threat.turn != GameManager_TurnCounter) {
        SDL_Log("AI stealth: team %d notes a %s threat (%s: %s at [%d,%d]).", team,
                kind == AI_STEALTH_SEA ? "sea" : "land", reason,
                ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
                unit->grid_y + 1);
    }

    threat.turn = GameManager_TurnCounter;
    threat.position = Point(unit->grid_x, unit->grid_y);
}

static bool AiStealth_IsNearBuilding(uint16_t team, UnitInfo* unit) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).team == team && ((*it).flags & BUILDING) && (*it).hits > 0 &&
            std::max(std::abs((*it).grid_x - unit->grid_x), std::abs((*it).grid_y - unit->grid_y)) <=
                AI_STEALTH_THREAT_RANGE) {
            return true;
        }
    }

    return false;
}

void AiStealth_UnitSpotted(UnitInfo* unit, uint16_t team) {
    AiStealthKind kind;

    if (AiStealth_IsEnabled(team) && unit->team != team && AiStealth_GetKind(unit, kind)) {
        if (kind == AI_STEALTH_LAND &&
            (unit->GetOrder() == ORDER_AWAIT_DISABLE_UNIT || unit->GetOrder() == ORDER_AWAIT_STEAL_UNIT)) {
            AiStealth_Note(team, kind, unit,
                           unit->GetOrder() == ORDER_AWAIT_STEAL_UNIT ? "stole a unit" : "disabled a unit");

        } else if (AiStealth_IsNearBuilding(team, unit)) {
            AiStealth_Note(team, kind, unit, "spotted");
        }
    }
}

void AiStealth_Update(uint16_t team) {
    if (!AiStealth_IsEnabled(team) || AiStealth_UpdateTurns[team] == GameManager_TurnCounter) {
        return;
    }

    AiStealth_UpdateTurns[team] = GameManager_TurnCounter;

    for (auto it = UnitsManager_MobileLandSeaUnits.Begin(), it_end = UnitsManager_MobileLandSeaUnits.End();
         it != it_end; ++it) {
        AiStealthKind kind;

        if ((*it).team != team && AiStealth_GetKind(it->Get(), kind) && (*it).IsVisibleToTeam(team) &&
            AiStealth_IsNearBuilding(team, it->Get())) {
            AiStealth_Note(team, kind, it->Get(), "visible");
        }
    }
}

bool AiStealth_IsThreatActive(uint16_t team, AiStealthKind kind) {
    if (!AiStealth_IsEnabled(team)) {
        return false;
    }

    const int32_t age = GameManager_TurnCounter - AiStealth_Threats[team][kind].turn;

    return AiStealth_Threats[team][kind].turn >= 0 && age >= 0 && age <= AI_STEALTH_THREAT_TURNS;
}
