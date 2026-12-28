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

#include "gamerecord.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <utility>

#include "ai_version.hpp"
#include "aidifficulty.hpp"
#include "aiplayer.hpp"
#include "autoplay.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "custommaps.hpp"
#include "economyreport.hpp"
#include "game_manager.hpp"
#include "gamerecordfolder.hpp"
#include "gzip.hpp"
#include "heatmap.hpp"
#include "menu.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
#include "settings.hpp"
#include "turnrecord.hpp"
#include "units_manager.hpp"
#include "version.hpp"

using json = nlohmann::ordered_json;

namespace {

/* a save is kept at the start of every turn that this divides */
constexpr int32_t GameRecord_SaveInterval{10};
/* a unit that stood still for more ticks than this begins a new move */
constexpr int32_t GameRecord_MovePause{48};

/* the last move of a unit in GameRecord_Acts, while the unit did nothing else after it */
struct GameRecordMove {
    size_t index;
    int32_t tick;
    Point position;
};

/* the numbers of a team in the order of TurnRecordState::teams, those of the research topics follow in blocks */
const char* const GameRecord_TeamKeys[] = {"kind",       "points",    "credits",    "raw",         "fuel",
                                           "gold",       "raw_mined", "fuel_mined", "gold_mined",  "raw_used",
                                           "fuel_used",  "gold_used", "power_made", "power_used",  "workers",
                                           "workers_used", "upgrades_paid"};

const char* const GameRecord_TopicKeys[] = {"centers", "level", "turns_left"};

bool GameRecord_On{false};
/* the name of the file without its folder, empty until the first line is written */
std::string GameRecord_Name;
/* the record of the game that is just over */
std::filesystem::path GameRecord_FinishedPath;
/* a game is on the map */
bool GameRecord_IsPlaying{false};
/* the line that begins the record or goes on with it is written with the first turn that ends, so that looking into a
 * save leaves no trace; empty when it is written
 */
std::string GameRecord_FirstLine;
TurnRecordState GameRecord_State;
std::vector<TurnRecordHit> GameRecord_Hits;
std::vector<TurnRecordUpgrade> GameRecord_Upgrades;
int32_t GameRecord_LastTurn{-1};
/* by team and unit: where the unit left the sight of the team in this turn, the last place counts */
std::map<std::pair<uint16_t, uint32_t>, Point> GameRecord_Hidden;
/* for each team the cells that it lost out of sight in this turn, empty for none */
std::array<std::vector<bool>, PLAYER_TEAM_ALIEN> GameRecord_HiddenCells;
/* for each team the cells that it saw when GameRecord_State was made */
std::array<std::vector<bool>, PLAYER_TEAM_ALIEN> GameRecord_SeenCells;
/* for each team the cells that are known in the record to be surveyed */
std::array<std::vector<bool>, PLAYER_TEAM_ALIEN> GameRecord_SurveyedCells;
/* what happened since the last line, and the game ticks since then */
std::vector<TurnRecordAct> GameRecord_Acts;
std::map<uint32_t, GameRecordMove> GameRecord_Moves;
int32_t GameRecord_Ticks{0};
/* the packed save of the beginning of this turn, written with the line of the turn; empty for none */
std::string GameRecord_Save;
int32_t GameRecord_SaveTurn{-1};
/* what the player chose for the save that is loaded next */
struct GameRecordPlan {
    std::filesystem::path save;
    std::filesystem::path record;
    GameRecordCut cut;
    GameRecordChoice choice;
};

std::optional<GameRecordPlan> GameRecord_Plan;
/* the choice for this game until the first turn ends and the files are changed; GameRecord_Name is still the old one */
std::optional<GameRecordPlan> GameRecord_Pending;
/* the player chose what becomes of the later turns of the record when this game was loaded */
bool GameRecord_IsBranch{false};
/* the file of a map that did not come with the game, until it is written with the first line; empty for none */
std::filesystem::path GameRecord_MapPath;

void GameRecord_Forget() {
    GameRecord_FirstLine.clear();
    GameRecord_State = TurnRecordState();
    GameRecord_Hits.clear();
    GameRecord_Upgrades.clear();
    GameRecord_LastTurn = -1;
    GameRecord_Hidden.clear();

    for (std::vector<bool>& cells : GameRecord_HiddenCells) {
        cells.clear();
    }

    GameRecord_Acts.clear();
    GameRecord_Moves.clear();
    GameRecord_Ticks = 0;
    GameRecord_Save.clear();
    GameRecord_MapPath.clear();
}

/* a network game keeps what the other players do to itself */
[[nodiscard]] bool GameRecord_IsRecorded(uint16_t team) {
    return team < PLAYER_TEAM_MAX && (!Remote_IsNetworkGame || team == GameManager_PlayerTeam);
}

[[nodiscard]] std::filesystem::path GameRecord_GetPath() {
    if (const std::string path = Autoplay_GetRecordPath(); !path.empty()) {
        return path;
    }

    return (ResourceManager_FilePathGamePref / "game_records" / GameRecord_Name).lexically_normal();
}

[[nodiscard]] std::filesystem::path GameRecord_GetFolder() {
    return (ResourceManager_FilePathGamePref / "game_records").lexically_normal();
}

/* a name that no record has */
[[nodiscard]] std::string GameRecord_CreateName() {
    SDL_Time now{0};
    SDL_DateTime date{};
    std::string base = "game";

    if (SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &date, true)) {
        base = std::format("{:04}-{:02}-{:02}_{:02}{:02}{:02}", date.year, date.month, date.day, date.hour, date.minute,
                           date.second);
    }

    std::string result = base + ".maxrec";
    std::error_code error;

    for (int32_t i = 2; std::filesystem::exists(GameRecord_GetFolder() / result, error); ++i) {
        result = std::format("{}_{}.maxrec", base, i);
    }

    return result;
}

/* the enemy teams that see the unit; a network game does not tell the player who sees the own units */
[[nodiscard]] int32_t GameRecord_GetSeenBy(const UnitInfo& unit) {
    int32_t result = 0;

    for (uint16_t team = PLAYER_TEAM_RED; !Remote_IsNetworkGame && team < PLAYER_TEAM_ALIEN; ++team) {
        if (team != unit.team && UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE &&
            unit.IsVisibleToTeam(team)) {
            result |= 1 << team;
        }
    }

    return result;
}

void GameRecord_AddUnits(TurnRecordState& state, const SmartList<UnitInfo>& units) {
    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        const UnitInfo& unit = *it;
        const ResourceID type = unit.GetUnitType();

        /* it has no hit points */
        const bool is_rubble = type == SMLRUBLE || type == LRGRUBLE;

        if (!GameRecord_IsRecorded(unit.team) || (unit.hits == 0 && !is_rubble) ||
            unit.GetId() == UnitInfo::NO_ID) {
            continue;
        }

        if (unit.flags & GROUND_COVER) {
            if (!is_rubble && type != ROAD && type != BRIDGE && type != WTRPLTFM && type != LANDMINE &&
                type != SEAMINE) {
                continue;
            }

        } else if (!(unit.flags & SELECTABLE) ||
                   (unit.GetOrder() == ORDER_IDLE && unit.GetOrderState() == ORDER_STATE_BUILDING_READY)) {
            /* tapes and the like, and a building its builder is still at work on */
            continue;
        }

        TurnRecordUnit entry;
        auto& values = entry.values;

        values[TURNRECORD_TYPE] = type;
        values[TURNRECORD_TEAM] = unit.team;
        values[TURNRECORD_X] = unit.grid_x;
        values[TURNRECORD_Y] = unit.grid_y;
        values[TURNRECORD_HITS] = unit.hits;
        values[TURNRECORD_MARK] = unit.GetBaseValues() ? unit.GetBaseValues()->GetVersion() : 0;

        if (unit.GetOrder() == ORDER_IDLE && unit.GetParent()) {
            values[TURNRECORD_INSIDE] = static_cast<int32_t>(unit.GetParent()->GetId());
        }

        values[TURNRECORD_MODE] = (unit.IsOnSentry() ? TURNRECORD_MODE_SENTRY : 0) |
                                  (unit.IsSwitchedOff() ? TURNRECORD_MODE_OFF : 0) |
                                  (unit.IsDisabled() ? TURNRECORD_MODE_DISABLED : 0) |
                                  (unit.auto_survey ? TURNRECORD_MODE_AUTO_SURVEY : 0) |
                                  (unit.auto_bulldozer ? TURNRECORD_MODE_AUTO_BULLDOZER : 0) |
                                  (unit.auto_repair ? TURNRECORD_MODE_AUTO_REPAIR : 0) |
                                  (unit.auto_upgrade ? TURNRECORD_MODE_AUTO_UPGRADE : 0) |
                                  (unit.auto_supply ? TURNRECORD_MODE_AUTO_SUPPLY : 0) |
                                  (unit.auto_scout ? TURNRECORD_MODE_AUTO_SCOUT : 0);

        /* the stores of buildings are in the numbers of the team */
        if (is_rubble || !(unit.flags & (STATIONARY | GROUND_COVER))) {
            values[TURNRECORD_LOAD] = unit.storage;
        }

        if (is_rubble) {
            state.units[unit.GetId()] = std::move(entry);

            continue;
        }

        values[TURNRECORD_AMMO] = unit.ammo;

        if (!(unit.flags & (STATIONARY | GROUND_COVER))) {
            values[TURNRECORD_ANGLE] = unit.angle;

        } else if (unit.flags & TURRET_SPRITE) {
            values[TURNRECORD_ANGLE] = unit.turret_angle;
        }

        /* as Access_UpdateMapStatus() has it */
        if ((unit.flags & SELECTABLE) && unit.GetOrder() != ORDER_IDLE && !unit.IsDisabled() &&
            unit.GetBaseValues()) {
            values[TURNRECORD_SCAN] = unit.GetBaseValues()->GetAttribute(ATTRIB_SCAN);
        }

        values[TURNRECORD_SEEN] = GameRecord_GetSeenBy(unit);

        if (type == MININGST || type == SMLMINE) {
            values[TURNRECORD_MINING_RAW] = unit.raw_mining;
            values[TURNRECORD_MINING_FUEL] = unit.fuel_mining;
            values[TURNRECORD_MINING_GOLD] = unit.gold_mining;
        }

        if (unit.GetOrder() == ORDER_BUILD || unit.IsBuildSuspended()) {
            const SmartObjectArray<ResourceID> build_list = unit.GetBuildList();

            for (uint32_t i = 0; i < build_list.GetCount(); ++i) {
                entry.queue.push_back(*build_list[i]);
            }

            if (!entry.queue.empty()) {
                values[TURNRECORD_BUILD] = entry.queue.front();
                values[TURNRECORD_RATE] = unit.GetBuildRate();
                values[TURNRECORD_REPEAT] = unit.GetRepeatBuildState() ? 1 : 0;
                entry.turns_left = unit.build_time;
            }
        }

        state.units[unit.GetId()] = std::move(entry);
    }
}

[[nodiscard]] std::vector<int32_t> GameRecord_GetTeam(uint16_t team) {
    const CTInfo& info = UnitsManager_TeamInfo[team];
    std::vector<int32_t> result;

    if (info.team_type == TEAM_TYPE_NONE || !info.team_units || !GameRecord_IsRecorded(team)) {
        return result;
    }

    const EconomyStats stats = EconomyReport_GetTeamStats(team);
    Cargo stored;

    for (Complex* const complex : EconomyReport_GetComplexes(team)) {
        Cargo materials;
        Cargo capacity;

        complex->GetCargoInfo(materials, capacity);

        stored += materials;
    }

    result = {info.team_type,
              static_cast<int32_t>(info.team_points),
              static_cast<int32_t>(info.team_units->GetGold()),
              stored.raw,
              stored.fuel,
              stored.gold,
              stats[ECONOMY_RAW_MINED],
              stats[ECONOMY_FUEL_MINED],
              stats[ECONOMY_GOLD_MINED],
              stats[ECONOMY_RAW_USED],
              stats[ECONOMY_FUEL_USED],
              stats[ECONOMY_GOLD_USED],
              stats[ECONOMY_POWER_GENERATED],
              stats[ECONOMY_POWER_USED],
              stats[ECONOMY_WORKERS_AVAILABLE],
              stats[ECONOMY_WORKERS_USED],
              static_cast<int32_t>(info.stats_gold_spent_on_upgrades)};

    for (const ResearchTopic& topic : info.research_topics) {
        result.push_back(topic.allocation);
    }

    for (const ResearchTopic& topic : info.research_topics) {
        result.push_back(topic.research_level);
    }

    for (const ResearchTopic& topic : info.research_topics) {
        result.push_back(topic.turns_to_complete);
    }

    return result;
}

[[nodiscard]] TurnRecordState GameRecord_GetState() {
    TurnRecordState result;

    GameRecord_AddUnits(result, UnitsManager_GroundCoverUnits);
    GameRecord_AddUnits(result, UnitsManager_StationaryUnits);
    GameRecord_AddUnits(result, UnitsManager_MobileLandSeaUnits);
    GameRecord_AddUnits(result, UnitsManager_MobileAirUnits);

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        result.teams.push_back(GameRecord_GetTeam(team));
    }

    return result;
}

/* for each team the cells surveyed since the last call as TurnRecord_GetRuns() */
[[nodiscard]] std::vector<std::string> GameRecord_GetSurveyed() {
    const size_t count = static_cast<size_t>(ResourceManager_MapSize.x) * ResourceManager_MapSize.y;
    std::vector<std::string> result;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const CTInfo& info = UnitsManager_TeamInfo[team];
        std::vector<bool> cells;

        if (info.team_type != TEAM_TYPE_NONE && info.team_units && GameRecord_IsRecorded(team)) {
            std::vector<bool>& known = GameRecord_SurveyedCells[team];

            known.resize(count);
            cells.resize(count);

            for (size_t i = 0; i < count; ++i) {
                if (!known[i] && (ResourceManager_CargoMap[i] & info.team_units->hash_team_id)) {
                    known[i] = true;
                    cells[i] = true;
                }
            }
        }

        result.push_back(TurnRecord_GetRuns(cells));
    }

    return result;
}

/* what happened since the line before and is not in the state now, above all what the teams saw */
[[nodiscard]] TurnRecordTrace GameRecord_GetTrace(const TurnRecordState& state) {
    TurnRecordTrace result;

    for (const auto& [key, position] : GameRecord_Hidden) {
        const auto unit = state.units.find(key.second);

        if (unit == state.units.end() || !(unit->second.values[TURNRECORD_SEEN] & (1 << key.first))) {
            result.sightings.push_back({key.first, key.second, position.x, position.y});
        }
    }

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        std::vector<bool>& cells = GameRecord_HiddenCells[team];
        const HeatMap* const heat_map = UnitsManager_TeamInfo[team].heat_map.get();

        if (heat_map) {
            const std::vector<HeatMapCell>& now = heat_map->GetCells();
            const std::vector<bool>& before = GameRecord_SeenCells[team];

            for (size_t i = 0; i < cells.size() && i < now.size(); ++i) {
                cells[i] = cells[i] && now[i].complete == 0 && !(i < before.size() && before[i]);
            }

            result.passed.push_back(TurnRecord_GetRuns(cells));

        } else {
            result.passed.emplace_back();
        }
    }

    result.surveyed = GameRecord_GetSurveyed();
    result.acts = GameRecord_Acts;

    return result;
}

void GameRecord_KeepSeenCells() {
    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const HeatMap* const heat_map = UnitsManager_TeamInfo[team].heat_map.get();
        std::vector<bool>& cells = GameRecord_SeenCells[team];

        cells.clear();

        if (heat_map && GameRecord_IsRecorded(team)) {
            for (const HeatMapCell& cell : heat_map->GetCells()) {
                cells.push_back(cell.complete > 0);
            }
        }
    }
}

/* the upgrades every team starts with, bought with its start gold */
[[nodiscard]] std::vector<TurnRecordUpgrade> GameRecord_GetStandingUpgrades() {
    std::vector<TurnRecordUpgrade> result;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        TeamUnits* const team_units = UnitsManager_TeamInfo[team].team_units;

        if (UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_NONE || !team_units || !GameRecord_IsRecorded(team)) {
            continue;
        }

        for (uint16_t type = 0; type < UNIT_END; ++type) {
            UnitValues* const base = team_units->GetBaseUnitValues(type);
            UnitValues* const current = team_units->GetCurrentUnitValues(type);

            for (int32_t attribute = 0; base && current && attribute < ATTRIB_COUNT; ++attribute) {
                const char index = static_cast<char>(attribute);

                if (base->GetAttribute(index) != current->GetAttribute(index)) {
                    result.push_back({team, type, attribute, current->GetAttribute(index)});
                }
            }
        }
    }

    return result;
}

/* the deposits of the map, they stay as they are for the whole game */
[[nodiscard]] json GameRecord_GetOre() {
    json result;

    for (const auto& [key, type] : {std::pair<const char*, uint32_t>{"raw", CARGO_MATERIALS},
                                    {"fuel", CARGO_FUEL},
                                    {"gold", CARGO_GOLD}}) {
        std::vector<uint8_t> cells(static_cast<size_t>(ResourceManager_MapSize.x) * ResourceManager_MapSize.y);

        for (size_t i = 0; i < cells.size(); ++i) {
            const uint32_t cargo = ResourceManager_CargoMap[i];

            cells[i] = (cargo & type) ? static_cast<uint8_t>(cargo & CARGO_MASK) : 0;
        }

        result[key] = TurnRecord_GetAmounts(cells);
    }

    return result;
}

/* the line that says what the game is and what the numbers mean */
[[nodiscard]] std::string GameRecord_GetHeader() {
    const auto settings = ResourceManager_GetSettings();
    json header;
    json rules;
    json teams = json::array();
    json names = json::array();
    json keys = json::array();

    header["maxrec"] = 1;
    header["game"] =
        std::format("{}.{}.{}", GAME_VERSION_GET_MAJOR(GAME_VERSION), GAME_VERSION_GET_MINOR(GAME_VERSION),
                    GAME_VERSION_GET_PATCH(GAME_VERSION));
    header["ai_version"] = AI_VERSION;
    header["map"] = CustomMaps_GetWorldTitle(settings->GetNumericValue("world"));
    header["map_key"] = CustomMaps_GetWorldKey(settings->GetNumericValue("world"));

    /* GameRecord_WriteMap() begins the file of the saves with it */
    if (!GameRecord_MapPath.empty()) {
        header["map_file"] = 0;
        header["map_type"] = CustomMaps_GetWorldType(settings->GetNumericValue("world"));
    }

    header["size"] = {ResourceManager_MapSize.x, ResourceManager_MapSize.y};
    header["player"] = GameManager_PlayerTeam;
    header["network"] = Remote_IsNetworkGame ? 1 : 0;

    for (const char* const key : {"start_gold", "raw_resource", "fuel_resource", "gold_resource", "alien_derelicts",
                                  "play_mode", "victory_type", "victory_limit", "opponent"}) {
        rules[key] = settings->GetNumericValue(key);
    }

    /* 1: every team sees everything, whatever the units scan */
    rules["all_visible"] = GameManager_AllVisible ? 1 : 0;

    header["rules"] = rules;
    /* what the teams see is in the record */
    header["vision"] = 1;

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const CTInfo& info = UnitsManager_TeamInfo[team];
        json entry;

        if (info.team_type == TEAM_TYPE_NONE) {
            continue;
        }

        entry["team"] = team;
        entry["kind"] = info.team_type == TEAM_TYPE_COMPUTER ? "computer" : "human";
        entry["name"] = settings->GetStringValue(menu_team_name_setting[team]);
        entry["clan"] = info.team_clan;

        if (info.team_type == TEAM_TYPE_COMPUTER) {
            entry["strategy"] = AiPlayer_Teams[team].GetStrategy();
            entry["level"] = AiDifficulty_GetLevel(team);
        }

        teams.push_back(entry);
    }

    header["teams"] = teams;

    for (const char* const key : GameRecord_TeamKeys) {
        keys.push_back(key);
    }

    header["team_keys"] = keys;
    header["topics"] = RESEARCH_TOPIC_COUNT;

    json topic_keys = json::array();

    for (const char* const key : GameRecord_TopicKeys) {
        topic_keys.push_back(key);
    }

    header["topic_keys"] = topic_keys;
    /* the order of things, ammo, directions and rubble are in the record */
    header["acts"] = 1;

    /* nobody finds the deposits of a network game in the record */
    if (!Remote_IsNetworkGame) {
        header["ore"] = GameRecord_GetOre();
    }

    for (int32_t type = 0; type < UNIT_END; ++type) {
        names.push_back(ResourceManager_GetResourceID(static_cast<ResourceID>(type)));
    }

    header["units"] = names;

    /* a player name typed with another code page is no reason to fail */
    return header.dump(-1, ' ', false, json::error_handler_t::replace) + "\n";
}

/* A record that cannot be written ends quietly: the game matters more. */
void GameRecord_Write(const std::string& text) {
    const std::filesystem::path path = GameRecord_GetPath();
    std::error_code error;

    std::filesystem::create_directories(path.parent_path(), error);

    std::ofstream file(path, std::ios::binary | std::ios::app);

    file.write(text.data(), static_cast<std::streamsize>(text.size()));
    file.close();

    if (!file) {
        SDL_Log("The game record %s cannot be written, recording ends.", path.string().c_str());

        GameRecord_On = false;
        GameRecord_Forget();
    }
}

/* the record begins, or goes on in its file, with the state as it is now */
void GameRecord_Begin() {
    std::error_code error;
    /* a test game has its file from the game file, a save it loads goes on in it */
    const bool goes_on =
        (!GameRecord_Name.empty() || Autoplay_IsOn()) && std::filesystem::exists(GameRecord_GetPath(), error);

    GameRecord_Forget();

    if (!goes_on) {
        /* a new game, one that was not recorded until now, or a save whose record is on another computer */
        GameRecord_Name = GameRecord_CreateName();

        /* the test games are played on installed maps */
        if (const auto map = CustomMaps_GetMapByWorld(ResourceManager_GetSettings()->GetNumericValue("world"));
            map && !Autoplay_IsOn()) {
            GameRecord_MapPath = map->path;
        }

        GameRecord_FirstLine = GameRecord_GetHeader();
    }

    std::vector<TurnRecordUpgrade> upgrades;

    if (!goes_on) {
        upgrades = GameRecord_GetStandingUpgrades();
    }

    for (std::vector<bool>& cells : GameRecord_SurveyedCells) {
        cells.clear();
    }

    TurnRecordTrace trace;

    trace.surveyed = GameRecord_GetSurveyed();

    GameRecord_State = GameRecord_GetState();
    GameRecord_KeepSeenCells();
    GameRecord_FirstLine += TurnRecord_GetLine(goes_on ? "load" : "start", GameManager_TurnCounter, TurnRecordState(),
                                               GameRecord_State, {}, upgrades, nullptr, &trace);
}

/* Begins the file of the saves with the packed map. The record can be watched and played on without the map installed
 * then, and does without it when it cannot be written.
 */
void GameRecord_WriteMap() {
    const std::filesystem::path path = GameRecord_GetPath().replace_extension(GameRecordFolder_SavesExtension);
    std::error_code error;
    std::ifstream map(GameRecord_MapPath, std::ios::binary);
    const std::string data{std::istreambuf_iterator<char>(map), std::istreambuf_iterator<char>()};

    std::filesystem::create_directories(path.parent_path(), error);

    /* saves without a record are of no use, this one has only begun */
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    const std::string packed = Gzip_Pack(data);

    file.write(packed.data(), static_cast<std::streamsize>(packed.size()));
    file.close();

    if (data.empty() || !file) {
        SDL_Log("The map of the game record %s cannot be written.", path.string().c_str());
    }

    GameRecord_MapPath.clear();
}

/* Adds the save to those of the record. The record does without it when it cannot be written.
 *
 * \return the place in the file, -1 for none
 */
[[nodiscard]] int64_t GameRecord_WriteSave() {
    if (GameRecord_Save.empty()) {
        return -1;
    }

    const std::filesystem::path path = GameRecord_GetPath().replace_extension(GameRecordFolder_SavesExtension);
    std::error_code error;

    std::filesystem::create_directories(path.parent_path(), error);

    const uintmax_t size = std::filesystem::file_size(path, error);
    const int64_t result = error ? 0 : static_cast<int64_t>(size);
    std::ofstream file(path, std::ios::binary | std::ios::app);

    file.write(GameRecord_Save.data(), static_cast<std::streamsize>(GameRecord_Save.size()));
    file.close();

    if (!file) {
        SDL_Log("The save of the game record %s cannot be written.", path.string().c_str());

        return -1;
    }

    return result;
}

/* Does with the files what the player chose when the game was loaded: at once for a save that is overwritten, else when
 * the first turn ends. When that fails the old record stays as it is.
 */
void GameRecord_CarryOutChoice() {
    if (!GameRecord_Pending) {
        return;
    }

    const GameRecordPlan plan = *std::exchange(GameRecord_Pending, std::nullopt);
    std::string error;

    if (plan.choice == GAME_RECORD_CHOICE_COPY) {
        const std::string name = GameRecord_CreateName();

        if (GameRecordFolder_Copy(plan.record, plan.cut, GameRecord_GetFolder() / name, error)) {
            GameRecord_Name = name;

        } else {
            /* not into the old record: a new one, which begins now */
            GameRecord_Name.clear();
            GameRecord_Begin();
        }

    } else {
        /* a record that could not be cut goes on all the same, its readers leave out the turns that were given up */
        (void)GameRecordFolder_Cut(plan.record, plan.cut, error);
    }

    if (!error.empty()) {
        SDL_Log("The game record: %s", error.c_str());
    }
}

void GameRecord_WriteTurn(const char* kind, int32_t turn, const TurnRecordResult* result = nullptr) {
    std::error_code error;

    GameRecord_CarryOutChoice();

    /* the record was deleted while the game goes on: a new one, a file without its beginning is of no use */
    if ((GameRecord_FirstLine.empty() || GameRecord_FirstLine.starts_with("{\"load\"")) &&
        !std::filesystem::exists(GameRecord_GetPath(), error)) {
        GameRecord_Begin();
    }

    TurnRecordState state = GameRecord_GetState();
    TurnRecordTrace trace = GameRecord_GetTrace(state);

    if (!GameRecord_MapPath.empty()) {
        GameRecord_WriteMap();
    }

    trace.save = GameRecord_WriteSave();

    const std::string text =
        GameRecord_FirstLine + TurnRecord_GetLine(kind, turn, GameRecord_State, state, GameRecord_Hits,
                                                  GameRecord_Upgrades, result, &trace);

    GameRecord_Forget();

    GameRecord_State = std::move(state);
    GameRecord_KeepSeenCells();
    GameRecord_LastTurn = turn;

    GameRecord_Write(text);
}

}  // namespace

bool GameRecord_IsOn() { return GameRecord_On; }

void GameRecord_SetOn(bool on) {
    if (on != GameRecord_On) {
        GameRecord_On = on;

        if (on && GameRecord_IsPlaying) {
            GameRecord_Begin();

        } else {
            GameRecord_Forget();
        }
    }
}

void GameRecord_Init() {
    GameRecord_Forget();

    GameRecord_Name.clear();
    GameRecord_Pending.reset();
    GameRecord_IsBranch = false;
    GameRecord_FinishedPath.clear();
    GameRecord_IsPlaying = false;
    GameRecord_SaveTurn = -1;
    GameRecord_On = Autoplay_IsOn() ? !Autoplay_GetRecordPath().empty()
                                    : ResourceManager_GetSettings()->GetNumericValue("game_record") != 0;
}

void GameRecord_GameStart() {
    GameRecord_IsPlaying = true;

    if (GameRecord_On) {
        GameRecord_Begin();
    }
}

void GameRecord_EndTurn(int32_t turn) {
    if (GameRecord_On && GameRecord_IsPlaying) {
        GameRecord_WriteTurn("t", turn);
    }
}

void GameRecord_GameEnd() {
    /* a game that was only loaded and left again writes nothing */
    if (GameRecord_On && GameRecord_IsPlaying && GameRecord_LastTurn >= 0) {
        GameRecord_WriteTurn("end", GameManager_TurnCounter);
    }

    GameRecord_IsPlaying = false;

    GameRecord_Forget();
}

std::filesystem::path GameRecord_GetFinishedPath() { return GameRecord_FinishedPath; }

void GameRecord_GameOver(bool player_won, const int32_t* places) {
    GameRecord_FinishedPath.clear();

    if (GameRecord_On && GameRecord_IsPlaying) {
        const TurnRecordResult result{player_won, {places, places + PLAYER_TEAM_ALIEN}};

        GameRecord_WriteTurn("end", GameManager_TurnCounter, &result);

        /* off when the file could not be written */
        if (GameRecord_On) {
            GameRecord_FinishedPath = GameRecord_GetPath();
        }
    }

    GameRecord_IsPlaying = false;

    GameRecord_Forget();
}

void GameRecord_Tick() { ++GameRecord_Ticks; }

void GameRecord_TurnStart(bool is_loaded) {
    if (!GameRecord_On || !GameRecord_IsPlaying || Remote_IsNetworkGame ||
        (Autoplay_IsOn() && !Autoplay_HasRecordSaves()) || GameRecord_SaveTurn == GameManager_TurnCounter) {
        return;
    }

    /* the record begins with this turn, a save makes it possible to play from there */
    const bool is_first = GameRecord_FirstLine.starts_with("{\"maxrec\"");

    /* what is given up can have the save of this turn; it can be gone as well when the game is loaded once more */
    const bool is_new_branch = is_loaded && GameRecord_IsBranch;

    if (!is_first && !is_new_branch && GameManager_TurnCounter % GameRecord_SaveInterval != 0) {
        return;
    }

    const std::filesystem::path path = GameRecord_GetPath().replace_extension(".tmp");
    std::error_code error;

    std::filesystem::create_directories(path.parent_path(), error);

    if (SaveLoadMenu_SaveCopy(path, std::format("Turn {}", GameManager_TurnCounter).c_str())) {
        std::ifstream file(path, std::ios::binary);
        const std::string data{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

        if (!data.empty()) {
            GameRecord_Save = Gzip_Pack(data);
            GameRecord_SaveTurn = GameManager_TurnCounter;
        }
    }

    std::filesystem::remove(path, error);
}

/* adds something that happened; the unit that did it begins a new move when it goes on driving */
static void GameRecord_AddAct(char kind, uint32_t unit_id, std::vector<int32_t> values) {
    GameRecord_Acts.push_back({kind, GameRecord_Ticks, std::move(values), {}});
    GameRecord_Moves.erase(unit_id);
}

void GameRecord_AddStep(const UnitInfo* unit, int32_t from_x, int32_t from_y) {
    if (!GameRecord_On || !GameRecord_IsPlaying || !GameRecord_IsRecorded(unit->team) ||
        unit->GetId() == UnitInfo::NO_ID || (unit->flags & (STATIONARY | GROUND_COVER | MISSILE_UNIT | EXPLODING))) {
        return;
    }

    const Point position(unit->grid_x, unit->grid_y);
    const char step = TurnRecord_GetStep(position.x - from_x, position.y - from_y);
    auto move = GameRecord_Moves.find(unit->GetId());

    if (!step || move == GameRecord_Moves.end() || !(move->second.position == Point(from_x, from_y)) ||
        GameRecord_Ticks - move->second.tick > GameRecord_MovePause) {
        const Point start = step ? Point(from_x, from_y) : position;

        GameRecord_Acts.push_back(
            {TURNRECORD_ACT_MOVE, GameRecord_Ticks, {static_cast<int32_t>(unit->GetId()), 0, start.x, start.y}, {}});

        move = GameRecord_Moves.insert_or_assign(unit->GetId(), GameRecordMove{GameRecord_Acts.size() - 1, 0, start})
                   .first;
    }

    TurnRecordAct& act = GameRecord_Acts[move->second.index];

    if (step) {
        act.way += step;
    }

    act.values[1] = GameRecord_Ticks - act.tick;

    move->second.tick = GameRecord_Ticks;
    move->second.position = position;
}

void GameRecord_AddJob(const UnitInfo* unit) {
    if (GameRecord_On && GameRecord_IsPlaying && GameRecord_IsRecorded(unit->team)) {
        GameRecord_AddAct(TURNRECORD_ACT_JOB, unit->GetId(),
                          {static_cast<int32_t>(unit->GetId()), unit->GetConstructedUnitType(), unit->GetBuildRate()});
    }
}

void GameRecord_AddFinished(const UnitInfo* unit) {
    if (GameRecord_On && GameRecord_IsPlaying && GameRecord_IsRecorded(unit->team)) {
        GameRecord_AddAct(TURNRECORD_ACT_FINISHED, unit->GetId(),
                          {static_cast<int32_t>(unit->GetId()), unit->GetUnitType(), unit->team, unit->grid_x,
                           unit->grid_y});
    }
}

void GameRecord_AddHit(const UnitInfo* target, const UnitInfo* attacker, int32_t damage, bool attacker_was_seen) {
    /* a network game does not tell who fired at the player's units, the player may not have seen it */
    if (GameRecord_On && GameRecord_IsPlaying && GameRecord_IsRecorded(attacker->team)) {
        TurnRecord_AddHit(GameRecord_Hits,
                          {attacker->GetId(), attacker->GetUnitType(), attacker->team, target->GetId(),
                           target->GetUnitType(), target->team, damage, target->hits == 0, attacker_was_seen});
        GameRecord_AddAct(TURNRECORD_ACT_HIT, attacker->GetId(),
                          {static_cast<int32_t>(attacker->GetId()), static_cast<int32_t>(target->GetId()), damage,
                           static_cast<int32_t>(target->hits)});
    }
}

void GameRecord_UnitHidden(const UnitInfo* unit, uint16_t team) {
    if (GameRecord_On && GameRecord_IsPlaying && team < PLAYER_TEAM_ALIEN && GameRecord_IsRecorded(team) &&
        GameRecord_IsRecorded(unit->team) && unit->GetId() != UnitInfo::NO_ID && !(unit->flags & GROUND_COVER)) {
        GameRecord_Hidden[{team, unit->GetId()}] = Point(unit->grid_x, unit->grid_y);
    }
}

void GameRecord_CellHidden(uint16_t team, int32_t grid_x, int32_t grid_y) {
    if (GameRecord_On && GameRecord_IsPlaying && team < PLAYER_TEAM_ALIEN && GameRecord_IsRecorded(team)) {
        std::vector<bool>& cells = GameRecord_HiddenCells[team];

        if (cells.empty()) {
            cells.resize(static_cast<size_t>(ResourceManager_MapSize.x) * ResourceManager_MapSize.y);
        }

        cells[static_cast<size_t>(ResourceManager_MapSize.x) * grid_y + grid_x] = true;
    }
}

void GameRecord_AddUpgrade(uint16_t team, int32_t unit_type, UnitValues& before, UnitValues& after) {
    if (GameRecord_On && GameRecord_IsPlaying && GameRecord_IsRecorded(team)) {
        const size_t count = GameRecord_Upgrades.size();

        for (int32_t attribute = 0; attribute < ATTRIB_COUNT; ++attribute) {
            const char index = static_cast<char>(attribute);

            if (before.GetAttribute(index) != after.GetAttribute(index)) {
                GameRecord_Upgrades.push_back({team, unit_type, attribute, after.GetAttribute(index)});
            }
        }

        if (GameRecord_Upgrades.size() > count) {
            GameRecord_AddAct(TURNRECORD_ACT_UPGRADE, UnitInfo::NO_ID, {team, unit_type});
        }
    }
}

std::filesystem::path GameRecord_GetRestartPath() {
    return GameRecord_GetFolder() / "restart.dta";
}

bool GameRecord_FindRecord(const std::string& state, int32_t turn, std::filesystem::path& record,
                           GameRecordCut& cut) {
    const json data = json::parse(state, nullptr, false);

    if (!data.is_object() || !data.contains("on") || !data["on"].is_number_integer() || data["on"] == 0 ||
        !data.contains("name") || !data["name"].is_string()) {
        return false;
    }

    /* only the name of a file, whatever the save says */
    const auto name = std::filesystem::path(data["name"].get<std::string>()).filename();
    const uint64_t size = data.contains("size") && data["size"].is_number_unsigned() ? data["size"].get<uint64_t>() : 0;

    record = GameRecord_GetFolder() / name;

    return name.extension() == GameRecordFolder_Extension && GameRecordFolder_FindCut(record, turn, size, cut);
}

void GameRecord_SetChoice(const std::filesystem::path& save, const std::filesystem::path& record,
                          const GameRecordCut& cut, GameRecordChoice choice) {
    GameRecord_Plan = GameRecordPlan{save, record, cut, choice};
}

void GameRecord_ClearChoice() { GameRecord_Plan.reset(); }

void GameRecord_LoadedFrom(const std::filesystem::path& path) {
    const std::optional<GameRecordPlan> plan = std::exchange(GameRecord_Plan, std::nullopt);
    std::error_code error;

    if (plan && std::filesystem::equivalent(path, plan->save, error)) {
        GameRecord_On = plan->choice != GAME_RECORD_CHOICE_OFF;

        if (GameRecord_On) {
            GameRecord_Name = plan->record.filename().string();
            GameRecord_Pending = plan;
            GameRecord_IsBranch = true;

            /* at once, else the same save asks again each time it is loaded before a turn has ended; a game that is
             * restarted from its record has no save but that record, so nothing is lost until it goes on
             */
            if (plan->choice == GAME_RECORD_CHOICE_OVERWRITE &&
                !std::filesystem::equivalent(path, GameRecord_GetRestartPath(), error)) {
                GameRecord_CarryOutChoice();
            }

        } else {
            GameRecord_Name.clear();
        }

    } else if (std::filesystem::equivalent(path, GameRecord_GetRestartPath(), error)) {
        GameRecord_Name.clear();
    }
}

std::string GameRecord_SaveState() {
    json data;

    data["on"] = GameRecord_On ? 1 : 0;
    /* a record without a turn has no file yet; when it never gets one, a load begins a new record */
    data["name"] = GameRecord_Name;

    /* where the record goes on when this save is loaded, 0 for its beginning */
    uint64_t size = 0;

    if (GameRecord_Pending) {
        size = GameRecord_Pending->cut.size;

    } else if (!GameRecord_Name.empty() && !GameRecord_FirstLine.starts_with("{\"maxrec\"")) {
        std::error_code error;
        const uintmax_t file_size = std::filesystem::file_size(GameRecord_GetPath(), error);

        size = error ? 0 : file_size;
    }

    data["size"] = size;

    return data.dump();
}

bool GameRecord_LoadState(const std::string& text) {
    GameRecord_Init();

    const json data = json::parse(text, nullptr, false);

    if (data.is_discarded() || !data.is_object() || !data.contains("on") || !data["on"].is_number_integer()) {
        return false;
    }

    if (!Autoplay_IsOn()) {
        GameRecord_On = data["on"].get<int32_t>() != 0;

        if (data.contains("name") && data["name"].is_string()) {
            /* only the name of a file, whatever the save says */
            const auto name = std::filesystem::path(data["name"].get<std::string>()).filename();

            GameRecord_Name = name.extension() == ".maxrec" ? name.string() : "";
        }
    }

    return true;
}
