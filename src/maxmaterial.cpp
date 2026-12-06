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

#include "maxmaterial.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>

#include "access.hpp"
#include "aieconomy.hpp"
#include "complex.hpp"
#include "remote.hpp"
#include "survey.hpp"
#include "teamunits.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

bool MaxMaterial_IsWorkingMine(UnitInfo& unit, const Complex* complex) {
    return unit.GetComplex() == complex && UnitsManager_IsMiningStation(unit.GetUnitType()) &&
           unit.GetOrder() != ORDER_POWER_OFF && unit.GetOrder() != ORDER_DISABLE && unit.GetOrder() != ORDER_IDLE;
}

bool MaxMaterial_IsComputerMaterialFirst(const Complex* complex);

/* the fuel the buildings of the complex burn a turn, as the allocation screen shows it; a computer player with Material
 * priority mines one power generator's fuel more while its buildings burn any, so that the next generator its
 * production manager switches on does not leave the complex short (the player's Max Material mines the exact need)
 */
int32_t MaxMaterial_GetFuelNeed(Complex* complex) {
    Cargo usage;

    complex->GetCargoMinable(usage);

    int32_t need = std::max<int32_t>(usage.fuel, 0);

    if (need > 0 && MaxMaterial_IsComputerMaterialFirst(complex)) {
        need += Cargo_GetFuelConsumptionRate(POWGEN);
    }

    return need;
}

/* the fuel need and the working mines, to see whether anything changed since the last allocation */
int64_t MaxMaterial_GetSignature(Complex* complex) {
    uint64_t signature = static_cast<uint64_t>(MaxMaterial_GetFuelNeed(complex));

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if (MaxMaterial_IsWorkingMine(*it, complex)) {
            signature = signature * 131u + static_cast<uint64_t>((*it).GetId()) + 1u;
        }
    }

    return static_cast<int64_t>(signature & 0x7FFFFFFFFFFFFFFFull);
}

bool MaxMaterial_Maintaining{false};

/* a computer player with the AI economy value Material priority keeps all its complexes on Max Material */
bool MaxMaterial_IsComputerMaterialFirst(const Complex* complex) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetComplex() == complex) {
            const uint16_t team = (*it).team;

            return UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_COMPUTER &&
                   AiEconomy_Get(team, AI_ECONOMY_MATERIAL_PRIORITY) != 0;
        }
    }

    return false;
}

}  // namespace

bool MaxMaterial_Allocate(Complex* complex) {
    std::vector<UnitInfo*> units;
    std::vector<MaxMaterialMine> mines;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if (MaxMaterial_IsWorkingMine(*it, complex)) {
            int16_t raw;
            int16_t fuel;
            int16_t gold;
            MaxMaterialMine mine;

            Survey_GetResourcesInArea((*it).grid_x, (*it).grid_y, UnitsManager_GetMiningRadius((*it).GetUnitType()), 16,
                                      &raw, &gold, &fuel, true, (*it).team);

            mine.raw_max = raw;
            mine.fuel_max = fuel;
            mine.gold_max = gold;

            units.push_back(it->Get());
            mines.push_back(mine);
        }
    }

    MaxMaterial_Solve(mines, MaxMaterial_GetFuelNeed(complex));

    bool changed = false;

    for (size_t i = 0; i < units.size(); ++i) {
        UnitInfo* unit = units[i];

        if (unit->raw_mining != mines[i].raw || unit->fuel_mining != mines[i].fuel ||
            unit->gold_mining != mines[i].gold) {
            unit->raw_mining = mines[i].raw;
            unit->fuel_mining = mines[i].fuel;
            unit->gold_mining = mines[i].gold;
            unit->total_mining = mines[i].raw + mines[i].fuel + mines[i].gold;

            changed = true;
        }
    }

    complex->max_material_signature = MaxMaterial_GetSignature(complex);

    return changed;
}

bool MaxMaterial_IsKept(const Complex* complex) { return complex && complex->keep_max_material; }

void MaxMaterial_SetKept(Complex* complex, bool kept) {
    if (complex) {
        complex->keep_max_material = kept;
        complex->max_material_signature = -1;
    }
}

void MaxMaterial_Maintain(Complex* complex) {
    /* the allocation updates the totals of the complex, which brings it here again */
    if (MaxMaterial_Maintaining || !complex || Remote_IsNetworkGame) {
        return;
    }

    if (!complex->keep_max_material && !MaxMaterial_IsComputerMaterialFirst(complex)) {
        return;
    }

    if (MaxMaterial_GetSignature(complex) == complex->max_material_signature) {
        return;
    }

    MaxMaterial_Maintaining = true;

    if (MaxMaterial_Allocate(complex)) {
        Access_UpdateResourcesTotal(complex);
    }

    MaxMaterial_Maintaining = false;
}

std::string MaxMaterial_SaveState() {
    nlohmann::json state = nlohmann::json::array();

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        if (!UnitsManager_TeamInfo[team].team_units) {
            continue;
        }

        auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

        for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
            if ((*it).keep_max_material) {
                state.push_back({team, (*it).GetId()});
            }
        }
    }

    return state.dump();
}

void MaxMaterial_LoadState(const std::string& state) {
    MaxMaterial_Clear();

    try {
        const auto json = nlohmann::json::parse(state);

        for (const auto& entry : json) {
            const int32_t team = entry.at(0).get<int32_t>();
            const int32_t id = entry.at(1).get<int32_t>();

            if (team >= PLAYER_TEAM_RED && team < PLAYER_TEAM_MAX && UnitsManager_TeamInfo[team].team_units) {
                Complex* complex = UnitsManager_TeamInfo[team].team_units->GetComplex(static_cast<uint16_t>(id));

                if (complex) {
                    complex->keep_max_material = true;
                    /* the mines are as saved, only a change starts a new allocation */
                    complex->max_material_signature = MaxMaterial_GetSignature(complex);
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Max Material: the kept complexes in the save file are damaged (%s).", e.what());
    }
}

void MaxMaterial_Clear() {
    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_MAX; ++team) {
        if (!UnitsManager_TeamInfo[team].team_units) {
            continue;
        }

        auto& complexes = UnitsManager_TeamInfo[team].team_units->GetComplexes();

        for (auto it = complexes.Begin(), it_end = complexes.End(); it != it_end; ++it) {
            (*it).keep_max_material = false;
            (*it).max_material_signature = -1;
        }
    }
}
