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

#include "aifavorite.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <nlohmann/json.hpp>

#include "ai.hpp"
#include "ailog.hpp"
#include "autoplay.hpp"
#include "enums.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

constexpr int32_t AiFavorite_DefaultChance{50};
constexpr int32_t AiFavorite_DefaultGoldPercent{60};
/* the value of the test switch that rolls one of all units */
constexpr int32_t AiFavorite_SwitchRoll{FAVORITE_UNIT_COUNT + 1};

struct FavoriteState {
    bool has_rolled{false};
    ResourceID unit_type{INVALID_ID};
};

constexpr std::array<const char*, FAVORITE_UNIT_COUNT> AiFavorite_SettingNames{
    "ai_favorite_tank", "ai_favorite_launcher", "ai_favorite_assault_gun", "ai_favorite_bomber", "ai_favorite_scout"};

bool AiFavorite_On;
int32_t AiFavorite_Chance{AiFavorite_DefaultChance};
int32_t AiFavorite_GoldPercent{AiFavorite_DefaultGoldPercent};
bool AiFavorite_ByStrategy;
int32_t AiFavorite_Units{FAVORITE_UNITS_ALL};
std::array<FavoriteState, PLAYER_TEAM_MAX> AiFavorite_States;

/* -1 when the team does not set the test switch */
[[nodiscard]] int32_t GetSwitch(uint16_t team) { return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_FAVORITE, -1); }

[[nodiscard]] bool IsOn(uint16_t team) {
    /* the helpers of a human player use parts of the AI as well */
    if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_COMPUTER) {
        return false;
    }

    const int32_t value = GetSwitch(team);

    return value >= 0 ? value > 0 : AiFavorite_On && !OriginalGame_IsOn() && !Remote_IsNetworkGame;
}

}  // namespace

const char* AiFavorite_GetSettingName(int32_t unit) { return AiFavorite_SettingNames[unit]; }

void AiFavorite_InitOff() {
    AiFavorite_On = false;
    AiFavorite_Chance = AiFavorite_DefaultChance;
    AiFavorite_GoldPercent = AiFavorite_DefaultGoldPercent;
    AiFavorite_ByStrategy = false;
    AiFavorite_Units = FAVORITE_UNITS_ALL;
    AiFavorite_States.fill(FavoriteState{});
}

void AiFavorite_Init() {
    AiFavorite_InitOff();

    if (AiFavorite_IsAvailable()) {
        const auto& settings = ResourceManager_GetSettings();
        int32_t units = 0;

        for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
            if (settings->GetNumericValue(AiFavorite_SettingNames[i], 1) != 0) {
                units |= 1 << i;
            }
        }

        AiFavorite_SetRules(settings->GetNumericValue("ai_favorite") != 0,
                            settings->GetNumericValue("ai_favorite_chance", AiFavorite_DefaultChance),
                            settings->GetNumericValue("ai_favorite_gold", AiFavorite_DefaultGoldPercent),
                            settings->GetNumericValue("ai_favorite_by_strategy") != 0, units);
    }
}

bool AiFavorite_IsAvailable() { return !Remote_IsNetworkGame && Ai_IsCustomGameSetup(); }

int32_t AiFavorite_GetStoredValue(const std::string& setting) {
    if (setting == "ai_favorite") {
        return AiFavorite_On ? 1 : 0;
    }

    if (setting == "ai_favorite_chance") {
        return AiFavorite_Chance;
    }

    if (setting == "ai_favorite_gold") {
        return AiFavorite_GoldPercent;
    }

    if (setting == "ai_favorite_by_strategy") {
        return AiFavorite_ByStrategy ? 1 : 0;
    }

    for (int32_t i = 0; i < FAVORITE_UNIT_COUNT; ++i) {
        if (setting == AiFavorite_SettingNames[i]) {
            return (AiFavorite_Units >> i) & 1;
        }
    }

    return 0;
}

void AiFavorite_SetRules(bool on, int32_t chance, int32_t gold_percent, bool by_strategy, int32_t units) {
    AiFavorite_On = on;
    AiFavorite_Chance = std::clamp(chance, 1, 100);
    AiFavorite_GoldPercent = std::clamp(gold_percent, 1, 100);
    AiFavorite_ByStrategy = by_strategy;
    AiFavorite_Units = units & FAVORITE_UNITS_ALL;
}

int32_t AiFavorite_GetGoldPercent() { return AiFavorite_GoldPercent; }

ResourceID AiFavorite_Get(uint16_t team) {
    return team < PLAYER_TEAM_ALIEN && IsOn(team) ? AiFavorite_States[team].unit_type : INVALID_ID;
}

bool AiFavorite_IsOn(uint16_t team) { return team < PLAYER_TEAM_ALIEN && IsOn(team); }

void AiFavorite_BeginTurn(uint16_t team, int32_t strategy, bool is_islands) {
    if (!AiFavorite_IsOn(team)) {
        return;
    }

    FavoriteState& state = AiFavorite_States[team];
    const int32_t value = GetSwitch(team);
    const bool is_rule = value < 0;
    const int32_t units = is_rule ? AiFavorite_Units : FAVORITE_UNITS_ALL;
    const ResourceID strategy_unit = is_rule && AiFavorite_ByStrategy
                                         ? Favorite_GetStrategyUnit(units, is_islands, strategy)
                                         : INVALID_ID;

    if (state.has_rolled) {
        /* no favorite stays no favorite; the strategy and the rule can change in a running game */
        if (!is_rule || state.unit_type == INVALID_ID || state.unit_type == strategy_unit ||
            (strategy_unit == INVALID_ID && (units & (1 << Favorite_GetUnit(state.unit_type))))) {
            return;
        }
    }

    if (value > 0 && value < AiFavorite_SwitchRoll) {
        state.unit_type = Favorite_GetUnitType(value - 1);

    } else {
        const int32_t weights = Favorite_GetPickWeights(units, is_islands);
        /* a team that had a favorite gets another one for sure */
        const bool has_favorite = !is_rule || state.has_rolled || Randomizer_Generate(100) < AiFavorite_Chance;

        if (!has_favorite || weights <= 0) {
            state.unit_type = INVALID_ID;

        } else if (strategy_unit != INVALID_ID) {
            state.unit_type = strategy_unit;

        } else {
            state.unit_type = Favorite_Pick(units, is_islands, Randomizer_Generate(weights));
        }
    }

    state.has_rolled = true;

    SDL_Log("AI: team %i has %s as its favorite unit.", team,
            state.unit_type != INVALID_ID ? AiLog_GetUnitName(state.unit_type) : "nothing");
}

std::string AiFavorite_SaveState() {
    json data = {{"on", AiFavorite_On ? 1 : 0},
                 {"chance", AiFavorite_Chance},
                 {"gold", AiFavorite_GoldPercent},
                 {"by_strategy", AiFavorite_ByStrategy ? 1 : 0},
                 {"units", AiFavorite_Units}};
    json teams = json::object();

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiFavorite_States[team].has_rolled) {
            /* the FavoriteUnit, -1 for a team that has rolled no favorite */
            teams[std::to_string(team)] = Favorite_GetUnit(AiFavorite_States[team].unit_type);
        }
    }

    data["teams"] = teams;

    return data.dump();
}

bool AiFavorite_LoadState(const std::string& text) {
    AiFavorite_InitOff();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        AiFavorite_SetRules(data.value("on", 0) != 0, data.value("chance", AiFavorite_DefaultChance),
                            data.value("gold", AiFavorite_DefaultGoldPercent), data.value("by_strategy", 0) != 0,
                            data.value("units", FAVORITE_UNITS_ALL));

        const json teams = data.value("teams", json::object());

        for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            const auto it = teams.find(std::to_string(team));

            if (it != teams.end() && it->is_number_integer()) {
                AiFavorite_States[team] = {true, Favorite_GetUnitType(it->get<int32_t>())};
            }
        }

        return true;

    } catch (const std::exception& e) {
        SDL_Log("The state of the favorite units is damaged (%s).", e.what());

        AiFavorite_InitOff();

        return false;
    }
}
