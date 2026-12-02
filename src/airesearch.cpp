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

#include "airesearch.hpp"

#include "aicommander.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>

#include "ai.hpp"
#include "aiteams.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"

using json = nlohmann::json;

static const AiResearchValueInfo AiResearch_ValueInfos[AI_RESEARCH_COUNT] = {
    {"ai_research_attack", 100, 0, 300, 25}, {"ai_research_shots", 100, 0, 300, 25},
    {"ai_research_range", 100, 0, 300, 25},  {"ai_research_armor", 100, 0, 300, 25},
    {"ai_research_hits", 100, 0, 300, 25},   {"ai_research_speed", 100, 0, 300, 25},
    {"ai_research_scan", 100, 0, 300, 25},   {"ai_research_cost", 0, 0, 300, 25},
};

/* The presets, in the order of the research topics. PROVISIONAL: the values are first guesses within the ranges above,
 * they are to be tuned with test games. Balanced is the built-in defaults.
 */
static constexpr std::array<std::array<int32_t, AI_RESEARCH_COUNT>, AI_RESEARCH_PRESET_COUNT> AiResearch_Presets{{
    /* Balanced: the original game */
    {100, 100, 100, 100, 100, 100, 100, 0},
    /* Firepower: attack and shots first, little interest in defence and speed */
    {200, 150, 100, 75, 75, 50, 75, 0},
    /* Long range: range and scan first */
    {100, 75, 250, 75, 75, 75, 200, 0},
    /* Armoured: armor and hits first */
    {75, 75, 75, 250, 200, 50, 75, 0},
    /* Mobile: speed first, then scan */
    {100, 100, 75, 75, 75, 250, 150, 0},
    /* Cheap units: cost is researched, with less interest in armor, hits, speed and scan */
    {100, 100, 100, 75, 75, 75, 75, 200},
}};

/* the key in save files is the setting name without the prefix */
static constexpr size_t AiResearch_KeyPrefixLength{sizeof("ai_research_") - 1};

/* the values of all computer players, and those of the teams that have their own */
static AiResearchConfig AiResearch_Config = AiResearch_GetDefaultConfig();
static std::array<std::optional<AiResearchConfig>, PLAYER_TEAM_MAX> AiResearch_TeamConfigs;

/* the switch of a team that uses values of its own */
#define AI_RESEARCH_KIND "ai_research"

const AiResearchValueInfo& AiResearch_GetValueInfo(int32_t value) {
    return AiResearch_ValueInfos[std::clamp(value, 0, AI_RESEARCH_COUNT - 1)];
}

const char* AiResearch_GetValueName(int32_t value) {
    /* the names of the research menu */
    switch (value) {
        case RESEARCH_TOPIC_ATTACK:
            return _(4cd5);
        case RESEARCH_TOPIC_SHOTS:
            return _(7382);
        case RESEARCH_TOPIC_RANGE:
            return _(86bc);
        case RESEARCH_TOPIC_ARMOR:
            return _(a592);
        case RESEARCH_TOPIC_HITS:
            return _(07f9);
        case RESEARCH_TOPIC_SPEED:
            return _(5857);
        case RESEARCH_TOPIC_SCAN:
            return _(920c);
        case RESEARCH_TOPIC_COST:
            return _(dbae);
        default:
            return "";
    }
}

const char* AiResearch_GetValueDescription(int32_t value) {
    switch (value) {
        case RESEARCH_TOPIC_ATTACK:
        case RESEARCH_TOPIC_SHOTS:
        case RESEARCH_TOPIC_RANGE:
        case RESEARCH_TOPIC_ARMOR:
        case RESEARCH_TOPIC_HITS:
        case RESEARCH_TOPIC_SPEED:
        case RESEARCH_TOPIC_SCAN:
            return _(d879);
        case RESEARCH_TOPIC_COST:
            return _(d880);
        default:
            return "";
    }
}

std::string AiResearch_GetValueText(int32_t value, int32_t number) {
    return number ? std::format("{}%", number) : std::string(_(d747));
}

AiResearchConfig AiResearch_Clamp(const AiResearchConfig& config) {
    AiResearchConfig result;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        result.values[i] =
            std::clamp(config.values[i], AiResearch_ValueInfos[i].minimum, AiResearch_ValueInfos[i].maximum);
    }

    return result;
}

AiResearchConfig AiResearch_GetDefaultConfig() {
    AiResearchConfig config;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        config.values[i] = AiResearch_ValueInfos[i].default_value;
    }

    return config;
}

const char* AiResearch_GetPresetName(int32_t preset) {
    switch (preset) {
        case AI_RESEARCH_PRESET_BALANCED:
            return _(d78e);
        case AI_RESEARCH_PRESET_FIREPOWER:
            return _(d87a);
        case AI_RESEARCH_PRESET_LONG_RANGE:
            return _(d87b);
        case AI_RESEARCH_PRESET_ARMOURED:
            return _(d87c);
        case AI_RESEARCH_PRESET_MOBILE:
            return _(d87d);
        case AI_RESEARCH_PRESET_CHEAP_UNITS:
            return _(d87e);
        default:
            return "";
    }
}

const char* AiResearch_GetPresetDescription(int32_t preset) {
    switch (preset) {
        case AI_RESEARCH_PRESET_BALANCED:
            return _(d793);
        case AI_RESEARCH_PRESET_FIREPOWER:
            return _(d87f);
        case AI_RESEARCH_PRESET_LONG_RANGE:
            return _(d881);
        case AI_RESEARCH_PRESET_ARMOURED:
            return _(d882);
        case AI_RESEARCH_PRESET_MOBILE:
            return _(d883);
        case AI_RESEARCH_PRESET_CHEAP_UNITS:
            return _(d884);
        default:
            return "";
    }
}

AiResearchConfig AiResearch_GetPresetConfig(int32_t preset) {
    AiResearchConfig config;

    config.values = AiResearch_Presets[std::clamp(preset, 0, static_cast<int32_t>(AI_RESEARCH_PRESET_COUNT) - 1)];

    return AiResearch_Clamp(config);
}

int32_t AiResearch_FindPreset(const AiResearchConfig& config) {
    for (int32_t preset = 0; preset < AI_RESEARCH_PRESET_COUNT; ++preset) {
        if (AiResearch_GetPresetConfig(preset) == config) {
            return preset;
        }
    }

    return -1;
}

static AiResearchConfig AiResearch_ReadSettings(int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    AiResearchConfig config;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        config.values[i] = settings->GetNumericValue(AiTeams_GetSettingKey(team, AiResearch_ValueInfos[i].key));
    }

    return AiResearch_Clamp(config);
}

bool AiResearch_HasSettingsTeamConfig(int32_t team) {
    return AiTeams_IsTeam(team) &&
           ResourceManager_GetSettings()->GetNumericValue(AiTeams_GetCustomKey(team, AI_RESEARCH_KIND)) != 0;
}

AiResearchConfig AiResearch_GetSettingsConfig(int32_t team) {
    return AiResearch_ReadSettings(AiResearch_HasSettingsTeamConfig(team) ? team : AI_TEAMS_ALL);
}

void AiResearch_SetSettingsConfig(const AiResearchConfig& config, int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    const AiResearchConfig clamped = AiResearch_Clamp(config);

    if (AiTeams_IsTeam(team)) {
        settings->SetNumericValue(AiTeams_GetCustomKey(team, AI_RESEARCH_KIND), 1);
    }

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        settings->SetNumericValue(AiTeams_GetSettingKey(team, AiResearch_ValueInfos[i].key), clamped.values[i]);
    }
}

void AiResearch_ClearSettingsTeamConfig(int32_t team) {
    /* only a switch that is on is written, so that settings.json gets no sections for teams that never had values */
    if (AiResearch_HasSettingsTeamConfig(team)) {
        ResourceManager_GetSettings()->SetNumericValue(AiTeams_GetCustomKey(team, AI_RESEARCH_KIND), 0);
    }
}

const AiResearchConfig& AiResearch_GetConfig(int32_t team) {
    if (AiTeams_IsTeam(team) && AiResearch_TeamConfigs[team]) {
        return *AiResearch_TeamConfigs[team];
    }

    return AiResearch_Config;
}

int32_t AiResearch_Get(int32_t team, int32_t topic) {
    const int32_t clamped = std::clamp(topic, 0, AI_RESEARCH_COUNT - 1);
    const int32_t base = AiResearch_GetConfig(team).values[clamped];

    if (AiCommander_IsActive(team)) {
        return AiCommander_GetResearchOverride(team, clamped, base);
    }

    return base;
}

void AiResearch_SetTeamConfigs(const AiResearchTeamConfigs& configs) {
    AiResearch_Config = AiResearch_Clamp(configs.all);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        AiResearch_TeamConfigs[team].reset();

        if (configs.teams[team]) {
            AiResearch_TeamConfigs[team] = AiResearch_Clamp(*configs.teams[team]);
        }
    }

    SDL_Log("AI research: %s.", AiResearch_SaveState().c_str());
}

AiResearchTeamConfigs AiResearch_GetSettingsTeamConfigs() {
    AiResearchTeamConfigs configs;

    configs.all = AiResearch_GetSettingsConfig(AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiResearch_HasSettingsTeamConfig(team)) {
            configs.teams[team] = AiResearch_GetSettingsConfig(team);
        }
    }

    return configs;
}

void AiResearch_SetSettingsTeamConfigs(const AiResearchTeamConfigs& configs) {
    AiResearch_SetSettingsConfig(configs.all, AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (configs.teams[team]) {
            AiResearch_SetSettingsConfig(*configs.teams[team], team);

        } else {
            AiResearch_ClearSettingsTeamConfig(team);
        }
    }
}

AiResearchTeamConfigs AiResearch_GetTeamConfigs() {
    AiResearchTeamConfigs configs;

    configs.all = AiResearch_Config;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        configs.teams[team] = AiResearch_TeamConfigs[team];
    }

    return configs;
}

void AiResearch_InitDefaults() {
    AiResearch_Config = AiResearch_GetDefaultConfig();

    for (auto& config : AiResearch_TeamConfigs) {
        config.reset();
    }
}

void AiResearch_Init() {
    AiResearch_InitDefaults();

    if (Ai_IsCustomGameSetup()) {
        AiResearch_Config = AiResearch_GetSettingsConfig();

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (AiResearch_HasSettingsTeamConfig(team)) {
                AiResearch_TeamConfigs[team] = AiResearch_ReadSettings(team);
            }
        }
    }
}

static json AiResearch_ConfigToJson(const AiResearchConfig& config) {
    json data;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        data[AiResearch_ValueInfos[i].key + AiResearch_KeyPrefixLength] = config.values[i];
    }

    return data;
}

/* \p base gives the values the JSON text lacks */
static AiResearchConfig AiResearch_ConfigFromJson(const json& data, const AiResearchConfig& base) {
    AiResearchConfig config = base;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        config.values[i] = data.value(AiResearch_ValueInfos[i].key + AiResearch_KeyPrefixLength, config.values[i]);
    }

    return AiResearch_Clamp(config);
}

std::string AiResearch_SaveState() {
    /* the values of all computer players stay at the top, where older versions of the game look for them */
    json data = AiResearch_ConfigToJson(AiResearch_Config);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiResearch_TeamConfigs[team]) {
            data["teams"][std::to_string(team + 1)] = AiResearch_ConfigToJson(*AiResearch_TeamConfigs[team]);
        }
    }

    return data.dump();
}

bool AiResearch_LoadState(const std::string& text) {
    AiResearch_InitDefaults();

    try {
        const json data = json::parse(text);

        if (data.is_object()) {
            /* values missing from the save keep the original rules */
            AiResearch_Config = AiResearch_ConfigFromJson(data, AiResearch_Config);

            if (data.contains("teams") && data["teams"].is_object()) {
                for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
                    const std::string key = std::to_string(team + 1);

                    if (data["teams"].contains(key) && data["teams"][key].is_object()) {
                        AiResearch_TeamConfigs[team] = AiResearch_ConfigFromJson(data["teams"][key], AiResearch_Config);
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("AI research state is damaged (%s).", e.what());

        AiResearch_InitDefaults();

        return false;
    }

    return true;
}
