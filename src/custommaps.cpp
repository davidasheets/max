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

#include "custommaps.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <string_view>

#include "atomicfile.hpp"
#include "color.h"
#include "gfx.hpp"
#include "grbuf.h"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "sha2.h"
#include "window_manager.hpp"

using json = nlohmann::json;

static constexpr int32_t CustomMaps_MinMapSize{16};
static constexpr int32_t CustomMaps_MaxMapSize{256};
static constexpr uint32_t CustomMaps_PaletteBytes{PALETTE_SIZE * PALETTE_STRIDE};
static constexpr uint32_t CustomMaps_TileBytes{GFX_MAP_TILE_SIZE * GFX_MAP_TILE_SIZE};

static std::vector<CustomMap> CustomMaps_Maps;
static bool CustomMaps_ReferencePalettesLoaded{false};
static std::array<std::vector<uint8_t>, CUSTOM_MAPS_ORIGINAL_WORLD_COUNT> CustomMaps_ReferencePalettes;

static constexpr std::array<std::string_view, CUSTOM_MAP_WORLD_TYPE_COUNT> CustomMaps_WorldTypeNames{
    "snow", "crater", "green", "desert"};

static std::string CustomMaps_FinishHash(sha256_ctx& ctx) {
    uint8_t digest[SHA256_DIGEST_SIZE];
    char hex_digest[SHA256_DIGEST_SIZE * 2 + 1];

    sha256_final(&ctx, digest);

    for (size_t i = 0; i < sizeof(digest); ++i) {
        snprintf(hex_digest + (i * 2), 3, "%02x", digest[i]);
    }

    return std::string(hex_digest, SHA256_DIGEST_SIZE * 2);
}

static std::string CustomMaps_Sha256File(const std::filesystem::path& path) {
    FILE* fp = fopen(path.string().c_str(), "rb");

    if (!fp) {
        return "";
    }

    uint8_t data[4096];
    sha256_ctx ctx;
    size_t data_read;

    sha256_init(&ctx);

    while ((data_read = fread(data, sizeof(uint8_t), sizeof(data), fp)) != 0) {
        sha256_update(&ctx, data, data_read);
    }

    fclose(fp);

    return CustomMaps_FinishHash(ctx);
}

std::string CustomMaps_GetHash(const std::string& data) {
    sha256_ctx ctx;

    sha256_init(&ctx);
    sha256_update(&ctx, reinterpret_cast<const uint8_t*>(data.data()), data.size());

    return CustomMaps_FinishHash(ctx);
}

bool CustomMaps_ReadWrlHeader(FILE* fp, WrlHeader& header, std::string* error) {
    auto fail = [error](const std::string& reason) {
        if (error) {
            *error = reason;
        }

        return false;
    };

    char magic[3];
    int16_t dimensions[2];

    if (fseek(fp, 0, SEEK_END) != 0) {
        return fail("cannot seek");
    }

    const long file_size = ftell(fp);

    if (file_size < 0 || fseek(fp, 0, SEEK_SET) != 0) {
        return fail("cannot seek");
    }

    if (fread(magic, sizeof(magic), 1, fp) != 1 || fread(&header.layer_count, sizeof(uint16_t), 1, fp) != 1) {
        return fail("file too short");
    }

    if (header.layer_count != 1) {
        return fail(std::format("unsupported layer count {}", header.layer_count));
    }

    if (fread(dimensions, sizeof(dimensions), 1, fp) != 1) {
        return fail("file too short");
    }

    if (dimensions[0] < CustomMaps_MinMapSize || dimensions[0] > CustomMaps_MaxMapSize ||
        dimensions[1] < CustomMaps_MinMapSize || dimensions[1] > CustomMaps_MaxMapSize) {
        return fail(std::format("unsupported map size {} x {}", dimensions[0], dimensions[1]));
    }

    header.size = Point(dimensions[0], dimensions[1]);

    const uint32_t cell_count = static_cast<uint32_t>(header.size.x) * header.size.y;

    header.minimap_offset = 3 + sizeof(uint16_t) + 4 * header.layer_count;

    if (fseek(fp, header.minimap_offset + cell_count * 3, SEEK_SET) != 0 ||
        fread(&header.tile_count, sizeof(uint16_t), 1, fp) != 1) {
        return fail("file too short");
    }

    if (header.tile_count == 0) {
        return fail("no tiles");
    }

    header.palette_offset = header.minimap_offset + cell_count * 3 + sizeof(uint16_t) +
                            static_cast<uint32_t>(header.tile_count) * CustomMaps_TileBytes;
    header.expected_size = static_cast<uint64_t>(header.palette_offset) + CustomMaps_PaletteBytes + header.tile_count;

    if (static_cast<uint64_t>(file_size) < header.expected_size) {
        return fail(std::format("file is {} bytes, expected {}", file_size, header.expected_size));
    }

    return true;
}

/* Full check of a custom map: every cell must use an existing tile and every pass table entry must be a known
 * surface type, otherwise the game would read past its buffers.
 */
static bool CustomMaps_ValidateWrl(FILE* fp, const WrlHeader& header, std::string& error) {
    const uint32_t cell_count = static_cast<uint32_t>(header.size.x) * header.size.y;
    std::vector<uint16_t> tile_ids(cell_count);
    std::vector<uint8_t> pass_table(header.tile_count);

    if (fseek(fp, header.minimap_offset + cell_count, SEEK_SET) != 0 ||
        fread(tile_ids.data(), sizeof(uint16_t), cell_count, fp) != cell_count) {
        error = "cannot read tile map";
        return false;
    }

    for (const auto tile_id : tile_ids) {
        if (tile_id >= header.tile_count) {
            error = std::format("tile {} used but only {} tiles stored", tile_id, header.tile_count);
            return false;
        }
    }

    if (fseek(fp, header.palette_offset + CustomMaps_PaletteBytes, SEEK_SET) != 0 ||
        fread(pass_table.data(), sizeof(uint8_t), header.tile_count, fp) != header.tile_count) {
        error = "cannot read pass table";
        return false;
    }

    for (const auto pass : pass_table) {
        if (pass > 3) {
            error = std::format("unknown terrain type {} in pass table", pass);
            return false;
        }
    }

    return true;
}

static bool CustomMaps_ReadPalette(FILE* fp, std::vector<uint8_t>& palette) {
    WrlHeader header;

    if (!CustomMaps_ReadWrlHeader(fp, header)) {
        return false;
    }

    palette.resize(CustomMaps_PaletteBytes);

    return fseek(fp, header.palette_offset, SEEK_SET) == 0 &&
           fread(palette.data(), sizeof(uint8_t), palette.size(), fp) == palette.size();
}

static void CustomMaps_LoadReferencePalettes() {
    if (CustomMaps_ReferencePalettesLoaded) {
        return;
    }

    CustomMaps_ReferencePalettesLoaded = true;

    for (int32_t i = 0; i < CUSTOM_MAPS_ORIGINAL_WORLD_COUNT; ++i) {
        FILE* fp = ResourceManager_OpenFileResource(static_cast<ResourceID>(SNOW_1 + i), ResourceType_GameData);

        if (fp) {
            if (!CustomMaps_ReadPalette(fp, CustomMaps_ReferencePalettes[i])) {
                CustomMaps_ReferencePalettes[i].clear();
            }

            fclose(fp);
        }
    }
}

/* Maps without a sidecar take the world type of the original map with the closest palette. Maps made from an
 * original's tile set share its palette exactly.
 */
static int32_t CustomMaps_GuessWorldType(FILE* fp) {
    std::vector<uint8_t> palette;
    int32_t best_type = CUSTOM_MAP_WORLD_GREEN;
    uint64_t best_distance = UINT64_MAX;

    if (!CustomMaps_ReadPalette(fp, palette)) {
        return best_type;
    }

    CustomMaps_LoadReferencePalettes();

    for (int32_t i = 0; i < CUSTOM_MAPS_ORIGINAL_WORLD_COUNT; ++i) {
        const auto& reference = CustomMaps_ReferencePalettes[i];

        if (reference.size() != palette.size()) {
            continue;
        }

        uint64_t distance = 0;

        for (size_t j = 0; j < palette.size(); ++j) {
            distance += static_cast<uint64_t>(std::abs(static_cast<int32_t>(palette[j]) - reference[j]));
        }

        if (distance < best_distance) {
            best_distance = distance;
            best_type = i / 6;
        }
    }

    return best_type;
}

static std::string CustomMaps_LocalizedString(const json& value) {
    if (value.is_string()) {
        return value.get<std::string>();
    }

    if (value.is_object()) {
        const auto language = ResourceManager_GetSettings()->GetStringValue("language");

        for (const auto& key : {language, std::string("en-US")}) {
            auto it = value.find(key);

            if (it != value.end() && it->is_string()) {
                return it->get<std::string>();
            }
        }

        for (const auto& [key, entry] : value.items()) {
            if (entry.is_string()) {
                return entry.get<std::string>();
            }
        }
    }

    return "";
}

static int32_t CustomMaps_ParseWorldType(const json& value) {
    if (value.is_number_integer()) {
        const int32_t type = value.get<int32_t>();

        return (type >= 0 && type < CUSTOM_MAP_WORLD_TYPE_COUNT) ? type : -1;
    }

    if (value.is_string()) {
        const auto name = ResourceManager_StringToLowerCase(value.get<std::string>());
        for (int32_t i = 0; i < CUSTOM_MAP_WORLD_TYPE_COUNT; ++i) {
            if (name == CustomMaps_WorldTypeNames[i]) {
                return i;
            }
        }
    }

    return -1;
}

static std::filesystem::path CustomMaps_FindSidecar(const std::filesystem::path& wrl_path) {
    const auto stem = ResourceManager_StringToLowerCase(wrl_path.stem().string());
    std::error_code ec;

    for (const auto& entry : std::filesystem::directory_iterator(wrl_path.parent_path(), ec)) {
        if (entry.is_regular_file(ec) &&
            ResourceManager_StringToLowerCase(entry.path().extension().string()) == ".json" &&
            ResourceManager_StringToLowerCase(entry.path().stem().string()) == stem) {
            return entry.path();
        }
    }

    return {};
}

static void CustomMaps_ReadSidecar(CustomMap& map) {
    const auto sidecar = CustomMaps_FindSidecar(map.path);

    if (sidecar.empty()) {
        return;
    }

    try {
        std::ifstream fs(sidecar);
        json data = json::parse(fs);

        if (data.contains("title")) {
            const auto title = CustomMaps_LocalizedString(data["title"]);

            if (!title.empty()) {
                map.title = title;
            }
        }

        if (data.contains("description")) {
            map.description = CustomMaps_LocalizedString(data["description"]);
        }

        if (data.contains("world_type")) {
            const int32_t type = CustomMaps_ParseWorldType(data["world_type"]);

            if (type >= 0) {
                map.world_type = type;
                map.world_type_from_sidecar = true;

            } else {
                SDL_Log("Custom maps: %s has an unknown world_type, expected snow, crater, green or desert.",
                        sidecar.string().c_str());
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Custom maps: cannot read %s: %s", sidecar.string().c_str(), e.what());
    }
}

static std::string CustomMaps_DefaultTitle(const std::filesystem::path& path) {
    std::string title = path.stem().string();

    std::replace(title.begin(), title.end(), '_', ' ');

    /* "FROST RING" reads better as "Frost Ring" */
    if (std::none_of(title.begin(), title.end(), [](unsigned char c) { return std::islower(c); })) {
        bool word_start = true;

        for (auto& c : title) {
            const auto letter = static_cast<unsigned char>(c);

            c = static_cast<char>(word_start ? std::toupper(letter) : std::tolower(letter));
            word_start = c == ' ';
        }
    }

    return title;
}

static bool CustomMaps_LoadMap(const std::filesystem::path& path, CustomMap& map) {
    FILE* fp = fopen(path.string().c_str(), "rb");

    if (!fp) {
        SDL_Log("Custom maps: cannot open %s.", path.string().c_str());
        return false;
    }

    WrlHeader header;
    std::string error;

    bool valid = CustomMaps_ReadWrlHeader(fp, header, &error) && CustomMaps_ValidateWrl(fp, header, error);

    if (valid) {
        map.path = path;
        map.file_name = path.filename().string();
        map.title = CustomMaps_DefaultTitle(path);
        map.size = header.size;
        map.world_type = CustomMaps_GuessWorldType(fp);

    } else {
        SDL_Log("Custom maps: skipped %s: %s.", path.string().c_str(), error.c_str());
    }

    fclose(fp);

    if (valid) {
        CustomMaps_ReadSidecar(map);
        map.hash = CustomMaps_Sha256File(path);
        valid = !map.hash.empty();
    }

    return valid;
}

std::vector<std::filesystem::path> CustomMaps_GetFolders() {
    std::vector<std::filesystem::path> folders;

    for (const auto& base :
         {ResourceManager_FilePathGamePref, ResourceManager_FilePathGameBase, ResourceManager_FilePathGameData}) {
        if (base.empty()) {
            continue;
        }

        const auto folder = (base / CUSTOM_MAPS_FOLDER).lexically_normal();
        std::error_code ec;
        const auto canonical = std::filesystem::weakly_canonical(folder, ec);
        const auto& key = ec ? folder : canonical;

        if (std::find(folders.begin(), folders.end(), key) == folders.end()) {
            folders.push_back(key);
        }
    }

    return folders;
}

void CustomMaps_Refresh() {
    const auto settings = ResourceManager_GetSettings();
    const int32_t world = settings->GetNumericValue("world");
    std::string selected = settings->GetStringValue("world_custom");

    if (const auto map = CustomMaps_GetMapByWorld(world)) {
        selected = map->file_name;
    }

    CustomMaps_Maps.clear();

    /* create the user's map folder so that it is easy to find */
    if (!ResourceManager_FilePathGamePref.empty()) {
        std::error_code ec;

        std::filesystem::create_directories(ResourceManager_FilePathGamePref / CUSTOM_MAPS_FOLDER, ec);
    }

    for (const auto& folder : CustomMaps_GetFolders()) {
        std::error_code ec;

        if (!std::filesystem::is_directory(folder, ec)) {
            continue;
        }

        std::vector<std::filesystem::path> files;

        for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
            if (entry.is_regular_file(ec) &&
                ResourceManager_StringToLowerCase(entry.path().extension().string()) == ".wrl") {
                files.push_back(entry.path());
            }
        }

        std::sort(files.begin(), files.end());

        for (const auto& path : files) {
            const auto name = ResourceManager_StringToLowerCase(path.filename().string());

            if (std::any_of(CustomMaps_Maps.begin(), CustomMaps_Maps.end(), [&name](const CustomMap& map) {
                    return ResourceManager_StringToLowerCase(map.file_name) == name;
                })) {
                SDL_Log("Custom maps: %s ignored, a map with the same file name was found first.",
                        path.string().c_str());
                continue;
            }

            CustomMap map;

            if (CustomMaps_LoadMap(path, map)) {
                CustomMaps_Maps.push_back(std::move(map));
            }
        }
    }

    std::stable_sort(CustomMaps_Maps.begin(), CustomMaps_Maps.end(), [](const CustomMap& a, const CustomMap& b) {
        return ResourceManager_StringToLowerCase(a.title) < ResourceManager_StringToLowerCase(b.title);
    });

    SDL_Log("Custom maps: %u found.", static_cast<uint32_t>(CustomMaps_Maps.size()));

    /* keep the setting on the same map, or fall back to the first original */
    if (!selected.empty()) {
        const auto lower = ResourceManager_StringToLowerCase(selected);
        int32_t found = -1;

        for (size_t i = 0; i < CustomMaps_Maps.size(); ++i) {
            if (ResourceManager_StringToLowerCase(CustomMaps_Maps[i].file_name) == lower) {
                found = static_cast<int32_t>(i);
                break;
            }
        }

        if (found >= 0) {
            CustomMaps_SelectWorld(CUSTOM_MAPS_WORLD_BASE + found);

        } else {
            SDL_Log("Custom maps: selected map %s is no longer available.", selected.c_str());
            CustomMaps_SelectWorld(CustomMaps_IsOriginalWorld(world) ? world : 0);
        }

    } else if (!CustomMaps_IsOriginalWorld(world)) {
        CustomMaps_SelectWorld(0);
    }
}

size_t CustomMaps_GetCount() { return CustomMaps_Maps.size(); }

const CustomMap* CustomMaps_GetMap(size_t index) {
    return index < CustomMaps_Maps.size() ? &CustomMaps_Maps[index] : nullptr;
}

bool CustomMaps_IsOriginalWorld(int32_t world) { return world >= 0 && world < CUSTOM_MAPS_ORIGINAL_WORLD_COUNT; }

bool CustomMaps_IsCustomWorld(int32_t world) {
    return world >= CUSTOM_MAPS_WORLD_BASE &&
           static_cast<size_t>(world - CUSTOM_MAPS_WORLD_BASE) < CustomMaps_Maps.size();
}

bool CustomMaps_IsValidWorld(int32_t world) {
    return CustomMaps_IsOriginalWorld(world) || CustomMaps_IsCustomWorld(world);
}

const CustomMap* CustomMaps_GetMapByWorld(int32_t world) {
    return CustomMaps_IsCustomWorld(world) ? &CustomMaps_Maps[world - CUSTOM_MAPS_WORLD_BASE] : nullptr;
}

int32_t CustomMaps_GetWorldType(int32_t world) {
    if (const auto map = CustomMaps_GetMapByWorld(world)) {
        return map->world_type;
    }

    return CustomMaps_IsOriginalWorld(world) ? world / 6 : CUSTOM_MAP_WORLD_SNOW;
}

std::string CustomMaps_GetWorldTitle(int32_t world) {
    if (const auto map = CustomMaps_GetMapByWorld(world)) {
        return map->title;
    }

    const char* names[CUSTOM_MAPS_ORIGINAL_WORLD_COUNT] = {
        _(e43b), _(f588), _(c78b), _(895d), _(5f5f), _(e7b2), _(f3fe), _(8524), _(4bb8), _(f408), _(0935), _(7303),
        _(94ef), _(c46c), _(48ac), _(275a), _(ea47), _(fcf0), _(6426), _(7ea8), _(386d), _(41e5), _(bbcb), _(ba99)};

    return CustomMaps_IsOriginalWorld(world) ? names[world] : "";
}

/* Same table as the hash keys of saved games, kept here so that the custom map lookup can tell originals apart. */
static constexpr std::string_view CustomMaps_OriginalHashes[CUSTOM_MAPS_ORIGINAL_WORLD_COUNT] = {
    "c3f5c757d02197efab583091287a046b4b8991f2f0634281a7dd300d5fb365b0",
    "e90592f415271319fa53e8ec3605b4ff6abfc55915e938a91eedfea3d3ea9172",
    "a625d409ca1d5cd24cdeed165813e5b79c538b123491791016372492f5106801",
    "a6367393db48e1621d5ac247c4c4b2aac07885317f3ca40d0f12b81a28596f2e",
    "11a9255e65af53b6438803d0aef4ca96ed9d57575da3cf13779838ccda25a6e9",
    "d86feaba2d0af91065030a7aad2e206c3e2d26f780074ad436a84a5f7de226ee",
    "1c7fd2dbf663bd59e44b805d4eefe01679e25ffea8eb68337adfca5ec6eba7c6",
    "f18045f9dd315bb2c91dce05efb196924f9fcdd64a873482b997c432af1a9b12",
    "91b3ed80b33560e0e14c61120a6bb9ef7d2dfa44a159c130ea78f944cb5b9c64",
    "3749ceabc5b53aa3e7126d8751479725786d93fc800cf4b3e59b32d22dd301bd",
    "2646e4c177bccf19e88a78365f18fda48e06c0f8e0aa62ebd442b6ab2de646e1",
    "f2a2b010c280a8a73f0a7e6af549eb318b7b981463c366a7511a4725a138d393",
    "fad64e38a8c405afd9dfe8a905e2b4d167c671d02f4422500f300175b839c321",
    "4663efd15a19949ffd6fb0f2b7a23475494d54c51c670f500ec5c0b5c0a95645",
    "fa3da4a51d99e9a69e28de3aadb984789a8f79016a1c286971fc2e8340e0b6b0",
    "dbcfc4495334640776e6a0b1776651f904583aa87f193a43436e6b1f04635241",
    "315a11f6a4cc9cf6066a9cba9f84fb2dde7df9ad3b3025779d06268f8938dcc8",
    "f1fcedbc7be8571ffad83133711a8d267ffa07d05b207dc8e0e9353e05e34204",
    "2a1e65b4e9d95c6edc3f6da12d85c1d801df860fac562bc60f612c6fc2087ad8",
    "ef341cff54196289740ea3156423897b0a4135741d8214f8c1104cba3ba7f37a",
    "5877fc3c584558330683909b0ec153712e25f3337e975b590a0cacca3d8b4c7a",
    "5a6ac1733af876ed603d076f03106ac0a46977d43dc29d8c2885684ab3269b30",
    "33771f1cd7b3b321dca8667976f3e1fcadbf9c2c978e509fda1819291f0cf80c",
    "ddcba1014d11165e219d17396457a640376b22ca099525264fc7f3a509a138e9",
};

std::string CustomMaps_GetWorldKey(int32_t world) {
    if (CustomMaps_IsOriginalWorld(world)) {
        return std::string(CustomMaps_OriginalHashes[world]);
    }

    if (const auto map = CustomMaps_GetMapByWorld(world)) {
        return map->hash + "/" + map->file_name;
    }

    return "";
}

std::string CustomMaps_GetKeyFileName(const std::string& key) {
    const auto separator = key.find('/');

    return separator == std::string::npos ? std::string() : key.substr(separator + 1);
}

int32_t CustomMaps_FindWorldByKey(const std::string& key, bool* name_match_only) {
    const auto separator = key.find('/');
    const auto hash = key.substr(0, separator);
    const auto file_name = ResourceManager_StringToLowerCase(CustomMaps_GetKeyFileName(key));

    if (name_match_only) {
        *name_match_only = false;
    }

    for (int32_t i = 0; i < CUSTOM_MAPS_ORIGINAL_WORLD_COUNT; ++i) {
        if (CustomMaps_OriginalHashes[i] == hash) {
            return i;
        }
    }

    for (size_t i = 0; i < CustomMaps_Maps.size(); ++i) {
        if (CustomMaps_Maps[i].hash == hash) {
            return CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);
        }
    }

    if (!file_name.empty()) {
        for (size_t i = 0; i < CustomMaps_Maps.size(); ++i) {
            if (ResourceManager_StringToLowerCase(CustomMaps_Maps[i].file_name) == file_name) {
                if (name_match_only) {
                    *name_match_only = true;
                }

                return CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);
            }
        }
    }

    return -1;
}

/* a file name for the map folder, whatever the key says, that no installed map and no other file has */
static std::filesystem::path CustomMaps_GetFreePath(const std::filesystem::path& folder, const std::string& key) {
    std::string stem = CustomMaps_GetKeyFileName(key);

    if (const auto extension = stem.rfind('.'); extension != std::string::npos) {
        stem.resize(extension);
    }

    for (char& character : stem) {
        if (static_cast<uint8_t>(character) < ' ' ||
            std::string_view("<>:\"/\\|?*.").find(character) != std::string_view::npos) {
            character = '_';
        }
    }

    if (stem.empty()) {
        stem = "MAP";
    }

    for (int32_t i = 1;; ++i) {
        const std::string name = (i == 1 ? stem : stem + "_" + std::to_string(i)) + ".WRL";
        const std::string lower = ResourceManager_StringToLowerCase(name);
        const auto path = folder / name;
        std::error_code ec;

        if (!std::filesystem::exists(path, ec) &&
            !std::filesystem::exists(std::filesystem::path(path).replace_extension(".json"), ec) &&
            std::none_of(CustomMaps_Maps.begin(), CustomMaps_Maps.end(), [&lower](const CustomMap& map) {
                return ResourceManager_StringToLowerCase(map.file_name) == lower;
            })) {
            return path;
        }
    }
}

int32_t CustomMaps_Install(const std::string& data, const std::string& key, const std::string& title,
                           int32_t world_type) {
    const auto folders = CustomMaps_GetFolders();
    const std::string hash = CustomMaps_GetHash(data);

    if (folders.empty() || key.substr(0, key.find('/')) != hash) {
        return -1;
    }

    const auto path = CustomMaps_GetFreePath(folders.front(), key);
    const auto sidecar_path = std::filesystem::path(path).replace_extension(".json");
    nlohmann::ordered_json sidecar;
    std::string error;
    std::error_code ec;

    sidecar["title"] = title;

    if (world_type >= 0 && world_type < CUSTOM_MAP_WORLD_TYPE_COUNT) {
        sidecar["world_type"] = CustomMaps_WorldTypeNames[world_type];
    }

    std::filesystem::create_directories(folders.front(), ec);

    const std::string sidecar_text = sidecar.dump(1, '\t', false, json::error_handler_t::replace) + "\n";

    if (AtomicFile_WriteText(path, data, error) && AtomicFile_WriteText(sidecar_path, sidecar_text, error)) {
        CustomMaps_Refresh();

        for (size_t i = 0; i < CustomMaps_Maps.size(); ++i) {
            if (CustomMaps_Maps[i].hash == hash) {
                SDL_Log("Custom maps: %s added.", path.string().c_str());

                return CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);
            }
        }

        error = "no valid map";
    }

    SDL_Log("Custom maps: %s cannot be added: %s.", path.string().c_str(), error.c_str());

    std::filesystem::remove(path, ec);
    std::filesystem::remove(sidecar_path, ec);

    return -1;
}

void CustomMaps_SelectWorld(int32_t world) {
    const auto settings = ResourceManager_GetSettings();

    if (const auto map = CustomMaps_GetMapByWorld(world)) {
        settings->SetNumericValue("world", world);
        settings->SetStringValue("world_custom", map->file_name);

    } else {
        settings->SetNumericValue("world", CustomMaps_IsOriginalWorld(world) ? world : 0);
        settings->SetStringValue("world_custom", "");
    }
}

void CustomMaps_DrawMinimapData(int32_t width, int32_t height, const uint8_t* minimap, const uint8_t* palette,
                                uint8_t* buffer, int32_t pitch, int32_t slot_width, int32_t slot_height,
                                bool use_animated_colors) {
    uint8_t color_map[PALETTE_SIZE];

    WindowManager_ColorPalette = Color_GetColorPalette();

    for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
        color_map[i] = Color_MapColor(WindowManager_ColorPalette, palette[i * PALETTE_STRIDE] / 4,
                                      palette[i * PALETTE_STRIDE + 1] / 4, palette[i * PALETTE_STRIDE + 2] / 4,
                                      use_animated_colors);
    }

    /* keep the aspect ratio of the map */
    int32_t draw_width = slot_width;
    int32_t draw_height = slot_height;

    if (width * slot_height > height * slot_width) {
        draw_height = std::max(1, height * slot_width / width);

    } else {
        draw_width = std::max(1, width * slot_height / height);
    }

    const int32_t off_x = (slot_width - draw_width) / 2;
    const int32_t off_y = (slot_height - draw_height) / 2;
    uint8_t* destination = &buffer[off_y * pitch + off_x];

    if (draw_width == width && draw_height == height) {
        buf_to_buf(const_cast<uint8_t*>(minimap), width, height, width, destination, pitch);

    } else {
        cscale(const_cast<uint8_t*>(minimap), width, height, width, destination, draw_width, draw_height, pitch);
    }

    for (int32_t y = 0; y < draw_height; ++y) {
        for (int32_t x = 0; x < draw_width; ++x) {
            destination[y * pitch + x] = color_map[destination[y * pitch + x]];
        }
    }
}

bool CustomMaps_DrawMinimap(const std::filesystem::path& path, uint8_t* buffer, int32_t pitch, int32_t slot_width,
                            int32_t slot_height, bool use_animated_colors) {
    FILE* fp = fopen(path.string().c_str(), "rb");

    if (!fp) {
        return false;
    }

    WrlHeader header;
    bool result = CustomMaps_ReadWrlHeader(fp, header);

    if (result) {
        const int32_t width = header.size.x;
        const int32_t height = header.size.y;
        auto minimap = std::make_unique<uint8_t[]>(width * height);
        uint8_t palette[CustomMaps_PaletteBytes];

        result = fseek(fp, header.minimap_offset, SEEK_SET) == 0 &&
                 fread(minimap.get(), sizeof(uint8_t), width * height, fp) == static_cast<size_t>(width * height) &&
                 fseek(fp, header.palette_offset, SEEK_SET) == 0 &&
                 fread(palette, sizeof(uint8_t), sizeof(palette), fp) == sizeof(palette);

        if (result) {
            CustomMaps_DrawMinimapData(width, height, minimap.get(), palette, buffer, pitch, slot_width, slot_height,
                                       use_animated_colors);
        }
    }

    fclose(fp);

    return result;
}
