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

#ifndef LOADOUT_HPP
#define LOADOUT_HPP

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "resourcetable.hpp"

/* A saved purchase: the units bought on the Purchase Menu with their cargo, and the unit upgrades bought there.
 *
 * Loadouts are JSON files in the "loadouts" folder next to settings.json:
 *
 *   {
 *     "version": 1,
 *     "name": "Tank rush",
 *     "start_gold": 200,                         (for information, the credits available when saved)
 *     "cost": 196,                               (for information, the credits spent)
 *     "units": [
 *       {"type": "CONSTRCT", "cargo": 40, "free": true},   (units the mission hands out for free)
 *       {"type": "TANK", "cargo": 0}
 *     ],
 *     "upgrades": {
 *       "TANK": {"attack": 22, "armor": 8}       (attribute values after the upgrades)
 *     }
 *   }
 *
 * Unit types are the resource names used by the game, attributes are attack, rounds, range, ammo, armor, hits, scan
 * and speed.
 */

#define LOADOUT_FILE_VERSION 1
#define LOADOUT_FOLDER "loadouts"

struct LoadoutUnit {
    ResourceID type{INVALID_ID};
    int32_t cargo{0};
    bool free{false};
};

struct LoadoutUpgrade {
    ResourceID type{INVALID_ID};
    int32_t attribute{0};
    int32_t value{0};
};

struct Loadout {
    std::string name;
    int32_t start_gold{0};
    int32_t cost{0};
    std::vector<LoadoutUnit> units;
    std::vector<LoadoutUpgrade> upgrades;
};

struct LoadoutFile {
    std::filesystem::path path;
    std::string name;
};

/* The attributes that the Purchase Menu can upgrade, in the order of its upgrade controls. */
[[nodiscard]] const std::vector<int32_t>& Loadout_GetUpgradableAttributes();
[[nodiscard]] const char* Loadout_GetAttributeName(int32_t attribute);

[[nodiscard]] std::filesystem::path Loadout_GetFolder();

/* Saved loadouts sorted by name. */
[[nodiscard]] std::vector<LoadoutFile> Loadout_List();

/* The file a loadout of this name is saved to. */
[[nodiscard]] std::filesystem::path Loadout_GetPath(const std::string& name);

[[nodiscard]] bool Loadout_Save(const std::filesystem::path& path, const Loadout& loadout, std::string& error);

/* Reads and checks the file format; whether the loadout fits the current game is checked by the Purchase Menu. */
[[nodiscard]] bool Loadout_Load(const std::filesystem::path& path, Loadout& loadout, std::string& error);

#endif /* LOADOUT_HPP */
