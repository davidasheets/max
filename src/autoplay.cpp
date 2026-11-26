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
#include "autoplay.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "ai.hpp"
#include "ai_version.hpp"
#include "aieconomy.hpp"
#include "ailoadout.hpp"
#include "aiplayer.hpp"
#include "airesearch.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "custommaps.hpp"
#include "economyreport.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "loadout.hpp"
#include "menu.hpp"
#include "missionmanager.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "saveloadmenu.hpp"
#include "settings.hpp"
#include "task.hpp"
#include "task_manager.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

extern bool GameManager_PlayScenarioIntro;

namespace {

struct AutoplayTeam {
    std::string label;
    AiEconomyConfig economy;
    /* the AI research weights of the team (the "research" object of the entry), the defaults when not set */
    AiResearchConfig research;
    int32_t clan{TEAM_CLAN_RANDOM};
    int32_t strategy{0};
    std::array<int32_t, AUTOPLAY_SWITCH_COUNT> switch_values{};
    std::array<bool, AUTOPLAY_SWITCH_COUNT> switch_set{};
    /* a loadout in the format of the loadout files (see loadout.hpp) that the team buys instead of choosing its own
     * start units, see ailoadout.hpp; null for none
     */
    json loadout;
    /* the entry sets the economy (a game that is loaded from a save keeps the saved economy of the other teams) */
    bool economy_set{false};
    /* the entry sets research weights */
    bool research_set{false};
};

/* the names of the switches in the game file, in the order of AutoplaySwitch */
const std::array<const char*, AUTOPLAY_SWITCH_COUNT> Autoplay_SwitchNames{
    "no_end_estimate", "reserve",    "constructor_cap",   "idle_ok",     "storage_cap",
    "survey_ring",     "mine_reach", "factory_per_mines", "heavy_plant", "builder_stock"};

struct AutoplayConfig {
    std::string world{"GREEN_3"};
    uint32_t seed{1};
    int32_t turns{100};
    int32_t play_mode{1};
    int32_t opponent{OPPONENT_TYPE_EXPERT};
    int32_t start_gold{150};
    int32_t raw_resource{1};
    int32_t fuel_resource{1};
    int32_t gold_resource{1};
    int32_t alien_derelicts{0};
    int32_t victory_limit{100};
    int32_t victory_type{VICTORY_TYPE_DURATION};
    std::vector<AutoplayTeam> teams;
    /* a .dta save file to play on from instead of a new game (empty: a new game); then the teams are the teams of the
     * save, the first listed_teams of them with the entries of the config
     */
    std::string load;
    size_t listed_teams{0};
    /* the metrics of the turns up to this turn are written, then the game ends: turns, or the turn of the loaded save
     * plus turns
     */
    int32_t stop_turn{0};
    std::string output;
    /* the game ends early when the team with the most asset value has at least early_stop_lead times the asset value of
     * the next team for early_stop_turns turns in a row (0: never)
     */
    double early_stop_lead{0.0};
    int32_t early_stop_turns{20};
    /* the rule Eliminate nearly dead teams (rules eliminate_units / eliminate_turns): a team with no buildings and no
     * builders and at most eliminate_units units for eliminate_turns turns in a row is removed (0: off)
     */
    int32_t eliminate_units{0};
    int32_t eliminate_turns{2};
    /* settings of the game rules set for this game ("rules" object of the game file, e.g. "original_game": 1), applied
     * after the other settings; the keys must be settings of the game
     */
    std::vector<std::pair<std::string, int32_t>> rules;
    /* save and load round trip (tools/aitest/roundtrip.py): at the start of save_turn the game is saved to save_file
     * (a file name in the save folder) and goes on with the random numbers a load of it starts with; at the start of
     * dump_turn the state of the units and teams is written to dump_file; player_load loads a save as a player does:
     * the random numbers and the built statistics of the save go on (otherwise the seed's sequence starts and the
     * statistics are counted again as at the start of a mission)
     */
    int32_t save_turn{0};
    std::string save_file;
    int32_t dump_turn{0};
    std::string dump_file;
    bool player_load{false};
};

AutoplayConfig Autoplay_Config;
FILE* Autoplay_Output{nullptr};
int32_t Autoplay_LastTurn{0};
uint64_t Autoplay_StartTime{0};
uint64_t Autoplay_LastTurnTick{0};
int64_t Autoplay_LastTurnMs{0};
bool Autoplay_ConfigWritten{false};
/* how often the game asked for each switch that the team sets, shows that the code place was reached */
std::array<std::array<uint64_t, AUTOPLAY_SWITCH_COUNT>, PLAYER_TEAM_MAX> Autoplay_SwitchUses{};
std::array<bool, PLAYER_TEAM_MAX> Autoplay_Eliminated{};

/* the combat counters of every team, cumulative from the start (or the load) of the game, see Autoplay_RecordDamage()
 */
struct AutoplayCombat {
    int64_t kills{0};
    int64_t kills_value{0};
    int64_t losses_value{0};
    int64_t damage_dealt{0};
    int32_t first_attack_turn{0};
    int32_t first_hit_turn{0};
    /* own mining stations and builders (constructors, engineers, surveyors) destroyed by enemies, for raids (item 70) */
    int64_t mines_lost{0};
    int64_t builders_lost{0};
};

std::array<AutoplayCombat, PLAYER_TEAM_MAX> Autoplay_Combat{};

void Autoplay_ResetCombat() { Autoplay_Combat.fill(AutoplayCombat{}); }

[[noreturn]] void Autoplay_Exit(int32_t code) {
    if (Autoplay_Output) {
        fclose(Autoplay_Output);
        Autoplay_Output = nullptr;
    }

    fflush(nullptr);

    /* no destructors: the settings are not written to disk */
    std::_Exit(code);
}

[[noreturn]] void Autoplay_Fail(const std::string& message) {
    SDL_Log("Autoplay: %s", message.c_str());

    Autoplay_Exit(2);
}

std::string Autoplay_Lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });

    return text;
}

int32_t Autoplay_FindValue(const std::string& key) {
    const std::string full = key.starts_with("ai_economy_") ? key : "ai_economy_" + key;

    for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
        if (full == AiEconomy_GetValueInfo(i).key) {
            return i;
        }
    }

    return -1;
}

int32_t Autoplay_FindResearchValue(const std::string& key) {
    const std::string full = key.starts_with("ai_research_") ? key : "ai_research_" + key;

    for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
        if (full == AiResearch_GetValueInfo(i).key) {
            return i;
        }
    }

    return -1;
}

int32_t Autoplay_FindPreset(const std::string& name) {
    for (int32_t i = 0; i < AI_ECONOMY_PRESET_COUNT; ++i) {
        if (Autoplay_Lower(AiEconomy_GetPresetName(i)) == Autoplay_Lower(name)) {
            return i;
        }
    }

    return -1;
}

AutoplayTeam Autoplay_ParseTeam(const json& entry) {
    AutoplayTeam team;
    const auto balanced = AiEconomy_GetPresetConfig(AI_ECONOMY_PRESET_BALANCED);

    team.economy = balanced;
    team.research = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_BALANCED);
    team.label = AiEconomy_GetPresetName(AI_ECONOMY_PRESET_BALANCED);

    if (!entry.is_object()) {
        return team;
    }

    team.economy_set = entry.contains("economy");
    team.clan = entry.value("clan", static_cast<int32_t>(TEAM_CLAN_RANDOM));
    team.strategy = entry.value("strategy", 0);

    const json& economy = entry.contains("economy") ? entry["economy"] : json();

    if (economy.is_string()) {
        const int32_t preset = Autoplay_FindPreset(economy.get<std::string>());

        if (preset < 0) {
            Autoplay_Fail("unknown economy preset " + economy.get<std::string>());
        }

        team.economy = AiEconomy_GetPresetConfig(preset);
        team.label = AiEconomy_GetPresetName(preset);

    } else if (economy.is_object()) {
        std::string label;

        /* the label is the preset, the overridden values and the switches, joined with + */
        team.label = AiEconomy_GetPresetName(AI_ECONOMY_PRESET_BALANCED);

        /* the preset first: the keys of a JSON object come in alphabetical order, the values go over the preset */
        if (economy.contains("preset")) {
            const int32_t preset = Autoplay_FindPreset(economy["preset"].get<std::string>());

            if (preset < 0) {
                Autoplay_Fail("unknown economy preset " + economy["preset"].get<std::string>());
            }

            team.economy = AiEconomy_GetPresetConfig(preset);
            team.label = AiEconomy_GetPresetName(preset);
        }

        for (const auto& [key, value] : economy.items()) {
            if (key == "preset") {
                continue;
            }

            const int32_t index = Autoplay_FindValue(key);

            if (index < 0) {
                Autoplay_Fail("unknown economy value " + key);
            }

            team.economy.values[index] = value.get<int32_t>();

            std::string short_key = key.starts_with("ai_economy_") ? key.substr(11) : key;

            label += "+" + short_key + "=" + std::to_string(value.get<int32_t>());
        }

        team.economy = AiEconomy_Clamp(team.economy);
        team.label += label;
    }

    /* research weights of this team only, an object of ai_research_* values (the key may leave out the prefix) */
    if (entry.contains("research")) {
        const json& research = entry["research"];

        if (!research.is_object()) {
            Autoplay_Fail("research must be an object of ai_research_* values");
        }

        team.research_set = true;

        for (const auto& [key, value] : research.items()) {
            const int32_t index = Autoplay_FindResearchValue(key);

            if (index < 0) {
                Autoplay_Fail("unknown research value " + key);
            }

            if (!value.is_number_integer()) {
                Autoplay_Fail("the research value " + key + " needs an integer");
            }

            team.research.values[index] = value.get<int32_t>();

            team.label += "+research_" + (key.starts_with("ai_research_") ? key.substr(12) : key) + "=" +
                          std::to_string(value.get<int32_t>());
        }

        team.research = AiResearch_Clamp(team.research);
    }

    /* a free word that keeps teams apart in the results that the rest of the label does not, e.g. a clan */
    if (entry.contains("tag")) {
        team.label += "+" + entry["tag"].get<std::string>();
    }

    if (entry.contains("loadout")) {
        team.loadout = entry["loadout"];

        if (!team.loadout.is_object() || !team.loadout.contains("units")) {
            Autoplay_Fail("a loadout must be an object in the format of the loadout files");
        }

        team.label += "+loadout=" + team.loadout.value("name", std::string("unnamed"));
    }

    if (entry.contains("switches")) {
        const json& switches = entry["switches"];

        if (!switches.is_object()) {
            Autoplay_Fail("switches must be an object");
        }

        for (const auto& [key, value] : switches.items()) {
            const auto it = std::find(Autoplay_SwitchNames.begin(), Autoplay_SwitchNames.end(), key);

            if (it == Autoplay_SwitchNames.end()) {
                Autoplay_Fail("unknown switch " + key);
            }

            if (!value.is_number_integer()) {
                Autoplay_Fail("the switch " + key + " needs an integer");
            }

            const auto id = static_cast<size_t>(it - Autoplay_SwitchNames.begin());

            team.switch_values[id] = value.get<int32_t>();
            team.switch_set[id] = true;
        }

        /* in the order of the switch list, so that the label is stable */
        for (size_t id = 0; id < Autoplay_SwitchNames.size(); ++id) {
            if (team.switch_set[id]) {
                team.label +=
                    std::string("+") + Autoplay_SwitchNames[id] + "=" + std::to_string(team.switch_values[id]);
            }
        }
    }

    return team;
}

void Autoplay_LoadConfig(const std::string& path) {
    std::ifstream file(path);

    if (!file) {
        Autoplay_Fail("cannot open " + path);
    }

    json data = json::parse(file, nullptr, false, true);

    if (data.is_discarded() || !data.is_object()) {
        Autoplay_Fail("cannot parse " + path);
    }

    AutoplayConfig& config = Autoplay_Config;

    config.world = data.value("world", config.world);
    config.seed = data.value("seed", config.seed);
    config.turns = data.value("turns", config.turns);
    config.play_mode = data.value("play_mode", std::string("simultaneous")) == "turn_based" ? 0 : 1;
    config.start_gold = data.value("start_gold", config.start_gold);
    config.raw_resource = data.value("raw_resource", config.raw_resource);
    config.fuel_resource = data.value("fuel_resource", config.fuel_resource);
    config.gold_resource = data.value("gold_resource", config.gold_resource);
    config.alien_derelicts = data.value("alien_derelicts", config.alien_derelicts);
    config.victory_limit = data.value("victory_limit", config.victory_limit);
    config.output = data.value("output", std::string());
    config.load = data.value("load", std::string());
    config.save_turn = data.value("save_turn", 0);
    config.save_file = data.value("save_file", std::string("roundtrip.dta"));
    config.dump_turn = data.value("dump_turn", 0);
    config.dump_file = data.value("dump_file", std::string());
    config.player_load = data.value("player_load", false);
    config.stop_turn = config.turns;
    config.early_stop_lead = data.value("early_stop_lead", config.early_stop_lead);
    config.early_stop_turns = std::max(1, data.value("early_stop_turns", config.early_stop_turns));
    config.eliminate_units = std::max(0, data.value("eliminate_units", config.eliminate_units));
    config.eliminate_turns = std::max(1, data.value("eliminate_turns", config.eliminate_turns));

    if (data.contains("rules")) {
        const json& rules = data["rules"];

        if (!rules.is_object()) {
            Autoplay_Fail("rules must be an object of setting name: value");
        }

        for (const auto& [key, value] : rules.items()) {
            if (!value.is_number_integer()) {
                Autoplay_Fail("rules: " + key + " must be a whole number");
            }

            config.rules.emplace_back(key, value.get<int32_t>());
        }
    }

    {
        const std::string type = Autoplay_Lower(data.value("victory_type", std::string("duration")));

        if (type == "duration") {
            config.victory_type = VICTORY_TYPE_DURATION;

        } else if (type == "score") {
            config.victory_type = VICTORY_TYPE_SCORE;

        } else if (type == "elimination") {
            config.victory_type = VICTORY_TYPE_ELIMINATION;

        } else {
            Autoplay_Fail("unknown victory_type " + type);
        }
    }

    {
        const std::string opponent = Autoplay_Lower(data.value("opponent", std::string("expert")));
        const std::array<const char*, 6> names{"clueless", "apprentice", "average", "expert", "master", "god"};
        const auto it = std::find(names.begin(), names.end(), opponent);

        if (it == names.end()) {
            Autoplay_Fail("unknown opponent " + opponent);
        }

        config.opponent = static_cast<int32_t>(it - names.begin());
    }

    if (config.load.empty()) {
        if (!data.contains("teams") || !data["teams"].is_array() || data["teams"].size() < 2 ||
            data["teams"].size() > PLAYER_TEAM_ALIEN) {
            Autoplay_Fail("teams must list 2 to 8 teams");
        }

    } else if (data.contains("teams") && (!data["teams"].is_array() || data["teams"].size() > PLAYER_TEAM_ALIEN)) {
        Autoplay_Fail("teams must list up to 8 teams");
    }

    if (data.contains("teams") && data["teams"].is_array()) {
        for (const auto& entry : data["teams"]) {
            config.teams.push_back(Autoplay_ParseTeam(entry));
        }
    }

    config.listed_teams = config.teams.size();

    if (config.output.empty()) {
        Autoplay_Fail("output is missing");
    }
}

int32_t Autoplay_FindWorld(const std::string& name) {
    const std::string key = Autoplay_Lower(name);
    const std::array<const char*, 4> types{"snow", "crater", "green", "desert"};

    for (size_t type = 0; type < types.size(); ++type) {
        const std::string prefix = std::string(types[type]) + "_";

        if (key.starts_with(prefix) && key.size() == prefix.size() + 1 && key.back() >= '1' && key.back() <= '6') {
            const int32_t world = static_cast<int32_t>(type) * 6 + (key.back() - '1');

            /* without the planet's file the game would start on an empty map and crash (SIGFPE) */
            if (FILE* fp = ResourceManager_OpenFileResource(static_cast<ResourceID>(SNOW_1 + world),
                                                            ResourceType_GameData)) {
                fclose(fp);

            } else {
                Autoplay_Fail("the planet file of " + name + " is missing in the game data folder");
            }

            return world;
        }
    }

    CustomMaps_Refresh();

    for (size_t i = 0; i < CustomMaps_GetCount(); ++i) {
        const auto map = CustomMaps_GetMap(i);

        if (map && Autoplay_Lower(map->file_name) == key) {
            return CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);
        }
    }

    Autoplay_Fail("unknown world " + name);
}

/* the settings of a game that nobody watches: they also go over what a loaded save brings along */
void Autoplay_ApplyViewSettings() {
    const auto settings = ResourceManager_GetSettings();

    /* nothing to see or hear, nothing to save, no clock */
    settings->SetNumericValue("auto_save", 0);
    settings->SetNumericValue("effects", 0);
    settings->SetNumericValue("fast_movement", 1);
    settings->SetNumericValue("disable_music", 1);
    settings->SetNumericValue("disable_fx", 1);
    settings->SetNumericValue("disable_voice", 1);
    settings->SetNumericValue("disable_movie", 1);
    settings->SetNumericValue("intro_movie", 0);
    settings->SetNumericValue("timer", 0);
    settings->SetNumericValue("endturn", 180);
    settings->SetNumericValue("all_visible", 0);
    settings->SetNumericValue("real_time", 0);
}

void Autoplay_ApplySettings() {
    const auto settings = ResourceManager_GetSettings();
    const AutoplayConfig& config = Autoplay_Config;

    Autoplay_ApplyViewSettings();

    /* a loaded game keeps what its save says (world, rules, teams), see Autoplay_AfterLoad() */
    if (!config.load.empty()) {
        CustomMaps_Refresh();

        return;
    }

    settings->SetNumericValue("play_mode", config.play_mode);
    settings->SetNumericValue("opponent", config.opponent);
    settings->SetNumericValue("start_gold", config.start_gold);
    settings->SetNumericValue("raw_resource", config.raw_resource);
    settings->SetNumericValue("fuel_resource", config.fuel_resource);
    settings->SetNumericValue("gold_resource", config.gold_resource);
    settings->SetNumericValue("alien_derelicts", config.alien_derelicts);
    settings->SetNumericValue("victory_type", config.victory_type);
    settings->SetNumericValue("victory_limit", config.victory_limit);
    settings->SetNumericValue("distant_opponents_percent", 0);
    settings->SetNumericValue("choose_computer_sites", 0);
    settings->SetNumericValue("eliminate_units", config.eliminate_units);
    settings->SetNumericValue("eliminate_turns", config.eliminate_turns);

    for (const auto& [key, value] : config.rules) {
        /* a key the settings do not have would be ignored silently: the test would not test what it says */
        constexpr int32_t missing{std::numeric_limits<int32_t>::min()};

        if (settings->GetNumericValue(key, missing) == missing) {
            Autoplay_Fail("rules: unknown setting " + key);
        }

        settings->SetNumericValue(key, value);
    }

    menu_update_resource_levels();

    ini_setting_victory_type = config.victory_type;
    ini_setting_victory_limit = config.victory_limit;

    CustomMaps_SelectWorld(Autoplay_FindWorld(config.world));

    AiEconomyTeamConfigs economy;

    economy.all = AiEconomy_GetPresetConfig(AI_ECONOMY_PRESET_BALANCED);

    /* research weights: those of the original game, a team with a "research" object has values of its own */
    AiResearchTeamConfigs research;

    research.all = AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_BALANCED);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const bool is_used = team < static_cast<int32_t>(config.teams.size());

        settings->SetNumericValue(menu_team_player_setting[team], is_used ? TEAM_TYPE_COMPUTER : TEAM_TYPE_NONE);
        settings->SetNumericValue(menu_team_clan_setting[team], is_used ? config.teams[team].clan : TEAM_CLAN_RANDOM);

        if (is_used) {
            settings->SetNumericValue(menu_team_computer_clan_setting[team], config.teams[team].clan);
            settings->SetNumericValue(menu_team_computer_strategy_setting[team], config.teams[team].strategy);

            /* the loadout goes into the loadouts folder of the game's home, where the computer player reads it */
            std::string loadout_file;

            if (!config.teams[team].loadout.is_null()) {
                const std::filesystem::path folder = Loadout_GetFolder();
                const std::filesystem::path path = folder / ("autoplay_team" + std::to_string(team + 1) + ".json");
                std::error_code ec;

                std::filesystem::create_directories(folder, ec);

                std::ofstream file(path);

                file << config.teams[team].loadout.dump(1);
                file.close();

                Loadout loadout;
                std::string error;

                if (!file || !Loadout_Load(path, loadout, error)) {
                    Autoplay_Fail("the loadout of team " + std::to_string(team + 1) + " cannot be used: " + error);
                }

                loadout_file = path.filename().string();
            }

            settings->SetStringValue(AiLoadout_GetSettingKey(team), loadout_file);

            economy.teams[team] = config.teams[team].economy;

            if (config.teams[team].research_set) {
                research.teams[team] = config.teams[team].research;
            }
        }
    }

    AiEconomy_SetSettingsTeamConfigs(economy);
    AiResearch_SetSettingsTeamConfigs(research);
}

/* the counts of a team, all of them integers */
json Autoplay_GetTeamMetrics(uint16_t team, int32_t turn, bool is_final) {
    const CTInfo& info = UnitsManager_TeamInfo[team];
    int64_t mines{0};
    int64_t capacity_raw{0};
    int64_t capacity_fuel{0};
    int64_t capacity_gold{0};
    int64_t stored_raw{0};
    int64_t stored_fuel{0};
    int64_t stored_gold{0};
    int64_t factories_light{0};
    int64_t factories_land{0};
    int64_t factories_ship{0};
    int64_t factories_air{0};
    int64_t factories_train{0};
    int64_t buildings{0};
    int64_t units_mobile{0};
    int64_t units_combat{0};
    int64_t surveyors{0};
    int64_t asset_value{0};
    int64_t units_alive{0};
    int64_t turrets_gun{0};
    int64_t turrets_aa{0};
    int64_t turrets_missile{0};
    int64_t turrets_artillery{0};
    int64_t radars{0};
    int64_t builders{0};
    int64_t mined_raw{0};
    int64_t mined_fuel{0};
    int64_t mined_gold{0};
    int64_t constructors{0};
    int64_t engineers{0};
    int64_t builders_idle{0};
    int64_t ecospheres{0};
    int64_t ecospheres_off{0};
    int64_t power_short{0};
    /* the squares within the scan range of the stationary units, each one counted once */
    std::vector<uint8_t> territory_map(static_cast<size_t>(std::max<int32_t>(ResourceManager_MapSize.x, 0)) *
                                           static_cast<size_t>(std::max<int32_t>(ResourceManager_MapSize.y, 0)),
                                       0);
    int64_t territory{0};
    /* centers in half squares and the range of the gun turrets, the centers of the other buildings */
    std::vector<std::pair<Point, int32_t>> guns;
    std::vector<Point> targets;

    for (SmartList<UnitInfo>* list :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            UnitInfo* unit = it->Get();

            if (unit->team != team || !(unit->flags & SELECTABLE) || (unit->flags & GROUND_COVER)) {
                continue;
            }

            /* a building that is still being put down by its builder does not count yet */
            if (unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_BUILDING_READY) {
                continue;
            }

            const ResourceID type = unit->GetUnitType();

            ++units_alive;
            asset_value += unit->GetNormalRateBuildCost();

            if (unit->flags & BUILDING) {
                ++buildings;
            }

            if (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) {
                ++units_mobile;
            }

            if (UnitsManager_GetCurrentUnitValues(const_cast<CTInfo*>(&info), type)->GetAttribute(ATTRIB_ATTACK) > 0) {
                ++units_combat;
            }

            {
                const bool big = (unit->flags & BUILDING) != 0;
                const Point center(unit->grid_x * 2 + (big ? 2 : 1), unit->grid_y * 2 + (big ? 2 : 1));

                if ((unit->flags & STATIONARY) && type != CNCT_4W && type != ROAD && type != BRIDGE &&
                    type != WTRPLTFM && type != LANDMINE && type != SEAMINE) {
                    const int32_t scan = unit->GetBaseValues()->GetAttribute(ATTRIB_SCAN);
                    const int32_t x_min = std::max<int32_t>(0, (center.x - 2 * scan) / 2 - 1);
                    const int32_t x_max =
                        std::min<int32_t>(ResourceManager_MapSize.x - 1, (center.x + 2 * scan) / 2 + 1);
                    const int32_t y_min = std::max<int32_t>(0, (center.y - 2 * scan) / 2 - 1);
                    const int32_t y_max =
                        std::min<int32_t>(ResourceManager_MapSize.y - 1, (center.y + 2 * scan) / 2 + 1);

                    for (int32_t y = y_min; y <= y_max; ++y) {
                        for (int32_t x = x_min; x <= x_max; ++x) {
                            const int32_t dx = x * 2 + 1 - center.x;
                            const int32_t dy = y * 2 + 1 - center.y;
                            uint8_t& mark = territory_map[static_cast<size_t>(y) * ResourceManager_MapSize.x + x];

                            if (!mark && dx * dx + dy * dy <= 4 * scan * scan) {
                                mark = 1;
                                ++territory;
                            }
                        }
                    }
                }

                if (type == GUNTURRT) {
                    guns.emplace_back(center, unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE));

                } else if ((unit->flags & STATIONARY) && type != ANTIAIR && type != ANTIMSSL && type != ARTYTRRT &&
                           type != CNCT_4W && type != ROAD && type != BRIDGE && type != WTRPLTFM && type != LANDPAD) {
                    targets.push_back(center);
                }
            }

            /* a mine or factory that is off was switched off by the production manager for lack of power, fuel or
             * material; eco-spheres are not counted, the computer player switches them off on purpose (to feed the
             * mines) and they are reported separately
             */
            if (unit->GetOrder() == ORDER_POWER_OFF) {
                if (type == MININGST || type == LIGHTPLT || type == LANDPLT || type == SHIPYARD || type == AIRPLT ||
                    type == TRAINHAL) {
                    power_short = 1;

                } else if (type == GREENHSE) {
                    ++ecospheres_off;
                }
            }

            if (unit->GetOrder() == ORDER_POWER_ON && type == GREENHSE) {
                ++ecospheres;
            }

            if ((type == CONSTRCT || type == ENGINEER) && (!unit->GetTask() || unit->GetOrder() == ORDER_AWAIT)) {
                ++builders_idle;
            }

            switch (type) {
                case GUNTURRT: {
                    ++turrets_gun;
                } break;

                case ANTIAIR: {
                    ++turrets_aa;
                } break;

                case ANTIMSSL: {
                    ++turrets_missile;
                } break;

                case ARTYTRRT: {
                    ++turrets_artillery;
                } break;

                case RADAR: {
                    ++radars;
                } break;

                case CONSTRCT: {
                    ++builders;
                    ++constructors;
                } break;

                case ENGINEER: {
                    ++builders;
                    ++engineers;
                } break;

                case MININGST: {
                    ++mines;

                    if (unit->GetOrder() != ORDER_POWER_OFF && unit->GetOrder() != ORDER_DISABLE) {
                        mined_raw += unit->raw_mining;
                        mined_fuel += unit->fuel_mining;
                        mined_gold += unit->gold_mining;
                    }

                    capacity_raw += unit->raw_mining_max;
                    capacity_fuel += unit->fuel_mining_max;
                    capacity_gold += unit->gold_mining_max;
                } break;

                case LIGHTPLT: {
                    ++factories_light;
                } break;

                case LANDPLT: {
                    ++factories_land;
                } break;

                case SHIPYARD: {
                    ++factories_ship;
                } break;

                case AIRPLT: {
                    ++factories_air;
                } break;

                case TRAINHAL: {
                    ++factories_train;
                } break;

                case SURVEYOR: {
                    ++surveyors;
                } break;

                default: {
                } break;
            }
        }
    }

    int64_t storage_raw{0};
    int64_t storage_fuel{0};
    int64_t storage_gold{0};

    for (Complex* complex : EconomyReport_GetComplexes(team)) {
        Cargo materials;
        Cargo capacity;

        stored_raw += complex->material;
        stored_fuel += complex->fuel;
        stored_gold += complex->gold;

        complex->GetCargoInfo(materials, capacity);

        storage_raw += capacity.raw;
        storage_fuel += capacity.fuel;
        storage_gold += capacity.gold;
    }

    int64_t casualties{0};

    for (const uint32_t count : info.casualties) {
        casualties += count;
    }

    int64_t research_levels{0};

    for (const auto& topic : info.research_topics) {
        research_levels += topic.research_level;
    }

    /* percent of the buildings in range of at least 2 gun turrets */
    int64_t covered{0};

    for (const Point& target : targets) {
        int32_t count{0};

        for (const auto& [gun, range] : guns) {
            const int32_t dx = gun.x - target.x;
            const int32_t dy = gun.y - target.y;

            if (dx * dx + dy * dy <= 4 * range * range) {
                ++count;
            }
        }

        if (count >= 2) {
            ++covered;
        }
    }

    json line;

    line["ai_version"] = AI_VERSION;
    line["turn"] = turn;
    line["team"] = team;
    line["label"] = Autoplay_Config.teams[team].label;
    line["final"] = is_final ? 1 : 0;
    line["eliminated"] = units_alive == 0 ? 1 : 0;
    line["mines"] = mines;
    line["capacity_raw"] = capacity_raw;
    line["capacity_fuel"] = capacity_fuel;
    line["capacity_gold"] = capacity_gold;
    line["stored_raw"] = stored_raw;
    line["stored_fuel"] = stored_fuel;
    line["stored_gold"] = stored_gold;
    line["factories"] = factories_light + factories_land + factories_ship + factories_air + factories_train;
    line["factories_light"] = factories_light;
    line["factories_land"] = factories_land;
    line["factories_ship"] = factories_ship;
    line["factories_air"] = factories_air;
    line["factories_train"] = factories_train;
    line["buildings"] = buildings;
    line["units_mobile"] = units_mobile;
    line["units_combat"] = units_combat;
    line["surveyors"] = surveyors;
    line["asset_value"] = asset_value;
    line["units_built"] = info.stats_units_built;
    line["buildings_built"] = info.stats_buildings_built;
    line["casualties"] = casualties;
    line["kills"] = Autoplay_Combat[team].kills;
    line["kills_value"] = Autoplay_Combat[team].kills_value;
    line["losses_value"] = Autoplay_Combat[team].losses_value;
    line["damage_dealt"] = Autoplay_Combat[team].damage_dealt;
    line["first_attack_turn"] = Autoplay_Combat[team].first_attack_turn;
    line["first_hit_turn"] = Autoplay_Combat[team].first_hit_turn;
    line["mines_lost"] = Autoplay_Combat[team].mines_lost;
    line["builders_lost"] = Autoplay_Combat[team].builders_lost;
    line["territory"] = territory;
    line["team_points"] = info.team_points;
    line["research_levels"] = research_levels;
    line["gold_upgrades"] = info.stats_gold_spent_on_upgrades;
    line["turrets_gun"] = turrets_gun;
    line["turrets_aa"] = turrets_aa;
    line["turrets_missile"] = turrets_missile;
    line["turrets_artillery"] = turrets_artillery;
    line["radars"] = radars;
    line["offer_limit_units"] = Ai_GetOfferLimitCount(team);
    line["round_limit_turns"] = Ai_GetRoundLimitCount(team);
    line["attacks_held_margin"] = Ai_GetAttackHeldMarginCount(team);
    line["attacks_held_gather"] = Ai_GetAttackHeldGatherCount(team);
    line["builders"] = builders;
    line["gun_cover2_pct"] = targets.empty() ? 0 : (covered * 100) / static_cast<int64_t>(targets.size());
    {
        const AutoplayTeam& entry = Autoplay_Config.teams[team];
        json uses = json::object();

        for (size_t id = 0; id < Autoplay_SwitchNames.size(); ++id) {
            if (entry.switch_set[id]) {
                uses[Autoplay_SwitchNames[id]] = Autoplay_SwitchUses[team][id];
            }
        }

        if (!uses.empty()) {
            line["switch_uses"] = uses;
        }
    }

    line["mined_raw"] = mined_raw;
    line["mined_fuel"] = mined_fuel;
    line["mined_gold"] = mined_gold;
    line["storage_raw"] = storage_raw;
    line["storage_fuel"] = storage_fuel;
    line["storage_gold"] = storage_gold;
    line["mines_waiting"] = TaskManager_GetWaitingMineCount(team);
    line["mines_building"] = TaskManager_GetBuildingMineCount(team);
    line["constructors"] = constructors;
    line["engineers"] = engineers;
    line["builders_idle"] = builders_idle;
    line["ecospheres"] = ecospheres;
    line["turns_left"] = Task_EstimateTurnsTillMissionEnd();
    line["power_short"] = power_short;
    line["ecospheres_off"] = ecospheres_off;
    line["turn_ms"] = Autoplay_LastTurnMs;
    line["wall_ms"] = static_cast<int64_t>(SDL_GetTicks() - Autoplay_StartTime);

    return line;
}

/* One line per team before the first metrics: what the game really uses (label, strategy, all AI economy values,
 * switches), so that a result can be checked against what the experiment meant.
 */
void Autoplay_WriteConfigLines() {
    for (uint16_t team = PLAYER_TEAM_RED; team < Autoplay_Config.teams.size(); ++team) {
        const AutoplayTeam& entry = Autoplay_Config.teams[team];
        const AiEconomyConfig& economy = AiEconomy_GetConfig(team);
        json line;
        json values = json::object();
        json switches = json::object();
        json research_values = json::object();

        for (int32_t i = 0; i < AI_RESEARCH_COUNT; ++i) {
            const std::string key = AiResearch_GetValueInfo(i).key;

            research_values[key.starts_with("ai_research_") ? key.substr(12) : key] = AiResearch_Get(team, i);
        }

        for (int32_t i = 0; i < AI_ECONOMY_COUNT; ++i) {
            const std::string key = AiEconomy_GetValueInfo(i).key;

            values[key.starts_with("ai_economy_") ? key.substr(11) : key] = economy.values[i];
        }

        for (size_t id = 0; id < Autoplay_SwitchNames.size(); ++id) {
            if (entry.switch_set[id]) {
                switches[Autoplay_SwitchNames[id]] = entry.switch_values[id];
            }
        }

        line["config"] = 1;
        line["team"] = team;
        line["label"] = entry.label;
        line["strategy"] = AiPlayer_Teams[team].GetStrategy();
        line["strategy_set"] = entry.strategy;
        line["clan"] = entry.clan;
        line["economy"] = values;
        line["research"] = research_values;
        line["switches"] = switches;

        if (!entry.loadout.is_null()) {
            line["loadout"] = entry.loadout;
        }

        const std::string text = line.dump() + "\n";

        fwrite(text.data(), 1, text.size(), Autoplay_Output);
    }

    fflush(Autoplay_Output);
}

/* the asset values of the teams that are still in the game, of the last metrics written */
std::vector<int32_t> Autoplay_AliveAssets;
/* turns in a row in which the leader had the early stop lead */
int32_t Autoplay_LeadTurns{0};

/* the teams that still have units */
int32_t Autoplay_WriteMetrics(int32_t turn, bool is_final) {
    int32_t teams_alive{0};

    Autoplay_AliveAssets.clear();

    for (uint16_t team = PLAYER_TEAM_RED; team < Autoplay_Config.teams.size(); ++team) {
        const json line = Autoplay_GetTeamMetrics(team, turn, is_final);
        const bool eliminated = line["eliminated"].get<int32_t>() != 0;

        if (!eliminated) {
            ++teams_alive;

            Autoplay_AliveAssets.push_back(line.value("asset_value", 0));
        }

        /* an eliminated team is written once, when it is found out, and in the final records */
        if (!eliminated || !Autoplay_Eliminated[team] || is_final) {
            const std::string text = line.dump() + "\n";

            fwrite(text.data(), 1, text.size(), Autoplay_Output);
        }

        Autoplay_Eliminated[team] = eliminated;
    }

    fflush(Autoplay_Output);

    return teams_alive;
}

}  // namespace

/* A snapshot of every team for the analysis of saved games: units by type, the economy, and how densely the buildings
 * are covered by defensive turrets. Called from a debugger (gdb: call Autoplay_Census("/path/out.json")) in a loaded
 * game; nothing in the game calls it.
 */
/* The state of the game for the save and load round trip: every unit (sorted by team and id) and every team, the
 * things a save must keep. Written at the start of a turn by the game that saved and by the game that loaded the save.
 */
static void Autoplay_DumpState(const char* path) {
    json dump;
    std::vector<json> units;

    dump["turn"] = GameManager_TurnCounter;

    for (SmartList<UnitInfo>* list : {&UnitsManager_GroundCoverUnits, &UnitsManager_MobileLandSeaUnits,
                                      &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const UnitInfo& unit = *it;
            UnitValues* values = unit.GetBaseValues();
            json entry;

            entry["id"] = unit.GetId();
            entry["type"] = static_cast<int32_t>(unit.GetUnitType());
            entry["team"] = unit.team;
            entry["pos"] = {unit.grid_x, unit.grid_y};
            entry["order"] = {static_cast<int32_t>(unit.GetOrder()), static_cast<int32_t>(unit.GetOrderState())};
            entry["prior"] = {static_cast<int32_t>(unit.GetPriorOrder()),
                              static_cast<int32_t>(unit.GetPriorOrderState())};
            entry["flags"] = unit.flags;
            entry["hits"] = unit.hits;
            entry["ammo"] = unit.ammo;
            entry["shots"] = unit.shots;
            entry["speed"] = unit.speed;
            entry["storage"] = unit.storage;
            entry["experience"] = unit.experience;
            entry["build_time"] = unit.build_time;
            entry["mining"] = {unit.raw_mining, unit.fuel_mining, unit.gold_mining};
            entry["move_to"] = {unit.move_to_grid_x, unit.move_to_grid_y};
            entry["fire_on"] = {unit.fire_on_grid_x, unit.fire_on_grid_y};
            entry["angle"] = unit.angle;
            entry["disabled"] = unit.disabled_turns_remaining;
            entry["parent"] = unit.GetParent() ? unit.GetParent()->GetId() : -1;
            entry["values"] =
                values ? json::array({values->GetAttribute(ATTRIB_HITS), values->GetAttribute(ATTRIB_ATTACK),
                                      values->GetAttribute(ATTRIB_ARMOR), values->GetAttribute(ATTRIB_RANGE),
                                      values->GetAttribute(ATTRIB_SPEED), values->GetAttribute(ATTRIB_SCAN),
                                      values->GetAttribute(ATTRIB_ROUNDS), values->GetAttribute(ATTRIB_AMMO)})
                       : json();
            entry["auto"] = {unit.auto_survey, unit.auto_bulldozer, unit.auto_repair, unit.auto_supply,
                             unit.auto_scout};

            units.push_back(std::move(entry));
        }
    }

    std::sort(units.begin(), units.end(), [](const json& a, const json& b) {
        return std::make_pair(a["team"].get<int32_t>(), a["id"].get<int32_t>()) <
               std::make_pair(b["team"].get<int32_t>(), b["id"].get<int32_t>());
    });

    dump["units"] = units;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        const CTInfo& info = UnitsManager_TeamInfo[team];

        if (info.team_type == TEAM_TYPE_NONE) {
            continue;
        }

        json entry;

        entry["type"] = info.team_type;
        entry["points"] = info.team_points;
        entry["gold"] = info.team_units ? info.team_units->GetGold() : 0;
        entry["objects_created"] = info.number_of_objects_created;
        entry["finished_turn"] = info.finished_turn;

        for (const auto& topic : info.research_topics) {
            entry["research"].push_back({topic.research_level, topic.turns_to_complete, topic.allocation});
        }

        entry["stats"] = {info.stats_factories_built, info.stats_mines_built, info.stats_buildings_built,
                          info.stats_units_built, info.stats_gold_spent_on_upgrades};

        dump["teams"][std::to_string(team)] = entry;
    }

    /* the computer players' tasks are not saved, the game builds them again after a load: for information only */
    std::map<int32_t, int32_t> tasks;

    for (auto it = TaskManager.GetTaskList().Begin(), it_end = TaskManager.GetTaskList().End(); it != it_end; ++it) {
        ++tasks[(*it).GetType()];
    }

    for (const auto& [type, count] : tasks) {
        dump["tasks"][std::to_string(type)] = count;
    }

    std::ofstream file(path);

    file << dump.dump(1) << "\n";

    SDL_Log("Autoplay: state of turn %i written to %s.", GameManager_TurnCounter, path);
}

void Autoplay_Census(const char* path) {
    static const ResourceID defense_types[] = {GUNTURRT, ARTYTRRT, ANTIAIR, ANTIMSSL};
    json census;

    census["turn"] = GameManager_TurnCounter;
    census["map"] = {ResourceManager_MapSize.x, ResourceManager_MapSize.y};

    for (const char* option :
         {"raw_resource", "fuel_resource", "gold_resource", "opponent", "start_gold", "alien_derelicts", "play_mode"}) {
        census["options"][option] = ResourceManager_GetSettings()->GetNumericValue(option);
    }

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        const CTInfo& info = UnitsManager_TeamInfo[team];

        if (info.team_type == TEAM_TYPE_NONE) {
            continue;
        }

        struct Item {
            ResourceID type;
            Point center;
            int32_t range;
            bool building;
        };

        std::vector<Item> items;
        json counts = json::object();
        json units = json::array();

        for (SmartList<UnitInfo>* list :
             {&UnitsManager_MobileLandSeaUnits, &UnitsManager_StationaryUnits, &UnitsManager_MobileAirUnits}) {
            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                UnitInfo* unit = it->Get();

                if (unit->team != team || !(unit->flags & SELECTABLE) || unit->hits == 0) {
                    continue;
                }

                const ResourceID type = unit->GetUnitType();
                const std::string name = ResourceManager_GetUnit(type).GetSingularName().data();
                const bool big = (unit->flags & BUILDING) != 0;
                Item item{type, Point(unit->grid_x * 2 + (big ? 2 : 1), unit->grid_y * 2 + (big ? 2 : 1)),
                          unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE), big || (unit->flags & STATIONARY) != 0};

                counts[name] = counts.value(name, 0) + 1;
                items.push_back(item);

                if (unit->flags & STATIONARY) {
                    units.push_back({name, unit->grid_x, unit->grid_y,
                                     unit->GetComplex() ? static_cast<int32_t>(unit->GetComplex()->GetId()) : -1});
                }
            }
        }

        /* centers in half squares, ranges in squares */
        auto in_range = [](const Item& turret, const Item& target) {
            const int32_t dx = turret.center.x - target.center.x;
            const int32_t dy = turret.center.y - target.center.y;

            return dx * dx + dy * dy <= 4 * turret.range * turret.range;
        };

        json coverage = json::object();

        for (const ResourceID defense : defense_types) {
            int32_t histogram[6]{};
            int32_t mine_histogram[6]{};

            for (const Item& target : items) {
                if (!target.building || target.type == defense || target.type == ROAD || target.type == BRIDGE ||
                    target.type == WTRPLTFM || target.type == LANDPAD || target.type == CNCT_4W) {
                    continue;
                }

                int32_t covering{0};

                for (const Item& turret : items) {
                    if (turret.type == defense && in_range(turret, target)) {
                        ++covering;
                    }
                }

                ++histogram[std::min(covering, 5)];

                if (target.type == MININGST) {
                    ++mine_histogram[std::min(covering, 5)];
                }
            }

            coverage[ResourceManager_GetUnit(defense).GetSingularName().data()] = {
                {"buildings", std::vector<int32_t>(histogram, histogram + 6)},
                {"mines", std::vector<int32_t>(mine_histogram, mine_histogram + 6)}};
        }

        int32_t research{0};

        for (const auto& topic : info.research_topics) {
            research += topic.research_level;
        }

        json stored = {0, 0, 0};
        int32_t complexes{0};

        for (Complex* complex : EconomyReport_GetComplexes(team)) {
            stored[0] = stored[0].get<int32_t>() + complex->material;
            stored[1] = stored[1].get<int32_t>() + complex->fuel;
            stored[2] = stored[2].get<int32_t>() + complex->gold;
            ++complexes;
        }

        census["teams"].push_back({{"team", team},
                                   {"team_type", info.team_type},
                                   {"clan", info.team_clan},
                                   {"points", info.team_points},
                                   {"research_levels", research},
                                   {"gold_upgrades", info.stats_gold_spent_on_upgrades},
                                   {"units_built", info.stats_units_built},
                                   {"buildings_built", info.stats_buildings_built},
                                   {"complexes", complexes},
                                   {"stored", stored},
                                   {"counts", counts},
                                   {"coverage", coverage},
                                   {"stationary", units}});
    }

    std::ofstream(path) << census.dump(1) << "\n";
}

bool Autoplay_IsOn() {
    static const bool is_on = [] {
        const char* value = std::getenv("MAX_AUTOPLAY");

        return value != nullptr && *value != '\0';
    }();

    return is_on;
}

uint32_t Autoplay_GetSeed() { return Autoplay_Config.seed; }

int32_t Autoplay_GetSwitch(uint16_t team, AutoplaySwitch id, int32_t normal) {
    if (!Autoplay_IsOn() || team >= Autoplay_Config.teams.size() || id < 0 || id >= AUTOPLAY_SWITCH_COUNT ||
        !Autoplay_Config.teams[team].switch_set[id]) {
        return normal;
    }

    ++Autoplay_SwitchUses[team][id];

    return Autoplay_Config.teams[team].switch_values[id];
}

void Autoplay_RecordDamage(uint16_t attacker_team, uint16_t target_team, int32_t damage) {
    if (!Autoplay_IsOn() || attacker_team == target_team || attacker_team >= PLAYER_TEAM_MAX ||
        target_team >= PLAYER_TEAM_MAX || damage <= 0) {
        return;
    }

    AutoplayCombat& attacker = Autoplay_Combat[attacker_team];
    AutoplayCombat& target = Autoplay_Combat[target_team];

    attacker.damage_dealt += damage;

    if (attacker.first_attack_turn == 0) {
        attacker.first_attack_turn = GameManager_TurnCounter;
    }

    if (target.first_hit_turn == 0) {
        target.first_hit_turn = GameManager_TurnCounter;
    }
}

/* a destroyed unit counts as a kill and a loss of its value, like it counts in the asset value */
static void Autoplay_CountKill(uint16_t attacker_team, const UnitInfo* target) {
    if (!(target->flags & SELECTABLE) || (target->flags & (GROUND_COVER | EXPLODING | MISSILE_UNIT)) ||
        target->team >= PLAYER_TEAM_MAX) {
        return;
    }

    const int64_t value = target->GetNormalRateBuildCost();

    ++Autoplay_Combat[attacker_team].kills;
    Autoplay_Combat[attacker_team].kills_value += value;
    Autoplay_Combat[target->team].losses_value += value;

    switch (target->GetUnitType()) {
        case MININGST: {
            ++Autoplay_Combat[target->team].mines_lost;
        } break;

        case CONSTRCT:
        case ENGINEER:
        case SURVEYOR: {
            ++Autoplay_Combat[target->team].builders_lost;
        } break;

        default: {
        } break;
    }
}

void Autoplay_RecordKill(uint16_t attacker_team, const UnitInfo* target) {
    if (!Autoplay_IsOn() || target == nullptr || attacker_team == target->team || attacker_team >= PLAYER_TEAM_MAX) {
        return;
    }

    Autoplay_CountKill(attacker_team, target);

    /* the units inside a destroyed transport or hangar are destroyed with it, see UnitsManager_DestroyUnit() */
    const ResourceID type = target->GetUnitType();

    if (type == HANGAR || type == AIRPLT || type == SEATRANS || type == AIRTRANS || type == CLNTRANS) {
        SmartList<UnitInfo>* units =
            (type == HANGAR || type == AIRPLT) ? &UnitsManager_MobileAirUnits : &UnitsManager_MobileLandSeaUnits;

        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).GetOrder() == ORDER_IDLE && (*it).GetParent() == target) {
                if (attacker_team != (*it).team) {
                    Autoplay_CountKill(attacker_team, it->Get());
                }

                const ResourceID held_type = (*it).GetUnitType();

                if (held_type == SEATRANS || held_type == AIRTRANS || held_type == CLNTRANS) {
                    for (auto it2 = UnitsManager_MobileLandSeaUnits.Begin(),
                              it2_end = UnitsManager_MobileLandSeaUnits.End();
                         it2 != it2_end; ++it2) {
                        if ((*it2).GetOrder() == ORDER_IDLE && (*it2).GetParent() == it->Get() &&
                            attacker_team != (*it2).team) {
                            Autoplay_CountKill(attacker_team, it2->Get());
                        }
                    }
                }
            }
        }
    }
}

void Autoplay_AfterLoad() {
    AutoplayConfig& config = Autoplay_Config;

    /* a loaded game counts the combat from the load */
    Autoplay_ResetCombat();

    if (config.load.empty()) {
        return;
    }

    const auto settings = ResourceManager_GetSettings();

    /* the save brings its own timer, end turn time and display settings */
    Autoplay_ApplyViewSettings();

    /* the teams of the save: up to the last one that plays, the config entries are for the teams in the order of the
     * save (red first), the other teams are played with what the save says
     */
    size_t team_count{0};

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
            team_count = static_cast<size_t>(team) + 1;
        }
    }

    if (team_count < 2) {
        Autoplay_Fail("the save " + config.load + " has fewer than 2 teams");
    }

    if (config.listed_teams > team_count) {
        SDL_Log("Autoplay: the config lists %i teams, the save has %i, the others are ignored.",
                static_cast<int>(config.listed_teams), static_cast<int>(team_count));
    }

    config.teams.resize(team_count);

    for (size_t team = config.listed_teams; team < team_count; ++team) {
        config.teams[team] = AutoplayTeam();
        config.teams[team].label = "saved";
    }

    AiEconomyTeamConfigs economy = AiEconomy_GetTeamConfigs();
    AiResearchTeamConfigs research = AiResearch_GetTeamConfigs();

    for (uint16_t team = PLAYER_TEAM_RED; team < team_count; ++team) {
        CTInfo& info = UnitsManager_TeamInfo[team];

        /* the players of the save are computer players now: nothing else is needed for the team, like in a game where
         * the team was switched in the Preferences (the AI of every team was set up when the game was loaded)
         */
        if (info.team_type == TEAM_TYPE_PLAYER) {
            info.team_type = TEAM_TYPE_COMPUTER;

            SDL_Log("Autoplay: team %i was a human player, now a computer player.", static_cast<int>(team) + 1);
        }

        settings->SetNumericValue(menu_team_player_setting[team], info.team_type);

        if (team >= config.listed_teams || info.team_type != TEAM_TYPE_COMPUTER) {
            continue;
        }

        const AutoplayTeam& entry = config.teams[team];

        if (entry.economy_set) {
            economy.teams[team] = entry.economy;
        }

        if (entry.research_set) {
            research.teams[team] = entry.research;
        }

        if (entry.strategy > 0) {
            settings->SetNumericValue(menu_team_computer_strategy_setting[team], entry.strategy);

            AiPlayer_Teams[team].SetStrategy(entry.strategy);
        }
    }

    AiEconomy_SetTeamConfigs(economy);
    AiResearch_SetTeamConfigs(research);

    /* the rules of the save */
    config.victory_type = ini_setting_victory_type;
    config.victory_limit = ini_setting_victory_limit;
    config.play_mode = settings->GetNumericValue("play_mode");

    /* the random numbers: the same sequence for the same seed, not the one of the save (a round trip test keeps the
     * save's, as a player's load does)
     */
    if (!config.player_load) {
        Remote_RngSeed = config.seed;
        Randomizer_SetSeed(config.seed);
    }

    config.stop_turn = GameManager_TurnCounter + config.turns;

    SDL_Log("Autoplay: the save is at turn %i with %i teams, playing until turn %i.", GameManager_TurnCounter,
            static_cast<int>(team_count), config.stop_turn);
}

void Autoplay_Run() {
    Autoplay_LoadConfig(std::getenv("MAX_AUTOPLAY"));
    Autoplay_ApplySettings();

    Autoplay_Output = fopen(Autoplay_Config.output.c_str(), "w");

    if (!Autoplay_Output) {
        Autoplay_Fail("cannot write " + Autoplay_Config.output);
    }

    Autoplay_StartTime = SDL_GetTicks();
    Autoplay_ResetCombat();

    if (!Autoplay_Config.load.empty()) {
        SDL_Log("Autoplay: save %s, seed %u, %i turns.", Autoplay_Config.load.c_str(),
                static_cast<unsigned int>(Autoplay_Config.seed), static_cast<int>(Autoplay_Config.turns));

        SaveFileInfo save_file_info;

        if (!SaveLoad_GetSaveFileInfo(std::filesystem::path(Autoplay_Config.load), save_file_info)) {
            Autoplay_Fail("cannot read the save " + Autoplay_Config.load);
        }

        if (save_file_info.damaged) {
            Autoplay_Fail("the save " + Autoplay_Config.load + " is damaged");
        }

        if (SaveLoadMenu_SelectSaveFile(save_file_info, 1) == 0) {
            Autoplay_Fail("cannot use the save " + Autoplay_Config.load);
        }

        GameManager_PlayScenarioIntro = false;

        ResourceManager_GetMissionManager()->SetMissionStart(!Autoplay_Config.player_load);

        GameManager_GameLoop(GAME_STATE_10_LOAD_GAME);

        Autoplay_Fail("the game ended early");
    }

    SDL_Log("Autoplay: %s, %i teams, seed %u, %i turns.", Autoplay_Config.world.c_str(),
            static_cast<int>(Autoplay_Config.teams.size()), static_cast<unsigned int>(Autoplay_Config.seed),
            static_cast<int>(Autoplay_Config.turns));

    if (!ResourceManager_GetMissionManager()->LoadMission(MISSION_CATEGORY_CUSTOM, "MISSION_CATEGORY_CUSTOM")) {
        Autoplay_Fail("cannot load the custom game mission");
    }

    GameManager_PlayScenarioIntro = false;

    GameManager_GameLoop(GAME_STATE_6_GAME_SETUP);

    /* the game loop ended without autoplay finishing it: a failed start or an unexpected end */
    Autoplay_Fail("the game ended early");
}

void Autoplay_TurnStart(int32_t turn) {
    if (turn == Autoplay_LastTurn) {
        return;
    }

    Autoplay_LastTurn = turn;

    /* the size of the task list of the computer players by task type, for finding tasks that pile up (a long list
     * makes every tick slower)
     */
    {
        std::array<uint32_t, 64> counts{};
        uint32_t total = 0;

        for (auto it = TaskManager.GetTaskList().Begin(), it_end = TaskManager.GetTaskList().End(); it != it_end;
             ++it) {
            ++counts[std::min<uint32_t>((*it).GetType(), 63)];
            ++total;
        }

        std::string text;

        for (uint32_t type = 0; type < counts.size(); ++type) {
            if (counts[type] >= 50) {
                text += " " + std::to_string(type) + ":" + std::to_string(counts[type]);
            }
        }

        SDL_Log("Autoplay tasks: turn %i, %u tasks%s", turn, total, text.c_str());
    }

    {
        const uint64_t now = SDL_GetTicks();

        Autoplay_LastTurnMs = Autoplay_LastTurnTick ? static_cast<int64_t>(now - Autoplay_LastTurnTick) : 0;
        Autoplay_LastTurnTick = now;
    }

    if (!Autoplay_ConfigWritten) {
        Autoplay_ConfigWritten = true;

        Autoplay_WriteConfigLines();
    }

    const bool is_over = turn > Autoplay_Config.stop_turn;
    const int32_t teams_alive = Autoplay_WriteMetrics(turn, is_over);

    if (turn == Autoplay_Config.save_turn && !Autoplay_Config.save_file.empty()) {
        /* a deterministic save (safe_save): the game goes on with the random numbers a load of it starts with */
        ResourceManager_GetSettings()->SetNumericValue("safe_save", 1);
        SaveLoadMenu_Save(Autoplay_Config.save_file.c_str(), "Round trip", false, false, true);

        SDL_Log("Autoplay: saved turn %i to %s.", turn, Autoplay_Config.save_file.c_str());
    }

    if (turn == Autoplay_Config.dump_turn && !Autoplay_Config.dump_file.empty()) {
        Autoplay_DumpState(Autoplay_Config.dump_file.c_str());
    }

    SDL_Log("Autoplay: turn %i, %i teams, %llu s.", turn, teams_alive,
            static_cast<unsigned long long>((SDL_GetTicks() - Autoplay_StartTime) / 1000));

    /* a score game ends when a team reaches the limit, the normal end of game check is off in autoplay */
    if (!is_over && Autoplay_Config.victory_type == VICTORY_TYPE_SCORE) {
        for (uint16_t team = PLAYER_TEAM_RED; team < Autoplay_Config.teams.size(); ++team) {
            if (static_cast<int32_t>(UnitsManager_TeamInfo[team].team_points) >= Autoplay_Config.victory_limit) {
                SDL_Log("Autoplay: team %i reached the score limit.", team + 1);

                Autoplay_WriteMetrics(turn, true);
                Autoplay_Exit(0);
            }
        }
    }

    /* the early stop of an experiment: a clear leader for a number of turns in a row */
    if (!is_over && Autoplay_Config.early_stop_lead > 0.0 && Autoplay_AliveAssets.size() >= 2) {
        std::vector<int32_t> assets = Autoplay_AliveAssets;

        std::sort(assets.begin(), assets.end(), std::greater<int32_t>());

        if (assets[0] >= Autoplay_Config.early_stop_lead * std::max(assets[1], 1)) {
            ++Autoplay_LeadTurns;

        } else {
            Autoplay_LeadTurns = 0;
        }

        if (Autoplay_LeadTurns >= Autoplay_Config.early_stop_turns) {
            SDL_Log("Autoplay: early stop at turn %i, the leader held a %.2fx asset lead for %i turns.", turn,
                    Autoplay_Config.early_stop_lead, static_cast<int>(Autoplay_LeadTurns));

            Autoplay_WriteMetrics(turn, true);
            Autoplay_Exit(0);
        }
    }

    if (is_over || teams_alive <= 1) {
        if (!is_over) {
            Autoplay_WriteMetrics(turn, true);
        }

        Autoplay_Exit(0);
    }
}
