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
#include <array>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>

#include "ai.hpp"
#include "aicommander.hpp"
#include "aiplayer.hpp"
#include "aistores.hpp"
#include "aiteams.hpp"
#include "autoplay.hpp"
#include "complex.hpp"
#include "economyreport.hpp"
#include "game_manager.hpp"
#include "pointsrace.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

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
    {"ai_economy_survey_coordination", 0, 0, 1, 1},
    {"ai_economy_defense_depth", 1, 1, 4, 1},
    {"ai_economy_defense_orders", 1, 1, 4, 1},
    {"ai_economy_builders", 0, 0, 10, 1},
    {"ai_economy_first_factory", 0, 0, 30, 2},
    {"ai_economy_mines_per_factory", 0, 0, 4, 1},
    {"ai_economy_mine_cover", 0, 0, 1, 1},
    {"ai_economy_material_priority", 0, 0, 1, 1},
    {"ai_economy_survey_first", 0, 0, 1, 1},
    {"ai_economy_build_speed", AI_BUILD_SPEED_ORIGINAL, 0, AI_BUILD_SPEED_COUNT - 1, 1},
    {"ai_economy_early_defense", 0, 0, 60, 10},
    {"ai_economy_artillery", 0, 0, 1, 1},
    {"ai_economy_radar_cover", 0, 0, 1, 1},
    {"ai_economy_ecospheres_early", 0, 0, 1, 1},
    {"ai_economy_ecosphere_ratio", 0, 0, 15, 1},
    {"ai_economy_repair_giveup", 0, 0, 10, 1},
    {"ai_economy_stealth_watch", 0, 0, 1, 1},
    {"ai_economy_attack_margin", 0, 0, 200, 25},
    {"ai_economy_attack_gather", 0, 0, 100, 25},
    {"ai_economy_points_chase", 0, 0, 1, 1},
    {"ai_economy_ecosphere_cover", 0, 0, 1, 1},
    {"ai_economy_factory_spare", 0, 0, 15, 1},
};

/* the values the attack margin, the attack gathering and the factory spare can have, Off first */
static constexpr std::array<int32_t, 4> AiEconomy_AttackMarginChoices{0, 125, 150, 200};
static constexpr std::array<int32_t, 4> AiEconomy_AttackGatherChoices{0, 50, 75, 100};
static constexpr std::array<int32_t, 5> AiEconomy_FactorySpareChoices{0, 6, 8, 10, 15};

static std::span<const int32_t> AiEconomy_GetChoices(int32_t row) {
    switch (row) {
        case AI_ECONOMY_ATTACK_MARGIN:
            return AiEconomy_AttackMarginChoices;
        case AI_ECONOMY_ATTACK_GATHER:
            return AiEconomy_AttackGatherChoices;
        case AI_ECONOMY_FACTORY_SPARE:
            return AiEconomy_FactorySpareChoices;
        default:
            return {};
    }
}

int32_t AiEconomy_SnapChoiceValue(int32_t row, int32_t value) {
    const auto choices = AiEconomy_GetChoices(row);

    if (!choices.empty()) {
        for (const int32_t choice : choices) {
            if (value <= choice) {
                return choice;
            }
        }

        return choices.back();
    }

    return value;
}

int32_t AiEconomy_StepChoiceValue(int32_t row, int32_t value, int32_t direction) {
    const auto choices = AiEconomy_GetChoices(row);

    if (!choices.empty()) {
        const int32_t count = static_cast<int32_t>(choices.size());
        int32_t index = 0;

        for (int32_t i = 0; i < count; ++i) {
            if (choices[i] == AiEconomy_SnapChoiceValue(row, value)) {
                index = i;
            }
        }

        return choices[(index + direction + count) % count];
    }

    return value;
}

/* The presets, in the order of AiEconomyValue. PROVISIONAL: the values are first guesses within the ranges above, they
 * are to be tuned with test games. Balanced is the built-in defaults.
 */
static constexpr std::array<std::array<int32_t, AI_ECONOMY_COUNT>, AI_ECONOMY_PRESET_COUNT> AiEconomy_Presets{{
    /* Balanced: the original game */
    {0, 0, 0, 100, 3, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Expansion: economy first, 4 mines at least and one more every 30 turns, less stock counted, 2 surveyors; builders
     * and mines for the factories, a turret for every mine, material first
     */
    {0, 0, 0, 70, 3, 0, 1, 4, 30, 0, 2, 1, 1, 1, 3, 0, 2, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Industry: factories grow with half of all factories and one more every 40 turns, a surplus to feed them */
    {3, 2, 0, 100, 2, 40, 0, 2, 60, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Turtle: a lot of stock counted and a surplus of material and fuel, no growth of mines, at most 12 */
    {4, 4, 0, 150, 4, 0, 0, 0, 0, 12, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Large Map: economy first, 6 mines at least and one more every 25 turns, 3 surveyors; as Expansion for the rest */
    {0, 0, 0, 80, 3, 0, 1, 6, 25, 0, 3, 1, 1, 1, 3, 0, 2, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Fortress: mines first and all the time, every building in range of 2 turrets of each type, 1 builder per 2 mines,
     * no new factory before 4 mines (after the way David builds; he waits for about 10
     * mines, which held the computer back too long in the tests), material first
     */
    {0, 0, 0, 80, 4, 0, 1, 6, 5, 0, 2, 1, 2, 2, 2, 4, 0, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    /* Early Economy: mines first with 3 at least, one more every 8 turns and 2 per factory, a builder per 3 mines (more
     * constructors while mines wait), a turret for every mine, material first. The
     * heavy plant is not held back: it makes the constructors the mines need. Survey first stays off, it held back
     * every building in the tests.
     */
    {0, 0, 0, 80, 3, 0, 1, 3, 8, 0, 2, 1, 1, 1, 3, 0, 2, 1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
}};

/* the key in save files is the setting name without the prefix */
static constexpr size_t AiEconomy_KeyPrefixLength{sizeof("ai_economy_") - 1};

/* the values of all computer players, and those of the teams that have their own */
static AiEconomyConfig AiEconomy_Config = AiEconomy_GetDefaultConfig();
static std::array<std::optional<AiEconomyConfig>, PLAYER_TEAM_MAX> AiEconomy_TeamConfigs;

/* the switch of a team that uses values of its own */
#define AI_ECONOMY_KIND "ai_economy"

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
        case AI_ECONOMY_SURVEY_COORDINATION:
            return _(d7c6);
        case AI_ECONOMY_DEFENSE_DEPTH:
            return _(d89b);
        case AI_ECONOMY_DEFENSE_ORDERS:
            return _(d89c);
        case AI_ECONOMY_BUILDERS:
            return _(d89d);
        case AI_ECONOMY_FIRST_FACTORY:
            return _(d89e);
        case AI_ECONOMY_MINES_PER_FACTORY:
            return _(d8aa);
        case AI_ECONOMY_MINE_COVER:
            return _(d8ab);
        case AI_ECONOMY_MATERIAL_PRIORITY:
            return _(d8ac);
        case AI_ECONOMY_SURVEY_FIRST:
            return _(d8ad);
        case AI_ECONOMY_BUILD_SPEED:
            return _(ddd3);
        case AI_ECONOMY_EARLY_DEFENSE:
            return _(de42);
        case AI_ECONOMY_ARTILLERY:
            return _(de43);
        case AI_ECONOMY_RADAR_COVER:
            return _(de44);
        case AI_ECONOMY_ECOSPHERES_EARLY:
            return _(de48);
        case AI_ECONOMY_ECOSPHERE_RATIO:
            return _(de49);
        case AI_ECONOMY_REPAIR_GIVEUP:
            return _(de53);
        case AI_ECONOMY_STEALTH_WATCH:
            return _(de54);
        case AI_ECONOMY_ATTACK_MARGIN:
            return _(de62);
        case AI_ECONOMY_ATTACK_GATHER:
            return _(de63);
        case AI_ECONOMY_POINTS_CHASE:
            return _(de68);
        case AI_ECONOMY_ECOSPHERE_COVER:
            return _(de69);
        case AI_ECONOMY_FACTORY_SPARE:
            return _(de70);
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
        case AI_ECONOMY_SURVEY_COORDINATION:
            return _(d7c7);
        case AI_ECONOMY_DEFENSE_DEPTH:
            return _(d89f);
        case AI_ECONOMY_DEFENSE_ORDERS:
            return _(d8a0);
        case AI_ECONOMY_BUILDERS:
            return _(d8a1);
        case AI_ECONOMY_FIRST_FACTORY:
            return _(d8a2);
        case AI_ECONOMY_MINES_PER_FACTORY:
            return _(d8ae);
        case AI_ECONOMY_MINE_COVER:
            return _(d8af);
        case AI_ECONOMY_MATERIAL_PRIORITY:
            return _(d8b0);
        case AI_ECONOMY_SURVEY_FIRST:
            return _(d8b1);
        case AI_ECONOMY_BUILD_SPEED:
            return _(ddd4);
        case AI_ECONOMY_EARLY_DEFENSE:
            return _(de45);
        case AI_ECONOMY_ARTILLERY:
            return _(de46);
        case AI_ECONOMY_RADAR_COVER:
            return _(de47);
        case AI_ECONOMY_ECOSPHERES_EARLY:
            return _(de50);
        case AI_ECONOMY_ECOSPHERE_RATIO:
            return _(de51);
        case AI_ECONOMY_REPAIR_GIVEUP:
            return _(de55);
        case AI_ECONOMY_STEALTH_WATCH:
            return _(de56);
        case AI_ECONOMY_ATTACK_MARGIN:
            return _(de64);
        case AI_ECONOMY_ATTACK_GATHER:
            return _(de65);
        case AI_ECONOMY_POINTS_CHASE:
            return _(de71);
        case AI_ECONOMY_ECOSPHERE_COVER:
            return _(de72);
        case AI_ECONOMY_FACTORY_SPARE:
            return _(de73);
        default:
            return "";
    }
}

static const char* AiEconomy_GetBuildSpeedName(int32_t mode) {
    switch (mode) {
        case AI_BUILD_SPEED_BY_STRATEGY:
            return _(ddd5);
        case AI_BUILD_SPEED_ORIGINAL:
            return _(ddd6);
        case AI_BUILD_SPEED_X1_ONLY:
            return _(ddd7);
        case AI_BUILD_SPEED_BY_NEED:
            return _(ddd8);
        case AI_BUILD_SPEED_PREFER_X4:
            return _(ddd9);
        case AI_BUILD_SPEED_BY_SURPLUS:
            return _(ddda);
        case AI_BUILD_SPEED_EARLY_RUSH:
            return _(dddb);
        case AI_BUILD_SPEED_MILITARY_X4:
            return _(dddc);
        case AI_BUILD_SPEED_BY_SPARE_MINING:
            return _(de74);
        default:
            return "";
    }
}

std::string AiEconomy_GetValueText(int32_t value, int32_t number) {
    switch (value) {
        case AI_ECONOMY_BUILD_SPEED:
            return AiEconomy_GetBuildSpeedName(number);

        case AI_ECONOMY_FIRST:
        case AI_ECONOMY_SURVEY_COORDINATION:
        case AI_ECONOMY_MINE_COVER:
        case AI_ECONOMY_MATERIAL_PRIORITY:
        case AI_ECONOMY_SURVEY_FIRST:
        case AI_ECONOMY_ARTILLERY:
        case AI_ECONOMY_RADAR_COVER:
        case AI_ECONOMY_ECOSPHERES_EARLY:
        case AI_ECONOMY_STEALTH_WATCH:
        case AI_ECONOMY_POINTS_CHASE:
        case AI_ECONOMY_ECOSPHERE_COVER:
            return number ? _(d748) : _(d747);

        case AI_ECONOMY_FACTORY_TURNS:
        case AI_ECONOMY_MINE_TURNS:
        case AI_ECONOMY_EARLY_DEFENSE:
            return number ? std::format("{} {}", number, _(d74a)) : std::string(_(d747));

        case AI_ECONOMY_MAX_MINES:
            return number ? std::format("{}", number) : std::string(_(d749));

        case AI_ECONOMY_BUILDERS:
        case AI_ECONOMY_FIRST_FACTORY:
        case AI_ECONOMY_MINES_PER_FACTORY:
            return number ? std::format("{}", number) : std::string(_(d747));

        case AI_ECONOMY_ECOSPHERE_RATIO:
            return number ? std::format("{}", number) : std::string(_(de52));

        case AI_ECONOMY_REPAIR_GIVEUP:
        case AI_ECONOMY_FACTORY_SPARE:
            return number ? std::format("{}", number) : std::string(_(d747));

        case AI_ECONOMY_ATTACK_MARGIN:
        case AI_ECONOMY_ATTACK_GATHER:
            return number ? std::format("{}%", number) : std::string(_(d747));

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

    /* the eco-sphere share is 0 (by strategy) or 2 and more */
    if (result.values[AI_ECONOMY_ECOSPHERE_RATIO] == 1) {
        result.values[AI_ECONOMY_ECOSPHERE_RATIO] = 2;
    }

    /* giving up a repair is Off or after 2 and more turns */
    if (result.values[AI_ECONOMY_REPAIR_GIVEUP] == 1) {
        result.values[AI_ECONOMY_REPAIR_GIVEUP] = 2;
    }

    /* the attack margin and attack gathering take only their listed values */
    result.values[AI_ECONOMY_ATTACK_MARGIN] =
        AiEconomy_SnapChoiceValue(AI_ECONOMY_ATTACK_MARGIN, result.values[AI_ECONOMY_ATTACK_MARGIN]);
    result.values[AI_ECONOMY_ATTACK_GATHER] =
        AiEconomy_SnapChoiceValue(AI_ECONOMY_ATTACK_GATHER, result.values[AI_ECONOMY_ATTACK_GATHER]);
    result.values[AI_ECONOMY_FACTORY_SPARE] =
        AiEconomy_SnapChoiceValue(AI_ECONOMY_FACTORY_SPARE, result.values[AI_ECONOMY_FACTORY_SPARE]);

    return result;
}

AiEconomyConfig AiEconomy_GetDefaultConfig() {
    AiEconomyConfig config;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        config.values[i] = AiEconomy_ValueInfos[i].default_value;
    }

    return config;
}

const char* AiEconomy_GetPresetName(int32_t preset) {
    switch (preset) {
        case AI_ECONOMY_PRESET_BALANCED:
            return _(d78e);
        case AI_ECONOMY_PRESET_EXPANSION:
            return _(d78f);
        case AI_ECONOMY_PRESET_INDUSTRY:
            return _(d790);
        case AI_ECONOMY_PRESET_TURTLE:
            return _(d791);
        case AI_ECONOMY_PRESET_LARGE_MAP:
            return _(d792);
        case AI_ECONOMY_PRESET_FORTRESS:
            return _(d8a3);
        case AI_ECONOMY_PRESET_EARLY_ECONOMY:
            return _(d8b2);
        default:
            return "";
    }
}

const char* AiEconomy_GetPresetDescription(int32_t preset) {
    switch (preset) {
        case AI_ECONOMY_PRESET_BALANCED:
            return _(d793);
        case AI_ECONOMY_PRESET_EXPANSION:
            return _(d794);
        case AI_ECONOMY_PRESET_INDUSTRY:
            return _(d795);
        case AI_ECONOMY_PRESET_TURTLE:
            return _(d796);
        case AI_ECONOMY_PRESET_LARGE_MAP:
            return _(d797);
        case AI_ECONOMY_PRESET_FORTRESS:
            return _(d8a4);
        case AI_ECONOMY_PRESET_EARLY_ECONOMY:
            return _(d8b3);
        default:
            return "";
    }
}

AiEconomyConfig AiEconomy_GetPresetConfig(int32_t preset) {
    AiEconomyConfig config;

    config.values = AiEconomy_Presets[std::clamp(preset, 0, static_cast<int32_t>(AI_ECONOMY_PRESET_COUNT) - 1)];

    return AiEconomy_Clamp(config);
}

AiEconomyConfig AiEconomy_ApplyPreset(const AiEconomyConfig& config, int32_t preset) {
    AiEconomyConfig result = AiEconomy_GetPresetConfig(preset);

    result.values[AI_ECONOMY_BUILD_SPEED] = config.values[AI_ECONOMY_BUILD_SPEED];

    return result;
}

int32_t AiEconomy_FindPreset(const AiEconomyConfig& config) {
    for (int32_t preset = 0; preset < AI_ECONOMY_PRESET_COUNT; ++preset) {
        if (AiEconomy_ApplyPreset(config, preset) == config) {
            return preset;
        }
    }

    return -1;
}

static AiEconomyConfig AiEconomy_ReadSettings(int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    AiEconomyConfig config;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        config.values[i] = settings->GetNumericValue(AiTeams_GetSettingKey(team, AiEconomy_ValueInfos[i].key));
    }

    return AiEconomy_Clamp(config);
}

bool AiEconomy_HasSettingsTeamConfig(int32_t team) {
    return AiTeams_IsTeam(team) &&
           ResourceManager_GetSettings()->GetNumericValue(AiTeams_GetCustomKey(team, AI_ECONOMY_KIND)) != 0;
}

AiEconomyConfig AiEconomy_GetSettingsConfig(int32_t team) {
    return AiEconomy_ReadSettings(AiEconomy_HasSettingsTeamConfig(team) ? team : AI_TEAMS_ALL);
}

void AiEconomy_SetSettingsConfig(const AiEconomyConfig& config, int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    const AiEconomyConfig clamped = AiEconomy_Clamp(config);

    if (AiTeams_IsTeam(team)) {
        settings->SetNumericValue(AiTeams_GetCustomKey(team, AI_ECONOMY_KIND), 1);
    }

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        settings->SetNumericValue(AiTeams_GetSettingKey(team, AiEconomy_ValueInfos[i].key), clamped.values[i]);
    }
}

void AiEconomy_ClearSettingsTeamConfig(int32_t team) {
    /* only a switch that is on is written, so that settings.json gets no sections for teams that never had values */
    if (AiEconomy_HasSettingsTeamConfig(team)) {
        ResourceManager_GetSettings()->SetNumericValue(AiTeams_GetCustomKey(team, AI_ECONOMY_KIND), 0);
    }
}

const AiEconomyConfig& AiEconomy_GetConfig(int32_t team) {
    if (AiTeams_IsTeam(team) && AiEconomy_TeamConfigs[team]) {
        return *AiEconomy_TeamConfigs[team];
    }

    return AiEconomy_Config;
}

static std::array<std::optional<AiEconomyPhaseConfig>, PLAYER_TEAM_MAX> AiEconomy_PhaseConfigs;

void AiEconomy_SetTeamPhaseConfig(int32_t team, const std::optional<AiEconomyPhaseConfig>& config) {
    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN) {
        AiEconomy_PhaseConfigs[team] = config;
    }
}

void AiEconomy_ClearAllPhaseConfigs() {
    for (auto& cfg : AiEconomy_PhaseConfigs) {
        cfg.reset();
    }
}

int32_t AiEconomy_ApplyPhaseOverride(int32_t value_id, int32_t base_value, int32_t turn, int32_t victory_type,
                                     const AiEconomyPhaseConfig& phases) {
    const int32_t clamped = std::clamp(value_id, 0, AI_ECONOMY_COUNT - 1);

    if (victory_type == VICTORY_TYPE_ELIMINATION &&
        (clamped == AI_ECONOMY_ECOSPHERES_EARLY || clamped == AI_ECONOMY_ECOSPHERE_RATIO ||
         clamped == AI_ECONOMY_POINTS_CHASE || clamped == AI_ECONOMY_ECOSPHERE_COVER)) {
        return base_value;
    }

    const AiEconomyPhaseOverrides& phase =
        (turn <= phases.early_until) ? phases.early : (turn <= phases.mid_until) ? phases.mid : phases.late;

    if (!phase.values[clamped].has_value()) {
        return base_value;
    }

    const auto& info = AiEconomy_ValueInfos[clamped];

    return std::clamp(*phase.values[clamped], info.minimum, info.maximum);
}

int32_t AiEconomy_Get(int32_t team, int32_t value) {
    const int32_t clamped = std::clamp(value, 0, AI_ECONOMY_COUNT - 1);
    const int32_t base = AiEconomy_GetConfig(team).values[clamped];

    /* a version 1 commander policy sets the values itself, without the phases (Apex, Sovereign) */
    if (AiCommander_IsActive(team) && !AiCommander_IsRelative(team)) {
        return AiCommander_GetEconomyOverride(team, clamped, base);
    }

    int32_t phased = base;

    if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN && AiEconomy_PhaseConfigs[team].has_value()) {
        phased = AiEconomy_ApplyPhaseOverride(clamped, base, GameManager_TurnCounter, ini_setting_victory_type,
                                              *AiEconomy_PhaseConfigs[team]);
    }

    /* a version 2 policy adjusts the team's value of the current phase */
    if (AiCommander_IsActive(team)) {
        return AiCommander_GetEconomyOverride(team, clamped, phased);
    }

    return phased;
}

void AiEconomy_SetTeamConfigs(const AiEconomyTeamConfigs& configs) {
    AiEconomy_Config = AiEconomy_Clamp(configs.all);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        AiEconomy_TeamConfigs[team].reset();

        if (configs.teams[team]) {
            AiEconomy_TeamConfigs[team] = AiEconomy_Clamp(*configs.teams[team]);
        }
    }

    SDL_Log("AI economy: %s.", AiEconomy_SaveState().c_str());
}

AiEconomyTeamConfigs AiEconomy_GetSettingsTeamConfigs() {
    AiEconomyTeamConfigs configs;

    configs.all = AiEconomy_GetSettingsConfig(AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiEconomy_HasSettingsTeamConfig(team)) {
            configs.teams[team] = AiEconomy_GetSettingsConfig(team);
        }
    }

    return configs;
}

void AiEconomy_SetSettingsTeamConfigs(const AiEconomyTeamConfigs& configs) {
    AiEconomy_SetSettingsConfig(configs.all, AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (configs.teams[team]) {
            AiEconomy_SetSettingsConfig(*configs.teams[team], team);

        } else {
            AiEconomy_ClearSettingsTeamConfig(team);
        }
    }
}

AiEconomyTeamConfigs AiEconomy_GetTeamConfigs() {
    AiEconomyTeamConfigs configs;

    configs.all = AiEconomy_Config;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        configs.teams[team] = AiEconomy_TeamConfigs[team];
    }

    return configs;
}

void AiEconomy_InitDefaults() {
    AiEconomy_Config = AiEconomy_GetDefaultConfig();

    for (auto& config : AiEconomy_TeamConfigs) {
        config.reset();
    }
}

void AiEconomy_Init() {
    AiEconomy_InitDefaults();

    if (Ai_IsCustomGameSetup()) {
        AiEconomy_Config = AiEconomy_GetSettingsConfig();

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (AiEconomy_HasSettingsTeamConfig(team)) {
                AiEconomy_TeamConfigs[team] = AiEconomy_ReadSettings(team);
            }
        }
    }
}

int32_t AiEconomy_GetBuildSpeedMode(int32_t team) {
    const int32_t mode = AiEconomy_Get(team, AI_ECONOMY_BUILD_SPEED);

    if (mode != AI_BUILD_SPEED_BY_STRATEGY) {
        return mode;
    }

    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_MAX - 1) {
        return AI_BUILD_SPEED_ORIGINAL;
    }

    switch (AiPlayer_Teams[team].GetStrategy()) {
        case AI_STRATEGY_DEFENSIVE:
        case AI_STRATEGY_VANGUARD:
        case AI_STRATEGY_APEX:
        case AI_STRATEGY_SOVEREIGN:
        case AI_STRATEGY_BUILDER:
        case AI_STRATEGY_CREEPER:
        case AI_STRATEGY_COMBINED_ARMS:
        case AI_STRATEGY_ESPIONAGE:
            return AI_BUILD_SPEED_BY_NEED;

        case AI_STRATEGY_MISSILES:
        case AI_STRATEGY_AIR:
        case AI_STRATEGY_SEA:
        case AI_STRATEGY_TANK_HORDE:
            return AI_BUILD_SPEED_MILITARY_X4;

        case AI_STRATEGY_SCOUT_HORDE:
        case AI_STRATEGY_FAST_ATTACK:
            return AI_BUILD_SPEED_EARLY_RUSH;

        case AI_STRATEGY_FORTRESS:
            return AI_BUILD_SPEED_BY_SURPLUS;

        default:
            return AI_BUILD_SPEED_ORIGINAL;
    }
}

int32_t AiEconomy_GetMinimumMines(int32_t team) {
    /* through AiEconomy_Get, like every other value, so the phases and a commander policy act on them (AI version 27;
     * before, the team's configuration was read directly and commander outputs 0 and 1 never did anything)
     */
    int32_t minimum = AiEconomy_Get(team, AI_ECONOMY_MIN_MINES);
    const int32_t turns = AiEconomy_Get(team, AI_ECONOMY_MINE_TURNS);
    const int32_t maximum = AiEconomy_Get(team, AI_ECONOMY_MAX_MINES);
    const int32_t mines_per_factory = AiEconomy_Get(team, AI_ECONOMY_MINES_PER_FACTORY);

    if (turns > 0) {
        minimum += std::max(0, GameManager_TurnCounter) / turns;
    }

    /* the factories grow the economy they need */
    if (mines_per_factory > 0 && team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_MAX) {
        int32_t factories{0};

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            const ResourceID type = (*it).GetUnitType();

            if ((*it).team == team &&
                (type == LIGHTPLT || type == LANDPLT || type == AIRPLT || type == SHIPYARD || type == TRAINHAL)) {
                ++factories;
            }
        }

        minimum = std::max(minimum, factories * mines_per_factory);
    }

    if (maximum > 0) {
        minimum = std::min(minimum, maximum);
    }

    return minimum;
}

int32_t AiEconomy_GetFactoryBonus(int32_t team) {
    const int32_t turns = AiEconomy_Get(team, AI_ECONOMY_FACTORY_TURNS);

    return turns > 0 ? std::max(0, GameManager_TurnCounter) / turns : 0;
}

int32_t AiEconomy_GetSpareRaw(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return 0;
    }

    const EconomyStats stats = EconomyReport_GetTeamStats(static_cast<uint16_t>(team));

    return std::max(0, stats[ECONOMY_RAW_MAX_MINED] - stats[ECONOMY_RAW_USED]);
}

int32_t AiEconomy_GetComingRaw(int32_t team, int32_t turns) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return 0;
    }

    int32_t stored{0};

    for (Complex* const complex : EconomyReport_GetComplexes(static_cast<uint16_t>(team))) {
        Cargo materials;
        Cargo capacity;

        complex->GetCargoInfo(materials, capacity);

        stored += materials.raw;
    }

    const EconomyStats stats = EconomyReport_GetTeamStats(static_cast<uint16_t>(team));

    return stored + turns * (stats[ECONOMY_RAW_MAX_MINED] - stats[ECONOMY_RAW_USED]);
}

int32_t AiEconomy_GetSurplusTurns(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return 0;
    }

    return Autoplay_GetSwitch(static_cast<uint16_t>(team), AUTOPLAY_SWITCH_SURPLUS_TURNS,
                              AiCommander_IsBuilderStrategy(AiPlayer_Teams[team].GetStrategy()) ? 10 : 0);
}

int32_t AiEconomy_GetStoreRules(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return AI_STORES_NONE;
    }

    return Autoplay_GetSwitch(static_cast<uint16_t>(team), AUTOPLAY_SWITCH_FULL_STORES, AI_STORES_ALL);
}

int32_t AiEconomy_GetFactorySpareBonus(int32_t team) {
    const int32_t spare = AiEconomy_Get(team, AI_ECONOMY_FACTORY_SPARE);

    return spare > 0 ? AiEconomy_GetSpareRaw(team) / spare : 0;
}

/* the turn after which the points chase may start (it starts 20% and ends 10% behind the leader) */
static constexpr int32_t AiEconomy_PointsChaseStartTurn{40};

struct AiEconomyPointsChase {
    bool is_on{false};
    int32_t turn{-1};
};

static std::array<AiEconomyPointsChase, PLAYER_TEAM_MAX> AiEconomy_PointsChases;

struct AiEconomyPointsRace {
    int32_t turn{-1};
    int32_t need{0};
    int32_t turns_behind{0};
};

static std::array<AiEconomyPointsRace, PLAYER_TEAM_MAX> AiEconomy_PointsRaces;

void AiEconomy_ClearPointsRace() { AiEconomy_PointsRaces.fill({}); }

bool AiEconomy_IsPointsRace(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN || ini_setting_victory_type == VICTORY_TYPE_ELIMINATION) {
        return false;
    }

    return Autoplay_GetSwitch(team, AUTOPLAY_SWITCH_POINTS_RACE,
                              AiCommander_IsBuilderStrategy(AiPlayer_Teams[team].GetStrategy()) ? 1 : 0) != 0;
}

int32_t AiEconomy_GetNeededSpheres(int32_t team) {
    if (!AiEconomy_IsPointsRace(team)) {
        return 0;
    }

    AiEconomyPointsRace& race = AiEconomy_PointsRaces[team];

    if (race.turn == GameManager_TurnCounter) {
        return race.need;
    }

    race.turn = GameManager_TurnCounter;

    std::array<PointsRaceTeam, PLAYER_TEAM_MAX> teams{};
    std::vector<PointsRaceTeam> rivals;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() == GREENHSE && (*it).IsPowered()) {
            ++teams[(*it).team].spheres;
        }
    }

    for (int32_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_ALIEN; ++other) {
        const uint8_t type = UnitsManager_TeamInfo[other].team_type;

        teams[other].points = UnitsManager_TeamInfo[other].team_points;

        if (other != team && type != TEAM_TYPE_NONE && type != TEAM_TYPE_ELIMINATED) {
            rivals.push_back(teams[other]);
        }
    }

    const int32_t turns_left = PointsRace_GetTurnsLeft(ini_setting_victory_type == VICTORY_TYPE_SCORE,
                                                       ini_setting_victory_limit, GameManager_TurnCounter,
                                                       teams[team], rivals);

    race.need = PointsRace_GetNeed(teams[team], rivals, turns_left);
    race.turns_behind += race.need > 0 ? 1 : 0;

    return race.need;
}

int32_t AiEconomy_GetPointsRaceTurns(int32_t team) {
    return team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_ALIEN ? AiEconomy_PointsRaces[team].turns_behind : 0;
}

bool AiEconomy_IsPointsChase(int32_t team) {
    if (team < PLAYER_TEAM_RED || team >= PLAYER_TEAM_ALIEN) {
        return false;
    }

    AiEconomyPointsChase& chase = AiEconomy_PointsChases[team];

    if (chase.turn == GameManager_TurnCounter) {
        return chase.is_on;
    }

    if (GameManager_TurnCounter < chase.turn) {
        /* a new game or an earlier save was loaded */
        chase.is_on = false;
    }

    chase.turn = GameManager_TurnCounter;

    const bool is_enabled =
        AiEconomy_Get(team, AI_ECONOMY_POINTS_CHASE) != 0 && ini_setting_victory_type != VICTORY_TYPE_ELIMINATION;
    int64_t leader_points{0};

    for (int32_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_ALIEN; ++other) {
        const uint8_t type = UnitsManager_TeamInfo[other].team_type;

        if (type != TEAM_TYPE_NONE && type != TEAM_TYPE_ELIMINATED) {
            leader_points = std::max<int64_t>(leader_points, UnitsManager_TeamInfo[other].team_points);
        }
    }

    const int64_t gap = leader_points - static_cast<int64_t>(UnitsManager_TeamInfo[team].team_points);
    /* at least 20 points behind too: a leader with 1 or 2 points is no reason to change the plan */
    const bool is_behind_20 = leader_points > 0 && gap * 5 >= leader_points && gap >= 20;
    const bool is_behind_10 = leader_points > 0 && gap * 10 >= leader_points;
    const bool was_on = chase.is_on;

    if (!is_enabled) {
        chase.is_on = false;

    } else if (!chase.is_on) {
        chase.is_on = GameManager_TurnCounter > AiEconomy_PointsChaseStartTurn && is_behind_20;

    } else {
        chase.is_on = is_behind_10;
    }

    if (chase.is_on != was_on) {
        SDL_Log("AI economy: team %i turn %i: points chase %s (%u points, leader %lld).", team + 1,
                GameManager_TurnCounter, chase.is_on ? "starts" : "stops",
                static_cast<unsigned>(UnitsManager_TeamInfo[team].team_points), static_cast<long long>(leader_points));
    }

    return chase.is_on;
}

static json AiEconomy_ConfigToJson(const AiEconomyConfig& config) {
    json data;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        data[AiEconomy_ValueInfos[i].key + AiEconomy_KeyPrefixLength] = config.values[i];
    }

    return data;
}

/* \p base gives the values the JSON text lacks */
static AiEconomyConfig AiEconomy_ConfigFromJson(const json& data, const AiEconomyConfig& base) {
    AiEconomyConfig config = base;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        config.values[i] = data.value(AiEconomy_ValueInfos[i].key + AiEconomy_KeyPrefixLength, config.values[i]);
    }

    return AiEconomy_Clamp(config);
}

std::string AiEconomy_SaveState() {
    /* the values of all computer players stay at the top, where older versions of the game look for them */
    json data = AiEconomy_ConfigToJson(AiEconomy_Config);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiEconomy_TeamConfigs[team]) {
            data["teams"][std::to_string(team + 1)] = AiEconomy_ConfigToJson(*AiEconomy_TeamConfigs[team]);
        }
    }

    return data.dump();
}

bool AiEconomy_LoadState(const std::string& text) {
    AiEconomy_InitDefaults();

    try {
        const json data = json::parse(text);

        if (data.is_object()) {
            /* values missing from the save keep the original rules */
            AiEconomy_Config = AiEconomy_ConfigFromJson(data, AiEconomy_Config);

            if (data.contains("teams") && data["teams"].is_object()) {
                for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
                    const std::string key = std::to_string(team + 1);

                    if (data["teams"].contains(key) && data["teams"][key].is_object()) {
                        AiEconomy_TeamConfigs[team] = AiEconomy_ConfigFromJson(data["teams"][key], AiEconomy_Config);
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("AI economy state is damaged (%s).", e.what());

        AiEconomy_InitDefaults();

        return false;
    }

    return true;
}

/* Page 1: what and how much the computer mines. Page 2: what it builds and how fast, its builders, surveyors and
 * defense. A page with fewer rows than AI_ECONOMY_PAGE_ROWS is filled up with -1.
 */
static constexpr std::array<std::array<int32_t, AI_ECONOMY_PAGE_ROWS>, AI_ECONOMY_PAGE_COUNT> AiEconomy_Pages{{
    {AI_ECONOMY_FIRST, AI_ECONOMY_MIN_MINES, AI_ECONOMY_MINE_TURNS, AI_ECONOMY_MINES_PER_FACTORY, AI_ECONOMY_MAX_MINES,
     AI_ECONOMY_MATERIAL_PRIORITY, AI_ECONOMY_SURPLUS_RAW, AI_ECONOMY_SURPLUS_FUEL, AI_ECONOMY_SURPLUS_GOLD,
     AI_ECONOMY_STOCKPILE, AI_ECONOMY_ECOSPHERES_EARLY, AI_ECONOMY_ECOSPHERE_RATIO, AI_ECONOMY_REPAIR_GIVEUP,
     AI_ECONOMY_STEALTH_WATCH},
    {AI_ECONOMY_BUILD_SPEED, AI_ECONOMY_FACTORY_DIVISOR, AI_ECONOMY_FACTORY_TURNS, AI_ECONOMY_FIRST_FACTORY,
     AI_ECONOMY_BUILDERS, AI_ECONOMY_SURVEYORS, AI_ECONOMY_SURVEY_COORDINATION, AI_ECONOMY_SURVEY_FIRST,
     AI_ECONOMY_DEFENSE_DEPTH, AI_ECONOMY_DEFENSE_ORDERS, AI_ECONOMY_EARLY_DEFENSE, AI_ECONOMY_ARTILLERY,
     AI_ECONOMY_RADAR_COVER, AI_ECONOMY_MINE_COVER},
    {AI_ECONOMY_ATTACK_MARGIN, AI_ECONOMY_ATTACK_GATHER, AI_ECONOMY_POINTS_CHASE, AI_ECONOMY_ECOSPHERE_COVER,
     AI_ECONOMY_FACTORY_SPARE, -1, -1, -1, -1, -1, -1, -1, -1, -1},
}};

int32_t AiEconomy_GetPageRows(int32_t page) {
    const auto& rows = AiEconomy_Pages[std::clamp(page, 0, AI_ECONOMY_PAGE_COUNT - 1)];

    return static_cast<int32_t>(std::count_if(rows.begin(), rows.end(), [](int32_t value) { return value >= 0; }));
}

int32_t AiEconomy_GetPageValue(int32_t page, int32_t row) {
    const int32_t value =
        AiEconomy_Pages[std::clamp(page, 0, AI_ECONOMY_PAGE_COUNT - 1)][std::clamp(row, 0, AI_ECONOMY_PAGE_ROWS - 1)];

    return std::max(value, 0);
}

const char* AiEconomy_GetPageName(int32_t page) { return page == 0 ? _(d8b4) : page == 1 ? _(d8b5) : _(de67); }
