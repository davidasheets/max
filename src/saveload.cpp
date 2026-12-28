/* Copyright (c) 2025 M.A.X. Port Team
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

#include "saveload.hpp"

#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <nlohmann/json.hpp>
#include <stdexcept>

#include "ai.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "aifavorite.hpp"
#include "airules.hpp"
#include "aiopening.hpp"
#include "airesearch.hpp"
#include "autohistory.hpp"
#include "autotransfer.hpp"
#include "autounits.hpp"
#include "behaviordefaults.hpp"
#include "ignoredunits.hpp"
#include "leadalerts.hpp"
#include "lineunits.hpp"
#include "buildingsets.hpp"
#include "constructorblocks.hpp"
#include "constructorseries.hpp"
#include "controlgroups.hpp"
#include "custommaps.hpp"
#include "displaymemory.hpp"
#include "economyreport.hpp"
#include "elimination.hpp"
#include "factoryrally.hpp"
#include "fogmemory.hpp"
#include "fillarrival.hpp"
#include "fileteams.hpp"
#include "game_manager.hpp"
#include "gamerecord.hpp"
#include "hash.hpp"
#include "heatmap.hpp"
#include "maphashrepair.hpp"
#include "maxmaterial.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "missionregistry.hpp"
#include "pathchain.hpp"
#include "randomizer.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "reportmenu.hpp"
#include "researchbalance.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "savequeue.hpp"
#include "sentryfire.hpp"
#include "settings.hpp"
#include "smartfile.hpp"
#include "surveycoordination.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskfollow.hpp"
#include "turnevents.hpp"
#include "turnsummary.hpp"
#include "unitaudit.hpp"
#include "units_manager.hpp"
#include "unitstate.hpp"
#include "waypoints.hpp"
#include "world.hpp"

/// \todo
extern uint16_t SaveLoadMenu_TurnTimer;
extern uint8_t SaveLoadMenu_GameState;

static void SaveLoad_TeamClearUnitList(SmartList<UnitInfo>& units, uint16_t team);
static bool SaveLoad_GetSaveFileInfoV70(SmartFileReader& file, struct SaveFileInfo& save_file_info,
                                        const bool load_options);
static bool SaveLoad_GetSaveFileInfoV71(SmartFileReader& file, struct SaveFileInfo& save_file_info,
                                        const bool load_options);
static MissionCategory SaveLoad_GetFileKind(const std::filesystem::path& filepath,
                                            const MissionCategory mission_category);
static bool SaveLoad_LoadFormatV70(SmartFileReader& file, const MissionCategory file_kind, bool is_remote_game,
                                   bool ini_load_mode);
static bool SaveLoad_LoadFormatV71(SmartFileReader& file, const MissionCategory file_kind, bool is_remote_game,
                                   bool ini_load_mode);
static std::string SaveLoad_TranslateMissionIndexToHashKey(const uint32_t save_file_type, const uint32_t index);
static uint32_t SaveLoad_TranslateHashKeyToWorldIndex(const std::string hash);
static std::string SaveLoad_TranslateWorldIndexToHashKey(const uint32_t index);
static MissionCategory SaveLoad_TranslateSaveFileCategory(const uint32_t save_file_type);
static void SaveLoad_LoadOptions(SmartFileReader& file, bool mode);

void SaveLoad_TeamClearUnitList(SmartList<UnitInfo>& units, uint16_t team) {
    for (auto it = units.Begin(), it_end = units.End(); it != it_end; ++it) {
        if ((*it).team == team) {
            UnitsManager_DestroyUnit(it->Get(), false);
        }
    }
}

std::filesystem::path SaveLoad_GetFilePath(const MissionCategory mission_category, const int32_t save_slot,
                                           std::string* file_name) {
    const auto savename = SaveLoad_GetSaveFileName(mission_category, save_slot);
    const bool use_pref_path =
        (mission_category == MISSION_CATEGORY_CUSTOM || mission_category == MISSION_CATEGORY_HOT_SEAT ||
         mission_category == MISSION_CATEGORY_MULTI);
    const auto& rootpath = use_pref_path ? ResourceManager_FilePathGamePref : ResourceManager_FilePathGameData;

    auto filename = ResourceManager_StringToLowerCase(savename);
    auto filepath = (rootpath / filename).lexically_normal();

    if (file_name) {
        *file_name = filename;
    }

    std::error_code ec;

    if (!std::filesystem::exists(filepath, ec) || ec) {
        filename = ResourceManager_StringToUpperCase(savename);
        filepath = (rootpath / filename).lexically_normal();
    }

    return filepath;
}

void SaveLoad_LoadOptions(SmartFileReader& file, bool mode) {
    {
        int32_t world{0};
        int32_t timer{0};
        int32_t endturn{0};
        int32_t start_gold{0};
        int32_t play_mode{0};
        int32_t victory_type{0};
        int32_t victory_limit{0};
        int32_t opponent{0};
        int32_t raw_resource{0};
        int32_t fuel_resource{0};
        int32_t gold_resource{0};
        int32_t alien_derelicts{0};
        const auto settings = ResourceManager_GetSettings();

        file.Read(world);
        file.Read(timer);
        file.Read(endturn);
        file.Read(start_gold);
        file.Read(play_mode);
        file.Read(victory_type);
        file.Read(victory_limit);
        file.Read(opponent);
        file.Read(raw_resource);
        file.Read(fuel_resource);
        file.Read(gold_resource);
        file.Read(alien_derelicts);

        if (mode) {
            /* custom maps are stored as 0 here, the world key of the save file identifies them */
            CustomMaps_SelectWorld(CustomMaps_IsOriginalWorld(world) ? world : 0);
            settings->SetNumericValue("timer", timer);
            settings->SetNumericValue("endturn", endturn);
            settings->SetNumericValue("start_gold", start_gold);
            settings->SetNumericValue("play_mode", play_mode);
            settings->SetNumericValue("opponent", opponent);
            settings->SetNumericValue("raw_resource", raw_resource);
            settings->SetNumericValue("fuel_resource", fuel_resource);
            settings->SetNumericValue("gold_resource", gold_resource);
            settings->SetNumericValue("alien_derelicts", alien_derelicts);

            ini_setting_victory_type = victory_type;
            ini_setting_victory_limit = victory_limit;
        }
    }
}

bool SaveLoad_GetSaveFileInfoV70(SmartFileReader& file, struct SaveFileInfo& save_file_info, const bool load_options) {
    std::string mission_hash;
    uint32_t save_file_category;
    uint32_t rng_seed;
    uint16_t version;
    uint16_t mission_index;
    char save_name[30];
    char team_names[4][30];
    uint8_t save_game_type;
    uint8_t world_index;
    uint8_t team_type[5];
    uint8_t team_clan[5];

    bool result;

    try {
        file.Read(version);

        if (version != static_cast<uint32_t>(SmartFileFormat::V70)) {
            throw std::runtime_error(std::format("Invalid version: {}", version));
        }

        file.Read(save_game_type);

        save_file_category = SaveLoad_TranslateSaveFileCategory(save_game_type);

        if (save_file_category >= MISSION_CATEGORY_COUNT) {
            throw std::runtime_error(std::format("Invalid save file category: {}", save_file_category));
        }

        file.Read(save_name);
        file.Read(world_index);
        file.Read(mission_index);
        file.Read(team_names);
        file.Read(team_type);
        file.Read(team_clan);
        file.Read(rng_seed);

        if (load_options) {
            uint8_t play_mode;
            uint8_t opponent;
            uint16_t turn_timer_time;
            uint16_t endturn_time;

            file.Read(play_mode);
            file.Read(opponent);
            file.Read(turn_timer_time);
            file.Read(endturn_time);

            SaveLoad_LoadOptions(file, true);
        }

        save_file_info.version = version;
        save_file_info.save_file_category = save_file_category;
        save_file_info.save_name = save_name;
        save_file_info.mission = SaveLoad_TranslateMissionIndexToHashKey(save_game_type, mission_index - 1);
        save_file_info.world = SaveLoad_TranslateWorldIndexToHashKey(world_index);

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
            save_file_info.team_names[team].clear();
            save_file_info.team_type[team] = TEAM_TYPE_NONE;
            save_file_info.team_clan[team] = TEAM_CLAN_RANDOM;
        }

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_LEGACY_COUNT; ++team) {
            save_file_info.team_names[team] = team_names[team];
            save_file_info.team_type[team] = team_type[team];
            save_file_info.team_clan[team] = team_clan[team];
        }

        // Initialize alien team with default values as if a new game would be started
        save_file_info.team_type[PLAYER_TEAM_ALIEN] = TEAM_TYPE_NONE;
        save_file_info.team_clan[PLAYER_TEAM_ALIEN] = TEAM_CLAN_RANDOM;

        save_file_info.random_seed = rng_seed;

        result = true;

    } catch (const std::exception& e) {
        result = false;

        SDL_Log("Save Format V71 error: %s.", e.what());
    };

    return result;
}

/* Enemy halt: one value in the options of the saves from before the merge of 2026-12, one per team in the team records
 * of all others (see SmartFile_HasMergeLayout)
 */
static bool SaveLoad_HasEnemyHaltOption(SmartFileFormat format) { return !SmartFile_HasMergeLayout(format); }

static bool SaveLoad_HasTeamEnemyHalt(SmartFileFormat format) { return SmartFile_HasMergeLayout(format); }

/* Numbers that files of earlier development versions have with another layout: klei1984/max before 2026-11-16 (V71) and
 * this version before 2026-12-02 (V71 and V72, 16 bit unit ids). SaveLoad_ReadTurn tells them apart.
 */
static bool SaveLoad_HasSeveralLayouts(SmartFileFormat format) {
    return format == SmartFileFormat::V71 || format == SmartFileFormat::OLD_V71 || format == SmartFileFormat::OLD_V72;
}

static void SaveLoad_ReadTeamInfo(SmartFileReader& file, CTInfo* team_info, uint32_t* selected_unit_id) {
    const int32_t file_unit_count = FileTeams_GetUnitCount(file.GetFormat());

    file.Read(team_info->team_type);
    file.Read(team_info->finished_turn);
    file.Read(team_info->team_clan);
    file.Read(team_info->research_topics);
    file.Read(team_info->team_points);
    std::fill(std::begin(team_info->unit_counters), std::end(team_info->unit_counters), 0u);
    file.Read(team_info->unit_counters, static_cast<size_t>(file_unit_count) * sizeof(uint32_t));
    file.Read(team_info->screen_locations);
    file.Read(team_info->score_graph, sizeof(team_info->score_graph));
    file.Read(*selected_unit_id);
    file.Read(team_info->zoom_level);
    file.Read(team_info->camera_position.x);
    file.Read(team_info->camera_position.y);
    file.Read(team_info->display_button_range);
    file.Read(team_info->display_button_scan);
    file.Read(team_info->display_button_status);
    file.Read(team_info->display_button_colors);
    file.Read(team_info->display_button_hits);
    file.Read(team_info->display_button_ammo);
    file.Read(team_info->display_button_paths);
    file.Read(team_info->display_button_minimap_2x);
    file.Read(team_info->display_button_minimap_tnt);
    file.Read(team_info->display_button_grid);
    file.Read(team_info->display_button_survey);
    file.Read(team_info->stats_factories_built);
    file.Read(team_info->stats_mines_built);
    file.Read(team_info->stats_buildings_built);
    file.Read(team_info->stats_units_built);
    std::fill(std::begin(team_info->casualties), std::end(team_info->casualties), 0u);
    file.Read(team_info->casualties, static_cast<size_t>(file_unit_count) * sizeof(uint32_t));
    file.Read(team_info->stats_gold_spent_on_upgrades);

    if (SaveLoad_HasTeamEnemyHalt(file.GetFormat())) {
        file.Read(team_info->enemy_halt);
    }
}

/* The turn of a save that is not V70, read from the file without loading it: the header has been read up to the random seed
 * (and the game options when \p options_read). The map data in between is skipped, its size follows from the world.
 * \p team_types are those of the header, the team records repeat them: \p layout_fits is false when they differ, as in
 * the files of another layout (see SaveLoad_HasSeveralLayouts).
 * \return The turn, or -1 when it cannot be found (the map of the save is missing, the file is damaged).
 */
static int32_t SaveLoad_ReadTurn(SmartFileReader& file, const std::string& world, const bool options_read,
                                 const uint32_t (&team_types)[PLAYER_TEAM_MAX], bool& layout_fits) {
    if (!options_read) {
        uint32_t timers[3];
        int32_t options[12];

        file.Read(timers);
        file.Read(options);
    }

    int32_t preferences[7];

    file.Read(preferences, (SaveLoad_HasEnemyHaltOption(file.GetFormat()) ? 7 : 6) * sizeof(int32_t));

    const int32_t world_index = CustomMaps_FindWorldByKey(world);

    if (world_index < 0) {
        return -1;
    }

    /* the original worlds are all 112 x 112 squares */
    Point map_size(112, 112);

    if (CustomMaps_IsCustomWorld(world_index)) {
        const CustomMap* map = CustomMaps_GetMapByWorld(world_index);

        if (map == nullptr || map->size.x <= 0 || map->size.y <= 0) {
            return -1;
        }

        map_size = map->size;
    }

    const size_t cell_count = static_cast<size_t>(map_size.x) * map_size.y;
    const size_t cargo_size = FileTeams_IsLegacy(file.GetFormat()) ? sizeof(uint16_t) : sizeof(uint32_t);
    std::vector<uint8_t> skipped(cell_count * (sizeof(uint8_t) + cargo_size));

    file.Read(skipped.data(), skipped.size());

    for (int32_t file_team = 0; file_team < FileTeams_GetCount(file.GetFormat()); ++file_team) {
        CTInfo team_info;
        uint32_t selected_unit_id;

        SaveLoad_ReadTeamInfo(file, &team_info, &selected_unit_id);

        if (team_info.team_type != team_types[FileTeams_FromFile(static_cast<uint16_t>(file_team), file.GetFormat())]) {
            layout_fits = false;
        }

        /* the records of this version before 2026-12-02 have the same size, but the counters are 2 bytes further on: 1,
         * the start value, reads as 65536
         */
        if (std::any_of(std::begin(team_info.unit_counters), std::end(team_info.unit_counters),
                        [](const uint32_t counter) { return counter > UINT16_MAX; })) {
            layout_fits = false;
        }
    }

    uint32_t unit_id_counter;
    uint32_t active_turn_team;
    uint32_t player_team;
    uint32_t turn_counter;

    file.Read(unit_id_counter);
    file.Read(active_turn_team);
    file.Read(player_team);
    file.Read(turn_counter);

    return file.HasFailed() || turn_counter > 100000 ? -1 : static_cast<int32_t>(turn_counter);
}

bool SaveLoad_GetSaveFileInfoV71(SmartFileReader& file, struct SaveFileInfo& save_file_info, const bool load_options) {
    bool result;

    uint32_t save_file_category;
    std::vector<uint8_t> binary_script;
    std::string save_name;
    std::string world;
    std::string team_names[PLAYER_TEAM_MAX];
    uint32_t team_type[PLAYER_TEAM_MAX];
    uint32_t team_clan[PLAYER_TEAM_MAX];
    uint32_t random_seed;

    try {
        file.ReadHeader();

        file.Read(save_file_category);

        if (save_file_category >= MISSION_CATEGORY_COUNT) {
            throw std::runtime_error(std::format("Invalid save file category: {}", save_file_category));
        }

        file.Read(binary_script);
        file.Read(save_name);
        file.Read(world);

        uint32_t difficulty_levels[PLAYER_TEAM_MAX];

        FileTeams_ReadArray(file, team_names);
        FileTeams_ReadArray(file, team_type);
        FileTeams_ReadArray(file, team_clan);
        FileTeams_ReadArray(file, difficulty_levels);

        file.Read(random_seed);

        if (load_options) {
            uint32_t turn_timer_time;
            uint32_t endturn_time;
            uint32_t game_play_mode;

            file.Read(turn_timer_time);
            file.Read(endturn_time);
            file.Read(game_play_mode);

            SaveLoad_LoadOptions(file, true);
        }

        /* the header decides whether the file looks damaged, the turn further in is a bonus */
        save_file_info.damaged = file.HasFailed();

        bool layout_fits{true};

        save_file_info.turn =
            save_file_info.damaged ? -1 : SaveLoad_ReadTurn(file, world, load_options, team_type, layout_fits);

        if (!layout_fits && SaveLoad_HasSeveralLayouts(file.GetFormat())) {
            throw std::runtime_error("the layout of an earlier development version");
        }

        save_file_info.version = static_cast<uint32_t>(file.GetFormat());
        save_file_info.script = binary_script;
        save_file_info.save_file_category = save_file_category;
        save_file_info.save_name = save_name;
        save_file_info.world = world;

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
            save_file_info.team_names[team] = team_names[team];
            save_file_info.team_type[team] = team_type[team];
            save_file_info.team_clan[team] = team_clan[team];
        }

        save_file_info.random_seed = random_seed;

        result = true;

    } catch (const std::exception& e) {
        result = false;

        SDL_Log("Save Format V71 error: %s.", e.what());
    };

    return result;
}

bool SaveLoad_GetSaveFileInfo(const MissionCategory mission_category, const int32_t save_slot,
                              struct SaveFileInfo& save_file_info, const bool load_options) {
    auto filepath = SaveLoad_GetFilePath(mission_category, save_slot);

    return SaveLoad_GetSaveFileInfo(filepath, save_file_info, load_options);
}

bool SaveLoad_GetSaveFileInfo(const std::filesystem::path& filepath, struct SaveFileInfo& save_file_info,
                              const bool load_options) {
    SmartFileReader file;
    bool result;

    if (file.Open(filepath.string())) {
        switch (file.GetFormat()) {
            case SmartFileFormat::V70: {
                result = SaveLoad_GetSaveFileInfoV70(file, save_file_info, load_options);
            } break;

            case SmartFileFormat::V71:
            case SmartFileFormat::OLD_V71:
            case SmartFileFormat::OLD_V72:
            case SmartFileFormat::OLD_V73:
            case SmartFileFormat::OLD_V74:
            case SmartFileFormat::OWN:
            case SmartFileFormat::OWN_LARGE: {
                result = SaveLoad_GetSaveFileInfoV71(file, save_file_info, load_options);

                /* the slot stays visible with a mark, loading it shows why it is refused */
                if (result && (file.GetChecksum() == SmartFileChecksum::BAD || save_file_info.damaged)) {
                    save_file_info.save_name = std::string(_(d898)) + save_file_info.save_name;
                    save_file_info.damaged = true;
                }
            } break;

            default: {
                result = false;
            } break;
        }

        file.Close();

        /* the save menu shows the file, its slot is not free */
        save_file_info.unsupported = !result;

        save_file_info.file_name = filepath.filename().string();
        save_file_info.file_path = filepath;

    } else {
        result = false;
    }

    return result;
}

/* Set when the last load was refused because the file is cut or damaged, see SaveLoad_Load(). */
static bool SaveLoad_LastLoadDamaged{false};

bool SaveLoad_IsFileDamaged(const std::filesystem::path& filepath) {
    SmartFileReader file;

    return file.Open(filepath.string()) && file.GetChecksum() == SmartFileChecksum::BAD;
}

std::string SaveLoad_GetGameRecordState(const std::filesystem::path& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    const std::string data{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    std::string mark(2 * sizeof(uint32_t), '\0');

    std::memcpy(mark.data(), &SmartFile_ExtensionsMagic, sizeof(uint32_t));
    std::memcpy(mark.data() + sizeof(uint32_t), &SmartFile_ExtensionsVersion, sizeof(uint32_t));

    /* the block is the last one of the file, before the checksum */
    const size_t place = data.rfind(mark);
    uint32_t length{0};

    if (place == std::string::npos || data.size() - place < mark.size() + sizeof(length)) {
        return "";
    }

    const size_t begin = place + mark.size() + sizeof(length);

    std::memcpy(&length, data.data() + begin - sizeof(length), sizeof(length));

    if (length > data.size() - begin) {
        return "";
    }

    const auto extensions = nlohmann::json::parse(data.data() + begin, data.data() + begin + length, nullptr, false);

    return extensions.is_object() && extensions.contains("game_record") ? extensions["game_record"].dump() : "";
}

bool SaveLoad_WasLastLoadDamaged() { return SaveLoad_LastLoadDamaged; }

/* Makes the mission a save was written in the current one, set to load that save. A save whose mission is not
 * available leaves the current mission as it is.
 */
bool SaveLoad_LoadFileMission(const SaveFileInfo& save_file_info) {
    const auto mission_manager = ResourceManager_GetMissionManager();
    bool result{false};

    if (save_file_info.version == static_cast<uint32_t>(SmartFileFormat::V70)) {
        const auto mission_category = static_cast<MissionCategory>(save_file_info.save_file_category);
        std::string hash;

        if (mission_category == MISSION_CATEGORY_CUSTOM) {
            hash = "MISSION_CATEGORY_CUSTOM";

        } else if (mission_category == MISSION_CATEGORY_HOT_SEAT) {
            hash = "MISSION_CATEGORY_HOT_SEAT";

        } else if (mission_category == MISSION_CATEGORY_MULTI) {
            hash = "MISSION_CATEGORY_MULTI";

        } else {
            hash = save_file_info.mission;
        }

        if (mission_manager->FindMission(mission_category, hash) &&
            mission_manager->LoadMission(mission_category, hash)) {
            result = mission_manager->GetMission()->SetMission(save_file_info.file_path);
        }

    } else if (SaveLoad_IsSaveFileFormatSupported(save_file_info.version)) {
        /// \todo language
        auto mission = std::make_shared<Mission>();

        if (mission->LoadBinaryBuffer(save_file_info.script) && mission->SetMission(save_file_info.file_path)) {
            result = mission_manager->LoadMission(mission);
        }
    }

    return result;
}

bool SaveLoad_LoadSlotMission(const MissionCategory save_file_category, const int32_t save_slot) {
    SaveFileInfo save_file_info;

    return SaveLoad_GetSaveFileInfo(save_file_category, save_slot, save_file_info) &&
           SaveLoad_LoadFileMission(save_file_info);
}

[[nodiscard]] bool SaveLoad_IsSaveFileFormatSupported(const uint32_t format_version) {
    return format_version != static_cast<uint32_t>(SmartFileFormat::UNSPECIFIED) &&
           format_version != static_cast<uint32_t>(SmartFileFormat::UNSUPPORTED);
}

/* Games that klei1984/max could play have its layout, those with the teams 5 to 8 or Small Mining Stations the large one
 * (see SmartFile_OwnNumber).
 */
static SmartFileFormat SaveLoad_GetSaveFormat() {
    if (ResourceManager_GetSettings()->GetNumericValue("small_mining_station")) {
        return SmartFileFormat::OWN_LARGE;
    }

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        const CTInfo& team_info = UnitsManager_TeamInfo[team];

        if (team >= PLAYER_TEAM_LEGACY_COUNT && team != PLAYER_TEAM_ALIEN && team_info.team_type != TEAM_TYPE_NONE) {
            return SmartFileFormat::OWN_LARGE;
        }

        /* the rule can be off by now */
        if (team_info.unit_counters[SMLMINE] > 1 || team_info.casualties[SMLMINE] > 0) {
            return SmartFileFormat::OWN_LARGE;
        }
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetUnitType() == SMLMINE) {
            return SmartFileFormat::OWN_LARGE;
        }
    }

    return SmartFileFormat::OWN;
}

/* An optional block at the end of save files for data the original file format has no room for: a magic number, a
 * version and a JSON text. Files without it come from older versions of the game.
 */
static constexpr uint32_t SaveLoad_ExtensionsMagic{SmartFile_ExtensionsMagic};
static constexpr uint32_t SaveLoad_ExtensionsVersion{SmartFile_ExtensionsVersion};

/* A cut or damaged save is refused at the next stage boundary, before the game uses what was read so far. */
static bool SaveLoad_IsDamaged(SmartFileReader& file, const char* const stage) {
    if (file.HasFailed()) {
        SDL_Log("SaveLoad: the save file is cut or damaged (%s), it is not loaded.", stage);

        SaveLoad_LastLoadDamaged = true;

        return true;
    }

    return false;
}

/* Saves of this version keep the states of units in the middle of an action and the game continues them after a load:
 * a step between two squares (with its in-transit square), a path being started, a clearing in progress. Only a path
 * request on its way is not saved, such a unit stops and waits for a new order. Older saves get the reset of the
 * original game: every move in progress stops on the unit's square.
 */
static void SaveLoad_LoadUnitStates(const bool states_kept) {
    int32_t reset_count{0};

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits,
                                      &UnitsManager_StationaryUnits, &UnitsManager_GroundCoverUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const auto description = states_kept ? UnitState_Describe(*it) : std::string();

            if ((*it).ResetLoadedStates(states_kept)) {
                if (states_kept) {
                    SDL_Log("SaveLoad: %s waited for a path, it waits for a new order.", description.c_str());
                }

                ++reset_count;
            }

            if (ConstructorBlocks_IsWaitingInBlock(it->Get())) {
                (*it).UpdateUnitDrawZones();
            }

            if ((*it).ReturnToMap()) {
                SDL_Log("SaveLoad: %s was outside the map or on its way there, it is back on the map.",
                        UnitState_Describe(*it).c_str());
            }
        }
    }

    if (reset_count && !states_kept) {
        SDL_Log("SaveLoad: save of an older version, %i units stopped in the middle of an action.", reset_count);
    }
}

/* The display buttons and the zoom of a load (item 132): the ones of the save. A save that has none (an older save, or
 * one that is damaged) keeps the buttons the original save format stores per team. The panel takes them after the
 * load, when the switch remember_display_buttons is on.
 */
static void SaveLoad_LoadDisplayButtons(const nlohmann::json* state) {
    if (state) {
        if (const auto parsed = DisplayMemory_ParseState(state->dump())) {
            DisplayMemory_SetPending(*parsed);

            return;
        }
    }

    DisplayMemory_ClearPending();
}

/* \return true if the save keeps the states of units in the middle of an action, see SaveLoad_LoadUnitStates() */
static bool SaveLoad_LoadExtensions(SmartFileReader& file, bool keep_rules = false) {
    uint32_t magic{0};
    uint32_t version{0};
    std::string text;

    TurnEvents_BeginLoad();

    /* saves of older versions end where the block would start; a block that starts but is cut is damage, the reader
     * remembers the failed read and the load is refused
     */
    if (file.GetRemaining() == 0 || !file.Read(magic) || magic != SaveLoad_ExtensionsMagic || !file.Read(version) ||
        !file.Read(text)) {
        /* saved before the AI settings existed, the computer players keep the original rules */
        AiEconomy_InitDefaults();
        AiResearch_InitDefaults();
        AiDifficulty_InitDefaults();

        /* a network game that starts from a scenario keeps the rules the host chose (Ai_Init() read them) */
        if (!keep_rules) {
            Elimination_InitDefaults();
            RepairUpgrade_InitDefaults();
        }

        AiFavorite_InitOff();
        AiRules_InitDefaults();
        EconomyReport_ClearHistory();
        SurveyCoordination_Clear();
        AutoBulldozer_Clear();
        AutoRepair_Clear();
        AutoSupply_Clear();
        AutoScout_Clear();
        AutoUnits_AreaClear();
        AutoHistory_Clear();
        AiOpening_Clear();
        Follow_Clear();
        TurnSummary_Clear();
        LeadAlerts_Clear();
        MaxMaterial_Clear();
        ResearchMenu_ClearRespreadPending();
        ControlGroups_Clear();
        FactoryRally_Clear();
        FogMemory_Clear();
        SentryFire_Clear();
        IgnoredUnits_Clear();
        AutoTransfer_Clear();
        FillOnArrival_Clear();
        ConstructorSeries_Clear();
        PathChain_Clear();
        LineUnits_Clear();
        AutoRoadBridge_Clear();
        BuildingSets_ClearActive();
        Waypoints_ClearAll();
        ResearchBalance_Clear();
        ReportMenu_ClearState();
        SaveLoad_LoadDisplayButtons(nullptr);

        return false;
    }

    bool states_kept{false};

    try {
        const auto extensions = nlohmann::json::parse(text);

        states_kept = extensions.contains("unit_states") && extensions["unit_states"].is_number_integer() &&
                      extensions["unit_states"].get<int32_t>() >= 1;

        if (extensions.contains("ai_economy")) {
            (void)AiEconomy_LoadState(extensions["ai_economy"].dump());

        } else {
            AiEconomy_InitDefaults();
        }

        /* a save without the block gives every team the level of the game and the cheating level of the settings */
        if (extensions.contains("ai_difficulty")) {
            (void)AiDifficulty_LoadState(extensions["ai_difficulty"].dump());

        } else {
            AiDifficulty_InitDefaults();
        }

        if (extensions.contains("ai_research")) {
            (void)AiResearch_LoadState(extensions["ai_research"].dump());

        } else {
            AiResearch_InitDefaults();
        }

        if (extensions.contains("in_transit")) {
            MapHashRepair_LoadInTransit(extensions["in_transit"].dump());
        }

        if (extensions.contains("repair_upgrades")) {
            (void)RepairUpgrade_LoadState(extensions["repair_upgrades"].dump());

        } else {
            RepairUpgrade_InitDefaults();
        }

        if (extensions.contains("ai_favorite")) {
            (void)AiFavorite_LoadState(extensions["ai_favorite"].dump());

        } else {
            AiFavorite_InitOff();
        }

        if (extensions.contains("ai_rules")) {
            (void)AiRules_LoadState(extensions["ai_rules"].dump());

        } else {
            AiRules_InitDefaults();
        }

        if (extensions.contains("elimination")) {
            (void)Elimination_LoadState(extensions["elimination"].dump());

        } else {
            Elimination_InitDefaults();
        }

        if (extensions.contains("economy_history")) {
            (void)EconomyReport_LoadState(extensions["economy_history"].dump());

        } else {
            EconomyReport_ClearHistory();
        }

        if (extensions.contains("survey_claims")) {
            (void)SurveyCoordination_LoadState(extensions["survey_claims"].dump());

        } else {
            SurveyCoordination_Clear();
        }

        if (extensions.contains("auto_bulldozers")) {
            (void)AutoBulldozer_LoadState(extensions["auto_bulldozers"].dump());

        } else {
            AutoBulldozer_Clear();
        }

        if (extensions.contains("auto_repair")) {
            (void)AutoRepair_LoadState(extensions["auto_repair"].dump());

        } else {
            AutoRepair_Clear();
        }

        if (extensions.contains("auto_supply")) {
            (void)AutoSupply_LoadState(extensions["auto_supply"].dump());

        } else {
            AutoSupply_Clear();
        }

        if (extensions.contains("auto_scouts")) {
            (void)AutoScout_LoadState(extensions["auto_scouts"].dump());

        } else {
            AutoScout_Clear();
        }

        if (extensions.contains("auto_areas")) {
            (void)AutoUnits_AreaLoadState(extensions["auto_areas"].dump());

        } else {
            AutoUnits_AreaClear();
        }

        if (extensions.contains("attack_history")) {
            (void)AutoHistory_LoadState(extensions["attack_history"].dump());

        } else {
            AutoHistory_Clear();
        }

        if (extensions.contains("ai_opening")) {
            (void)AiOpening_LoadState(extensions["ai_opening"].dump());

        } else {
            AiOpening_Clear();
        }

        if (extensions.contains("follow")) {
            (void)Follow_LoadState(extensions["follow"].dump());

        } else {
            Follow_Clear();
        }

        if (extensions.contains("turn_summaries")) {
            TurnSummary_LoadState(extensions["turn_summaries"].dump());

        } else {
            TurnSummary_Clear();
            LeadAlerts_Clear();
        }

        if (extensions.contains("max_material")) {
            MaxMaterial_LoadState(extensions["max_material"].dump());

        } else {
            MaxMaterial_Clear();
        }

        if (extensions.contains("control_groups")) {
            ControlGroups_LoadState(extensions["control_groups"].dump());

        } else {
            ControlGroups_Clear();
        }

        if (extensions.contains("factory_rally")) {
            FactoryRally_LoadState(extensions["factory_rally"].dump());

        } else {
            FactoryRally_Clear();
        }

        if (extensions.contains("fog_memory")) {
            FogMemory_LoadState(extensions["fog_memory"].dump());

        } else {
            FogMemory_Clear();
        }

        if (extensions.contains("turn_events")) {
            TurnEvents_LoadState(extensions["turn_events"].dump());
        }

        if (extensions.contains("auto_transfer")) {
            (void)AutoTransfer_LoadState(extensions["auto_transfer"].dump());

        } else {
            AutoTransfer_Clear();
        }

        if (extensions.contains("fill_on_arrival")) {
            FillOnArrival_LoadState(extensions["fill_on_arrival"].dump());

        } else {
            FillOnArrival_Clear();
        }

        if (extensions.contains("path_chains")) {
            (void)PathChain_LoadState(extensions["path_chains"].dump());
        }

        if (extensions.contains("constructor_series")) {
            (void)ConstructorSeries_LoadState(extensions["constructor_series"].dump());

        } else {
            ConstructorSeries_Clear();
            AutoRoadBridge_Clear();
            BuildingSets_ClearActive();
            Waypoints_ClearAll();
        }

        if (extensions.contains("auto_road_bridge")) {
            (void)AutoRoadBridge_LoadState(extensions["auto_road_bridge"].dump());

        } else {
            AutoRoadBridge_Clear();
        }

        if (extensions.contains("building_sets_active")) {
            (void)BuildingSets_LoadState(extensions["building_sets_active"].dump());

        } else {
            BuildingSets_ClearActive();
        }

        if (extensions.contains("waypoints")) {
            (void)Waypoints_LoadState(extensions["waypoints"].dump());

        } else {
            Waypoints_ClearAll();
        }

        if (extensions.contains("research_balance")) {
            ResearchBalance_LoadState(extensions["research_balance"].dump());

        } else {
            ResearchBalance_Clear();
        }

        /* the turns of the messages (item 206); older saves show none */
        if (extensions.contains("message_turns")) {
            MessageManager_LoadTurns(extensions["message_turns"].dump());
        }

        if (extensions.contains("report_menu")) {
            ReportMenu_LoadState(extensions["report_menu"].dump());

        } else {
            ReportMenu_ClearState();
        }

        if (extensions.contains("sentry_buildings")) {
            (void)SentryFire_LoadState(extensions["sentry_buildings"].dump());

        } else {
            SentryFire_Clear();
        }

        /* item 229: the default modes of new units; older saves start from the last defaults chosen */
        /* item 262: the units marked as ignored */
        if (extensions.contains("ignored_units")) {
            IgnoredUnits_LoadState(extensions["ignored_units"].dump());

        } else {
            IgnoredUnits_Clear();
        }

        if (extensions.contains("behavior_defaults")) {
            BehaviorDefaults_LoadState(extensions["behavior_defaults"].dump());

        } else {
            BehaviorDefaults_Init();
        }

        /* item 318; a game saved before the record existed takes the setting, Ai_Init() did that */
        if (extensions.contains("game_record")) {
            (void)GameRecord_LoadState(extensions["game_record"].dump());

        } else {
            GameRecord_Init();
        }

        SaveLoad_LoadDisplayButtons(extensions.contains("display_buttons") ? &extensions["display_buttons"] : nullptr);

    } catch (const std::exception& e) {
        SDL_Log("Save file extensions are damaged (%s).", e.what());

        TurnEvents_Clear();

        AiEconomy_InitDefaults();
        AiResearch_InitDefaults();
        AiDifficulty_InitDefaults();
        Elimination_InitOff();
        RepairUpgrade_InitOff();
        AiFavorite_InitOff();
        AiRules_InitDefaults();
        EconomyReport_ClearHistory();
        SurveyCoordination_Clear();
        AutoBulldozer_Clear();
        AutoRepair_Clear();
        AutoSupply_Clear();
        AutoScout_Clear();
        AutoUnits_AreaClear();
        AutoHistory_Clear();
        AiOpening_Clear();
        Follow_Clear();
        TurnSummary_Clear();
        LeadAlerts_Clear();
        MaxMaterial_Clear();
        ResearchMenu_ClearRespreadPending();
        ControlGroups_Clear();
        FactoryRally_Clear();
        FogMemory_Clear();
        SentryFire_Clear();
        IgnoredUnits_Clear();
        AutoTransfer_Clear();
        FillOnArrival_Clear();
        ConstructorSeries_Clear();
        PathChain_Clear();
        LineUnits_Clear();
        AutoRoadBridge_Clear();
        BuildingSets_ClearActive();
        Waypoints_ClearAll();
        ResearchBalance_Clear();
        ReportMenu_ClearState();
        SaveLoad_LoadDisplayButtons(nullptr);
    }

    return states_kept;
}

bool SaveLoad_Save(const std::filesystem::path& filepath, const char* const save_name, const uint32_t rng_seed) {
    const auto menu_team_names = menu_get_team_names();
    bool result{false};
    const auto mission = ResourceManager_GetMissionManager().get()->GetMission();
    const auto mission_category = mission->GetCategory();
    SmartFileWriter file;
    const uint32_t map_cell_count{static_cast<uint32_t>(ResourceManager_MapSize.x * ResourceManager_MapSize.y)};

    if (file.Open(filepath.string())) {
        bool error{false};

        // save file format version
        {
            file.SetFormat(SaveLoad_GetSaveFormat());
            error |= !file.WriteHeader();
        }

        const SmartFileFormat format = file.GetFormat();
        const int32_t file_team_count = FileTeams_GetCount(format);

        // save file category
        {
            uint32_t save_file_category = mission_category;

            error |= !file.Write(save_file_category);
        }

        // mission
        {
            auto script = mission->GetBinaryScript();

            error |= !file.Write(*script);
        }

        // save file title
        {
            std::string local_save_name = save_name;

            error |= !file.Write(local_save_name);
        }

        // world hash
        {
            uint32_t world_index = ResourceManager_GetSettings()->GetNumericValue("world");
            std::string world = SaveLoad_TranslateWorldIndexToHashKey(world_index);

            error |= !file.Write(world);
        }

        // team names
        {
            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                std::string team_name;

                if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                    team_name = ResourceManager_GetSettings()->GetStringValue(menu_team_name_setting[team]);

                    if (team_name.empty()) {
                        team_name = menu_team_names[team];
                    }
                }

                error |= !file.Write(team_name);
            }
        }

        // team types
        {
            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                uint32_t team_type;

                if ((mission_category == MISSION_CATEGORY_TRAINING || mission_category == MISSION_CATEGORY_SCENARIO ||
                     mission_category == MISSION_CATEGORY_CAMPAIGN) &&
                    team != PLAYER_TEAM_RED && UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER) {
                    SDL_assert(0);  /// \todo Fix broken missions
                    UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_COMPUTER;
                }

                if (mission_category == MISSION_CATEGORY_DEMO &&
                    UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                    SDL_assert(0);  /// \todo Fix broken missions
                    UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_COMPUTER;
                }

                team_type = UnitsManager_TeamInfo[team].team_type;

                error |= !file.Write(team_type);
            }
        }

        // team clans
        {
            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                uint32_t team_clan = UnitsManager_TeamInfo[team].team_clan;

                error |= !file.Write(team_clan);
            }
        }

        // team difficulty levels
        {
            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                /* the level of the team: older versions of the game read the one of the game from every entry */
                int32_t difficulty_level = AiDifficulty_GetLevel(team);

                switch (difficulty_level) {
                    case OPPONENT_TYPE_CLUELESS:
                    case OPPONENT_TYPE_APPRENTICE:
                    case OPPONENT_TYPE_AVERAGE:
                    case OPPONENT_TYPE_EXPERT:
                    case OPPONENT_TYPE_MASTER:
                    case OPPONENT_TYPE_GOD: {
                    } break;

                    default: {
                        difficulty_level = OPPONENT_TYPE_EXPERT;
                    } break;
                }

                error |= !file.Write(difficulty_level);
            }
        }

        // random generator seed
        {
            uint32_t random_seed = rng_seed;

            error |= !file.Write(random_seed);
        }

        // turn timer time setting
        {
            int32_t turn_timer_time = ResourceManager_GetSettings()->GetNumericValue("timer");

            error |= !file.Write(turn_timer_time);
        }

        // end-turn time setting
        {
            int32_t endturn_time = ResourceManager_GetSettings()->GetNumericValue("endturn");

            error |= !file.Write(endturn_time);
        }

        // game play mode setting
        {
            int32_t game_play_mode = ResourceManager_GetSettings()->GetNumericValue("play_mode");

            switch (game_play_mode) {
                case PLAY_MODE_TURN_BASED:
                case PLAY_MODE_SIMULTANEOUS_MOVES: {
                } break;

                default: {
                    game_play_mode = PLAY_MODE_TURN_BASED;
                } break;
            }

            error |= !file.Write(game_play_mode);
        }

        // settings
        {
            const auto settings = ResourceManager_GetSettings();

            /* older versions of the game only know the original planets, they find custom maps by the world key */
            int32_t world = settings->GetNumericValue("world");
            int32_t timer = settings->GetNumericValue("timer");

            if (!CustomMaps_IsOriginalWorld(world)) {
                world = 0;
            }

            int32_t endturn = settings->GetNumericValue("endturn");
            int32_t start_gold = settings->GetNumericValue("start_gold");
            int32_t play_mode = settings->GetNumericValue("play_mode");
            int32_t victory_type = ini_setting_victory_type;
            int32_t victory_limit = ini_setting_victory_limit;
            int32_t opponent = settings->GetNumericValue("opponent");
            int32_t raw_resource = settings->GetNumericValue("raw_resource");
            int32_t fuel_resource = settings->GetNumericValue("fuel_resource");
            int32_t gold_resource = settings->GetNumericValue("gold_resource");
            int32_t alien_derelicts = settings->GetNumericValue("alien_derelicts");
            int32_t effects = settings->GetNumericValue("effects");
            int32_t click_scroll = settings->GetNumericValue("click_scroll");
            int32_t quick_scroll = settings->GetNumericValue("quick_scroll");
            int32_t fast_movement = settings->GetNumericValue("fast_movement");
            int32_t follow_unit = settings->GetNumericValue("follow_unit");
            int32_t auto_select = settings->GetNumericValue("auto_select");

            file.Write(world);
            file.Write(timer);
            file.Write(endturn);
            file.Write(start_gold);
            file.Write(play_mode);
            file.Write(victory_type);
            file.Write(victory_limit);
            file.Write(opponent);
            file.Write(raw_resource);
            file.Write(fuel_resource);
            file.Write(gold_resource);
            file.Write(alien_derelicts);
            file.Write(effects);
            file.Write(click_scroll);
            file.Write(quick_scroll);
            file.Write(fast_movement);
            file.Write(follow_unit);
            file.Write(auto_select);
        }

        // surface map (pass table)
        {
            auto world = ResourceManager_GetActiveWorld();

            SDL_assert(world && world->GetSurfaceMap() != nullptr);

            error |= !file.Write(world->GetSurfaceMap(), map_cell_count * sizeof(uint8_t));
        }

        // cargo map (survey map)
        {
            SDL_assert(ResourceManager_CargoMap != nullptr);

            if (FileTeams_IsLegacy(format)) {
                /* the survey bits of the teams 5 to 8 are not in use in games saved in this format */
                std::vector<uint16_t> cargo_map(map_cell_count);

                for (uint32_t i = 0; i < map_cell_count; ++i) {
                    cargo_map[i] = static_cast<uint16_t>(ResourceManager_CargoMap[i]);
                }

                error |= !file.Write(cargo_map.data(), map_cell_count * sizeof(uint16_t));

            } else {
                error |= !file.Write(ResourceManager_CargoMap, map_cell_count * sizeof(uint32_t));
            }
        }

        // team info
        {
            const int32_t file_unit_count = FileTeams_GetUnitCount(format);

            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                const CTInfo* const team_info = &UnitsManager_TeamInfo[team];
                uint32_t unit_id;

                file.Write(team_info->team_type);
                file.Write(team_info->finished_turn);
                file.Write(team_info->team_clan);
                file.Write(team_info->research_topics);
                file.Write(team_info->team_points);
                file.Write(team_info->unit_counters, static_cast<size_t>(file_unit_count) * sizeof(uint32_t));
                file.Write(team_info->screen_locations);
                file.Write(team_info->score_graph, sizeof(team_info->score_graph));

                if (team_info->selected_unit != nullptr) {
                    unit_id = team_info->selected_unit->GetId();
                } else {
                    unit_id = UnitInfo::NO_ID;
                }

                file.Write(unit_id);
                file.Write(team_info->zoom_level);
                file.Write(team_info->camera_position.x);
                file.Write(team_info->camera_position.y);
                file.Write(team_info->display_button_range);
                file.Write(team_info->display_button_scan);
                file.Write(team_info->display_button_status);
                file.Write(team_info->display_button_colors);
                file.Write(team_info->display_button_hits);
                file.Write(team_info->display_button_ammo);
                file.Write(team_info->display_button_paths);
                file.Write(team_info->display_button_minimap_2x);
                file.Write(team_info->display_button_minimap_tnt);
                file.Write(team_info->display_button_grid);
                file.Write(team_info->display_button_survey);
                file.Write(team_info->stats_factories_built);
                file.Write(team_info->stats_mines_built);
                file.Write(team_info->stats_buildings_built);
                file.Write(team_info->stats_units_built);
                file.Write(team_info->casualties, static_cast<size_t>(file_unit_count) * sizeof(uint32_t));
                file.Write(team_info->stats_gold_spent_on_upgrades);
                file.Write(team_info->enemy_halt);
            }
        }

        // unit id counter
        {
            uint32_t unit_id_counter = UnitsManager_UnitIdCounter;

            error |= !file.Write(unit_id_counter);
        }

        // active team index
        {
            uint32_t active_turn_team = GameManager_ActiveTurnTeam;

            SDL_assert(active_turn_team < PLAYER_TEAM_MAX);

            error |= !file.Write(active_turn_team);
        }

        // player team
        {
            uint32_t player_team = GameManager_PlayerTeam;

            SDL_assert(player_team < PLAYER_TEAM_MAX);

            error |= !file.Write(player_team);
        }

        // turn counter value
        {
            uint32_t turn_counter = GameManager_TurnCounter;

            error |= !file.Write(turn_counter);
        }

        // turn timer value
        {
            uint32_t turn_timer = GameManager_TurnTimerValue;

            error |= !file.Write(turn_timer);
        }

        // game state machine state
        {
            uint32_t game_state = GameManager_GameState;

            error |= !file.Write(game_state);
        }

        // cheater flag and team (sticky - once set, cannot be unset)
        {
            uint32_t is_cheater = GameManager_IsCheater ? 1 : 0;
            uint32_t cheater_team = GameManager_CheaterTeam;

            error |= !file.Write(is_cheater);
            error |= !file.Write(cheater_team);
        }

        // team units
        {
            for (int32_t team = PLAYER_TEAM_RED; team < file_team_count - 1; ++team) {
                ResourceManager_TeamUnits[team].FileSave(file);
            }
        }

        // units
        {
            SmartList_UnitInfo_FileSave(UnitsManager_GroundCoverUnits, file);
            SmartList_UnitInfo_FileSave(UnitsManager_MobileLandSeaUnits, file);
            SmartList_UnitInfo_FileSave(UnitsManager_StationaryUnits, file);
            SmartList_UnitInfo_FileSave(UnitsManager_MobileAirUnits, file);
            SmartList_UnitInfo_FileSave(UnitsManager_ParticleUnits, file);
        }

        // unit hash-map
        { Hash_UnitHash.FileSave(file); }

        // map hash-map
        { Hash_MapHash.FileSave(file); }

        // heat maps
        {
            for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
                const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);

                if (UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_NONE) {
                    SDL_assert(UnitsManager_TeamInfo[team].heat_map != nullptr);

                    UnitsManager_TeamInfo[team].heat_map->Save(file);
                }
            }
        }

        // message logs
        { MessageManager_SaveMessageLogs(file); }

        // computer ai
        { Ai_FileSave(file); }

        // M.A.X. Port extensions, older versions of the game stop reading before them
        {
            nlohmann::json extensions;

            extensions["ai_economy"] = nlohmann::json::parse(AiEconomy_SaveState());
            extensions["ai_research"] = nlohmann::json::parse(AiResearch_SaveState());
            extensions["ai_difficulty"] = nlohmann::json::parse(AiDifficulty_SaveState());
            extensions["ai_opening"] = nlohmann::json::parse(AiOpening_SaveState());
            extensions["elimination"] = nlohmann::json::parse(Elimination_SaveState());
            extensions["repair_upgrades"] = nlohmann::json::parse(RepairUpgrade_SaveState());
            extensions["ai_favorite"] = nlohmann::json::parse(AiFavorite_SaveState());
            extensions["ai_rules"] = nlohmann::json::parse(AiRules_SaveState());
            extensions["in_transit"] = nlohmann::json::parse(MapHashRepair_SaveInTransit());
            extensions["economy_history"] = nlohmann::json::parse(EconomyReport_SaveState());
            extensions["survey_claims"] = nlohmann::json::parse(SurveyCoordination_SaveState());
            extensions["auto_bulldozers"] = nlohmann::json::parse(AutoBulldozer_SaveState());
            extensions["auto_repair"] = nlohmann::json::parse(AutoRepair_SaveState());
            extensions["auto_supply"] = nlohmann::json::parse(AutoSupply_SaveState());
            extensions["auto_scouts"] = nlohmann::json::parse(AutoScout_SaveState());
            extensions["auto_areas"] = nlohmann::json::parse(AutoUnits_AreaSaveState());
            extensions["attack_history"] = nlohmann::json::parse(AutoHistory_SaveState());
            extensions["follow"] = nlohmann::json::parse(Follow_SaveState());
            extensions["turn_summaries"] = nlohmann::json::parse(TurnSummary_SaveState());
            extensions["max_material"] = nlohmann::json::parse(MaxMaterial_SaveState());
            extensions["control_groups"] = nlohmann::json::parse(ControlGroups_SaveState());
            extensions["factory_rally"] = nlohmann::json::parse(FactoryRally_SaveState());
            extensions["fog_memory"] = nlohmann::json::parse(FogMemory_SaveState());
            extensions["turn_events"] = nlohmann::json::parse(TurnEvents_SaveState());
            extensions["auto_transfer"] = nlohmann::json::parse(AutoTransfer_SaveState());
            extensions["fill_on_arrival"] = nlohmann::json::parse(FillOnArrival_SaveState());
            extensions["constructor_series"] = nlohmann::json::parse(ConstructorSeries_SaveState());
            extensions["path_chains"] = nlohmann::json::parse(PathChain_SaveState());
            extensions["auto_road_bridge"] = nlohmann::json::parse(AutoRoadBridge_SaveState());
            extensions["building_sets_active"] = nlohmann::json::parse(BuildingSets_SaveState());
            extensions["waypoints"] = nlohmann::json::parse(Waypoints_SaveState());
            extensions["research_balance"] = nlohmann::json::parse(ResearchBalance_SaveState());
            extensions["report_menu"] = nlohmann::json::parse(ReportMenu_SaveState());
            extensions["message_turns"] = nlohmann::json::parse(MessageManager_SaveTurns());
            extensions["sentry_buildings"] = nlohmann::json::parse(SentryFire_SaveState());
            extensions["behavior_defaults"] = nlohmann::json::parse(BehaviorDefaults_SaveState());
            extensions["ignored_units"] = nlohmann::json::parse(IgnoredUnits_SaveState());
            extensions["game_record"] = nlohmann::json::parse(GameRecord_SaveState());
            extensions["display_buttons"] =
                nlohmann::json::parse(DisplayMemory_SaveState(GameManager_GetDisplayState()));
            /* units in the middle of an action continue after a load, see SaveLoad_LoadUnitStates() */
            extensions["unit_states"] = 1;

            error |= !file.Write(SaveLoad_ExtensionsMagic);
            error |= !file.Write(SaveLoad_ExtensionsVersion);
            error |= !file.Write(extensions.dump());
        }

        /* The checksum covers everything before it. Older versions of the game stop reading before the trailer, the
         * check on load comes with Batch S-B. The file replaces the old save only if all of it was written.
         */
        error |= !file.WriteChecksumTrailer();

        result = !error && !file.HasFailed() && file.Commit();
    }

    return result;
}

/* The cargo map has 16 bits per cell in files with 4 teams and 32 bits in files with 8 teams. */
static void SaveLoad_ReadCargoMap(SmartFileReader& file, uint32_t map_cell_count) {
    if (FileTeams_IsLegacy(file.GetFormat())) {
        std::vector<uint16_t> cargo_map(map_cell_count);

        file.Read(cargo_map.data(), map_cell_count * sizeof(uint16_t));

        for (uint32_t i = 0; i < map_cell_count; ++i) {
            ResourceManager_CargoMap[i] = cargo_map[i];
        }

    } else {
        file.Read(ResourceManager_CargoMap, map_cell_count * sizeof(uint32_t));
    }
}

/* Legacy files know the teams 1 to 4 only, whatever the settings say about the others. */
static void SaveLoad_ClearNewTeams(SmartFileReader& file) {
    if (FileTeams_IsLegacy(file.GetFormat())) {
        for (int32_t team = PLAYER_TEAM_LEGACY_COUNT; team < PLAYER_TEAM_ALIEN; ++team) {
            UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_NONE;
            UnitsManager_TeamInfo[team].team_clan = TEAM_CLAN_RANDOM;
        }
    }
}

bool SaveLoad_LoadFormatV70(SmartFileReader& file, const MissionCategory file_kind, bool is_remote_game,
                            bool ini_load_mode) {
    const auto menu_team_names = menu_get_team_names();
    const auto settings = ResourceManager_GetSettings();
    bool result;
    bool save_load_flag;
    uint16_t version;
    uint8_t save_game_type;
    char save_name[30];
    uint8_t world_index;
    uint16_t mission_index;
    char team_names[4][30];
    uint8_t team_type[5];
    uint8_t team_clan[5];
    uint32_t rng_seed;
    int8_t opponent;
    uint16_t turn_timer_time;
    uint16_t endturn_time;
    int8_t play_mode;

    file.Read(version);
    file.Read(save_game_type);
    file.Read(save_name);
    file.Read(world_index);
    file.Read(mission_index);
    file.Read(team_names);
    file.Read(team_type);
    file.Read(team_clan);
    file.Read(rng_seed);
    file.Read(opponent);
    file.Read(turn_timer_time);
    file.Read(endturn_time);
    file.Read(play_mode);

    if (SaveLoad_IsDamaged(file, "header")) {
        return false;
    }

    int32_t backup_start_gold;
    int32_t backup_raw_resource;
    int32_t backup_fuel_resource;
    int32_t backup_gold_resource;
    int32_t backup_alien_derelicts;
    uint16_t selected_unit_ids[PLAYER_TEAM_MAX];

    std::fill(std::begin(selected_unit_ids), std::end(selected_unit_ids), 0xFFFF);
    uint16_t game_state;

    if (!is_remote_game) {
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_LEGACY_COUNT; ++team) {
            settings->SetStringValue(menu_team_name_setting[team], team_names[team]);
        }
    }

    ResourceManager_InitInGameAssets(world_index);

    opponent = settings->GetNumericValue("opponent");
    turn_timer_time = settings->GetNumericValue("timer");
    endturn_time = settings->GetNumericValue("endturn");
    play_mode = settings->GetNumericValue("play_mode");
    backup_start_gold = settings->GetNumericValue("start_gold");
    backup_raw_resource = settings->GetNumericValue("raw_resource");
    backup_fuel_resource = settings->GetNumericValue("fuel_resource");
    backup_gold_resource = settings->GetNumericValue("gold_resource");
    backup_alien_derelicts = settings->GetNumericValue("alien_derelicts");

    SaveLoad_LoadOptions(file, ini_load_mode);

    if (file_kind == MISSION_CATEGORY_TRAINING || file_kind == MISSION_CATEGORY_CAMPAIGN ||
        file_kind == MISSION_CATEGORY_SCENARIO || file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
        settings->SetNumericValue("opponent", opponent);
        settings->SetNumericValue("timer", turn_timer_time);
        settings->SetNumericValue("endturn", endturn_time);
        settings->SetNumericValue("play_mode", play_mode);
        settings->SetNumericValue("start_gold", backup_start_gold);
        settings->SetNumericValue("raw_resource", backup_raw_resource);
        settings->SetNumericValue("fuel_resource", backup_fuel_resource);
        settings->SetNumericValue("gold_resource", backup_gold_resource);
        settings->SetNumericValue("alien_derelicts", backup_alien_derelicts);
    }

    GameManager_PlayMode = settings->GetNumericValue("play_mode");

    const uint32_t map_cell_count{static_cast<uint32_t>(ResourceManager_MapSize.x * ResourceManager_MapSize.y)};

    file.Read(const_cast<uint8_t*>(ResourceManager_GetActiveWorld()->GetSurfaceMap()),
              map_cell_count * sizeof(uint8_t));
    SaveLoad_ReadCargoMap(file, map_cell_count);

    ResourceManager_InitTeamInfo();

    // V70 ids hold the team from bit 13 on, new ids start above all of them
    UnitsManager_UnitIdCounter = PLAYER_TEAM_MAX << 13;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_LEGACY_COUNT; ++team) {
        CTInfo* team_info;
        uint16_t number_of_objects_created_v70;
        uint8_t unit_counters_v70[UNIT_LEGACY_END];
        Point markers_v70[10];

        team_info = &UnitsManager_TeamInfo[team];

        file.Read(markers_v70);
        file.Read(team_info->team_type);
        file.Read(team_info->finished_turn);
        file.Read(team_info->team_clan);
        file.Read(team_info->research_topics);
        file.Read(team_info->team_points);
        file.Read(number_of_objects_created_v70);

        file.Read(unit_counters_v70);

        std::fill(std::begin(team_info->unit_counters), std::end(team_info->unit_counters), 0u);
        for (int32_t i = 0; i < UNIT_LEGACY_END; ++i) {
            team_info->unit_counters[i] = static_cast<uint32_t>(unit_counters_v70[i]);
        }

        ScreenLocation screen_locations_v70[6];

        file.Read(screen_locations_v70);

        for (int32_t i = 0; i < 4; ++i) {
            team_info->screen_locations[i] = screen_locations_v70[i];
        }

        file.Read(team_info->score_graph, sizeof(team_info->score_graph));
        file.Read(selected_unit_ids[team]);
        file.Read(team_info->zoom_level);
        file.Read(team_info->camera_position.x);
        file.Read(team_info->camera_position.y);
        file.Read(team_info->display_button_range);
        file.Read(team_info->display_button_scan);
        file.Read(team_info->display_button_status);
        file.Read(team_info->display_button_colors);
        file.Read(team_info->display_button_hits);
        file.Read(team_info->display_button_ammo);
        file.Read(team_info->display_button_paths);
        file.Read(team_info->display_button_minimap_2x);
        file.Read(team_info->display_button_minimap_tnt);
        file.Read(team_info->display_button_grid);
        file.Read(team_info->display_button_survey);
        file.Read(team_info->stats_factories_built);
        file.Read(team_info->stats_mines_built);
        file.Read(team_info->stats_buildings_built);
        file.Read(team_info->stats_units_built);

        {
            uint16_t casualties_v70[UNIT_LEGACY_END];

            file.Read(casualties_v70);

            std::fill(std::begin(team_info->casualties), std::end(team_info->casualties), 0u);
            for (int32_t i = 0; i < UNIT_LEGACY_END; ++i) {
                team_info->casualties[i] = casualties_v70[i];
            }
        }

        int16_t stats_gold_spent_on_upgrades_v70;

        file.Read(stats_gold_spent_on_upgrades_v70);

        team_info->stats_gold_spent_on_upgrades =
            static_cast<uint32_t>(std::max(0, static_cast<int32_t>(stats_gold_spent_on_upgrades_v70)));
    }

    file.Read(GameManager_ActiveTurnTeam);
    file.Read(GameManager_PlayerTeam);
    file.Read(GameManager_TurnCounter);
    file.Read(game_state);

    SaveLoadMenu_GameState = game_state;

    file.Read(SaveLoadMenu_TurnTimer);

    {
        int32_t effects{0};
        int32_t click_scroll{0};
        int32_t quick_scroll{0};
        int32_t fast_movement{0};
        int32_t follow_unit{0};
        int32_t auto_select{0};
        int32_t enemy_halt{0};

        file.Read(effects);
        file.Read(click_scroll);
        file.Read(quick_scroll);
        file.Read(fast_movement);
        file.Read(follow_unit);
        file.Read(auto_select);
        file.Read(enemy_halt);

        settings->SetNumericValue("effects", effects);
        settings->SetNumericValue("click_scroll", click_scroll);
        settings->SetNumericValue("quick_scroll", quick_scroll);
        settings->SetNumericValue("fast_movement", fast_movement);
        settings->SetNumericValue("follow_unit", follow_unit);
        settings->SetNumericValue("auto_select", auto_select);

        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
            UnitsManager_TeamInfo[team].enemy_halt = enemy_halt != 0;
        }
    }

    SaveLoad_ClearNewTeams(file);

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_LEGACY_COUNT; ++team) {
        ResourceManager_TeamUnits[team].FileLoad(file);
    }

    UnitsManager_InitPopupMenus();

    SmartList_UnitInfo_FileLoad(UnitsManager_GroundCoverUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_MobileLandSeaUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_StationaryUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_MobileAirUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_ParticleUnits, file);

    Hash_UnitHash.FileLoad(file);
    Hash_MapHash.FileLoad(file);

    if (SaveLoad_IsDamaged(file, "units")) {
        return false;
    }

    /* saves of earlier versions can hold alien units with the ids of team 1's units */
    (void)UnitsManager_RenumberDuplicateIds();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        UnitsManager_TeamInfo[team].team_units = &ResourceManager_TeamUnits[team];
    }

    save_load_flag = true;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        CTInfo* team_info;

        team_info = &UnitsManager_TeamInfo[team];

        if (team_info->team_type != TEAM_TYPE_NONE) {
            if (is_remote_game) {
                team_info->team_type = settings->GetNumericValue(menu_team_player_setting[team]);

                if (team_info->team_type == TEAM_TYPE_PLAYER) {
                    GameManager_PlayerTeam = team;
                    settings->SetStringValue("player_name", settings->GetStringValue(menu_team_name_setting[team]));
                }

            } else if (file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                team_info->team_type = settings->GetNumericValue(menu_team_player_setting[team]);

                if (save_load_flag && team_info->team_type == TEAM_TYPE_PLAYER) {
                    GameManager_PlayerTeam = team;
                    save_load_flag = false;
                }

            } else {
                switch (team_info->team_type) {
                    case TEAM_TYPE_PLAYER: {
                        if (file_kind != MISSION_CATEGORY_HOT_SEAT) {
                            settings->SetStringValue(menu_team_name_setting[team],
                                                     settings->GetStringValue("player_name"));
                        }
                    } break;

                    case TEAM_TYPE_COMPUTER: {
                        settings->SetStringValue(menu_team_name_setting[team], menu_team_names[team]);
                    } break;

                    case TEAM_TYPE_REMOTE: {
                        team_info->team_type = TEAM_TYPE_PLAYER;
                    } break;
                }
            }

            ResourceManager_InitHeatMaps(team);

            if (team_info->team_type != TEAM_TYPE_NONE) {
                team_info->heat_map->LoadV70(file, map_cell_count);

            } else {
                char* temp_buffer;

                temp_buffer = new (std::nothrow) char[map_cell_count];

                file.Read(temp_buffer, map_cell_count);
                file.Read(temp_buffer, map_cell_count);
                file.Read(temp_buffer, map_cell_count);

                delete[] temp_buffer;

                SaveLoad_TeamClearUnitList(UnitsManager_GroundCoverUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_MobileLandSeaUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_StationaryUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_MobileAirUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_ParticleUnits, team);

                if (team == UnitsManager_DelayedReactionsTeam) {
                    ++UnitsManager_DelayedReactionsTeam;
                }
            }

        } else {
            ResourceManager_InitHeatMaps(team);
        }

        settings->SetNumericValue(menu_team_player_setting[team], team_info->team_type);
    }

    ResourceManager_InitHeatMaps(PLAYER_TEAM_ALIEN);

    MessageManager_LoadMessageLogs(file);

    if (SaveLoad_IsDamaged(file, "message logs")) {
        return false;
    }

    if (file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
        Ai_Init();

    } else {
        Ai_FileLoad(file);
    }

    const bool states_kept = SaveLoad_LoadExtensions(
        file, Remote_IsNetworkGame && file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO);

    if (SaveLoad_IsDamaged(file, "computer players and extensions")) {
        return false;
    }

    SaveLoad_LoadUnitStates(states_kept);
    (void)UnitsManager_RestorePendingAttacks();

    file.Close();

    /* the random numbers continue as in the game that was saved, see SaveLoadMenu_Save() */
    if (!is_remote_game && SaveQueue_IsOn()) {
        Remote_RngSeed = rng_seed;
        Randomizer_SetSeed(rng_seed);
    }

    GameManager_SelectedUnit = nullptr;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (selected_unit_ids[team] != 0xFFFF) {
            UnitsManager_TeamInfo[team].selected_unit = Hash_UnitHash[selected_unit_ids[team]];

        } else {
            UnitsManager_TeamInfo[team].selected_unit = nullptr;
        }
    }

    result = true;

    return result;
}

bool SaveLoad_LoadFormatV71(SmartFileReader& file, const MissionCategory file_kind, bool is_remote_game,
                            bool ini_load_mode) {
    const auto menu_team_names = menu_get_team_names();
    const auto settings = ResourceManager_GetSettings();
    bool result;
    bool save_load_flag;
    uint32_t save_file_category;
    std::vector<uint8_t> binary_script;
    std::string save_name;
    std::string world;
    std::string team_names[PLAYER_TEAM_MAX];
    uint32_t team_types[PLAYER_TEAM_MAX];
    uint32_t team_clans[PLAYER_TEAM_MAX];
    uint32_t difficulty_levels[PLAYER_TEAM_MAX];
    uint32_t random_seed;
    uint32_t turn_timer_time;
    uint32_t endturn_time;
    uint32_t game_play_mode;

    file.ReadHeader();

    const SmartFileFormat format = file.GetFormat();
    const int32_t file_team_count = FileTeams_GetCount(format);

    file.Read(save_file_category);
    file.Read(binary_script);
    file.Read(save_name);
    file.Read(world);

    FileTeams_ReadArray(file, team_names);
    FileTeams_ReadArray(file, team_types);
    FileTeams_ReadArray(file, team_clans);
    FileTeams_ReadArray(file, difficulty_levels);

    file.Read(random_seed);
    file.Read(turn_timer_time);
    file.Read(endturn_time);
    file.Read(game_play_mode);

    int32_t opponent;
    int32_t play_mode;
    int32_t backup_start_gold;
    int32_t backup_raw_resource;
    int32_t backup_fuel_resource;
    int32_t backup_gold_resource;
    int32_t backup_alien_derelicts;
    uint32_t selected_unit_ids[PLAYER_TEAM_MAX];

    std::fill(std::begin(selected_unit_ids), std::end(selected_unit_ids), UnitInfo::NO_ID);

    if (SaveLoad_IsDamaged(file, "header")) {
        return false;
    }

    bool world_name_match_only;
    const int32_t world_index = CustomMaps_FindWorldByKey(world, &world_name_match_only);

    if (world_index < 0) {
        const auto file_name = CustomMaps_GetKeyFileName(world);
        const auto folders = CustomMaps_GetFolders();
        char message[600];

        SDL_Log("SaveLoad: the map of this saved game is not available (%s).", world.c_str());

        snprintf(message, sizeof(message), _(c0a1), file_name.empty() ? "?" : file_name.c_str(),
                 folders.empty() ? "" : folders.front().string().c_str());

        MessageManager_DrawMessage(message, MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);

        return false;
    }

    if (world_name_match_only) {
        SDL_Log("SaveLoad: custom map %s changed since the game was saved, loading it anyway.",
                CustomMaps_GetKeyFileName(world).c_str());
    }

    if (!is_remote_game) {
        for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
            settings->SetStringValue(menu_team_name_setting[team], team_names[team].c_str());
        }
    }

    ResourceManager_InitInGameAssets(world_index);

    opponent = settings->GetNumericValue("opponent");
    turn_timer_time = settings->GetNumericValue("timer");
    endturn_time = settings->GetNumericValue("endturn");
    play_mode = settings->GetNumericValue("play_mode");
    backup_start_gold = settings->GetNumericValue("start_gold");
    backup_raw_resource = settings->GetNumericValue("raw_resource");
    backup_fuel_resource = settings->GetNumericValue("fuel_resource");
    backup_gold_resource = settings->GetNumericValue("gold_resource");
    backup_alien_derelicts = settings->GetNumericValue("alien_derelicts");

    SaveLoad_LoadOptions(file, ini_load_mode);

    /* the options hold 0 for custom maps */
    CustomMaps_SelectWorld(world_index);

    {
        int32_t effects{0};
        int32_t click_scroll{0};
        int32_t quick_scroll{0};
        int32_t fast_movement{0};
        int32_t follow_unit{0};
        int32_t auto_select{0};

        file.Read(effects);
        file.Read(click_scroll);
        file.Read(quick_scroll);
        file.Read(fast_movement);
        file.Read(follow_unit);
        file.Read(auto_select);

        settings->SetNumericValue("effects", effects);
        settings->SetNumericValue("click_scroll", click_scroll);
        settings->SetNumericValue("quick_scroll", quick_scroll);
        settings->SetNumericValue("fast_movement", fast_movement);
        settings->SetNumericValue("follow_unit", follow_unit);
        settings->SetNumericValue("auto_select", auto_select);

        if (SaveLoad_HasEnemyHaltOption(format)) {
            int32_t enemy_halt{0};

            file.Read(enemy_halt);

            for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
                UnitsManager_TeamInfo[team].enemy_halt = enemy_halt != 0;
            }
        }
    }

    if (file_kind == MISSION_CATEGORY_TRAINING || file_kind == MISSION_CATEGORY_CAMPAIGN ||
        file_kind == MISSION_CATEGORY_SCENARIO || file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
        settings->SetNumericValue("opponent", opponent);
        settings->SetNumericValue("timer", turn_timer_time);
        settings->SetNumericValue("endturn", endturn_time);
        settings->SetNumericValue("play_mode", play_mode);
        settings->SetNumericValue("start_gold", backup_start_gold);
        settings->SetNumericValue("raw_resource", backup_raw_resource);
        settings->SetNumericValue("fuel_resource", backup_fuel_resource);
        settings->SetNumericValue("gold_resource", backup_gold_resource);
        settings->SetNumericValue("alien_derelicts", backup_alien_derelicts);
    }

    GameManager_PlayMode = settings->GetNumericValue("play_mode");

    const uint32_t map_cell_count{static_cast<uint32_t>(ResourceManager_MapSize.x * ResourceManager_MapSize.y)};

    file.Read(const_cast<uint8_t*>(ResourceManager_GetActiveWorld()->GetSurfaceMap()),
              map_cell_count * sizeof(uint8_t));
    SaveLoad_ReadCargoMap(file, map_cell_count);

    ResourceManager_InitTeamInfo();

    for (int32_t file_team = 0; file_team < file_team_count; ++file_team) {
        const uint16_t team = FileTeams_FromFile(static_cast<uint16_t>(file_team), format);
        CTInfo* team_info = &UnitsManager_TeamInfo[team];

        SaveLoad_ReadTeamInfo(file, team_info, &selected_unit_ids[team]);
    }

    {
        uint32_t unit_id_counter;

        file.Read(unit_id_counter);

        UnitsManager_UnitIdCounter = unit_id_counter;
    }

    {
        uint32_t active_turn_team;

        file.Read(active_turn_team);

        if (active_turn_team >= PLAYER_TEAM_MAX) {
            file.SetFailed();
            active_turn_team = PLAYER_TEAM_RED;
        }

        GameManager_ActiveTurnTeam = active_turn_team;
    }

    {
        uint32_t player_team;

        file.Read(player_team);

        if (player_team >= PLAYER_TEAM_MAX) {
            file.SetFailed();
            player_team = PLAYER_TEAM_RED;
        }

        GameManager_PlayerTeam = player_team;
    }

    {
        uint32_t turn_counter;

        file.Read(turn_counter);

        GameManager_TurnCounter = turn_counter;
    }

    {
        uint32_t turn_timer;

        file.Read(turn_timer);

        SaveLoadMenu_TurnTimer = turn_timer;
    }

    {
        uint32_t game_state;

        file.Read(game_state);

        SaveLoadMenu_GameState = game_state;
    }

    {
        uint32_t is_cheater = 0;
        uint32_t cheater_team = 0;

        if (file.Read(is_cheater) && file.Read(cheater_team)) {
            if (is_cheater != 0) {
                GameManager_IsCheater = true;
                GameManager_CheaterTeam = static_cast<uint8_t>(cheater_team);
            }
        }
    }

    SaveLoad_ClearNewTeams(file);

    for (int32_t team = PLAYER_TEAM_RED; team < file_team_count - 1; ++team) {
        ResourceManager_TeamUnits[team].FileLoad(file);
    }

    UnitsManager_InitPopupMenus();

    SmartList_UnitInfo_FileLoad(UnitsManager_GroundCoverUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_MobileLandSeaUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_StationaryUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_MobileAirUnits, file);
    SmartList_UnitInfo_FileLoad(UnitsManager_ParticleUnits, file);

    Hash_UnitHash.FileLoad(file);
    Hash_MapHash.FileLoad(file);

    if (SaveLoad_IsDamaged(file, "units")) {
        return false;
    }

    /* saves of earlier versions can hold alien units with the ids of team 1's units */
    (void)UnitsManager_RenumberDuplicateIds();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        UnitsManager_TeamInfo[team].team_units = &ResourceManager_TeamUnits[team];
    }

    save_load_flag = true;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        CTInfo* team_info;

        team_info = &UnitsManager_TeamInfo[team];

        if (team_info->team_type != TEAM_TYPE_NONE) {
            if (is_remote_game) {
                team_info->team_type = settings->GetNumericValue(menu_team_player_setting[team]);

                if (team_info->team_type == TEAM_TYPE_PLAYER) {
                    GameManager_PlayerTeam = team;
                    settings->SetStringValue("player_name", settings->GetStringValue(menu_team_name_setting[team]));
                }

            } else if (file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                team_info->team_type = settings->GetNumericValue(menu_team_player_setting[team]);

                if (save_load_flag && team_info->team_type == TEAM_TYPE_PLAYER) {
                    GameManager_PlayerTeam = team;
                    save_load_flag = false;
                }

            } else {
                switch (team_info->team_type) {
                    case TEAM_TYPE_PLAYER: {
                        if (file_kind != MISSION_CATEGORY_HOT_SEAT) {
                            settings->SetStringValue(menu_team_name_setting[team],
                                                     settings->GetStringValue("player_name"));
                        }
                    } break;

                    case TEAM_TYPE_COMPUTER: {
                        settings->SetStringValue(menu_team_name_setting[team], menu_team_names[team]);
                    } break;

                    case TEAM_TYPE_REMOTE: {
                        team_info->team_type = TEAM_TYPE_PLAYER;
                    } break;
                }
            }

            ResourceManager_InitHeatMaps(team);

            if (team_info->team_type != TEAM_TYPE_NONE) {
                team_info->heat_map->Load(file);

            } else {
                // Load and discard heat map data for non-active team
                HeatMap(file, ResourceManager_MapSize.x, ResourceManager_MapSize.y, team, nullptr, nullptr);

                SaveLoad_TeamClearUnitList(UnitsManager_GroundCoverUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_MobileLandSeaUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_StationaryUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_MobileAirUnits, team);
                SaveLoad_TeamClearUnitList(UnitsManager_ParticleUnits, team);

                if (team == UnitsManager_DelayedReactionsTeam) {
                    ++UnitsManager_DelayedReactionsTeam;
                }
            }

        } else {
            ResourceManager_InitHeatMaps(team);
        }

        settings->SetNumericValue(menu_team_player_setting[team], team_info->team_type);
    }

    ResourceManager_InitHeatMaps(PLAYER_TEAM_ALIEN);

    MessageManager_LoadMessageLogs(file);

    if (SaveLoad_IsDamaged(file, "message logs")) {
        return false;
    }

    if (file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
        Ai_Init();

    } else {
        Ai_FileLoad(file);
    }

    const bool states_kept = SaveLoad_LoadExtensions(
        file, Remote_IsNetworkGame && file_kind == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO);

    if (SaveLoad_IsDamaged(file, "computer players and extensions")) {
        return false;
    }

    SaveLoad_LoadUnitStates(states_kept);
    (void)UnitsManager_RestorePendingAttacks();

    file.Close();

    /* the random numbers continue as in the game that was saved, see SaveLoadMenu_Save() */
    if (!is_remote_game && SaveQueue_IsOn()) {
        Remote_RngSeed = random_seed;
        Randomizer_SetSeed(random_seed);
    }

    GameManager_SelectedUnit = nullptr;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX - 1; ++team) {
        if (selected_unit_ids[team] != UnitInfo::NO_ID) {
            UnitsManager_TeamInfo[team].selected_unit = Hash_UnitHash[selected_unit_ids[team]];

        } else {
            UnitsManager_TeamInfo[team].selected_unit = nullptr;
        }
    }

    result = true;

    return result;
}

std::string SaveLoad_TranslateMissionIndexToHashKey(const uint32_t save_file_type, const uint32_t index) {
    const auto mission_category = SaveLoad_TranslateSaveFileCategory(save_file_type);

    constexpr std::string_view TrainingMissions[] = {
        "24c19a1201ad24cfdc0c4cfc158596a505284992e57b34d65f2ddc2b243ce549",
        "964a248d6ba1e4595366712f11f7a7800474225a61f73117e7f5cfcd7642eb08",
        "09f2722bf6b01c7b5f3e2be43ce9affeb232e18621df662c6d789c15f2ef6f9d",
        "28b444c0e8d92f9fd89894b5527d15c08249075d8107865dd72261cd049d2ac4",
        "0e9619e645bb16ea93e231c1bbdc54839f1eefebad1e23dba01ae29597ccf355",
        "708d7744c99175ec2680861433632b8640fc4e139a142ad609c362edee51651c",
        "575b555bff26baeafda70a3cf9226e8a5103ce4f8ff5928377d5b2e5cfa1b9c2",
        "dbea01e3013b81bacafa1c834b2b26b05fc8cc225b4d88f2687812eb488e7c11",
        "7694150b1e309b863437607ee4b04299b719356f1b4d41cfda8e28b26b256d43",
        "166c5137eca626b85916f39b10b6fdc3fd9b5ff2d7fd5e5544c6396c851b4371",
        "935fb3c0948490480170ccf2c9c6660ae2f833a4518dc08972c0c2523355a9a7",
        "fd2db0fdd8a98bb3016c16fec90b1f680e78a83910e345b4e0162c45a35386cf",
        "ab169e63d7d0f03f2b2c640d9fcbc1dfb94810c9e378556d3468d153c7659ba9",
        "49a8abab703cef9101b6733668d8b0ccb6d67faac02c38a5bf4dc7532960563b",
        "9ac9193e3a41e2e37cf5314ccc429a4559e433155891727aacbb2860fa0adf4c",
    };

    constexpr std::string_view CampaignMissions[] = {
        "e25f962bf3dcf478335b3163e755f1d394c64fb1fe9653862bc3d38ae1b8d556",
        "4fd41542e802db515bc92a1afc1a0676ac7052e20f7ce2890f6b4fa748789506",
        "c5fb0253b5116b0b5dc7ab5edc197ff798b6cfc355b961c4ea98864fabc569ad",
        "14e710e0a9c3c5ee017bb7f3b492f996892cf27e9943566858339216d0b955b8",
        "04fb40113d068f81eae2b9701545c4fe049635fbe382ab61cce0209db2a81d10",
        "3c5d41a8ced0b0a9561560a235038ed6d5534e13e90ad510299b04f37b78ca1c",
        "1d9da84128776d1bc264f26f1381d19c16dead2c0af9bba9dfe9433853a8f00e",
        "0891d72f39acbf972d72168060e99fdcd5dd5b571d2fee711b2b21f98ae67327",
        "df4dbce57e7486956c51a74743c86059c900b4442f5de55db97b836d90205004",
    };

    constexpr std::string_view ScenarioMissions[] = {
        "c8985d85117e72a1f7e821e220374cfa504bd1f955c5811d3be1be1f8e20646f",
        "ea5d400404c3321ff1b34b56d028ac488b7dbb055811d254e86e27ccd10cadbf",
        "89d813b5fbe05dbb0c2c4e625de70a962460047389b322f7d64e85a85d606506",
        "920f0327b807a9a52981b698c994ccab9582a803c2916ee1ecec3c603cf0ae79",
        "62d4ca2ca15324cb16f4d49a6beecf8b1fda2fe6f28519f5c63077a6f2834f2f",
        "e11c5dd4f456c3c9f8ed1f657b4c530bafba3cc34e21842b0aa3728d3b58c377",
        "fae6b52ce64bf2248b08ebdc3614210fe1c7e0a1e9219a0131cb36a92e049eca",
        "1aa8d83146e5a31ebc8efeed4f9e63f9ab48b326cd7ea3bb4c74eb696a5e8b0d",
        "83c1492d9c0125a217aaf7ba10d9d47a4a1429c0a50fe5ea6828054c1be9d23e",
        "fd20cfe181b1da9871da3134c97f6476d49b0f589b0f3a5abd3ceed0a5fedb48",
        "b1d99c48a3f308abd1ed4bded276c5b24e5da0f00300795ed20445f98a182388",
        "68a5a75a9de28b428e20a2f8dfd9e471c1cacbd745da5742c3169fc83dad2e08",
        "1e6fab79997f536c0c8de6230a445c0c4545f7bf6a22cb06a49a2d189dd443dd",
        "da5d002ab0dcc133c163678592e4b459fe6275feea8e84edc481f97e424a447a",
        "a8a27b3913511e67ceac3f0da093e1d123cbc776a55340e996a49b2ff2ee3714",
        "5e24064600898e7d044da7f418d3c895f8255a81542f90b8c6a335b49c441d58",
        "659fe1ab6d696a5dacaf4572d5180158e1707965045a82c5a40f9fe13668cbbd",
        "f115e93d4a52ba9a28939a651d85914ada0ca020153058929724c5ce80fb64bb",
        "a223762f13ced61a5cd325bab4d72da5ffcb8d26c145042f2e9579a660ed3390",
        "d7e88e8026c9709fc48d704361f90ced93b6ae85fb03b99b3dca398c1c4863cc",
        "a8e8ee9909371170eb44069995f52ec3f44a42db658b6bc9c1cb0db56cad2bec",
        "fbc1f269cadfe18655c0166a48fe27493bfb91fa0ee3b6036950598ad91b950d",
        "c312c771a8c560f3a51bf3db5f63877f7c2d58bbe76bed8bf7d0446129a3298c",
        "b2b391e19d8e399ac5f907b159119ffd13ceb5e8afda127b763216dbae2d3070",
    };

    constexpr std::string_view MultiScenarioMissions[] = {
        "2e5e7be790f4a03d85fe3943220e13040894fb7ef94455e425f10d0a5fb3388d",
        "9613d3557d29385acccf006a0e0dfba50ab5cdf7e40e385e9b68b56057f3b69c",
        "f57997258f167cd8843a469c87ca8d0b0cb9a205d96c4a9e0ad861eeac8b3c17",
        "d4c0610ceb8370f2d16d8d1c412a6b5efa98f3b8f7f7527b60c97fd74d0ed09f",
        "613bd95aea9ec08cd1540da55a47b1b4f3b0baaa85da75425a45bced30963924",
        "f5b11ca96f41062a8e2b5b9f7be0e591fd8deacaac82219a8769dec57828945a",
        "6ff33d83005c12bbf77c85001082c4bdce7eb0a88a9d50ed4942bba4c99eb61b",
        "87984122cc9d8096b40a4fba1479f285cc6eb4288852dd3a01a1b304b87cde58",
        "5396100cf35ca46ba76bd89f00510e353d563651904ea09c9675d5a3b809589f",
        "a29856db9a28c9f64dca45cad767ebc31669e7b39b85ef9feb7a06ff303bf948",
        "77465bebe8cefdb3329c802fa55ac42ce531a99a201d20adce84c0db29446955",
        "9e57ebf688b754f89417feabfe79539596487a11d05771834766aa85d53265fa",
    };

    std::string result;

    switch (mission_category) {
        case MISSION_CATEGORY_TRAINING: {
            if (index < std::size(TrainingMissions)) {
                result = TrainingMissions[index];

            } else {
                result = "";
            }
        } break;

        case MISSION_CATEGORY_CAMPAIGN: {
            if (index < std::size(CampaignMissions)) {
                result = CampaignMissions[index];

            } else {
                result = "";
            }
        } break;

        case MISSION_CATEGORY_SCENARIO: {
            if (index < std::size(ScenarioMissions)) {
                result = ScenarioMissions[index];

            } else {
                result = "";
            }
        } break;

        case MISSION_CATEGORY_MULTI_PLAYER_SCENARIO: {
            if (index < std::size(MultiScenarioMissions)) {
                result = MultiScenarioMissions[index];

            } else {
                result = "";
            }
        } break;

        default: {
            result = "";
        } break;
    }

    return result;
}

uint32_t SaveLoad_TranslateHashKeyToWorldIndex(const std::string hash) {
    const int32_t world = CustomMaps_FindWorldByKey(hash);

    return world >= 0 ? static_cast<uint32_t>(world) : 0;
}

std::string SaveLoad_TranslateWorldIndexToHashKey(const uint32_t index) {
    return CustomMaps_GetWorldKey(static_cast<int32_t>(index));
}

MissionCategory SaveLoad_TranslateSaveFileCategory(const uint32_t save_file_type) {
    enum GameType : uint8_t {
        GAME_TYPE_CUSTOM = 0x0,
        GAME_TYPE_TRAINING = 0x1,
        GAME_TYPE_CAMPAIGN = 0x2,
        GAME_TYPE_HOT_SEAT = 0x3,
        GAME_TYPE_MULTI = 0x4,
        GAME_TYPE_DEMO = 0x5,
        GAME_TYPE_DEBUG = 0x6,
        GAME_TYPE_TEXT = 0x7,
        GAME_TYPE_SCENARIO = 0x8,
        GAME_TYPE_MULTI_PLAYER_SCENARIO = 0x9
    };

    MissionCategory mission_category;

    switch (save_file_type) {
        case GAME_TYPE_CUSTOM: {
            mission_category = MISSION_CATEGORY_CUSTOM;
        } break;

        case GAME_TYPE_TRAINING: {
            mission_category = MISSION_CATEGORY_TRAINING;
        } break;

        case GAME_TYPE_CAMPAIGN: {
            mission_category = MISSION_CATEGORY_CAMPAIGN;
        } break;

        case GAME_TYPE_HOT_SEAT: {
            mission_category = MISSION_CATEGORY_HOT_SEAT;
        } break;

        case GAME_TYPE_MULTI: {
            mission_category = MISSION_CATEGORY_MULTI;
        } break;

        case GAME_TYPE_DEMO: {
            mission_category = MISSION_CATEGORY_DEMO;
        } break;

        case GAME_TYPE_SCENARIO: {
            mission_category = MISSION_CATEGORY_SCENARIO;
        } break;

        case GAME_TYPE_MULTI_PLAYER_SCENARIO: {
            mission_category = MISSION_CATEGORY_MULTI_PLAYER_SCENARIO;
        } break;

        default: {
            mission_category = MISSION_CATEGORY_COUNT;
        } break;
    }

    return mission_category;
}

/* The file kind picks the load rules: a start file has its mission's category, a save its slot kind by extension. */
MissionCategory SaveLoad_GetFileKind(const std::filesystem::path& filepath, const MissionCategory mission_category) {
    MissionCategory result;

    if (ResourceManager_GetMissionManager()->IsMissionStart()) {
        result = mission_category;

    } else {
        const auto extension = ResourceManager_StringToLowerCase(filepath.extension().string());

        if (extension == ".hot") {
            result = MISSION_CATEGORY_HOT_SEAT;

        } else if (extension == ".mlt") {
            result = MISSION_CATEGORY_MULTI;

        } else {
            result = MISSION_CATEGORY_CUSTOM;
        }
    }

    return result;
}

bool SaveLoad_Load(const std::filesystem::path& filepath, const MissionCategory mission_category, bool ini_load_mode,
                   bool is_remote_game) {
    const auto file_kind = SaveLoad_GetFileKind(filepath, mission_category);
    bool result;
    SmartFileReader file;

    SaveLoad_LastLoadDamaged = false;

    if (file.Open(filepath.string())) {
        SmartFileFormat format = file.GetFormat();

        /* the numbers V71 and V72 do not tell the layout, a wrong one is refused before anything is touched */
        if (SaveLoad_HasSeveralLayouts(format)) {
            SaveFileInfo save_file_info;

            if (!SaveLoad_GetSaveFileInfo(filepath, save_file_info)) {
                format = SmartFileFormat::UNSUPPORTED;
            }
        }

        switch (format) {
            case SmartFileFormat::V70: {
                result = SaveLoad_LoadFormatV70(file, file_kind, is_remote_game, ini_load_mode);
            } break;

            case SmartFileFormat::V71:
            case SmartFileFormat::OLD_V71:
            case SmartFileFormat::OLD_V72:
            case SmartFileFormat::OLD_V73:
            case SmartFileFormat::OLD_V74:
            case SmartFileFormat::OWN:
            case SmartFileFormat::OWN_LARGE: {
                if (file.GetChecksum() == SmartFileChecksum::BAD) {
                    /* refused before anything of the running game is touched */
                    SDL_Log("SaveLoad: the checksum of %s does not match, it is not loaded.",
                            filepath.string().c_str());

                    SaveLoad_LastLoadDamaged = true;
                    result = false;

                } else {
                    result = SaveLoad_LoadFormatV71(file, file_kind, is_remote_game, ini_load_mode);
                }
            } break;

            default: {
                MessageManager_DrawMessage(_(61ef), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);

                result = false;
            } break;
        }

    } else {
        result = false;
    }

    if (SaveLoad_LastLoadDamaged) {
        MessageManager_DrawMessage(_(d897), MESSAGE_BOX_WARNING, MESSAGE_BOX_MODAL, true);
    }

    /* saves from older versions can have map entries of units that no longer exist */
    if (result && !is_remote_game) {
        (void)MapHashRepair_Repair();
    }

    if (result) {
        (void)UnitAudit_Run("load", false);
    }

    /* a save that waited belongs to the game before */
    if (result) {
        GameRecord_LoadedFrom(filepath);
        SaveQueue_Cancel();
    }

    return result;
}

std::string SaveLoad_GetSaveFileName(const MissionCategory mission_category, const uint32_t save_slot) {
    const char* extension;

    switch (mission_category) {
        case MISSION_CATEGORY_CUSTOM: {
            extension = "dta";
        } break;

        case MISSION_CATEGORY_TRAINING: {
            extension = "tra";
        } break;

        case MISSION_CATEGORY_CAMPAIGN: {
            extension = "cam";
        } break;

        case MISSION_CATEGORY_HOT_SEAT: {
            extension = "hot";
        } break;

        case MISSION_CATEGORY_MULTI: {
            extension = "mlt";
        } break;

        case MISSION_CATEGORY_DEMO: {
            extension = "dmo";
        } break;

        case MISSION_CATEGORY_SCENARIO: {
            extension = "sce";
        } break;

        case MISSION_CATEGORY_MULTI_PLAYER_SCENARIO: {
            extension = "mps";
        } break;

        default: {
            extension = "dta";

            SDL_assert(0);
        } break;
    }

    return std::format("save{}.{}", save_slot, extension);
}

[[nodiscard]] MissionCategory SaveLoad_GetSaveFileCategory(const MissionCategory mission_category) {
    MissionCategory result;

    switch (mission_category) {
        case MISSION_CATEGORY_CUSTOM: {
            result = MISSION_CATEGORY_CUSTOM;
        } break;

        case MISSION_CATEGORY_TRAINING: {
            result = MISSION_CATEGORY_CUSTOM;
        } break;

        case MISSION_CATEGORY_CAMPAIGN: {
            result = MISSION_CATEGORY_CUSTOM;
        } break;

        case MISSION_CATEGORY_HOT_SEAT: {
            result = MISSION_CATEGORY_HOT_SEAT;
        } break;

        case MISSION_CATEGORY_MULTI: {
            result = MISSION_CATEGORY_MULTI;
        } break;

        case MISSION_CATEGORY_DEMO: {
            result = MISSION_CATEGORY_CUSTOM;
        } break;

        case MISSION_CATEGORY_SCENARIO: {
            result = MISSION_CATEGORY_CUSTOM;
        } break;

        case MISSION_CATEGORY_MULTI_PLAYER_SCENARIO: {
            if (Remote_IsNetworkGame) {
                result = MISSION_CATEGORY_MULTI;

            } else if (GameManager_HumanPlayerCount > 0) {
                result = MISSION_CATEGORY_HOT_SEAT;

            } else {
                result = MISSION_CATEGORY_CUSTOM;
            }
        } break;

        default: {
            result = MISSION_CATEGORY_CUSTOM;

            SDL_assert(0);
        } break;
    }

    return result;
}
