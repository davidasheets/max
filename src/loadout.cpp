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

#include "loadout.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <nlohmann/json.hpp>

#include "resource_manager.hpp"
#include "unitvalues.hpp"

using json = nlohmann::json;

const std::vector<int32_t>& Loadout_GetUpgradableAttributes() {
    static const std::vector<int32_t> attributes{ATTRIB_ATTACK, ATTRIB_ROUNDS, ATTRIB_RANGE, ATTRIB_AMMO,
                                                 ATTRIB_ARMOR,  ATTRIB_HITS,   ATTRIB_SCAN,  ATTRIB_SPEED};

    return attributes;
}

const char* Loadout_GetAttributeName(int32_t attribute) {
    switch (attribute) {
        case ATTRIB_ATTACK:
            return "attack";
        case ATTRIB_ROUNDS:
            return "rounds";
        case ATTRIB_RANGE:
            return "range";
        case ATTRIB_AMMO:
            return "ammo";
        case ATTRIB_ARMOR:
            return "armor";
        case ATTRIB_HITS:
            return "hits";
        case ATTRIB_SCAN:
            return "scan";
        case ATTRIB_SPEED:
            return "speed";
        default:
            return "";
    }
}

static int32_t Loadout_FindAttribute(const std::string& name) {
    for (const auto attribute : Loadout_GetUpgradableAttributes()) {
        if (name == Loadout_GetAttributeName(attribute)) {
            return attribute;
        }
    }

    return -1;
}

static ResourceID Loadout_FindUnitType(const std::string& name) {
    const auto upper = ResourceManager_StringToUpperCase(name);

    for (int32_t i = UNIT_START; i < UNIT_END; ++i) {
        if (upper == ResourceManager_GetResourceID(static_cast<ResourceID>(i))) {
            return static_cast<ResourceID>(i);
        }
    }

    return INVALID_ID;
}

std::filesystem::path Loadout_GetFolder() { return ResourceManager_FilePathGamePref / LOADOUT_FOLDER; }

/* Keeps letters, digits, spaces, '-' and '_' so that any name makes a valid file name on every system. */
static std::string Loadout_FileStem(const std::string& name) {
    std::string stem;

    for (const unsigned char c : name) {
        if (std::isalnum(c) || c == '-' || c == '_') {
            stem += static_cast<char>(c);

        } else if ((c == ' ' || c >= 0x80) && !stem.empty() && stem.back() != '_') {
            stem += '_';
        }
    }

    while (!stem.empty() && stem.back() == '_') {
        stem.pop_back();
    }

    if (stem.empty()) {
        stem = "loadout";
    }

    return stem.substr(0, 60);
}

std::filesystem::path Loadout_GetPath(const std::string& name) {
    const auto folder = Loadout_GetFolder();
    const auto stem = ResourceManager_StringToLowerCase(Loadout_FileStem(name));

    /* reuse an existing file of the same name in any letter case */
    for (const auto& file : Loadout_List()) {
        if (ResourceManager_StringToLowerCase(file.path.stem().string()) == stem) {
            return file.path;
        }
    }

    return folder / (Loadout_FileStem(name) + ".json");
}

std::vector<LoadoutFile> Loadout_List() {
    std::vector<LoadoutFile> files;
    std::error_code ec;

    for (const auto& entry : std::filesystem::directory_iterator(Loadout_GetFolder(), ec)) {
        if (!entry.is_regular_file(ec) ||
            ResourceManager_StringToLowerCase(entry.path().extension().string()) != ".json") {
            continue;
        }

        LoadoutFile file{entry.path(), entry.path().stem().string()};

        try {
            std::ifstream fs(entry.path());
            const json data = json::parse(fs);

            if (data.contains("name") && data["name"].is_string() && !data["name"].get<std::string>().empty()) {
                file.name = data["name"].get<std::string>();
            }

        } catch (const std::exception&) {
            /* listed under its file name, loading it reports the problem */
        }

        files.push_back(std::move(file));
    }

    std::sort(files.begin(), files.end(), [](const LoadoutFile& a, const LoadoutFile& b) {
        return ResourceManager_StringToLowerCase(a.name) < ResourceManager_StringToLowerCase(b.name);
    });

    return files;
}

bool Loadout_Save(const std::filesystem::path& path, const Loadout& loadout, std::string& error) {
    json data;

    data["version"] = LOADOUT_FILE_VERSION;
    data["name"] = loadout.name;
    data["start_gold"] = loadout.start_gold;
    data["cost"] = loadout.cost;
    data["units"] = json::array();

    for (const auto& unit : loadout.units) {
        json entry;

        entry["type"] = ResourceManager_GetResourceID(unit.type);
        entry["cargo"] = unit.cargo;

        if (unit.free) {
            entry["free"] = true;
        }

        data["units"].push_back(entry);
    }

    data["upgrades"] = json::object();

    for (const auto& upgrade : loadout.upgrades) {
        data["upgrades"][ResourceManager_GetResourceID(upgrade.type)][Loadout_GetAttributeName(upgrade.attribute)] =
            upgrade.value;
    }

    std::error_code ec;

    std::filesystem::create_directories(path.parent_path(), ec);

    std::ofstream fs(path);

    if (!fs) {
        error = std::format("cannot write {}", path.string());

        return false;
    }

    fs << data.dump(1, '\t') << std::endl;

    if (!fs) {
        error = std::format("cannot write {}", path.string());

        return false;
    }

    SDL_Log("Loadout: saved %s.", path.string().c_str());

    return true;
}

bool Loadout_Load(const std::filesystem::path& path, Loadout& loadout, std::string& error) {
    json data;

    try {
        std::ifstream fs(path);

        if (!fs) {
            error = std::format("cannot open {}", path.filename().string());

            return false;
        }

        data = json::parse(fs);

    } catch (const std::exception& e) {
        error = std::format("{} is not a valid JSON file ({})", path.filename().string(), e.what());

        return false;
    }

    try {
        if (!data.is_object() || !data.contains("version") || !data["version"].is_number_integer()) {
            error = "the file has no version number";

            return false;
        }

        if (data["version"].get<int32_t>() > LOADOUT_FILE_VERSION) {
            error = "the file was made by a newer version of the game";

            return false;
        }

        loadout = {};
        loadout.name = data.value("name", path.stem().string());
        loadout.start_gold = data.value("start_gold", 0);
        loadout.cost = data.value("cost", 0);

        if (data.contains("units")) {
            if (!data["units"].is_array()) {
                error = "\"units\" is not a list";

                return false;
            }

            for (const auto& entry : data["units"]) {
                LoadoutUnit unit;
                const std::string type_name = entry.value("type", "");

                unit.type = Loadout_FindUnitType(type_name);

                if (unit.type == INVALID_ID) {
                    error = std::format("unknown unit type \"{}\"", type_name);

                    return false;
                }

                unit.cargo = entry.value("cargo", 0);
                unit.free = entry.value("free", false);

                loadout.units.push_back(unit);
            }
        }

        if (data.contains("upgrades")) {
            if (!data["upgrades"].is_object()) {
                error = "\"upgrades\" is not an object";

                return false;
            }

            for (const auto& [type_name, attributes] : data["upgrades"].items()) {
                const ResourceID type = Loadout_FindUnitType(type_name);

                if (type == INVALID_ID) {
                    error = std::format("unknown unit type \"{}\"", type_name);

                    return false;
                }

                if (!attributes.is_object()) {
                    error = std::format("the upgrades of {} are not an object", type_name);

                    return false;
                }

                for (const auto& [attribute_name, value] : attributes.items()) {
                    const int32_t attribute = Loadout_FindAttribute(attribute_name);

                    if (attribute < 0 || !value.is_number_integer()) {
                        error = std::format("unknown upgrade \"{}\" of {}", attribute_name, type_name);

                        return false;
                    }

                    loadout.upgrades.push_back({type, attribute, value.get<int32_t>()});
                }
            }
        }

    } catch (const std::exception& e) {
        error = std::format("the file has an unexpected layout ({})", e.what());

        return false;
    }

    return true;
}
