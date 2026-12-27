/* Copyright (c) 2021 M.A.X. Port Team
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

#ifndef RESOURCE_MANAGER_HPP
#define RESOURCE_MANAGER_HPP

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "attributes.hpp"
#include "clans.hpp"
#include "enums.hpp"
#include "gnw.h"
#include "point.hpp"
#include "resourcetable.hpp"
#include "units.hpp"

class MissionManager;
class PathsManager;
class Settings;
class SoundManager;
class World;

struct __attribute__((packed)) ImageSimpleHeader {
    int16_t width;
    int16_t height;
    int16_t ulx;
    int16_t uly;
    uint8_t transparent_color;
};

static_assert(sizeof(struct ImageSimpleHeader) == 9, "The structure needs to be packed.");

struct __attribute__((packed)) ImageBigHeader {
    int16_t ulx;
    int16_t uly;
    int16_t width;
    int16_t height;
    Color palette[3 * PALETTE_SIZE];
    uint8_t transparent_color;
};

static_assert(sizeof(struct ImageBigHeader) == 777, "The structure needs to be packed.");

struct ImageMultiFrameHeader {
    int16_t width;
    int16_t height;
    int16_t hotx;
    int16_t hoty;
    uint32_t* rows;
};

struct ImageMultiHeader {
    uint16_t image_count;
    struct ImageMultiFrameHeader* frames[];
};

extern std::filesystem::path ResourceManager_FilePathGameData;
extern std::filesystem::path ResourceManager_FilePathGameBase;
extern std::filesystem::path ResourceManager_FilePathGamePref;

/* What the unit tests of the game need (test/game): the settings, kept in \p folder, and the paths manager. */
void ResourceManager_InitForTests(const std::filesystem::path& folder);
/* For the tests that need more: the names and attributes of the units, the schemas and the rules of a custom game from
 * our PATCHES.RES, and the texts of the language file. False when something of it is missing.
 */
[[nodiscard]] bool ResourceManager_LoadDataForTests(const std::filesystem::path& patches,
                                                    const std::filesystem::path& language);

extern bool ResourceManager_DisableEnhancedGraphics;

extern ColorIndex* ResourceManager_TeamRedColorIndexTable;
extern ColorIndex* ResourceManager_TeamGreenColorIndexTable;
extern ColorIndex* ResourceManager_TeamBlueColorIndexTable;
extern ColorIndex* ResourceManager_TeamGrayColorIndexTable;
extern ColorIndex* ResourceManager_TeamDerelictColorIndexTable;
/* the colour tables of all teams, PLAYER_TEAM_ALIEN is the derelict one */
extern ColorIndex* ResourceManager_TeamColorIndexTables[PLAYER_TEAM_MAX];

/* The one palette colour that stands for a team on the minimap, on far zoomed out units and in reports. */
[[nodiscard]] ColorIndex ResourceManager_GetTeamDisplayColor(uint16_t team);
extern ColorIndex* ResourceManager_MessageBoxWarningColorIndexTable;
extern ColorIndex* ResourceManager_MessageBoxNoticeColorIndexTable;
extern ColorIndex* ResourceManager_DarkeningColorIndexTable;
extern ColorIndex* ResourceManager_BrightnessColorIndexTable;

extern uint8_t* ResourceManager_Minimap;
extern uint8_t* ResourceManager_MinimapUnits;
extern uint8_t* ResourceManager_MinimapFov;
extern uint8_t* ResourceManager_MinimapBgImage;

/* low bits: resource type and amount, high bits: TeamUnits::hash_team_id of the teams that surveyed the cell */
extern uint32_t* ResourceManager_CargoMap;

extern Point ResourceManager_MapSize;
extern Point ResourceManager_MinimapWindowSize;
extern Point ResourceManager_MinimapWindowOffset;
extern double ResourceManager_MinimapWindowScale;
extern uint8_t* ResourceManager_MainmapBgImage;
extern int32_t ResourceManager_MainmapZoomLimit;

void ResourceManager_InitResources();
void ResourceManager_ExitGame(int32_t error_code);
void ResourceManager_Exit();
uint8_t* ResourceManager_ReadResource(ResourceID id);
uint8_t* ResourceManager_ReadRawResource(ResourceID id);
[[nodiscard]] std::string ResourceManager_ReadEncodedResource(const ResourceID id);
[[nodiscard]] uint8_t* ResourceManager_ReadPackedResource(const ResourceID id, size_t* const size);
uint8_t* ResourceManager_LoadResource(ResourceID id);
uint32_t ResourceManager_GetResourceSize(ResourceID id);
int32_t ResourceManager_ReadImageHeader(ResourceID id, struct ImageBigHeader* buffer);
int32_t ResourceManager_GetResourceFileID(ResourceID id);
const char* ResourceManager_GetResourceID(ResourceID id);
ResourceID ResourceManager_GetResourceID(std::string id);
void ResourceManager_Realloc(ResourceID id, uint8_t* buffer, int32_t data_size);
FILE* ResourceManager_GetFileHandle(ResourceID id);
FILE* ResourceManager_OpenFileResource(const std::string& string, const ResourceType type,
                                       const char* const mode = "rb", std::filesystem::path* path = nullptr);
FILE* ResourceManager_OpenFileResource(const ResourceID id, const ResourceType type, const char* const mode = "rb",
                                       std::filesystem::path* path = nullptr);
void ResourceManager_InitInGameAssets(int32_t world);
std::string ResourceManager_StringToUpperCase(const std::string& string);
std::string ResourceManager_StringToLowerCase(const std::string& string);
void ResourceManager_FreeResources();
void ResourceManager_InitClanUnitValues(uint16_t team);
void ResourceManager_InitTeamUnitValuesForClan(uint16_t team, int32_t team_clan);
void ResourceManager_InitHeatMaps(uint16_t team);
void ResourceManager_InitTeamInfo();
uint8_t* ResourceManager_GetBuffer(ResourceID id);
std::string ResourceManager_Sha256(const ResourceID world);
const std::string& ResourceManager_GetLanguageEntry(const uint32_t key);
std::string& ResourceManager_GetSystemLocale();
void ResourceManager_SetSystemLocale(const std::string locale);
std::string ResourceManager_GetHelpEntry(const std::string& section, const int32_t position_x,
                                         const int32_t position_y);
[[nodiscard]] bool ResourceManager_GetUnitAttributes(const uint32_t index, UnitAttributes* const attributes);
std::shared_ptr<MissionManager> ResourceManager_GetMissionManager();
std::shared_ptr<Clans> ResourceManager_GetClans();
std::shared_ptr<Settings> ResourceManager_GetSettings();
SoundManager& ResourceManager_GetSoundManager();
PathsManager& ResourceManager_GetPathsManager();
Unit& ResourceManager_GetUnit(const ResourceID unit_type);
Units& ResourceManager_GetUnits();
TeamClanType ResourceManager_GetClanID(const std::string clan_id);
std::string ResourceManager_GetClanID(const TeamClanType clan_id);
[[nodiscard]] World* ResourceManager_GetActiveWorld();
std::vector<std::filesystem::path> ResourceManager_GetFileList(const std::filesystem::path& folder,
                                                               const std::string& extension);

#define _(key) ResourceManager_GetLanguageEntry(0x##key).c_str()

#endif /* RESOURCE_MANAGER_HPP */
