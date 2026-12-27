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
#include <tuple>
#include <vector>

#include "access.hpp"
#include "ai.hpp"
#include "ai_version.hpp"
#include "aicommander.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aifavorite.hpp"
#include "ailoadout.hpp"
#include "aiopening.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "airescout.hpp"
#include "airesearch.hpp"
#include "aistyle.hpp"
#include "autoplayduel.hpp"
#include "autoplayvision.hpp"
#include "autounits.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "custommaps.hpp"
#include "economyreport.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "loadout.hpp"
#include "menu.hpp"
#include "missionmanager.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "saveloadmenu.hpp"
#include "settings.hpp"
#include "task.hpp"
#include "task_manager.hpp"
#include "taskattack.hpp"
#include "taskautoscout.hpp"
#include "taskfollow.hpp"
#include "tasktowerchain.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

extern bool GameManager_PlayScenarioIntro;

namespace {

/* The "human" object of a team entry: the team is a human player that nobody plays, only the helpers play for it (auto
 * survey, bulldozers, repair, upgrade, supply, scouting, work areas, Follow), see Autoplay_ProcessHumanTeam()
 */
struct AutoplayHuman {
    bool survey{true};
    bool bulldozer{true};
    bool repair{true};
    bool upgrade{true};
    bool supply{true};
    bool scout{true};
    /* every second unit that is put on Auto gets a work area around the landing site */
    bool areas{true};
    /* every tank follows another unit of the team */
    bool follow{true};
    /* there is work for the helpers: every few turns a unit of the team is damaged and a pile of debris appears near
     * the landing site (test games without enemies near the team have none)
     */
    bool wear{true};
};

struct AutoplayTeam {
    std::string label;
    /* the team is the human player of the game (at most one), see AutoplayHuman */
    bool human{false};
    AutoplayHuman human_config;
    AiEconomyConfig economy;
    /* the AI research weights of the team (the "research" object of the entry), the defaults when not set */
    AiResearchConfig research;
    /* optional per-team Early / Mid / Late game-phase economy overrides (the "phases" object of the entry) */
    std::optional<AiEconomyPhaseConfig> phases;
    /* optional Stage 3b (#170) hierarchical macro-commander MLP policy (the "commander" field of the entry) */
    std::optional<AiCommanderPolicy> commander;
    /* the shipped strategy whose settings the entry plays ("profile", item 216), 0 for none */
    int32_t profile{0};
    /* the scripted opponent style of the team ("style", item 215) */
    std::optional<AiStyleConfig> style;
    /* the rescout turns of the team ("rescout", item 232), -1 for the setting ai_rescout_turns */
    int32_t rescout{-1};
    /* watching enemy bases ("watch", item 232 step 4), none for the settings ai_watch_* */
    std::optional<AiRescoutWatchConfig> watch;
    int32_t clan{TEAM_CLAN_RANDOM};
    int32_t strategy{0};
    /* the level and cheating level of the team ("opponent" and "cheating" of the entry), AI_DIFFICULTY_GAME for those
     * of the game
     */
    int32_t level{AI_DIFFICULTY_GAME};
    int32_t cheating{AI_DIFFICULTY_GAME};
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
    "mine_reach", "factory_per_mines", "heavy_plant", "builder_stock",
    "smart_strategy",  "counter_build", "expand_mines", "survey_per_mines", "mines_first", "land_mines", "expand_queue", "expand_low", "builder_turns", "stock_factories",
    "fast_build",      "surplus_turns",    "early_units",     "tower_upgrades",
    "adaptive_counter", "adaptive_upgrades",
    "siege_turrets", "local_force", "early_repair",
    "hold_rich_ground",
    "raid_exposed", "strike_creep", "group_decision", "siege_army", "risk_budget",
    "army_plants", "mine_platforms", "gold_refineries", "refit_towers", "tower_chain", "opening",
    "tower_crew", "tower_speed", "points_race", "auto_picks",
    "range_race", "battery", "launchers", "favorite", "ai_repair",
    "ai_transfer", "ai_supply", "builder_jobs", "full_stores", "spend_x2", "spend_x4"};

struct AutoplayConfig {
    std::string world{"GREEN_3"};
    uint32_t seed{1};
    int32_t turns{100};
    int32_t play_mode{1};
    int32_t opponent{OPPONENT_TYPE_EXPERT};
    /* the cheating level of the game ("cheating" of the game object), -1 keeps the setting */
    int32_t cheating{-1};
    int32_t start_gold{150};
    int32_t raw_resource{1};
    int32_t fuel_resource{1};
    int32_t gold_resource{1};
    int32_t alien_derelicts{0};
    int32_t victory_limit{100};
    int32_t victory_type{VICTORY_TYPE_DURATION};
    std::vector<AutoplayTeam> teams;
    /* the team of the human player of the game (-1: none), see AutoplayHuman */
    int32_t human_team{-1};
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
    /* the file of the game record (gamerecord.hpp), empty for none */
    std::string record;
    /* the record keeps saves of the game too, for test games of the record itself */
    bool record_saves;
    /* a loaded game becomes a game of 1 against 1, see AutoplayDuel_Build(): the team whose base both get, the team
     * that gets it turned, and the team whose army both get; duel_from -1: no
     */
    int32_t duel_from{-1};
    int32_t duel_to{-1};
    int32_t duel_army{-1};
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
/* the turns of the human team that the safety net ended, see Autoplay_ProcessHumanTeam() */
std::array<int64_t, PLAYER_TEAM_MAX> Autoplay_SafetyEndTurns{};

/* the combat counters of every team, cumulative from the start (or the load) of the game, see Autoplay_RecordDamage()
 */
struct AutoplayCombat {
    int64_t kills{0};
    int64_t kills_value{0};
    /* the part of kills_value by towers, and by those of a tower chain (Creeper) */
    int64_t tower_kills_value{0};
    int64_t chain_kills_value{0};
    int64_t losses_value{0};
    int64_t damage_dealt{0};
    int32_t first_attack_turn{0};
    int32_t first_hit_turn{0};
    /* own mining stations and builders (constructors, engineers, surveyors) destroyed by enemies, for raids (item 70) */
    int64_t mines_lost{0};
    int64_t builders_lost{0};
    /* where and how the builders died (item 121 follow-up, see Autoplay_CountBuilderLoss()) */
    int64_t builders_lost_far{0};
    int64_t builders_lost_working{0};
    int64_t builders_lost_seen{0};
    int64_t builders_lost_to_turrets{0};
    int64_t builders_lost_to_air{0};
    int64_t builders_lost_constructors{0};
    int64_t builders_lost_distance_sum{0};
    /* what the AI made (commander-metrics.md, effect metrics): units from factories by the production classes of the
     * commander (land heavy, land light, air, sea, counter, other), AI build starts at x1 / x2 / x4, and the turns of
     * the team's factories and of those not building, summed over the turns
     */
    std::array<int64_t, 6> units_built_class{};
    std::array<int64_t, 3> build_rates{};
    int64_t factory_turns{0};
    int64_t factory_idle_turns{0};
    /* attacks and sieges (item 217): enemy turrets destroyed, also by what (artillery, missile, air, direct fire),
     * other enemy buildings destroyed, damage dealt to enemy buildings, the attack tasks by AutoplayAttackEvent, and
     * the turns in which the team had an attack with units (attack_turns) and of those the turns without any damage
     * dealt by the team (attack_idle_turns: a front that stands still)
     */
    int64_t turrets_destroyed{0};
    std::array<int64_t, 4> turrets_destroyed_by{};
    int64_t buildings_destroyed{0};
    int64_t building_damage{0};
    std::array<int64_t, AUTOPLAY_ATTACK_EVENT_COUNT> attacks{};
    int64_t attack_turns{0};
    int64_t attack_idle_turns{0};
    /* what the options against a fortress did, by AutoplayFortressEvent */
    std::array<int64_t, AUTOPLAY_FORTRESS_EVENT_COUNT> fortress{};
    /* own turrets and other buildings destroyed by enemies, and the value destroyed of each enemy team */
    int64_t turrets_lost{0};
    int64_t buildings_lost{0};
    std::array<int64_t, PLAYER_TEAM_MAX> kills_value_by_team{};
    /* the damage dealt when the attack turns were last counted */
    int64_t damage_at_turn{0};
};

/* the turn the attack turns were last counted, see Autoplay_CountAttackTurns() */
int32_t Autoplay_AttackTurn{-1};

std::array<AutoplayCombat, PLAYER_TEAM_MAX> Autoplay_Combat{};

void Autoplay_ResetCombat() {
    Autoplay_Combat.fill(AutoplayCombat{});
    Autoplay_AttackTurn = -1;

    AutoplayVision_Reset();
}

[[noreturn]] void Autoplay_Exit(int32_t code) {
    if (code == 0) {
        GameRecord_GameEnd();
    }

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

/* a level of a team entry or of the game: a name or a number, "game" (-1) for the level of the game */
int32_t Autoplay_ParseDifficulty(const json& value, const std::string& key, const char* const* names, int32_t count,
                                 bool allow_game) {
    if (value.is_number_integer()) {
        const int32_t number = value.get<int32_t>();

        if ((number >= 0 && number < count) || (allow_game && number == AI_DIFFICULTY_GAME)) {
            return number;
        }

    } else if (value.is_string()) {
        const std::string name = Autoplay_Lower(value.get<std::string>());

        if (allow_game && name == "game") {
            return AI_DIFFICULTY_GAME;
        }

        for (int32_t i = 0; i < count; ++i) {
            if (name == names[i]) {
                return i;
            }
        }
    }

    Autoplay_Fail(key + " is not a valid value: " + value.dump());
}

const std::array<const char*, AI_DIFFICULTY_LEVEL_COUNT> Autoplay_LevelNames{"clueless", "apprentice", "average",
                                                                             "expert",   "master",     "god"};
const std::array<const char*, AI_DIFFICULTY_CHEATING_COUNT> Autoplay_CheatingNames{"none", "tolerable", "shameless",
                                                                                   "insufferable", "by_level"};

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

    /* the label an economy object without a preset starts from: Balanced, or the profile or style */
    std::string base_label = team.label;

    if (entry.contains("profile") && entry.contains("style")) {
        Autoplay_Fail("a team has either a profile or a style, not both");
    }

    /* a shipped strategy as the game plays it (item 216): its strategy number, economy and research values, game phases
     * and Commander policy; the other keys of the entry go over them ("commander": false and "phases": false drop
     * those of the profile)
     */
    if (entry.contains("profile")) {
        if (!entry["profile"].is_string()) {
            Autoplay_Fail("profile must be apex, sovereign, vanguard, builder or creeper");
        }

        struct ProfileName {
            const char* key;
            const char* label;
            int32_t strategy;
        };
        static constexpr std::array<ProfileName, 5> profiles{{{"vanguard", "Vanguard", AI_STRATEGY_VANGUARD},
                                                              {"apex", "Apex", AI_STRATEGY_APEX},
                                                              {"sovereign", "Sovereign", AI_STRATEGY_SOVEREIGN},
                                                              {"builder", "Builder", AI_STRATEGY_BUILDER},
                                                              {"creeper", "Creeper", AI_STRATEGY_CREEPER}}};
        const std::string name = entry["profile"].get<std::string>();
        AiStrategyProfile profile;

        for (const auto& item : profiles) {
            if (SDL_strcasecmp(name.c_str(), item.key) == 0) {
                team.profile = item.strategy;
                team.label = std::string("Profile ") + item.label;
            }
        }

        if (team.profile == 0 || !AiCommander_GetStrategyProfile(team.profile, profile)) {
            Autoplay_Fail("unknown profile " + name + " (apex, sovereign, vanguard, builder or creeper)");
        }

        if (entry.contains("strategy") && team.strategy != team.profile) {
            Autoplay_Fail("the profile " + name + " plays strategy " + std::to_string(team.profile) + ", not " +
                          std::to_string(team.strategy));
        }

        team.strategy = team.profile;
        team.economy = profile.economy;
        team.research = profile.research;
        team.phases = profile.phases;
        team.commander = profile.policy;
        team.economy_set = true;
        team.research_set = true;
        base_label = team.label;
    }

    /* a scripted human-like opponent (item 215): a strategy and economy values that fit the style, and its posture
     * (holding back attacks, raiding); "style" is a name or {"name", "hold_until", "raid"}, the other keys of the entry
     * go over the style's settings
     */
    if (entry.contains("style")) {
        const json& style = entry["style"];
        std::string name;

        if (style.is_string()) {
            name = style.get<std::string>();

        } else if (style.is_object() && style.contains("name") && style["name"].is_string()) {
            name = style["name"].get<std::string>();

        } else {
            Autoplay_Fail("style must be a name or an object with \"name\"");
        }

        const int32_t style_type = AiStyle_Find(name);

        if (style_type == AI_STYLE_NONE) {
            Autoplay_Fail("unknown style " + name + " (turtle, rush, air or naval)");
        }

        AiStyleConfig config = AiStyle_GetDefaultConfig(style_type);

        if (style.is_object()) {
            config.hold_until = style.value("hold_until", config.hold_until);
            config.raid = style.value("raid", config.raid);
        }

        AiEconomyConfig economy = AiEconomy_GetPresetConfig(AI_ECONOMY_PRESET_BALANCED);
        int32_t strategy = AI_STRATEGY_RANDOM;

        switch (style_type) {
            case AI_STYLE_TURTLE: {
                /* a normal economy behind a deeper turret wall: the Fortress preset and strategy put so much into
                 * turrets that the team lost its mines and builders and was eliminated in 41% of the styles_land games
                 */
                strategy = AI_STRATEGY_DEFENSIVE;
                economy.values[AI_ECONOMY_DEFENSE_DEPTH] = 2;
                economy.values[AI_ECONOMY_DEFENSE_ORDERS] = 2;
                economy.values[AI_ECONOMY_ARTILLERY] = 1;
                economy.values[AI_ECONOMY_MINE_COVER] = 1;
            } break;

            case AI_STYLE_RUSH: {
                strategy = AI_STRATEGY_TANK_HORDE;
                economy.values[AI_ECONOMY_BUILD_SPEED] = AI_BUILD_SPEED_EARLY_RUSH;
            } break;

            case AI_STYLE_AIR: {
                strategy = AI_STRATEGY_AIR;
            } break;

            case AI_STYLE_NAVAL: {
                strategy = AI_STRATEGY_SEA;
            } break;
        }

        if (!entry.contains("strategy")) {
            team.strategy = strategy;
        }

        team.economy = AiEconomy_Clamp(economy);
        team.economy_set = true;
        team.style = config;
        team.label = std::string("Style ") + AiStyle_GetName(style_type);
        base_label = team.label;
    }

    if (entry.contains("opponent")) {
        team.level = Autoplay_ParseDifficulty(entry["opponent"], "team opponent", Autoplay_LevelNames.data(),
                                              AI_DIFFICULTY_LEVEL_COUNT, true);
    }

    if (entry.contains("cheating")) {
        team.cheating = Autoplay_ParseDifficulty(entry["cheating"], "team cheating", Autoplay_CheatingNames.data(),
                                                 AI_DIFFICULTY_CHEATING_COUNT, true);
    }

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

        /* the label is the preset (or the profile or style), the overridden values and the switches, joined with + */
        team.label = base_label;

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

    /* optional per-team Early / Mid / Late game-phase economy overrides */
    /* false or null drops the phases of a profile */
    if (entry.contains("phases") && (entry["phases"].is_null() || entry["phases"] == false)) {
        team.phases = std::nullopt;
        team.label += "+no_phases";

    } else if (entry.contains("phases")) {
        const json& ph = entry["phases"];

        if (!ph.is_object()) {
            Autoplay_Fail("phases must be an object");
        }

        AiEconomyPhaseConfig pcfg;
        pcfg.early_until = ph.value("early_until", 35);
        pcfg.mid_until = ph.value("mid_until", 75);

        auto parse_phase = [&](const char* name, AiEconomyPhaseOverrides& dst) {
            if (!ph.contains(name)) {
                return;
            }
            const json& obj = ph[name];
            if (!obj.is_object()) {
                Autoplay_Fail(std::string("phases.") + name + " must be an object");
            }
            for (const auto& [key, value] : obj.items()) {
                const int32_t idx = Autoplay_FindValue(key);
                if (idx < 0) {
                    Autoplay_Fail(std::string("unknown phases.") + name + " economy value " + key);
                }
                if (!value.is_number_integer()) {
                    Autoplay_Fail(std::string("phases.") + name + "." + key + " needs an integer");
                }
                dst.values[idx] = value.get<int32_t>();
            }
        };

        parse_phase("early", pcfg.early);
        parse_phase("mid", pcfg.mid);
        parse_phase("late", pcfg.late);
        team.phases = pcfg;
        team.label += "+phases";
    }

    /* item 232: re-scouting, the turns after which a square counts as not seen for the explore task */
    if (entry.contains("rescout")) {
        if (!entry["rescout"].is_number_integer() || entry["rescout"].get<int32_t>() < 0) {
            Autoplay_Fail("rescout must be a number of turns, 0 or more");
        }

        team.rescout = entry["rescout"].get<int32_t>();
        team.label += "+rescout=" + std::to_string(team.rescout);
    }

    /* item 232 step 4: watching enemy bases with the explore task's scouts and AWACs */
    if (entry.contains("watch")) {
        const json& value = entry["watch"];
        AiRescoutWatchConfig watch;

        if (value.is_boolean()) {
            watch.on = value.get<bool>();

        } else if (value.is_object()) {
            watch.on = true;

            for (const auto& [key, item] : value.items()) {
                if (key == "per_base" && item.is_number_integer() && item.get<int32_t>() >= 1) {
                    watch.per_base = item.get<int32_t>();

                } else if (key == "spacing" && item.is_number_integer() && item.get<int32_t>() >= 0) {
                    watch.spacing = item.get<int32_t>();

                } else if (key == "risky_path" && item.is_boolean()) {
                    watch.risky_path = item.get<bool>();

                } else if (key == "keep" && item.is_boolean()) {
                    watch.keep = item.get<bool>();

                } else if (key == "single_requests" && item.is_boolean()) {
                    watch.single_requests = item.get<bool>();

                } else {
                    Autoplay_Fail("watch: per_base must be 1 or more, spacing 0 or more, risky_path, keep and "
                                  "single_requests true or false");
                }
            }

        } else {
            Autoplay_Fail("watch must be true, false or an object with per_base, spacing and risky_path");
        }

        team.watch = watch;

        if (watch.on) {
            team.label += "+watch";

            if (watch.per_base != 1) {
                team.label += "x" + std::to_string(watch.per_base);
            }

            if (watch.spacing > 0) {
                team.label += "/s" + std::to_string(watch.spacing);
            }

            if (watch.risky_path) {
                team.label += "/risky";
            }

            if (watch.keep) {
                team.label += "/keep";
            }

            if (watch.single_requests) {
                team.label += "/single";
            }
        }
    }

    /* optional Stage 3b (#170) hierarchical macro-commander policy (inline object or JSON file path) */
    /* false or null drops the Commander policy of a profile */
    if (entry.contains("commander") && (entry["commander"].is_null() || entry["commander"] == false)) {
        team.commander = std::nullopt;
        team.label += "+no_commander";

    } else if (entry.contains("commander")) {
        json cobj;
        if (entry["commander"].is_string()) {
            const std::string path = entry["commander"].get<std::string>();
            std::ifstream f(path);
            if (!f) {
                Autoplay_Fail("cannot open commander policy file " + path);
            }
            try {
                f >> cobj;
            } catch (const std::exception& e) {
                Autoplay_Fail("cannot parse commander policy file " + path + ": " + e.what());
            }
        } else if (entry["commander"].is_object()) {
            cobj = entry["commander"];
        } else {
            Autoplay_Fail("commander must be an object or a path to a JSON file");
        }

        if (!cobj.is_object() || !cobj.contains("params") || !cobj["params"].is_array()) {
            Autoplay_Fail("commander policy must contain a 'params' array");
        }

        std::vector<float> flat;
        flat.reserve(cobj["params"].size());
        for (const auto& v : cobj["params"]) {
            if (!v.is_number()) {
                Autoplay_Fail("commander params must be numbers");
            }
            flat.push_back(v.get<float>());
        }

        AiCommanderPolicy pol;
        std::string err;
        if (!AiCommander_LoadParams(flat, cobj.value("interval", 5), pol, err, cobj.value("version", 1))) {
            Autoplay_Fail("invalid commander policy: " + err);
        }

        team.commander = pol;
        team.label += "+commander";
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

    if (entry.contains("human")) {
        const json& human = entry["human"];

        if (!human.is_object()) {
            Autoplay_Fail("human must be an object (an empty one is fine)");
        }

        team.human = true;

        for (const auto& [key, value] : human.items()) {
            if (key == "auto") {
                if (!value.is_array()) {
                    Autoplay_Fail("human: auto must be a list of survey, bulldozer, repair, upgrade, supply, scout");
                }

                AutoplayHuman& config = team.human_config;

                config.survey = config.bulldozer = config.repair = config.upgrade = config.supply = config.scout =
                    false;

                for (const auto& name : value) {
                    const std::string kind = name.is_string() ? name.get<std::string>() : std::string();

                    if (kind == "survey") {
                        config.survey = true;

                    } else if (kind == "bulldozer") {
                        config.bulldozer = true;

                    } else if (kind == "repair") {
                        config.repair = true;

                    } else if (kind == "upgrade") {
                        config.upgrade = true;

                    } else if (kind == "supply") {
                        config.supply = true;

                    } else if (kind == "scout") {
                        config.scout = true;

                    } else {
                        Autoplay_Fail("human: unknown auto kind " + name.dump());
                    }
                }

            } else if (key == "areas" || key == "follow" || key == "wear") {
                if (!value.is_boolean() && !value.is_number_integer()) {
                    Autoplay_Fail("human: " + key + " must be true or false");
                }

                (key == "areas" ? team.human_config.areas
                                : (key == "follow" ? team.human_config.follow : team.human_config.wear)) =
                    value.is_boolean() ? value.get<bool>() : value.get<int32_t>() != 0;

            } else {
                Autoplay_Fail("human: unknown key " + key + " (auto, areas, follow, wear)");
            }
        }

        team.label += "+human";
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
    config.record = data.value("record", std::string());
    config.record_saves = data.value("record_saves", false);

    /* the AI log of the whole test game in one file */
    if (const std::string ai_log = data.value("ai_log", std::string()); !ai_log.empty()) {
        AiLog_Open(ai_log);
        AiLog_SetEntryLimit(0);
    }
    config.stop_turn = config.turns;

    if (data.contains("duel")) {
        const json& duel = data["duel"];

        if (!duel.is_object() || config.load.empty()) {
            Autoplay_Fail("duel must be an object, in a game that loads a save");
        }

        config.duel_from = duel.value("from", 0);
        config.duel_to = duel.value("to", 1);
        config.duel_army = duel.value("army", -1);
    }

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

    if (data.contains("cheating")) {
        config.cheating = Autoplay_ParseDifficulty(data["cheating"], "cheating", Autoplay_CheatingNames.data(),
                                                   AI_DIFFICULTY_CHEATING_COUNT, false);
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

    for (size_t team = 0; team < config.teams.size(); ++team) {
        if (!config.teams[team].human) {
            continue;
        }

        if (config.human_team >= 0) {
            Autoplay_Fail("only one team can be the human player (teams " + std::to_string(config.human_team + 1) +
                          " and " + std::to_string(team + 1) + " have a human entry)");
        }

        if (config.load.empty() && config.teams[team].loadout.is_null()) {
            Autoplay_Fail("a human team needs a loadout (its start units)");
        }

        config.human_team = static_cast<int32_t>(team);
    }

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

    if (config.cheating >= 0) {
        AiDifficulty_SetSettingsGameCheating(config.cheating);
    }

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

    /* Auto upgrade of the repair units is a rule that is off in a new game; the games that use it set it, unless the
     * game file sets the rule itself
     */
    if (config.human_team >= 0 && config.teams[config.human_team].human_config.upgrade) {
        settings->SetNumericValue("repair_upgrades", 1);
    }

    for (const auto& [key, value] : config.rules) {
        /* the AI targeting values had no effect any more and were removed, older game files still set them */
        if (key.starts_with("ai_targeting")) {
            continue;
        }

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

    AiEconomy_ClearAllPhaseConfigs();
    AiCommander_ClearAll();
    AiStyle_ClearAll();
    AiRescout_ClearConfigured();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const bool is_used = team < static_cast<int32_t>(config.teams.size());

        /* the human team too: it lands and buys its start units as a computer player does (its loadout), and becomes
         * the human player when the first turn starts, see Autoplay_StartHumanTeam()
         */
        settings->SetNumericValue(menu_team_player_setting[team], is_used ? TEAM_TYPE_COMPUTER : TEAM_TYPE_NONE);
        settings->SetNumericValue(menu_team_clan_setting[team], is_used ? config.teams[team].clan : TEAM_CLAN_RANDOM);

        if (is_used) {
            settings->SetNumericValue(menu_team_computer_clan_setting[team], config.teams[team].clan);
            settings->SetNumericValue(menu_team_computer_strategy_setting[team], config.teams[team].strategy);

            AiDifficulty_SetSettingsLevel(team, config.teams[team].level);
            AiDifficulty_SetSettingsCheating(team, config.teams[team].cheating);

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

            if (config.teams[team].phases.has_value()) {
                AiEconomy_SetTeamPhaseConfig(team, config.teams[team].phases);
            }

            if (config.teams[team].commander.has_value()) {
                AiCommander_SetTeamPolicy(team, config.teams[team].commander);
            }

            AiStyle_SetTeam(team, config.teams[team].style);

            if (config.teams[team].rescout >= 0) {
                AiRescout_SetTurns(team, config.teams[team].rescout);
            }

            if (config.teams[team].watch.has_value()) {
                AiRescout_SetWatch(team, *config.teams[team].watch);
            }
        }
    }

    AiEconomy_SetSettingsTeamConfigs(economy);
    AiResearch_SetSettingsTeamConfigs(research);
}

/* The longest ranges of a team on the ground and in the air, and the towers whose own range is behind the range the team
 * has reached for their type
 */
struct AutoplayRanges {
    /* land units, ships and towers that can hit a tower, a ship or a tank */
    int32_t siege{0};
    int32_t ship{0};
    int32_t tower{0};
    int32_t bomber{0};
    /* what can hit a bomber: towers, land units and ships, fighters */
    int32_t aa_tower{0};
    int32_t aa_mobile{0};
    int32_t fighter{0};
    int64_t towers_behind{0};
    int64_t towers_behind_squares{0};
    /* of these: not connected to a base with a store, or connected to one whose stores are less than 3/4 full */
    int64_t towers_behind_alone{0};
    int64_t towers_behind_low{0};
};

void Autoplay_AddRange(UnitInfo* unit, AutoplayRanges& ranges) {
    const ResourceID type = unit->GetUnitType();
    UnitValues* const values = unit->GetBaseValues();
    const int32_t range = values->GetAttribute(ATTRIB_RANGE);

    if (values->GetAttribute(ATTRIB_ATTACK) <= 0 || type == LANDMINE || type == SEAMINE || type == COMMANDO) {
        return;
    }

    const auto raise = [range](int32_t& longest) { longest = std::max(longest, range); };
    const bool hits_air = Access_IsValidAttackTargetType(type, BOMBER);

    if (unit->flags & MOBILE_AIR_UNIT) {
        if (hits_air) {
            raise(ranges.fighter);
        }

        if (Access_IsValidAttackTargetType(type, GUNTURRT)) {
            raise(ranges.bomber);
        }

    } else if (unit->flags & STATIONARY) {
        if (hits_air) {
            raise(ranges.aa_tower);
        }

        if (Access_IsValidAttackTargetType(type, TANK)) {
            raise(ranges.tower);
        }

        const int32_t behind =
            UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[unit->team], type)->GetAttribute(ATTRIB_RANGE) -
            range;

        if (behind > 0) {
            Cargo materials;
            Cargo capacity;

            ++ranges.towers_behind;
            ranges.towers_behind_squares += behind;

            if (unit->GetComplex()) {
                unit->GetComplex()->GetCargoInfo(materials, capacity);
            }

            if (capacity.raw <= 0) {
                ++ranges.towers_behind_alone;

            } else if (materials.raw < (capacity.raw * 3) / 4) {
                ++ranges.towers_behind_low;
            }
        }

    } else {
        if (hits_air) {
            raise(ranges.aa_mobile);
        }

        if (Access_IsValidAttackTargetType(type, GUNTURRT)) {
            raise((unit->flags & MOBILE_SEA_UNIT) ? ranges.ship : ranges.siege);
        }
    }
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
    int64_t launchers{0};
    int64_t builders{0};
    int64_t mined_raw{0};
    int64_t mined_fuel{0};
    int64_t mined_gold{0};
    int64_t constructors{0};
    int64_t engineers{0};
    int64_t builders_idle{0};
    int64_t constructors_idle{0};
    int64_t ecospheres{0};
    int64_t ecospheres_off{0};
    int64_t power_short{0};
    int64_t auto_units{0};
    int64_t auto_idle{0};
    /* the squares within the scan range of the stationary units, each one counted once */
    std::vector<uint8_t> territory_map(static_cast<size_t>(std::max<int32_t>(ResourceManager_MapSize.x, 0)) *
                                           static_cast<size_t>(std::max<int32_t>(ResourceManager_MapSize.y, 0)),
                                       0);
    int64_t territory{0};
    /* centers in half squares and the range of the gun turrets, the centers of the other buildings */
    std::vector<std::pair<Point, int32_t>> guns;
    std::vector<Point> targets;
    AutoplayRanges ranges;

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
            Autoplay_AddRange(unit, ranges);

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
            if (unit->IsSwitchedOff() || unit->IsBuildStarved()) {
                if (type == MININGST || type == LIGHTPLT || type == LANDPLT || type == SHIPYARD || type == AIRPLT ||
                    type == TRAINHAL) {
                    power_short = 1;

                } else if (type == GREENHSE) {
                    ++ecospheres_off;
                }
            }

            if (unit->IsPowered() && type == GREENHSE) {
                ++ecospheres;
            }

            /* a factory that is not building this turn (for the cumulative factory_idle_turns) */
            if (!is_final &&
                (type == LIGHTPLT || type == LANDPLT || type == SHIPYARD || type == AIRPLT || type == TRAINHAL)) {
                ++Autoplay_Combat[team].factory_turns;

                if (unit->GetOrder() != ORDER_BUILD) {
                    ++Autoplay_Combat[team].factory_idle_turns;
                }
            }

            if ((type == CONSTRCT || type == ENGINEER) && (!unit->GetTask() || unit->GetOrder() == ORDER_AWAIT)) {
                ++builders_idle;

                if (type == CONSTRCT) {
                    ++constructors_idle;
                }
            }

            /* units on any Auto mode (helpers of a human player), and those that wait for orders without a task */
            if (AutoUnits_IsAuto(unit)) {
                ++auto_units;

                if (!unit->GetTask() && unit->GetOrder() == ORDER_AWAIT) {
                    ++auto_idle;
                }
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

                    if (!unit->IsSwitchedOff() && !unit->IsDisabled()) {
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

                case MISSLLCH: {
                    ++launchers;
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

    /* the squares the team has surveyed (item 151) */
    int64_t squares_surveyed{0};

    if (info.team_units) {
        const uint32_t hash_team_id = info.team_units->hash_team_id;
        const size_t squares = static_cast<size_t>(ResourceManager_MapSize.x) * ResourceManager_MapSize.y;

        for (size_t index = 0; index < squares; ++index) {
            if (ResourceManager_CargoMap[index] & hash_team_id) {
                ++squares_surveyed;
            }
        }
    }

    line["squares_surveyed"] = squares_surveyed;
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
    line["builders_lost_far"] = Autoplay_Combat[team].builders_lost_far;
    line["builders_lost_working"] = Autoplay_Combat[team].builders_lost_working;
    line["builders_lost_seen"] = Autoplay_Combat[team].builders_lost_seen;
    line["builders_lost_to_turrets"] = Autoplay_Combat[team].builders_lost_to_turrets;
    line["builders_lost_to_air"] = Autoplay_Combat[team].builders_lost_to_air;
    line["builders_lost_constructors"] = Autoplay_Combat[team].builders_lost_constructors;
    line["builders_lost_distance_sum"] = Autoplay_Combat[team].builders_lost_distance_sum;
    line["units_built_class"] = Autoplay_Combat[team].units_built_class;
    line["build_rates"] = Autoplay_Combat[team].build_rates;
    line["factory_turns"] = Autoplay_Combat[team].factory_turns;
    line["factory_idle_turns"] = Autoplay_Combat[team].factory_idle_turns;
    line["turrets_destroyed"] = Autoplay_Combat[team].turrets_destroyed;
    line["turrets_destroyed_by"] = Autoplay_Combat[team].turrets_destroyed_by;
    line["buildings_destroyed"] = Autoplay_Combat[team].buildings_destroyed;
    line["building_damage"] = Autoplay_Combat[team].building_damage;
    line["attacks"] = Autoplay_Combat[team].attacks;
    line["fortress"] = Autoplay_Combat[team].fortress;
    line["turrets_lost"] = Autoplay_Combat[team].turrets_lost;
    line["buildings_lost"] = Autoplay_Combat[team].buildings_lost;
    line["kills_value_by_team"] = Autoplay_Combat[team].kills_value_by_team;
    line["attack_turns"] = Autoplay_Combat[team].attack_turns;
    line["attack_idle_turns"] = Autoplay_Combat[team].attack_idle_turns;

    {
        std::array<int64_t, RESEARCH_TOPIC_COUNT> levels{};

        for (int32_t i = 0; i < RESEARCH_TOPIC_COUNT; ++i) {
            levels[i] = info.research_topics[i].research_level;
        }

        line["research_topics"] = levels;
    }

    if (AiCommander_IsRelative(team)) {
        nlohmann::json uses = nlohmann::json::array();

        for (const auto& use : AiCommander_GetUse(team)) {
            uses.push_back({use.changed, use.reads});
        }

        line["commander_use"] = uses;
    }
    line["territory"] = territory;
    line["team_points"] = info.team_points;
    line["research_levels"] = research_levels;
    line["gold_upgrades"] = info.stats_gold_spent_on_upgrades;

    /* item 367: the favorite unit, the gold in its values and how many of them the team has */
    if (const ResourceID favorite = AiFavorite_Get(team); favorite != INVALID_ID && info.team_units) {
        line["favorite"] = AiLog_GetUnitName(favorite);
        line["favorite_gold"] = AiPlayer_GetUpgradeGold(team, favorite);
        line["favorite_units"] = AiPlayer_CountUnits(team, favorite);
    }

    line["turrets_gun"] = turrets_gun;
    line["turrets_aa"] = turrets_aa;
    line["turrets_missile"] = turrets_missile;
    line["turrets_artillery"] = turrets_artillery;
    line["radars"] = radars;
    line["range_siege"] = ranges.siege;
    line["range_ship"] = ranges.ship;
    line["range_tower"] = ranges.tower;
    line["range_bomber"] = ranges.bomber;
    line["range_aa_tower"] = ranges.aa_tower;
    line["range_aa_mobile"] = ranges.aa_mobile;
    line["range_fighter"] = ranges.fighter;

    /* item 310: the ranges the team builds with, the longest ones it knows of its enemies, and its missile launchers */
    if (info.team_units && info.team_type == TEAM_TYPE_COMPUTER && units_alive > 0) {
        const AiRangeRace race = AiPlayer_GetRangeRace(team);

        line["range_race"] = {race.launcher,   race.turret,      race.anti_air, race.enemy_tower,
                              race.enemy_siege, race.enemy_bomber, launchers};
    }

    line["towers_behind"] = ranges.towers_behind;
    line["towers_behind_squares"] = ranges.towers_behind_squares;
    line["towers_behind_alone"] = ranges.towers_behind_alone;
    line["towers_behind_low"] = ranges.towers_behind_low;
    {
        const TowerChainStats& chain = TaskTowerChain_GetStats(team);

        line["chain_status"] = chain.turns;
        line["chain_turrets"] = chain.turrets;
        line["chain_cut_off"] = chain.cut_off;
        line["chain_distance"] = chain.distance;
        line["chain_built"] = chain.towers_built;
        line["chain_connectors"] = chain.connectors_built;
        line["chain_lost"] = chain.lost;
        line["chain_taken_back"] = chain.taken_back;
        line["chain_scouts"] = chain.scouts_sent;
        line["chain_blind"] = chain.blind_starts;
        line["chain_steps_cut_off"] = chain.steps_cut_off;
        line["chain_kills_value"] = Autoplay_Combat[team].chain_kills_value;
        line["chain_steps_done"] = chain.steps_done;
        line["chain_step_turns"] = chain.step_turns;
        line["chain_blocks"] = chain.blocks;
        line["chain_block_turns"] = chain.block_turns;
        line["chain_crew_lost"] = chain.crew_lost;
        line["tower_kills_value"] = Autoplay_Combat[team].tower_kills_value;
    }

    if (AiOpening_GetRules(team) & OPENING_COVER_FIRST) {
        line["cover_turns"] = AiOpening_GetCoverTurns(team);
    }

    line["offer_limit_units"] = Ai_GetOfferLimitCount(team);
    line["round_limit_turns"] = Ai_GetRoundLimitCount(team);
    line["attacks_held_margin"] = Ai_GetAttackHeldMarginCount(team);
    line["attacks_held_gather"] = Ai_GetAttackHeldGatherCount(team);
    line["builders"] = builders;
    line["gun_cover2_pct"] = targets.empty() ? 0 : (covered * 100) / static_cast<int64_t>(targets.size());

    /* item 232: map vision and the computer player's knowledge of its enemies */
    AutoplayVision_AddMetrics(team, turn, line);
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
    line["constructors_idle"] = constructors_idle;
    line["ecospheres"] = ecospheres;
    line["points_race_turns"] = AiEconomy_GetPointsRaceTurns(team);
    line["turns_left"] = Task_EstimateTurnsTillMissionEnd();
    line["power_short"] = power_short;
    line["ecospheres_off"] = ecospheres_off;
    line["auto_units"] = auto_units;
    line["auto_idle"] = auto_idle;
    line["auto_safety_end_turns"] = Autoplay_SafetyEndTurns[team];
    line["turn_ms"] = Autoplay_LastTurnMs;
    line["wall_ms"] = static_cast<int64_t>(SDL_GetTicks() - Autoplay_StartTime);

    return line;
}

/* the cheats the team has with its level and cheating (the config line shows them) */
json Autoplay_GetCheats(uint16_t team) {
    json cheats = json::array();

    if (AiDifficulty_HasCheat(team, AI_CHEAT_THREAT_MAP)) {
        cheats.push_back("threat_map");
    }

    if (AiDifficulty_HasCheat(team, AI_CHEAT_ONE_TARGET)) {
        cheats.push_back("one_target");
    }

    if (AiDifficulty_HasCheat(team, AI_CHEAT_TARGET_BY_BUILDINGS)) {
        cheats.push_back("target_by_buildings");
    }

    if (AiDifficulty_HasCheat(team, AI_CHEAT_KNOWN_MINES)) {
        cheats.push_back("known_mines");
    }

    return cheats;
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
        line["level"] = AiDifficulty_GetLevel(team);
        line["mining_factor"] = EconomyReport_GetDifficultyFactor(team);
        line["cheating_level"] = AiDifficulty_GetCheating(team);
        line["cheats"] = Autoplay_GetCheats(team);
        line["clan"] = entry.clan;
        line["economy"] = values;
        line["research"] = research_values;
        line["switches"] = switches;

        if (entry.profile != 0) {
            line["profile"] = entry.profile;
        }

        if (entry.rescout >= 0) {
            line["rescout"] = entry.rescout;
        }

        if (entry.watch.has_value()) {
            line["watch"] = {{"on", entry.watch->on},
                             {"per_base", entry.watch->per_base},
                             {"spacing", entry.watch->spacing},
                             {"risky_path", entry.watch->risky_path},
                             {"keep", entry.watch->keep},
                             {"single_requests", entry.watch->single_requests}};
        }

        if (entry.style.has_value()) {
            line["style"] = {{"name", AiStyle_GetName(entry.style->style)},
                             {"hold_until", entry.style->hold_until},
                             {"raid", entry.style->raid}};
        }

        if (!entry.loadout.is_null()) {
            line["loadout"] = entry.loadout;
        }

        if (entry.human) {
            const AutoplayHuman& human = entry.human_config;
            json kinds = json::array();

            for (const auto& [on, name] : {std::pair<bool, const char*>{human.survey, "survey"},
                                           {human.bulldozer, "bulldozer"},
                                           {human.repair, "repair"},
                                           {human.upgrade, "upgrade"},
                                           {human.supply, "supply"},
                                           {human.scout, "scout"}}) {
                if (on) {
                    kinds.push_back(name);
                }
            }

            line["human"] = {{"auto", kinds},
                             {"areas", human.areas ? 1 : 0},
                             {"follow", human.follow ? 1 : 0},
                             {"wear", human.wear ? 1 : 0}};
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

/* Once per turn, before the metrics: a team with an attack that has units (a leader) counts an attack turn, and an idle
 * one when it dealt no damage since the last count.
 */
static void Autoplay_CountAttackTurns(int32_t turn) {
    if (turn == Autoplay_AttackTurn) {
        return;
    }

    std::array<bool, PLAYER_TEAM_MAX> attacking{};

    for (auto it = TaskManager.GetTasksOfType(TaskType_TaskAttack).Begin(),
              it_end = TaskManager.GetTasksOfType(TaskType_TaskAttack).End();
         it != it_end; ++it) {
        const TaskAttack* attack = dynamic_cast<const TaskAttack*>(it->Get());

        if (attack && attack->GetTeam() < PLAYER_TEAM_MAX && attack->HasLeader()) {
            attacking[attack->GetTeam()] = true;
        }
    }

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        AutoplayCombat& combat = Autoplay_Combat[team];

        if (Autoplay_AttackTurn >= 0 && attacking[team]) {
            ++combat.attack_turns;

            if (combat.damage_dealt == combat.damage_at_turn) {
                ++combat.attack_idle_turns;
            }
        }

        combat.damage_at_turn = combat.damage_dealt;
    }

    Autoplay_AttackTurn = turn;
}

/* the teams that still have units */
int32_t Autoplay_WriteMetrics(int32_t turn, bool is_final) {
    int32_t teams_alive{0};

    if (!is_final) {
        Autoplay_CountAttackTurns(turn);
    }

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
            entry["status"] = {unit.IsOnSentry(), unit.IsPowered(), unit.IsBuildStopped(), unit.IsBuildStarved()};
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

const std::string& Autoplay_GetRecordPath() { return Autoplay_Config.record; }

bool Autoplay_HasRecordSaves() { return Autoplay_Config.record_saves; }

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

/* enemy turrets and buildings for the siege metrics (item 217): stationary units that are not ground cover or mines */
static bool Autoplay_IsTurret(ResourceID type) {
    return type == GUNTURRT || type == ANTIAIR || type == ARTYTRRT || type == ANTIMSSL;
}

static bool Autoplay_IsBuilding(const UnitInfo* unit) {
    return (unit->flags & STATIONARY) && !(unit->flags & GROUND_COVER) && unit->GetUnitType() != LANDMINE &&
           unit->GetUnitType() != SEAMINE;
}

void Autoplay_RecordDamage(uint16_t attacker_team, uint16_t target_team, int32_t damage, const UnitInfo* target_unit) {
    if (!Autoplay_IsOn() || attacker_team == target_team || attacker_team >= PLAYER_TEAM_MAX ||
        target_team >= PLAYER_TEAM_MAX || damage <= 0) {
        return;
    }

    AutoplayCombat& attacker = Autoplay_Combat[attacker_team];
    AutoplayCombat& target = Autoplay_Combat[target_team];

    attacker.damage_dealt += damage;

    if (target_unit && Autoplay_IsBuilding(target_unit)) {
        attacker.building_damage += damage;
    }

    if (attacker.first_attack_turn == 0) {
        attacker.first_attack_turn = GameManager_TurnCounter;
    }

    if (target.first_hit_turn == 0) {
        target.first_hit_turn = GameManager_TurnCounter;
    }
}

void Autoplay_RecordAttack(uint16_t team, int32_t event) {
    if (Autoplay_IsOn() && team < PLAYER_TEAM_MAX && event >= 0 && event < AUTOPLAY_ATTACK_EVENT_COUNT) {
        ++Autoplay_Combat[team].attacks[event];
    }
}

void Autoplay_RecordFortress(uint16_t team, int32_t event) {
    if (Autoplay_IsOn() && team < PLAYER_TEAM_MAX && event >= 0 && event < AUTOPLAY_FORTRESS_EVENT_COUNT) {
        ++Autoplay_Combat[team].fortress[event];
    }
}

int64_t Autoplay_GetKillsValue(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? Autoplay_Combat[team].kills_value : 0;
}

/* a builder farther than this from the nearest building of its team counts as lost far from the base */
static constexpr int32_t AUTOPLAY_BUILDER_FAR_SQUARES{10};

/* Where and how a builder of the target's team died: its distance to the nearest building of the team (stationary,
 * not ground cover, connectors or mines, not the site it builds), whether it was building, whether the team saw the
 * attacker before the shot (the builder stood or walked into fire the team knew of), and what killed it.
 */
static void Autoplay_CountBuilderLoss(const UnitInfo* target, const UnitInfo* attacker, bool attacker_was_seen) {
    AutoplayCombat& combat = Autoplay_Combat[target->team];
    int32_t nearest = std::numeric_limits<int32_t>::max();

    UnitsManager_StationaryUnits.ForEachRaw([target, &nearest](UnitInfo& unit) {
        if (unit.team == target->team && unit.hits > 0 && unit.GetId() != UnitInfo::NO_ID &&
            !(unit.flags & (GROUND_COVER | CONNECTOR_UNIT)) && unit.GetUnitType() != MININGST &&
            &unit != target->GetParent()) {
            nearest = std::min(
                nearest, Access_GetApproximateDistance(unit.grid_x - target->grid_x, unit.grid_y - target->grid_y));
        }
    });

    /* in squares; a team without buildings counts as far */
    const int32_t distance = nearest == std::numeric_limits<int32_t>::max() ? 99 : std::min(nearest / 2, 99);

    combat.builders_lost_distance_sum += distance;

    TaskTowerChain_CountBuilderLoss(*target);

    if (distance > AUTOPLAY_BUILDER_FAR_SQUARES) {
        ++combat.builders_lost_far;
    }

    if (target->GetOrder() == ORDER_BUILD) {
        ++combat.builders_lost_working;
    }

    if (target->GetUnitType() == CONSTRCT) {
        ++combat.builders_lost_constructors;
    }

    if (attacker) {
        if (attacker_was_seen) {
            ++combat.builders_lost_seen;
        }

        if (attacker->flags & STATIONARY) {
            ++combat.builders_lost_to_turrets;

        } else if (attacker->flags & MOBILE_AIR_UNIT) {
            ++combat.builders_lost_to_air;
        }
    }
}

/* a destroyed unit counts as a kill and a loss of its value, like it counts in the asset value */
static void Autoplay_CountKill(uint16_t attacker_team, const UnitInfo* target, const UnitInfo* attacker = nullptr,
                               bool attacker_was_seen = false) {
    if (!(target->flags & SELECTABLE) || (target->flags & (GROUND_COVER | EXPLODING | MISSILE_UNIT)) ||
        target->team >= PLAYER_TEAM_MAX) {
        return;
    }

    const int64_t value = target->GetNormalRateBuildCost();

    ++Autoplay_Combat[attacker_team].kills;
    Autoplay_Combat[attacker_team].kills_value += value;
    Autoplay_Combat[target->team].losses_value += value;
    Autoplay_Combat[attacker_team].kills_value_by_team[target->team] += value;

    if (attacker && Autoplay_IsTurret(attacker->GetUnitType())) {
        Autoplay_Combat[attacker_team].tower_kills_value += value;

        if (TaskTowerChain_GetMode(attacker_team) != TOWERCHAIN_MODE_OFF && TaskTowerChain_IsChainTower(*attacker)) {
            Autoplay_Combat[attacker_team].chain_kills_value += value;
        }
    }

    if (Autoplay_IsBuilding(target)) {
        ++(Autoplay_IsTurret(target->GetUnitType()) ? Autoplay_Combat[target->team].turrets_lost
                                                    : Autoplay_Combat[target->team].buildings_lost);
    }

    /* sieges (item 217): turrets by what destroyed them (the units inside a destroyed building have no attacker) */
    if (attacker && Autoplay_IsBuilding(target)) {
        AutoplayCombat& combat = Autoplay_Combat[attacker_team];

        if (Autoplay_IsTurret(target->GetUnitType())) {
            const ResourceID by = attacker->GetUnitType();
            int32_t kind = 3;

            if (attacker->flags & MOBILE_AIR_UNIT) {
                kind = 2;

            } else if (by == MISSLLCH || by == MSSLBOAT || by == ANTIMSSL) {
                kind = 1;

            } else if (by == ARTILLRY || by == ROCKTLCH || by == ARTYTRRT) {
                kind = 0;
            }

            ++combat.turrets_destroyed;
            ++combat.turrets_destroyed_by[kind];

        } else {
            ++combat.buildings_destroyed;
        }
    }

    switch (target->GetUnitType()) {
        case MININGST: {
            ++Autoplay_Combat[target->team].mines_lost;
        } break;

        case CONSTRCT:
        case ENGINEER:
        case SURVEYOR: {
            ++Autoplay_Combat[target->team].builders_lost;

            Autoplay_CountBuilderLoss(target, attacker, attacker_was_seen);
        } break;

        default: {
        } break;
    }
}

void Autoplay_RecordUnitBuilt(uint16_t team, ResourceID unit_type) {
    if (!Autoplay_IsOn() || team >= PLAYER_TEAM_MAX) {
        return;
    }

    const int32_t unit_class = AiCommander_GetUnitClass(unit_type);

    ++Autoplay_Combat[team].units_built_class[unit_class < 0 ? 5 : unit_class];
}

void Autoplay_RecordBuildRate(uint16_t team, int32_t rate) {
    if (!Autoplay_IsOn() || team >= PLAYER_TEAM_MAX) {
        return;
    }

    ++Autoplay_Combat[team].build_rates[rate >= 4 ? 2 : (rate >= 2 ? 1 : 0)];
}

void Autoplay_RecordCommander(uint16_t team, int32_t turn, int32_t version, const std::vector<float>& inputs,
                              const std::vector<float>& outputs) {
    if (!Autoplay_IsOn() || !Autoplay_Output) {
        return;
    }

    const auto rounded = [](const std::vector<float>& values) {
        std::vector<double> result;

        result.reserve(values.size());

        for (const float value : values) {
            result.push_back(std::round(static_cast<double>(value) * 10000.0) / 10000.0);
        }

        return result;
    };

    nlohmann::json line;

    /* "cmd_turn", not "turn": the tools read the lines with a "turn" as the metrics lines */
    line["commander"] = 1;
    line["cmd_turn"] = turn;
    line["team"] = team;
    line["version"] = version;
    line["inputs"] = rounded(inputs);
    line["outputs"] = rounded(outputs);

    const std::string text = line.dump() + "\n";

    fwrite(text.data(), 1, text.size(), Autoplay_Output);
}

void Autoplay_RecordKill(uint16_t attacker_team, const UnitInfo* target, const UnitInfo* attacker,
                         bool attacker_was_seen) {
    if (!Autoplay_IsOn() || target == nullptr || attacker_team == target->team || attacker_team >= PLAYER_TEAM_MAX) {
        return;
    }

    Autoplay_CountKill(attacker_team, target, attacker, attacker_was_seen);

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

/* ---- the human team of a test game ----
 *
 * The team is set up like the computer teams (it lands where the computer players do and buys its loadout), and at the
 * start of the first turn it becomes the human player: TEAM_TYPE_PLAYER and GameManager_PlayerTeam. Nobody plays it, no
 * unit gets an order but the ones the helpers give: at the start of every turn of the team the units of the kinds of
 * the "human" entry that are not on Auto yet are put on Auto (new and captured units too), and the turn ends as a click
 * on the End Turn button ends it, when nothing of the team is moving any more or after a fixed time.
 */

namespace {

/* the human team waits at least this many ticks (one second of the game) before it ends its turn, the helpers start
 * their jobs in the first ticks
 */
constexpr int32_t Autoplay_HumanMinTicks{24};

/* a turn of the human team that is not over after this many ticks (50 seconds of the game) is ended anyway, and logged
 * (auto_safety_end_turns of the metrics): something of the team is moving for too long or waits for a move that does
 * not start
 */
constexpr int32_t Autoplay_HumanSafetyTicks{1200};

/* half the side of the square work area around the landing site (item 54) */
constexpr int32_t Autoplay_HumanAreaRadius{16};

struct AutoplayHumanState {
    bool started{false};
    /* the turn the helpers were started for and the ticks of the team's turn so far */
    int32_t turn{0};
    int32_t ticks{0};
    /* units put on Auto so far: every second one gets a work area */
    int32_t switched{0};
};

AutoplayHumanState Autoplay_HumanState;

/* the letters of the Auto modes of the unit for the log: s survey, b bulldozer, r repair, u upgrade, p supply, c scout,
 * f follow, a work area
 */
std::string Autoplay_GetHelperFlags(const UnitInfo* unit) {
    std::string flags;

    if (unit->auto_survey) {
        flags += 's';
    }

    if (unit->auto_bulldozer) {
        flags += 'b';
    }

    if (unit->auto_repair) {
        flags += 'r';
    }

    if (unit->auto_upgrade) {
        flags += 'u';
    }

    if (unit->auto_supply) {
        flags += 'p';
    }

    if (unit->auto_scout) {
        flags += 'c';
    }

    if (unit->follow_target_id != Follow_NoTarget) {
        flags += 'f';
    }

    if (unit->area_set) {
        flags += 'a';
    }

    return flags;
}

/* the unit can be told what the popup menu of a unit on the map can tell it: alive, not stored or still being made */
bool Autoplay_IsHelperCandidate(const UnitInfo* unit, uint16_t team) {
    return unit->team == team && unit->hits > 0 && (unit->flags & SELECTABLE) && unit->GetOrder() != ORDER_IDLE;
}

/* puts the units of the human team on the Auto modes of the "human" entry that are not on yet, through the functions
 * the Auto buttons of the popup menus call (units_manager.cpp), under the same conditions as the buttons (the kind of
 * unit, the rule, the unit does not do the thing the button is left out for)
 */
void Autoplay_PutHelpersOnAuto(uint16_t team) {
    const AutoplayHuman& config = Autoplay_Config.teams[team].human_config;
    const Point start = UnitsManager_TeamMissionSupplies[team].starting_position;
    std::vector<UnitInfo*> units;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if (Autoplay_IsHelperCandidate(it->Get(), team)) {
                units.push_back(it->Get());
            }
        }
    }

    for (UnitInfo* unit : units) {
        const ResourceID type = unit->GetUnitType();
        bool switched{false};

        if (config.survey && type == SURVEYOR && !unit->auto_survey) {
            UnitsManager_SetAutoSurvey(unit, true);
            switched = true;
        }

        if (config.bulldozer && type == BULLDOZR && AutoBulldozers_IsOn() && !unit->auto_bulldozer &&
            unit->GetOrder() != ORDER_CLEAR) {
            UnitsManager_SetAutoBulldozer(unit, true);
            switched = true;
        }

        if (config.repair && type == REPAIR && AutoRepair_IsOn() && !unit->auto_repair &&
            unit->GetOrder() != ORDER_REPAIR && unit->GetOrder() != ORDER_UPGRADE) {
            UnitsManager_SetAutoRepair(unit, true);
            switched = true;
        }

        if (config.upgrade && type == REPAIR && AutoRepair_IsOn() && RepairUpgrade_IsOn() && !unit->auto_upgrade &&
            unit->GetOrder() != ORDER_REPAIR && unit->GetOrder() != ORDER_UPGRADE) {
            UnitsManager_SetAutoUpgrade(unit, true);
            switched = true;
        }

        if (config.supply && type == SPLYTRCK && AutoSupply_IsOn() && !unit->auto_supply &&
            unit->GetOrder() != ORDER_TRANSFER) {
            UnitsManager_SetAutoSupply(unit, true);
            switched = true;
        }

        if (config.scout && AutoScout_IsScoutType(type) && AutoScouting_IsOn() && !unit->auto_scout) {
            UnitsManager_SetAutoScout(unit, true);
            switched = true;
        }

        if (switched) {
            ++Autoplay_HumanState.switched;

            /* every second unit works inside a square around the landing site */
            if (config.areas && !unit->area_set && (Autoplay_HumanState.switched & 1) == 0) {
                AutoUnits_SetArea(unit, std::max(0, start.x - Autoplay_HumanAreaRadius),
                                  std::max(0, start.y - Autoplay_HumanAreaRadius),
                                  std::min<int32_t>(ResourceManager_MapSize.x - 1, start.x + Autoplay_HumanAreaRadius),
                                  std::min<int32_t>(ResourceManager_MapSize.y - 1, start.y + Autoplay_HumanAreaRadius));
            }

            SDL_Log("Autoplay helpers: turn %i, unit %i (%s) on Auto%s.", GameManager_TurnCounter,
                    static_cast<int>(unit->GetId()), ResourceManager_GetUnit(type).GetSingularName().data(),
                    unit->area_set ? " with a work area" : "");
        }
    }

    /* every tank that follows nobody follows another unit of the team, one that does not follow the tank (the first
     * unit that is not a tank, else a tank)
     */
    if (config.follow) {
        for (UnitInfo* tank : units) {
            if (tank->GetUnitType() != TANK || tank->follow_target_id != Follow_NoTarget) {
                continue;
            }

            for (const bool tanks : {false, true}) {
                bool started{false};

                for (UnitInfo* target : units) {
                    if ((target->GetUnitType() == TANK) == tanks && Follow_StartFollowing(tank, target)) {
                        started = true;

                        break;
                    }
                }

                if (started) {
                    SDL_Log("Autoplay helpers: turn %i, unit %i (tank) follows unit %i.", GameManager_TurnCounter,
                            static_cast<int>(tank->GetId()), static_cast<int>(tank->follow_target_id));

                    break;
                }
            }
        }
    }
}

/* Work for the helpers (the "wear" key): every fourth turn the next unit of the team (in the order of the unit ids)
 * loses half of its hit points and its ammunition, every fifth turn a small pile of debris appears on a free square
 * near the landing site, as a fight would leave them. Nothing random: the random numbers of the game are not used.
 */
void Autoplay_WearHumanTeam(uint16_t team) {
    const int32_t turn = GameManager_TurnCounter;
    std::vector<UnitInfo*> units;

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if (Autoplay_IsHelperCandidate(it->Get(), team)) {
                units.push_back(it->Get());
            }
        }
    }

    std::sort(units.begin(), units.end(), [](const UnitInfo* a, const UnitInfo* b) { return a->GetId() < b->GetId(); });

    if (turn % 4 == 2 && !units.empty()) {
        UnitInfo* const unit = units[static_cast<size_t>(turn / 4) % units.size()];
        const int32_t base_hits = unit->GetBaseValues()->GetAttribute(ATTRIB_HITS);

        unit->hits = std::clamp<int32_t>(base_hits / 2, 1, unit->hits);
        unit->ammo = 0;

        SDL_Log("Autoplay helpers: turn %i, unit %i (%s) damaged to %i hits.", turn, static_cast<int>(unit->GetId()),
                ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), static_cast<int>(unit->hits));
    }

    if (turn % 5 == 3) {
        const Point start = UnitsManager_TeamMissionSupplies[team].starting_position;
        const int32_t ring = 3 + (turn / 5) % 5;

        /* the squares of the ring around the start, from a square that changes with the turn */
        for (int32_t i = 0; i < 8 * ring; ++i) {
            const int32_t step = (i + turn * 3) % (8 * ring);
            Point square(start.x - ring, start.y - ring);

            if (step < 2 * ring) {
                square.x += step;

            } else if (step < 4 * ring) {
                square.x += 2 * ring;
                square.y += step - 2 * ring;

            } else if (step < 6 * ring) {
                square.x += 2 * ring - (step - 4 * ring);
                square.y += 2 * ring;

            } else {
                square.y += 2 * ring - (step - 6 * ring);
            }

            if (square.x < 0 || square.y < 0 || square.x >= ResourceManager_MapSize.x ||
                square.y >= ResourceManager_MapSize.y ||
                Access_IsAccessible(BULLDOZR, team, square.x, square.y, AccessModifier_SameClassBlocks) != 4) {
                continue;
            }

            SmartPointer<UnitInfo> rubble = UnitsManager_DeployUnit(SMLRUBLE, team, nullptr, square.x, square.y, 0);

            rubble->storage = 8;

            SDL_Log("Autoplay helpers: turn %i, debris at [%i,%i].", turn, square.x + 1, square.y + 1);

            break;
        }
    }
}

/* the log line of every unit of the human team that is on Auto, follows or is damaged, at the start of a turn: where it
 * is, what it does and the task it has, for finding helpers that stand idle for many turns
 */
void Autoplay_LogHelpers(uint16_t team) {
    int32_t count{0};

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const UnitInfo* unit = it->Get();

            if (unit->team != team || unit->hits <= 0 ||
                (!AutoUnits_IsAuto(unit) && unit->follow_target_id == Follow_NoTarget &&
                 unit->hits >= unit->GetBaseValues()->GetAttribute(ATTRIB_HITS))) {
                continue;
            }

            const std::string task = unit->GetTask() ? unit->GetTask()->WriteStatusLog() : std::string("none");

            SDL_Log("Autoplay helper: turn %i, unit %i %s [%i,%i] %s hits %i/%i order %i/%i speed %i task %s.",
                    GameManager_TurnCounter, static_cast<int>(unit->GetId()),
                    ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->grid_x + 1,
                    unit->grid_y + 1, Autoplay_GetHelperFlags(unit).c_str(), static_cast<int>(unit->hits),
                    unit->GetBaseValues()->GetAttribute(ATTRIB_HITS), static_cast<int>(unit->GetOrder()),
                    static_cast<int>(unit->GetOrderState()), static_cast<int>(unit->speed), task.c_str());

            ++count;
        }
    }

    /* the debris piles around the landing site, work for the bulldozers */
    const Point start = UnitsManager_TeamMissionSupplies[team].starting_position;
    int32_t debris{0};

    for (auto it = UnitsManager_GroundCoverUnits.Begin(), it_end = UnitsManager_GroundCoverUnits.End(); it != it_end;
         ++it) {
        if (((*it).GetUnitType() == SMLRUBLE || (*it).GetUnitType() == LRGRUBLE) &&
            std::abs((*it).grid_x - start.x) <= Autoplay_HumanAreaRadius &&
            std::abs((*it).grid_y - start.y) <= Autoplay_HumanAreaRadius) {
            ++debris;
        }
    }

    SDL_Log("Autoplay helpers: turn %i, %i helpers, %i debris piles near the start.", GameManager_TurnCounter,
            static_cast<int>(count), static_cast<int>(debris));
}

/* the human team becomes the human player, at the start of the first turn */
void Autoplay_StartHumanTeam() {
    const auto settings = ResourceManager_GetSettings();
    const uint16_t team = static_cast<uint16_t>(Autoplay_Config.human_team);
    CTInfo& info = UnitsManager_TeamInfo[team];

    Autoplay_HumanState.started = true;

    if (info.team_type != TEAM_TYPE_COMPUTER) {
        Autoplay_Fail("the human team " + std::to_string(team + 1) + " is not set up (team type " +
                      std::to_string(static_cast<int>(info.team_type)) + ")");
    }

    info.team_type = TEAM_TYPE_PLAYER;
    settings->SetNumericValue(menu_team_player_setting[team], TEAM_TYPE_PLAYER);

    GameManager_PlayerTeam = team;

    /* the computer player had no turn yet, its units have no tasks; nothing of its AI runs for a human team */
    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).team == team) {
                (*it).RemoveTasks();
            }
        }
    }

    const AutoplayHuman& config = Autoplay_Config.teams[team].human_config;

    SDL_Log("Autoplay: team %i is the human player (no one plays it, its helpers do).", team + 1);

    /* a rule that is off in the game file keeps its helper from working: say so */
    for (const auto& [wanted, is_on, name] :
         {std::tuple<bool, bool, const char*>{config.bulldozer, AutoBulldozers_IsOn(), "auto_bulldozers"},
          {config.repair, AutoRepair_IsOn(), "auto_repair"},
          {config.upgrade, RepairUpgrade_IsOn(), "repair_upgrades"},
          {config.supply, AutoSupply_IsOn(), "auto_supply"},
          {config.scout, AutoScouting_IsOn(), "auto_scouting"},
          {config.follow, Follow_IsOn(), "follow_button"}}) {
        if (wanted && !is_on) {
            SDL_Log("Autoplay: the rule %s is off, the human team's helper does not work.", name);
        }
    }
}

}  // namespace

void Autoplay_ProcessHumanTeam() {
    if (Autoplay_Config.human_team < 0 || !Autoplay_HumanState.started) {
        return;
    }

    const uint16_t team = static_cast<uint16_t>(Autoplay_Config.human_team);
    const CTInfo& info = UnitsManager_TeamInfo[team];

    /* only while the team plays its turn: not the turns of the others (turn based games), nor after End Turn */
    if (info.team_type != TEAM_TYPE_PLAYER || info.finished_turn || GameManager_GameState != GAME_STATE_8_IN_GAME ||
        GameManager_ActiveTurnTeam != team) {
        return;
    }

    AutoplayHumanState& state = Autoplay_HumanState;

    if (state.turn != GameManager_TurnCounter) {
        state.turn = GameManager_TurnCounter;
        state.ticks = 0;

        if (Autoplay_Config.teams[team].human_config.wear) {
            Autoplay_WearHumanTeam(team);
        }

        Autoplay_PutHelpersOnAuto(team);
    }

    ++state.ticks;

    if (state.ticks >= Autoplay_HumanSafetyTicks) {
        ++Autoplay_SafetyEndTurns[team];

        SDL_Log(
            "Autoplay: turn %i, the turn of the human team is ended after %i ticks, a unit of the team is still "
            "moving or waits for a move: %s",
            GameManager_TurnCounter, static_cast<int>(state.ticks), Access_DescribeTaskEvents(8).c_str());

    } else if (state.ticks < Autoplay_HumanMinTicks || Access_AreTeamEventsPending(team)) {
        return;
    }

    /* the End Turn button */
    GameManager_DebugEndTurn();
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

    if (config.duel_from >= 0 && !AutoplayDuel_Build(static_cast<uint16_t>(config.duel_from),
                                                     static_cast<uint16_t>(config.duel_to), config.duel_army)) {
        Autoplay_Fail("duel: a team is missing in the save " + config.load);
    }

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

    if (config.cheating >= 0) {
        AiDifficulty_SetGameCheating(config.cheating);
    }

    AiEconomyTeamConfigs economy = AiEconomy_GetTeamConfigs();
    AiResearchTeamConfigs research = AiResearch_GetTeamConfigs();
    AiEconomy_ClearAllPhaseConfigs();
    AiCommander_ClearAll();
    AiStyle_ClearAll();
    AiRescout_ClearConfigured();

    for (uint16_t team = PLAYER_TEAM_RED; team < team_count; ++team) {
        CTInfo& info = UnitsManager_TeamInfo[team];

        /* the human player of the save stays one that nobody plays, only the helpers the entry names work for it */
        if (config.human_team == team) {
            if (info.team_type != TEAM_TYPE_PLAYER) {
                Autoplay_Fail("team " + std::to_string(team + 1) + " is no human player in the save " + config.load);
            }

            Autoplay_HumanState.started = true;
            GameManager_PlayerTeam = team;
            settings->SetNumericValue(menu_team_player_setting[team], TEAM_TYPE_PLAYER);

            SDL_Log("Autoplay: team %i stays the human player, nobody plays it.", static_cast<int>(team) + 1);

            continue;
        }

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

        if (entry.phases.has_value()) {
            AiEconomy_SetTeamPhaseConfig(team, entry.phases);
        }

        if (entry.commander.has_value()) {
            AiCommander_SetTeamPolicy(team, entry.commander);
        }

        AiStyle_SetTeam(team, entry.style);

        if (entry.rescout >= 0) {
            AiRescout_SetTurns(team, entry.rescout);
        }

        if (entry.watch.has_value()) {
            AiRescout_SetWatch(team, *entry.watch);
        }

        if (entry.strategy > 0) {
            settings->SetNumericValue(menu_team_computer_strategy_setting[team], entry.strategy);

            AiPlayer_Teams[team].SetStrategy(entry.strategy);
        }

        if (entry.level != AI_DIFFICULTY_GAME) {
            AiDifficulty_SetTeamLevel(team, entry.level);
        }

        if (entry.cheating != AI_DIFFICULTY_GAME) {
            AiDifficulty_SetTeamCheating(team, entry.cheating);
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

/* The round trip save and the state dump are made where the game makes its turn start save (autosave): after the
 * economy and the build progress of the turn, before the computer players begin it; a loaded game goes on from there
 */
void Autoplay_AtTurnStartSave(bool is_loaded) {
    static int32_t done_turn{-1};
    const int32_t turn = GameManager_TurnCounter;

    if (turn == done_turn) {
        return;
    }

    done_turn = turn;

    /* a duel can be saved right after it was made (save_turn -1) */
    const bool is_save_due =
        is_loaded ? Autoplay_Config.duel_from >= 0 && Autoplay_Config.save_turn < 0 : turn == Autoplay_Config.save_turn;

    if (is_save_due && !Autoplay_Config.save_file.empty()) {
        /* a deterministic save (safe_save): the game goes on with the random numbers a load of it starts with */
        ResourceManager_GetSettings()->SetNumericValue("safe_save", 1);
        SaveLoadMenu_Save(Autoplay_Config.save_file.c_str(), "Round trip", false, false, true);

        SDL_Log("Autoplay: saved turn %i to %s.", turn, Autoplay_Config.save_file.c_str());
    }

    if (turn == Autoplay_Config.dump_turn && !Autoplay_Config.dump_file.empty()) {
        Autoplay_DumpState(Autoplay_Config.dump_file.c_str());
    }
}

void Autoplay_TurnStart(int32_t turn) {
    if (turn == Autoplay_LastTurn) {
        return;
    }

    Autoplay_LastTurn = turn;

    if (Autoplay_Config.human_team >= 0 && !Autoplay_HumanState.started) {
        Autoplay_StartHumanTeam();
    }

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

    AutoplayVision_TurnStart(turn);

    const int32_t teams_alive = Autoplay_WriteMetrics(turn, is_over);

    if (Autoplay_Config.human_team >= 0) {
        Autoplay_LogHelpers(static_cast<uint16_t>(Autoplay_Config.human_team));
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
