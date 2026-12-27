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

#ifndef CUSTOMMAPS_HPP
#define CUSTOMMAPS_HPP

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "point.hpp"

/* Custom maps are WRL files found in a "maps" folder next to the settings file, the game executable or the original
 * game data. Each may come with a JSON sidecar of the same name (MYMAP.WRL + MYMAP.json):
 *
 *   {
 *     "title": "My Map",                 (or {"en-US": "My Map", "de-DE": "Meine Karte"})
 *     "description": "Two continents.",  (same forms as title)
 *     "world_type": "green"              (snow, crater, green or desert; picks music, tints and planet picture)
 *   }
 *
 * The 24 original maps keep world indices 0 to 23. Custom maps get indices from CUSTOM_MAPS_WORLD_BASE upwards for
 * the current session only; the settings file remembers a custom map by its file name ("world_custom") and saved
 * games remember it by the SHA-256 of the file plus its file name.
 */

#define CUSTOM_MAPS_ORIGINAL_WORLD_COUNT 24
#define CUSTOM_MAPS_WORLD_BASE CUSTOM_MAPS_ORIGINAL_WORLD_COUNT
#define CUSTOM_MAPS_FOLDER "maps"

enum CustomMapWorldType : int32_t {
    CUSTOM_MAP_WORLD_SNOW,
    CUSTOM_MAP_WORLD_CRATER,
    CUSTOM_MAP_WORLD_GREEN,
    CUSTOM_MAP_WORLD_DESERT,
    CUSTOM_MAP_WORLD_TYPE_COUNT
};

struct CustomMap {
    std::filesystem::path path;
    std::string file_name;
    std::string title;
    std::string description;
    std::string hash;
    int32_t world_type{CUSTOM_MAP_WORLD_GREEN};
    bool world_type_from_sidecar{false};
    Point size;
};

/* Scans the map folders. Keeps the "world" setting pointing at the same custom map when its index changes. */
void CustomMaps_Refresh();

[[nodiscard]] size_t CustomMaps_GetCount();
[[nodiscard]] const CustomMap* CustomMaps_GetMap(size_t index);
[[nodiscard]] std::vector<std::filesystem::path> CustomMaps_GetFolders();

/* World index helpers. A world index is 0-23 for the originals and CUSTOM_MAPS_WORLD_BASE + n for custom map n. */
[[nodiscard]] bool CustomMaps_IsOriginalWorld(int32_t world);
[[nodiscard]] bool CustomMaps_IsCustomWorld(int32_t world);
[[nodiscard]] bool CustomMaps_IsValidWorld(int32_t world);
[[nodiscard]] const CustomMap* CustomMaps_GetMapByWorld(int32_t world);
[[nodiscard]] int32_t CustomMaps_GetWorldType(int32_t world);
[[nodiscard]] std::string CustomMaps_GetWorldTitle(int32_t world);

/* Saved game identity. Originals are stored as the bare SHA-256 as before, custom maps as "<sha256>/<FILE NAME>". */
[[nodiscard]] std::string CustomMaps_GetWorldKey(int32_t world);

/* Resolves a saved world key. Returns the world index or -1 if the map is not available. When only the file name
 * matches (the map was edited after the game was saved), \p name_match_only is set.
 */
[[nodiscard]] int32_t CustomMaps_FindWorldByKey(const std::string& key, bool* name_match_only = nullptr);

/* The file name part of a saved world key, empty for the originals. */
[[nodiscard]] std::string CustomMaps_GetKeyFileName(const std::string& key);

/* The SHA-256 of a WRL file in memory, as in the world keys. */
[[nodiscard]] std::string CustomMaps_GetHash(const std::string& data);

/* Adds a map that is not installed to the user's map folder: \p data is its WRL file, \p key its world key. It keeps
 * its file name unless another map has it. The maps get new world indices, the "world" setting stays on its map.
 *
 * \return the world index, or -1 when the data does not belong to the key, is no valid map or cannot be written
 */
[[nodiscard]] int32_t CustomMaps_Install(const std::string& data, const std::string& key, const std::string& title,
                                         int32_t world_type);

/* Updates the "world" and "world_custom" settings together. */
void CustomMaps_SelectWorld(int32_t world);

/* WRL helpers shared with the menus. */
struct WrlHeader {
    Point size;
    uint16_t layer_count{0};
    uint16_t tile_count{0};
    uint32_t minimap_offset{0};
    uint32_t palette_offset{0};
    uint64_t expected_size{0};
};

/* Reads and checks the header of an open WRL file; leaves the file position undefined. */
[[nodiscard]] bool CustomMaps_ReadWrlHeader(FILE* fp, WrlHeader& header, std::string* error = nullptr);

/* Draws the minimap of a WRL file, scaled to fit and centred in a \p slot_width x \p slot_height area of \p buffer,
 * converted to the active system palette. Returns false if the file cannot be read. A screen that opens over a running
 * game passes false for \p use_animated_colors: the game goes on changing those colors (the water).
 */
[[nodiscard]] bool CustomMaps_DrawMinimap(const std::filesystem::path& path, uint8_t* buffer, int32_t pitch,
                                          int32_t slot_width, int32_t slot_height, bool use_animated_colors = true);

/* Same for a minimap in memory: \p minimap holds a palette index per cell, \p palette 256 RGB triplets (8 bit). */
void CustomMaps_DrawMinimapData(int32_t width, int32_t height, const uint8_t* minimap, const uint8_t* palette,
                                uint8_t* buffer, int32_t pitch, int32_t slot_width, int32_t slot_height,
                                bool use_animated_colors = true);

#endif /* CUSTOMMAPS_HPP */
