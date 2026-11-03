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

#include "aitargeting.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>
#include <nlohmann/json.hpp>
#include <optional>

#include "access.hpp"
#include "ai.hpp"
#include "aiplayer.hpp"
#include "aiteams.hpp"
#include "game_manager.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

#define AI_TARGETING_MODE_SETTING "ai_targeting"

static const AiTargetingWeightInfo AiTargeting_WeightInfos[AI_WEIGHT_COUNT] = {
    {"ai_targeting_lead", 10, -200, 200, 1},         {"ai_targeting_lead_threshold", 2, 0, 50, 1},
    {"ai_targeting_proximity", 100, 0, 1000, 10},    {"ai_targeting_retaliation", 10, 0, 100, 1},
    {"ai_targeting_memory", 75, 0, 100, 5},          {"ai_targeting_crowding", 60, 0, 1000, 10},
    {"ai_targeting_human_bias", 0, -1000, 1000, 10}, {"ai_targeting_lock_turns", 6, 0, 50, 1},
    {"ai_targeting_switch_margin", 25, 0, 1000, 5},  {"ai_targeting_rush_turns", 0, 0, 50, 1},
};

/* the key in save files is the setting name without the prefix */
static constexpr size_t AiTargeting_KeyPrefixLength{sizeof("ai_targeting_") - 1};

/* the values of all computer players, and those of the teams that have their own */
static AiTargetingConfig AiTargeting_Config;
static std::array<std::optional<AiTargetingConfig>, PLAYER_TEAM_MAX> AiTargeting_TeamConfigs;

/* damage each team did to each computer player, faded every turn: AiTargeting_Grievance[victim][attacker] */
static int32_t AiTargeting_Grievance[PLAYER_TEAM_MAX][PLAYER_TEAM_MAX];

/* turns each computer player has kept its present main target */
static int32_t AiTargeting_TargetTurns[PLAYER_TEAM_MAX];

/* the team each computer player rushes because it is about to win, -1 for none */
static int32_t AiTargeting_RushTarget[PLAYER_TEAM_MAX] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};

const AiTargetingWeightInfo& AiTargeting_GetWeightInfo(int32_t weight) {
    return AiTargeting_WeightInfos[std::clamp(weight, 0, AI_WEIGHT_COUNT - 1)];
}

const char* AiTargeting_GetWeightName(int32_t weight) {
    switch (weight) {
        case AI_WEIGHT_POINTS:
            return _(d704);
        case AI_WEIGHT_POINTS_THRESHOLD:
            return _(d799);
        case AI_WEIGHT_PROXIMITY:
            return _(d705);
        case AI_WEIGHT_RETALIATION:
            return _(d706);
        case AI_WEIGHT_MEMORY:
            return _(d707);
        case AI_WEIGHT_CROWDING:
            return _(d708);
        case AI_WEIGHT_HUMAN_BIAS:
            return _(d709);
        case AI_WEIGHT_LOCK_TURNS:
            return _(d70a);
        case AI_WEIGHT_SWITCH_MARGIN:
            return _(d70b);
        case AI_WEIGHT_RUSH_TURNS:
            return _(d79b);
        default:
            return "";
    }
}

const char* AiTargeting_GetWeightDescription(int32_t weight) {
    switch (weight) {
        case AI_WEIGHT_POINTS:
            return _(d70c);
        case AI_WEIGHT_POINTS_THRESHOLD:
            return _(d79a);
        case AI_WEIGHT_PROXIMITY:
            return _(d70d);
        case AI_WEIGHT_RETALIATION:
            return _(d70e);
        case AI_WEIGHT_MEMORY:
            return _(d70f);
        case AI_WEIGHT_CROWDING:
            return _(d710);
        case AI_WEIGHT_HUMAN_BIAS:
            return _(d711);
        case AI_WEIGHT_LOCK_TURNS:
            return _(d712);
        case AI_WEIGHT_SWITCH_MARGIN:
            return _(d713);
        case AI_WEIGHT_RUSH_TURNS:
            return _(d79c);
        default:
            return "";
    }
}

const char* AiTargeting_GetModeName(int32_t mode) {
    switch (mode) {
        case AI_TARGETING_BALANCED:
            return _(d702);
        case AI_TARGETING_FREE_FOR_ALL:
            return _(d703);
        default:
            return _(d701);
    }
}

AiTargetingConfig AiTargeting_Clamp(const AiTargetingConfig& config) {
    AiTargetingConfig result;

    result.mode = std::clamp(config.mode, 0, AI_TARGETING_MODE_COUNT - 1);

    for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
        result.weights[i] =
            std::clamp(config.weights[i], AiTargeting_WeightInfos[i].minimum, AiTargeting_WeightInfos[i].maximum);
    }

    return result;
}

AiTargetingConfig AiTargeting_GetDefaultConfig() {
    AiTargetingConfig config;

    config.mode = AI_TARGETING_CLASSIC;

    for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
        config.weights[i] = AiTargeting_WeightInfos[i].default_value;
    }

    return config;
}

static AiTargetingConfig AiTargeting_ReadSettings(int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    AiTargetingConfig config;

    config.mode = settings->GetNumericValue(AiTeams_GetSettingKey(team, AI_TARGETING_MODE_SETTING));

    for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
        config.weights[i] = settings->GetNumericValue(AiTeams_GetSettingKey(team, AiTargeting_WeightInfos[i].key));
    }

    return AiTargeting_Clamp(config);
}

bool AiTargeting_HasSettingsTeamConfig(int32_t team) {
    return AiTeams_IsTeam(team) &&
           ResourceManager_GetSettings()->GetNumericValue(AiTeams_GetCustomKey(team, AI_TARGETING_MODE_SETTING)) != 0;
}

AiTargetingConfig AiTargeting_GetSettingsConfig(int32_t team) {
    return AiTargeting_ReadSettings(AiTargeting_HasSettingsTeamConfig(team) ? team : AI_TEAMS_ALL);
}

void AiTargeting_SetSettingsConfig(const AiTargetingConfig& config, int32_t team) {
    const auto settings = ResourceManager_GetSettings();
    const AiTargetingConfig clamped = AiTargeting_Clamp(config);

    if (AiTeams_IsTeam(team)) {
        settings->SetNumericValue(AiTeams_GetCustomKey(team, AI_TARGETING_MODE_SETTING), 1);
    }

    settings->SetNumericValue(AiTeams_GetSettingKey(team, AI_TARGETING_MODE_SETTING), clamped.mode);

    for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
        settings->SetNumericValue(AiTeams_GetSettingKey(team, AiTargeting_WeightInfos[i].key), clamped.weights[i]);
    }
}

void AiTargeting_ClearSettingsTeamConfig(int32_t team) {
    /* only a switch that is on is written, so that settings.json gets no sections for teams that never had values */
    if (AiTargeting_HasSettingsTeamConfig(team)) {
        ResourceManager_GetSettings()->SetNumericValue(AiTeams_GetCustomKey(team, AI_TARGETING_MODE_SETTING), 0);
    }
}

const AiTargetingConfig& AiTargeting_GetConfig(int32_t team) {
    if (AiTeams_IsTeam(team) && AiTargeting_TeamConfigs[team]) {
        return *AiTargeting_TeamConfigs[team];
    }

    return AiTargeting_Config;
}

/* Applies a change of the values, every computer player whose mode changed chooses its target again. */
template <typename Change>
static void AiTargeting_ChangeConfigs(Change change) {
    int32_t modes[PLAYER_TEAM_MAX];

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        modes[team] = AiTargeting_GetConfig(team).mode;
    }

    change();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiTargeting_GetConfig(team).mode != modes[team]) {
            AiTargeting_TargetTurns[team] = INT32_MAX / 2;
        }
    }
}

void AiTargeting_SetTeamConfigs(const AiTargetingTeamConfigs& configs) {
    AiTargeting_ChangeConfigs([&]() {
        AiTargeting_Config = AiTargeting_Clamp(configs.all);

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            AiTargeting_TeamConfigs[team].reset();

            if (configs.teams[team]) {
                AiTargeting_TeamConfigs[team] = AiTargeting_Clamp(*configs.teams[team]);
            }
        }
    });

    SDL_Log("AI targeting: %s.", AiTargeting_SaveState().c_str());
}

AiTargetingTeamConfigs AiTargeting_GetSettingsTeamConfigs() {
    AiTargetingTeamConfigs configs;

    configs.all = AiTargeting_GetSettingsConfig(AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiTargeting_HasSettingsTeamConfig(team)) {
            configs.teams[team] = AiTargeting_GetSettingsConfig(team);
        }
    }

    return configs;
}

void AiTargeting_SetSettingsTeamConfigs(const AiTargetingTeamConfigs& configs) {
    AiTargeting_SetSettingsConfig(configs.all, AI_TEAMS_ALL);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (configs.teams[team]) {
            AiTargeting_SetSettingsConfig(*configs.teams[team], team);

        } else {
            AiTargeting_ClearSettingsTeamConfig(team);
        }
    }
}

AiTargetingTeamConfigs AiTargeting_GetTeamConfigs() {
    AiTargetingTeamConfigs configs;

    configs.all = AiTargeting_Config;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        configs.teams[team] = AiTargeting_TeamConfigs[team];
    }

    return configs;
}

static void AiTargeting_ClearState() {
    std::memset(AiTargeting_Grievance, 0, sizeof(AiTargeting_Grievance));
    std::fill(std::begin(AiTargeting_TargetTurns), std::end(AiTargeting_TargetTurns), 0);
    std::fill(std::begin(AiTargeting_RushTarget), std::end(AiTargeting_RushTarget), -1);

    for (auto& config : AiTargeting_TeamConfigs) {
        config.reset();
    }
}

void AiTargeting_Init() {
    AiTargeting_ClearState();

    AiTargeting_Config = AiTargeting_GetSettingsConfig();

    if (Ai_IsCustomGameSetup()) {
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
            if (AiTargeting_HasSettingsTeamConfig(team)) {
                AiTargeting_TeamConfigs[team] = AiTargeting_ReadSettings(team);
            }
        }

    } else {
        AiTargeting_Config.mode = AI_TARGETING_CLASSIC;
    }
}

void AiTargeting_InitClassic() {
    AiTargeting_ClearState();

    AiTargeting_Config = AiTargeting_GetSettingsConfig();
    AiTargeting_Config.mode = AI_TARGETING_CLASSIC;
}

void AiTargeting_RecordDamage(uint16_t victim, uint16_t attacker, int32_t value) {
    if (victim >= PLAYER_TEAM_MAX - 1 || attacker >= PLAYER_TEAM_MAX - 1 || victim == attacker || value <= 0) {
        return;
    }

    if (UnitsManager_TeamInfo[victim].team_type != TEAM_TYPE_COMPUTER) {
        return;
    }

    AiTargeting_Grievance[victim][attacker] = std::min(AiTargeting_Grievance[victim][attacker] + value, 1000000);
}

void AiTargeting_BeginTurn(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX) {
        return;
    }

    const int32_t memory = AiTargeting_GetConfig(team).weights[AI_WEIGHT_MEMORY];

    for (int32_t attacker = 0; attacker < PLAYER_TEAM_MAX; ++attacker) {
        AiTargeting_Grievance[team][attacker] = (AiTargeting_Grievance[team][attacker] * memory) / 100;
    }
}

static bool AiTargeting_IsCandidate(uint16_t team, int32_t candidate) {
    if (candidate < PLAYER_TEAM_RED || candidate >= PLAYER_TEAM_MAX - 1 || candidate == team) {
        return false;
    }

    const auto team_type = UnitsManager_TeamInfo[candidate].team_type;

    return team_type == TEAM_TYPE_PLAYER || team_type == TEAM_TYPE_REMOTE || team_type == TEAM_TYPE_COMPUTER;
}

static bool AiTargeting_IsHuman(int32_t team) {
    return UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER ||
           UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_REMOTE;
}

/* The distance from \p position to the nearest unit of \p candidate that computer player \p team has seen, or -1. */
static int32_t AiTargeting_GetKnownDistance(uint16_t team, int32_t candidate, Point position) {
    int32_t minimum_distance = -1;

    for (auto it = AiPlayer_Teams[team].GetSpottedUnits().Begin(),
              it_end = AiPlayer_Teams[team].GetSpottedUnits().End();
         it != it_end; ++it) {
        UnitInfo* unit = (*it).GetUnit();

        if (unit && unit->team == candidate) {
            const int32_t distance = Access_GetApproximateDistance(position, (*it).GetLastPosition());

            if (minimum_distance < 0 || distance < minimum_distance) {
                minimum_distance = distance;
            }
        }
    }

    return minimum_distance;
}

/* The team that is about to win by points within the rush turns of computer player \p team, or -1. The rate of a team
 * is its number of powered eco-spheres, the same estimate the game uses for the end of a mission.
 */
static int32_t AiTargeting_FindRushTarget(uint16_t team, int32_t* turns_out) {
    const auto& config = AiTargeting_GetConfig(team);
    const int32_t rush_turns = config.weights[AI_WEIGHT_RUSH_TURNS];

    if (config.mode == AI_TARGETING_CLASSIC || ini_setting_victory_type != VICTORY_TYPE_SCORE || rush_turns <= 0) {
        return -1;
    }

    int32_t rates[PLAYER_TEAM_MAX] = {};

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() == GREENHSE && (*it).GetOrder() == ORDER_POWER_ON && (*it).team < PLAYER_TEAM_MAX) {
            ++rates[(*it).team];
        }
    }

    int32_t best_team = -1;
    int32_t best_turns = 0;

    for (int32_t candidate = PLAYER_TEAM_RED; candidate < PLAYER_TEAM_MAX - 1; ++candidate) {
        if (!AiTargeting_IsCandidate(team, candidate) || rates[candidate] <= 0) {
            continue;
        }

        const int32_t points = UnitsManager_TeamInfo[candidate].team_points;
        const int32_t missing = ini_setting_victory_limit - points;
        const int32_t turns = missing <= 0 ? 0 : (missing + rates[candidate] - 1) / rates[candidate];

        if (turns > rush_turns) {
            continue;
        }

        if (best_team < 0 || turns < best_turns ||
            (turns == best_turns && points > static_cast<int32_t>(UnitsManager_TeamInfo[best_team].team_points))) {
            best_team = candidate;
            best_turns = turns;
        }
    }

    if (best_team >= 0 && turns_out) {
        *turns_out = best_turns;
    }

    return best_team;
}

int16_t AiTargeting_ChooseTarget(uint16_t team, int16_t current_target, Point position) {
    const auto& weights = AiTargeting_GetConfig(team).weights;
    const bool has_target = AiTargeting_IsCandidate(team, current_target);

    int32_t rush_turns = 0;
    const int32_t rush_target = AiTargeting_FindRushTarget(team, &rush_turns);

    if (team < PLAYER_TEAM_MAX) {
        /* when a rush ends the target is chosen again at once instead of being held for the lock turns */
        if (rush_target < 0 && AiTargeting_RushTarget[team] >= 0) {
            AiTargeting_TargetTurns[team] = INT32_MAX / 2;
        }

        AiTargeting_RushTarget[team] = rush_target;
    }

    if (rush_target >= 0) {
        if (rush_target != current_target) {
            AiTargeting_TargetTurns[team] = 0;

            SDL_Log("AI targeting: team %i rushes team %i (wins in %i turns).", team, rush_target, rush_turns);

        } else {
            ++AiTargeting_TargetTurns[team];
        }

        return static_cast<int16_t>(rush_target);
    }

    /* a target picked before anything was known about it is not held on to */
    if (has_target && AiTargeting_TargetTurns[team] < weights[AI_WEIGHT_LOCK_TURNS] &&
        (AiTargeting_GetKnownDistance(team, current_target, position) >= 0 ||
         AiTargeting_Grievance[team][current_target] > 0)) {
        ++AiTargeting_TargetTurns[team];

        return current_target;
    }

    const int32_t map_diagonal = std::max(
        1, static_cast<int32_t>(std::sqrt(static_cast<double>(ResourceManager_MapSize.x * ResourceManager_MapSize.x +
                                                              ResourceManager_MapSize.y * ResourceManager_MapSize.y))));
    const int32_t own_points = UnitsManager_TeamInfo[team].team_points;

    /* the lead counts in percent of the goal: the points that win a score game, else the highest score */
    int64_t goal = own_points;

    if (ini_setting_victory_type == VICTORY_TYPE_SCORE) {
        goal = ini_setting_victory_limit;

    } else {
        for (int32_t candidate = PLAYER_TEAM_RED; candidate < PLAYER_TEAM_MAX - 1; ++candidate) {
            if (AiTargeting_IsCandidate(team, candidate)) {
                goal = std::max<int64_t>(goal, UnitsManager_TeamInfo[candidate].team_points);
            }
        }
    }

    goal = std::max<int64_t>(1, goal);

    int32_t best_team = -1;
    int64_t best_score = 0;
    std::string report;

    /* starting after the own team number spreads the computer players over different targets when scores tie */
    for (int32_t i = 1; i < PLAYER_TEAM_MAX - 1; ++i) {
        const int32_t candidate = (team + i) % (PLAYER_TEAM_MAX - 1);

        if (!AiTargeting_IsCandidate(team, candidate)) {
            continue;
        }

        const int32_t points = static_cast<int32_t>(UnitsManager_TeamInfo[candidate].team_points) - own_points;
        const int32_t distance = AiTargeting_GetKnownDistance(team, candidate, position);
        const int32_t proximity =
            distance < 0 ? 0 : (weights[AI_WEIGHT_PROXIMITY] * std::max(0, map_diagonal - distance)) / map_diagonal;
        const int32_t grievance = AiTargeting_Grievance[team][candidate];
        int32_t crowding = 0;

        for (int32_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_MAX - 1; ++other) {
            if (other != team && UnitsManager_TeamInfo[other].team_type == TEAM_TYPE_COMPUTER &&
                AiPlayer_Teams[other].GetTargetTeam() == candidate) {
                ++crowding;
            }
        }

        /* leads and deficits inside the threshold count 0 */
        const int64_t points_score = std::abs(static_cast<int64_t>(points)) * 100 <
                                             static_cast<int64_t>(weights[AI_WEIGHT_POINTS_THRESHOLD]) * goal
                                         ? 0
                                         : static_cast<int64_t>(weights[AI_WEIGHT_POINTS]) * points * 100 / goal;

        int64_t score = points_score + proximity +
                        (static_cast<int64_t>(weights[AI_WEIGHT_RETALIATION]) * grievance) / 10 -
                        static_cast<int64_t>(weights[AI_WEIGHT_CROWDING]) * crowding;

        if (AiTargeting_IsHuman(candidate)) {
            score += weights[AI_WEIGHT_HUMAN_BIAS];
        }

        if (has_target && candidate == current_target) {
            score += weights[AI_WEIGHT_SWITCH_MARGIN];
        }

        report +=
            std::format(" [team {}: score {}, lead {:+.1f}% ({:+}), distance {}, damage {}, crowded {}]", candidate,
                        score, points * 100.0 / static_cast<double>(goal), points, distance, grievance, crowding);

        if (best_team < 0 || score > best_score) {
            best_team = candidate;
            best_score = score;
        }
    }

    if (best_team < 0) {
        return current_target;
    }

    if (best_team != current_target) {
        AiTargeting_TargetTurns[team] = 0;

        SDL_Log("AI targeting: team %i targets team %i.%s", team, best_team, report.c_str());

    } else {
        ++AiTargeting_TargetTurns[team];
    }

    return static_cast<int16_t>(best_team);
}

int32_t AiTargeting_GetRushTarget(uint16_t team) { return team < PLAYER_TEAM_MAX ? AiTargeting_RushTarget[team] : -1; }

void AiTargeting_GetTargetTeams(uint16_t team, bool* teams) {
    if (AiTargeting_GetConfig(team).mode == AI_TARGETING_FREE_FOR_ALL) {
        std::fill(teams, teams + PLAYER_TEAM_MAX, true);

        return;
    }

    std::fill(teams, teams + PLAYER_TEAM_MAX, false);

    teams[PLAYER_TEAM_ALIEN] = true;

    const int16_t target_team = AiPlayer_Teams[team].GetTargetTeam();

    if (target_team >= PLAYER_TEAM_RED && target_team < PLAYER_TEAM_MAX) {
        teams[target_team] = true;
    }

    for (int32_t other = PLAYER_TEAM_RED; other < PLAYER_TEAM_MAX - 1; ++other) {
        if (other == team) {
            continue;
        }

        /* fight back against whoever hurt us lately */
        if (team < PLAYER_TEAM_MAX && AiTargeting_Grievance[team][other] > 0) {
            teams[other] = true;
        }

        if (UnitsManager_TeamInfo[other].team_type == TEAM_TYPE_COMPUTER &&
            AiPlayer_Teams[other].GetTargetTeam() == team) {
            teams[other] = true;
        }
    }
}

static json AiTargeting_ConfigToJson(const AiTargetingConfig& config) {
    json data;

    data["mode"] = config.mode;

    for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
        data["weights"][AiTargeting_WeightInfos[i].key + AiTargeting_KeyPrefixLength] = config.weights[i];
    }

    return data;
}

/* \p base gives the values the JSON text lacks */
static AiTargetingConfig AiTargeting_ConfigFromJson(const json& data, const AiTargetingConfig& base) {
    AiTargetingConfig config = base;

    config.mode = data.value("mode", static_cast<int32_t>(AI_TARGETING_CLASSIC));

    if (data.contains("weights") && data["weights"].is_object()) {
        for (int32_t i = 0; i < AI_WEIGHT_COUNT; ++i) {
            config.weights[i] =
                data["weights"].value(AiTargeting_WeightInfos[i].key + AiTargeting_KeyPrefixLength, config.weights[i]);
        }

        /* saves from before the lead weight keep their points weight, turned into score per percent of the goal */
        if (!data["weights"].contains("lead") && data["weights"].contains("points") &&
            data["weights"]["points"].is_number()) {
            const double goal = ini_setting_victory_type == VICTORY_TYPE_SCORE
                                    ? static_cast<double>(std::max(1, ini_setting_victory_limit))
                                    : 100.0;

            config.weights[AI_WEIGHT_POINTS] =
                static_cast<int32_t>(std::lround(data["weights"]["points"].get<double>() * goal / 100.0));
        }
    }

    return AiTargeting_Clamp(config);
}

std::string AiTargeting_SaveState() {
    /* the values of all computer players stay at the top, where older versions of the game look for them */
    json data = AiTargeting_ConfigToJson(AiTargeting_Config);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (AiTargeting_TeamConfigs[team]) {
            data["teams"][std::to_string(team + 1)] = AiTargeting_ConfigToJson(*AiTargeting_TeamConfigs[team]);
        }
    }

    for (int32_t victim = 0; victim < PLAYER_TEAM_MAX; ++victim) {
        json row = json::array();

        for (int32_t attacker = 0; attacker < PLAYER_TEAM_MAX; ++attacker) {
            row.push_back(AiTargeting_Grievance[victim][attacker]);
        }

        data["damage"].push_back(row);
        data["target_turns"].push_back(AiTargeting_TargetTurns[victim]);
        data["rush"].push_back(AiTargeting_RushTarget[victim]);
    }

    return data.dump();
}

bool AiTargeting_LoadState(const std::string& text) {
    AiTargeting_InitClassic();

    try {
        const json data = json::parse(text);

        /* weights missing from the save keep the values from the settings */
        AiTargeting_Config = AiTargeting_ConfigFromJson(data, AiTargeting_Config);

        if (data.contains("teams") && data["teams"].is_object()) {
            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
                const std::string key = std::to_string(team + 1);

                if (data["teams"].contains(key) && data["teams"][key].is_object()) {
                    AiTargeting_TeamConfigs[team] = AiTargeting_ConfigFromJson(data["teams"][key], AiTargeting_Config);
                }
            }
        }

        if (data.contains("damage") && data["damage"].is_array()) {
            for (int32_t victim = 0; victim < PLAYER_TEAM_MAX && victim < static_cast<int32_t>(data["damage"].size());
                 ++victim) {
                const auto& row = data["damage"][victim];

                for (int32_t attacker = 0; attacker < PLAYER_TEAM_MAX && attacker < static_cast<int32_t>(row.size());
                     ++attacker) {
                    AiTargeting_Grievance[victim][attacker] = row[attacker].get<int32_t>();
                }
            }
        }

        if (data.contains("target_turns") && data["target_turns"].is_array()) {
            for (int32_t team = 0; team < PLAYER_TEAM_MAX && team < static_cast<int32_t>(data["target_turns"].size());
                 ++team) {
                AiTargeting_TargetTurns[team] = data["target_turns"][team].get<int32_t>();
            }
        }

        if (data.contains("rush") && data["rush"].is_array()) {
            for (int32_t team = 0; team < PLAYER_TEAM_MAX && team < static_cast<int32_t>(data["rush"].size()); ++team) {
                AiTargeting_RushTarget[team] = data["rush"][team].get<int32_t>();
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("AI targeting: cannot read the saved state (%s), using the classic rules.", e.what());

        AiTargeting_InitClassic();

        return false;
    }

    SDL_Log("AI targeting: loaded mode %i.", AiTargeting_Config.mode);

    return true;
}
