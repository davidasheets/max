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

#include "elimination.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <nlohmann/json.hpp>
#include <vector>

#include "ai.hpp"
#include "enums.hpp"
#include "fogmemory.hpp"
#include "game_manager.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "smartpointer.hpp"
#include "teamunits.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

struct EliminationConfig {
    int32_t units{0};
    int32_t turns{2};
    bool humans{false};
};

static EliminationConfig Elimination_Config;
/* the game has the rule in its state, Init() and a loaded save file with the rule set it */
static bool Elimination_HasState;
static std::array<int32_t, PLAYER_TEAM_MAX> Elimination_Counters{};

static EliminationConfig Elimination_Clamp(EliminationConfig config) {
    config.units = std::clamp(config.units, 0, ELIMINATION_MAX_UNITS);
    config.turns = std::clamp(config.turns, 1, ELIMINATION_MAX_TURNS);

    return config;
}

void Elimination_InitOff() {
    Elimination_HasState = false;
    Elimination_Config = EliminationConfig{};
    Elimination_Counters.fill(0);
}

void Elimination_InitDefaults() {
    Elimination_InitOff();

    /* the default is off, but a custom game saved before the rule existed can switch it on in the Rules dialog */
    Elimination_HasState = Ai_IsCustomGameSetup();
}

void Elimination_Init() {
    Elimination_InitOff();

    Elimination_HasState = true;

    /* a network game plays by the host's values, they are in the settings of every computer (networkrules.hpp) */
    if (Rules_AreFromSettings()) {
        const auto settings = ResourceManager_GetSettings();

        Elimination_Config.units = settings->GetNumericValue("eliminate_units");
        Elimination_Config.turns = settings->GetNumericValue("eliminate_turns");
        Elimination_Config.humans = settings->GetNumericValue("eliminate_humans") != 0;
        Elimination_Config = Elimination_Clamp(Elimination_Config);
    }
}

bool Elimination_IsOn() { return Elimination_Config.units > 0 && !OriginalGame_IsOn(); }

bool Elimination_IsAvailable() { return Elimination_HasState && Ai_IsCustomGameSetup(); }

int32_t Elimination_GetUnits() { return Elimination_Config.units; }

int32_t Elimination_GetTurns() { return Elimination_Config.turns; }

bool Elimination_GetHumans() { return Elimination_Config.humans; }

void Elimination_SetRules(int32_t units, int32_t turns, bool humans) {
    EliminationConfig config;

    config.units = units;
    config.turns = turns;
    config.humans = humans;

    Elimination_Config = Elimination_Clamp(config);

    /* the counters only count while the rule is on */
    if (Elimination_Config.units == 0) {
        Elimination_Counters.fill(0);
    }
}

/* Things that count as units even though they are stationary. */
static bool Elimination_IsStationaryUnit(ResourceID type) {
    return type == GUNTURRT || type == ANTIAIR || type == ARTYTRRT || type == ANTIMSSL || type == RADAR;
}

/* Things that do not count at all: ground covers, connectors, platforms and mines. */
static bool Elimination_IsGroundCover(const UnitInfo& unit) {
    const ResourceID type = unit.GetUnitType();

    return (unit.flags & (GROUND_COVER | CONNECTOR_UNIT)) || type == ROAD || type == BRIDGE || type == WTRPLTFM ||
           type == CNCT_4W || type == LRGSLAB || type == SMLSLAB || type == LANDMINE || type == SEAMINE;
}

static void Elimination_CountUnits(SmartList<UnitInfo>& list, uint16_t team, int32_t& units, int32_t& buildings,
                                   int32_t& builders, bool stationary) {
    for (auto it = list.Begin(), end = list.End(); it != end; ++it) {
        const UnitInfo& unit = *it;

        if (unit.team != team) {
            continue;
        }

        const ResourceID type = unit.GetUnitType();

        if (stationary) {
            if (Elimination_IsStationaryUnit(type)) {
                ++units;

            } else if (!Elimination_IsGroundCover(unit)) {
                ++buildings;
            }

        } else {
            ++units;

            if (type == CONSTRCT || type == ENGINEER) {
                ++builders;
            }
        }
    }
}

/* Removes every unit of a team. The units go through UnitsManager_DestroyUnit() one by one without the explosion that a
 * unit killed in combat gets: explosions are animated by orders that are processed turn after turn, and the end of the
 * game turn would have to wait for them.
 */
void Elimination_DestroyTeam(uint16_t team) {
    std::vector<SmartPointer<UnitInfo>> doomed;

    SmartList<UnitInfo>* const lists[] = {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits,
                                          &UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits};

    for (auto list : lists) {
        for (auto it = list->Begin(), end = list->End(); it != end; ++it) {
            /* bridges can be in two lists */
            if ((*it).team == team && std::find(doomed.begin(), doomed.end(), &*it) == doomed.end()) {
                doomed.emplace_back(&*it);
            }
        }
    }

    for (auto& unit : doomed) {
        /* a destroyed transport or hangar already counts the units inside it as casualties */
        const bool is_held = unit->GetOrder() == ORDER_IDLE && unit->GetParent() != nullptr;

        UnitsManager_DestroyUnit(unit.Get(), !is_held);
    }

    /* the buildings that are gone leave complexes behind */
    if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_REMOTE && UnitsManager_TeamInfo[team].team_units) {
        UnitsManager_TeamInfo[team].team_units->OptimizeComplexes(team);
    }
}

static void Elimination_EliminateTeam(uint16_t team) {
    char message[200];

    SDL_Log("Elimination: team %i eliminated.", team);

    Elimination_DestroyTeam(team);
    FogMemory_ForgetOwner(team);

    if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER) {
        UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_ELIMINATED;
        ResourceManager_GetSettings()->SetNumericValue(menu_team_player_setting[team], TEAM_TYPE_ELIMINATED);
    }

    /* a human team without units has lost, menu_check_end_game_conditions() handles that right after this */

    std::snprintf(message, sizeof(message), _(d79d), menu_get_team_color_name(team), Elimination_Config.turns);
    MessageManager_DrawMessage(message, MESSAGE_BOX_WARNING, MESSAGE_BOX_MODELESS);

    Elimination_Counters[team] = 0;
}

void Elimination_EndTurn() {
    if (!Elimination_IsOn()) {
        return;
    }

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const auto team_type = UnitsManager_TeamInfo[team].team_type;

        /* every computer of a network game counts all the teams alike, the players of the other computers are remote
         * teams for it: the units are the same everywhere, so is the outcome
         */
        if (team_type != TEAM_TYPE_PLAYER && team_type != TEAM_TYPE_COMPUTER && team_type != TEAM_TYPE_REMOTE) {
            Elimination_Counters[team] = 0;

            continue;
        }

        int32_t units{0};
        int32_t buildings{0};
        int32_t builders{0};

        Elimination_CountUnits(UnitsManager_MobileLandSeaUnits, team, units, buildings, builders, false);
        Elimination_CountUnits(UnitsManager_MobileAirUnits, team, units, buildings, builders, false);
        Elimination_CountUnits(UnitsManager_StationaryUnits, team, units, buildings, builders, true);

        if (buildings == 0 && builders == 0 && units <= Elimination_Config.units) {
            ++Elimination_Counters[team];

            SDL_Log("Elimination: team %i has %i units and no buildings or builders, turn %i of %i.", team, units,
                    Elimination_Counters[team], Elimination_Config.turns);

            if (Elimination_Counters[team] >= Elimination_Config.turns &&
                (team_type == TEAM_TYPE_COMPUTER || Elimination_Config.humans)) {
                Elimination_EliminateTeam(team);
            }

        } else {
            Elimination_Counters[team] = 0;
        }
    }
}

std::string Elimination_SaveState() {
    json data;

    data["units"] = Elimination_Config.units;
    data["turns"] = Elimination_Config.turns;
    data["humans"] = Elimination_Config.humans ? 1 : 0;
    data["counters"] = Elimination_Counters;

    return data.dump();
}

bool Elimination_LoadState(const std::string& text) {
    Elimination_InitOff();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        EliminationConfig config;

        config.units = data.value("units", config.units);
        config.turns = data.value("turns", config.turns);
        config.humans = data.value("humans", 0) != 0;
        Elimination_Config = Elimination_Clamp(config);
        Elimination_HasState = true;

        if (data.contains("counters") && data["counters"].is_array()) {
            const auto& counters = data["counters"];

            for (size_t i = 0; i < counters.size() && i < Elimination_Counters.size(); ++i) {
                if (counters[i].is_number_integer()) {
                    Elimination_Counters[i] = std::max<int32_t>(0, counters[i].get<int32_t>());
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Elimination state is damaged (%s).", e.what());

        Elimination_InitOff();

        return false;
    }

    return true;
}
