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

#include "aieconomy.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <format>
#include <nlohmann/json.hpp>

#include "ai.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"

using json = nlohmann::json;

static const AiEconomyValueInfo AiEconomy_ValueInfos[AI_ECONOMY_COUNT] = {
    {"ai_economy_surplus_raw", 0, 0, 50, 1},
    {"ai_economy_surplus_fuel", 0, 0, 50, 1},
    {"ai_economy_surplus_gold", 0, 0, 50, 1},
    {"ai_economy_stockpile", 100, 0, 200, 10},
    {"ai_economy_factory_divisor", 3, 2, 10, 1},
    {"ai_economy_factory_turns", 0, 0, 200, 5},
    {"ai_economy_first", 0, 0, 1, 1},
    {"ai_economy_min_mines", 0, 0, 40, 1},
    {"ai_economy_mine_turns", 0, 0, 200, 5},
    {"ai_economy_max_mines", 0, 0, 60, 1},
    {"ai_economy_surveyors", 1, 0, 6, 1},
};

/* the key in save files is the setting name without the prefix */
static constexpr size_t AiEconomy_KeyPrefixLength{sizeof("ai_economy_") - 1};

static AiEconomyConfig AiEconomy_Config = AiEconomy_GetDefaultConfig();

const AiEconomyValueInfo& AiEconomy_GetValueInfo(int32_t value) {
    return AiEconomy_ValueInfos[std::clamp(value, 0, AI_ECONOMY_COUNT - 1)];
}

const char* AiEconomy_GetValueName(int32_t value) {
    switch (value) {
        case AI_ECONOMY_SURPLUS_RAW:
            return _(d731);
        case AI_ECONOMY_SURPLUS_FUEL:
            return _(d732);
        case AI_ECONOMY_SURPLUS_GOLD:
            return _(d733);
        case AI_ECONOMY_STOCKPILE:
            return _(d734);
        case AI_ECONOMY_FACTORY_DIVISOR:
            return _(d735);
        case AI_ECONOMY_FACTORY_TURNS:
            return _(d736);
        case AI_ECONOMY_FIRST:
            return _(d737);
        case AI_ECONOMY_MIN_MINES:
            return _(d738);
        case AI_ECONOMY_MINE_TURNS:
            return _(d739);
        case AI_ECONOMY_MAX_MINES:
            return _(d73a);
        case AI_ECONOMY_SURVEYORS:
            return _(d73b);
        default:
            return "";
    }
}

const char* AiEconomy_GetValueDescription(int32_t value) {
    switch (value) {
        case AI_ECONOMY_SURPLUS_RAW:
            return _(d73c);
        case AI_ECONOMY_SURPLUS_FUEL:
            return _(d73d);
        case AI_ECONOMY_SURPLUS_GOLD:
            return _(d73e);
        case AI_ECONOMY_STOCKPILE:
            return _(d73f);
        case AI_ECONOMY_FACTORY_DIVISOR:
            return _(d740);
        case AI_ECONOMY_FACTORY_TURNS:
            return _(d741);
        case AI_ECONOMY_FIRST:
            return _(d742);
        case AI_ECONOMY_MIN_MINES:
            return _(d743);
        case AI_ECONOMY_MINE_TURNS:
            return _(d744);
        case AI_ECONOMY_MAX_MINES:
            return _(d745);
        case AI_ECONOMY_SURVEYORS:
            return _(d746);
        default:
            return "";
    }
}

std::string AiEconomy_GetValueText(int32_t value, int32_t number) {
    switch (value) {
        case AI_ECONOMY_FIRST:
            return number ? _(d748) : _(d747);

        case AI_ECONOMY_FACTORY_TURNS:
        case AI_ECONOMY_MINE_TURNS:
            return number ? std::format("{} {}", number, _(d74a)) : std::string(_(d747));

        case AI_ECONOMY_MAX_MINES:
            return number ? std::format("{}", number) : std::string(_(d749));

        case AI_ECONOMY_STOCKPILE:
            return std::format("{}%", number);

        default:
            return std::format("{}", number);
    }
}

AiEconomyConfig AiEconomy_Clamp(const AiEconomyConfig& config) {
    AiEconomyConfig result;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        result.values[i] =
            std::clamp(config.values[i], AiEconomy_ValueInfos[i].minimum, AiEconomy_ValueInfos[i].maximum);
    }

    return result;
}

AiEconomyConfig AiEconomy_GetDefaultConfig() {
    AiEconomyConfig config;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        config.values[i] = AiEconomy_ValueInfos[i].default_value;
    }

    return config;
}

AiEconomyConfig AiEconomy_GetSettingsConfig() {
    const auto settings = ResourceManager_GetSettings();
    AiEconomyConfig config;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        config.values[i] = settings->GetNumericValue(AiEconomy_ValueInfos[i].key);
    }

    return AiEconomy_Clamp(config);
}

void AiEconomy_SetSettingsConfig(const AiEconomyConfig& config) {
    const auto settings = ResourceManager_GetSettings();
    const AiEconomyConfig clamped = AiEconomy_Clamp(config);

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        settings->SetNumericValue(AiEconomy_ValueInfos[i].key, clamped.values[i]);
    }
}

const AiEconomyConfig& AiEconomy_GetConfig() { return AiEconomy_Config; }

int32_t AiEconomy_Get(int32_t value) { return AiEconomy_Config.values[std::clamp(value, 0, AI_ECONOMY_COUNT - 1)]; }

void AiEconomy_SetConfig(const AiEconomyConfig& config) {
    AiEconomy_Config = AiEconomy_Clamp(config);

    SDL_Log("AI economy: %s.", AiEconomy_SaveState().c_str());
}

void AiEconomy_Init() {
    if (Ai_IsCustomGameSetup()) {
        AiEconomy_Config = AiEconomy_GetSettingsConfig();

    } else {
        AiEconomy_Config = AiEconomy_GetDefaultConfig();
    }
}

void AiEconomy_InitDefaults() { AiEconomy_Config = AiEconomy_GetDefaultConfig(); }

int32_t AiEconomy_GetMinimumMines() {
    int32_t minimum = AiEconomy_Config.values[AI_ECONOMY_MIN_MINES];
    const int32_t turns = AiEconomy_Config.values[AI_ECONOMY_MINE_TURNS];
    const int32_t maximum = AiEconomy_Config.values[AI_ECONOMY_MAX_MINES];

    if (turns > 0) {
        minimum += std::max(0, GameManager_TurnCounter) / turns;
    }

    if (maximum > 0) {
        minimum = std::min(minimum, maximum);
    }

    return minimum;
}

int32_t AiEconomy_GetFactoryBonus() {
    const int32_t turns = AiEconomy_Config.values[AI_ECONOMY_FACTORY_TURNS];

    return turns > 0 ? std::max(0, GameManager_TurnCounter) / turns : 0;
}

std::string AiEconomy_SaveState() {
    json data;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        data[AiEconomy_ValueInfos[i].key + AiEconomy_KeyPrefixLength] = AiEconomy_Config.values[i];
    }

    return data.dump();
}

bool AiEconomy_LoadState(const std::string& text) {
    AiEconomy_InitDefaults();

    try {
        const json data = json::parse(text);
        AiEconomyConfig config = AiEconomy_Config;

        if (data.is_object()) {
            for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
                /* values missing from the save keep the original rules */
                config.values[i] =
                    data.value(AiEconomy_ValueInfos[i].key + AiEconomy_KeyPrefixLength, config.values[i]);
            }
        }

        AiEconomy_Config = AiEconomy_Clamp(config);

    } catch (const std::exception& e) {
        SDL_Log("AI economy state is damaged (%s).", e.what());

        AiEconomy_InitDefaults();

        return false;
    }

    return true;
}
