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

#include "maphashrepair.hpp"

#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <utility>
#include <vector>

#include "hash.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

std::string MapHashRepair_SaveInTransit() {
    json data = json::array();

    for (SmartList<UnitInfo>* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).IsInTransit()) {
                const Point target = (*it).GetInTransitTarget();

                data.push_back(json::array({(*it).GetId(), target.x, target.y}));
            }
        }
    }

    return data.dump();
}

void MapHashRepair_LoadInTransit(const std::string& text) {
    try {
        const json data = json::parse(text);

        if (!data.is_array()) {
            return;
        }

        for (const auto& entry : data) {
            if (entry.is_array() && entry.size() == 3 && entry[0].is_number_integer() && entry[1].is_number_integer() &&
                entry[2].is_number_integer()) {
                const int32_t id = entry[0].get<int32_t>();

                if (id >= 0 && id < 0xFFFF) {
                    UnitInfo* unit = Hash_UnitHash[static_cast<uint16_t>(id)];

                    if (unit) {
                        unit->RestoreInTransit(Point(entry[1].get<int32_t>(), entry[2].get<int32_t>()));
                    }
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("In-transit units of the save file are damaged (%s).", e.what());
    }
}

static void MapHashRepair_Log(const char* reason, UnitInfo* unit, int32_t grid_x, int32_t grid_y) {
    SDL_Log("Map hash: removed %s %s (id %i, team %i, %i hits, own square %i,%i) at %i,%i.", reason,
            ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data(), unit->GetId(), unit->team,
            unit->hits, unit->grid_x + 1, unit->grid_y + 1, grid_x + 1, grid_y + 1);
}

int32_t MapHashRepair_Repair() {
    if (Remote_IsNetworkGame || !ResourceManager_GetSettings()->GetNumericValue("repair_lost_units")) {
        return 0;
    }

    std::set<UnitInfo*> units_in_game;

    for (SmartList<UnitInfo>* list :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits,
          &UnitsManager_GroundCoverUnits, &UnitsManager_ParticleUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            units_in_game.insert(it->Get());
        }
    }

    const std::vector<MapHashEntry> entries = Hash_MapHash.GetEntries();
    std::set<std::pair<UnitInfo*, std::pair<int32_t, int32_t>>> seen;
    int32_t removed = 0;

    for (const auto& entry : entries) {
        UnitInfo* unit = entry.unit.Get();
        const int32_t x = entry.grid_x;
        const int32_t y = entry.grid_y;

        if (!units_in_game.contains(unit)) {
            MapHashRepair_Log("lost", unit, x, y);

            Hash_MapHash.RemoveAt(unit, x, y);
            ++removed;

            continue;
        }

        const int32_t dx = x - unit->grid_x;
        const int32_t dy = y - unit->grid_y;
        bool expected = (dx == 0 && dy == 0) || ((unit->flags & BUILDING) && dx >= 0 && dx <= 1 && dy >= 0 && dy <= 1);

        if (!expected && unit->IsInTransit()) {
            const Point target = unit->GetInTransitTarget();

            expected = target.x == x && target.y == y;
        }

        if (!expected) {
            MapHashRepair_Log("misplaced", unit, x, y);

            Hash_MapHash.RemoveAt(unit, x, y);
            ++removed;

        } else if (!seen.insert({unit, {x, y}}).second) {
            MapHashRepair_Log("duplicate", unit, x, y);

            Hash_MapHash.RemoveAt(unit, x, y);
            ++removed;
        }
    }

    if (removed) {
        SDL_Log("Map hash: %i lost entries removed after loading.", removed);
    }

    return removed;
}
