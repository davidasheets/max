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

#include "ailoadout.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <filesystem>
#include <vector>

#include "builder.hpp"
#include "cargo.hpp"
#include "loadout.hpp"
#include "remote.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teammissionsupplies.hpp"
#include "units_manager.hpp"
#include "upgradecontrol.hpp"

static const char* const AiLoadout_TeamColors[] = {"red",    "green",  "blue",   "gray",
                                                   "yellow", "orange", "purple", "indigo"};

/* the step of the Purchase Menu's upgrade controls for an attribute with this base value (as CargoMenu) */
static int32_t AiLoadout_GetUpgradeStep(int32_t team_base_value) {
    if (team_base_value >= 50) {
        return 10;
    }

    if (team_base_value >= 25) {
        return 5;
    }

    if (team_base_value >= 10) {
        return 2;
    }

    return 1;
}

std::string AiLoadout_GetSettingKey(int32_t team) {
    if (team < 0 || team >= static_cast<int32_t>(std::size(AiLoadout_TeamColors))) {
        return {};
    }

    return std::string(AiLoadout_TeamColors[team]) + "_team_computer_loadout";
}

std::string AiLoadout_GetSelected(int32_t team) {
    const auto key = AiLoadout_GetSettingKey(team);

    return key.empty() ? std::string() : ResourceManager_GetSettings()->GetStringValue(key);
}

bool AiLoadout_Apply(int32_t team, TeamMissionSupplies& supplies) {
    const std::string file = AiLoadout_GetSelected(team);

    if (file.empty() || Remote_IsNetworkGame) {
        return false;
    }

    const auto path = Loadout_GetFolder() / file;
    Loadout loadout;
    std::string error;

    if (!Loadout_Load(path, loadout, error)) {
        SDL_Log("AI loadout: team %i cannot use %s: %s. It buys its own units.", team + 1, file.c_str(), error.c_str());

        return false;
    }

    CTInfo* const team_info = &UnitsManager_TeamInfo[team];
    const int32_t budget = supplies.team_gold;
    int32_t gold = budget;
    int32_t upgrade_gold = 0;
    int32_t units_bought = 0;
    int32_t upgrade_steps = 0;
    bool cut = false;
    std::string cut_at;

    const auto storage_of = [team_info](ResourceID type) {
        return type == GOLDTRCK ? 0 : UnitsManager_GetCurrentUnitValues(team_info, type)->GetAttribute(ATTRIB_STORAGE);
    };

    /* the extra cargo of the free units, if the loadout was saved with the same free units */
    std::vector<const LoadoutUnit*> free_units;

    for (const auto& unit : loadout.units) {
        if (unit.free) {
            free_units.push_back(&unit);
        }
    }

    const uint32_t free_count = supplies.units.GetCount();
    bool free_match = free_units.size() == free_count;

    for (uint32_t i = 0; free_match && i < free_count; ++i) {
        free_match = free_units[i]->type == *supplies.units[i];
    }

    for (uint32_t i = 0; free_match && i < free_count && !cut; ++i) {
        const ResourceID type = *supplies.units[i];
        const int32_t current = *supplies.cargos[i];
        const int32_t wanted = std::min<int32_t>(free_units[i]->cargo, std::max(current, storage_of(type)));

        if (wanted > current && (wanted - current) % 5 == 0) {
            const int32_t affordable = std::min(wanted - current, gold * 5);

            *supplies.cargos[i] = static_cast<uint16_t>(current + affordable);
            gold -= affordable / 5;

            if (affordable < wanted - current) {
                cut = true;
                cut_at = std::string(ResourceManager_GetUnit(type).GetSingularName()) + " cargo";
            }
        }
    }

    /* the bought units in their order */
    for (const auto& unit : loadout.units) {
        if (unit.free || cut) {
            continue;
        }

        ResourceID type = unit.type;

        if (!Builder_IsBuildable(team, type)) {
            SDL_Log("AI loadout: team %i cannot build %s, skipped.", team + 1,
                    std::string(ResourceManager_GetUnit(type).GetSingularName()).c_str());
            continue;
        }

        const int32_t price = Cargo_GetRawConsumptionRate(LANDPLT, 1) *
                              UnitsManager_GetCurrentUnitValues(team_info, type)->GetAttribute(ATTRIB_TURNS);
        int32_t cargo = std::clamp(unit.cargo - unit.cargo % 5, 0, storage_of(type));

        if (price > gold) {
            cut = true;
            cut_at = std::string(ResourceManager_GetUnit(type).GetSingularName());

            break;
        }

        if (price + cargo / 5 > gold) {
            cargo = (gold - price) * 5;
            cut = true;
            cut_at = std::string(ResourceManager_GetUnit(type).GetSingularName()) + " cargo";
        }

        const uint16_t cargo_value = static_cast<uint16_t>(cargo);

        supplies.units.PushBack(&type);
        supplies.cargos.PushBack(&cargo_value);
        gold -= price + cargo / 5;
        ++units_bought;
    }

    /* the upgrades in their order, step by step like the Purchase Menu */
    for (const auto& upgrade : loadout.upgrades) {
        if (cut) {
            break;
        }

        const ResourceID type = upgrade.type;

        if (!(ResourceManager_GetUnit(type).GetFlags() & UPGRADABLE) || !Builder_IsBuildable(team, type)) {
            continue;
        }

        SmartPointer<UnitValues> base(team_info->team_units->GetBaseUnitValues(type));
        SmartPointer<UnitValues> current(UnitsManager_GetCurrentUnitValues(team_info, type));
        const int32_t team_base_value = base->GetAttribute(upgrade.attribute);
        const bool military = upgrade.attribute == ATTRIB_ATTACK || upgrade.attribute == ATTRIB_ROUNDS ||
                              upgrade.attribute == ATTRIB_RANGE || upgrade.attribute == ATTRIB_AMMO;

        if (team_base_value <= 0 || (military && base->GetAttribute(ATTRIB_ATTACK) <= 0)) {
            continue;
        }

        const int32_t step = AiLoadout_GetUpgradeStep(team_base_value);
        const int32_t research_factor =
            upgrade.attribute == ATTRIB_AMMO ? 0 : ResearchMenu_CalculateFactor(team, upgrade.attribute, type);
        const int32_t start_value = current->GetAttribute(upgrade.attribute);
        int32_t value = start_value;

        while (value + step <= upgrade.value) {
            const int32_t cost = std::max(
                1, UpgradeControl_CalculateCost(upgrade.attribute, value + step, research_factor, team_base_value) -
                       UpgradeControl_CalculateCost(upgrade.attribute, value, research_factor, team_base_value));

            if (cost >= UPGRADECONTROL_UPGRADE_COST_LIMIT || value + step > UINT16_MAX) {
                break;
            }

            if (cost > gold) {
                cut = true;
                cut_at = std::string(ResourceManager_GetUnit(type).GetSingularName()) + " " +
                         Loadout_GetAttributeName(upgrade.attribute);
                break;
            }

            gold -= cost;
            upgrade_gold += cost;
            value += step;
            ++upgrade_steps;
        }

        if (value != start_value) {
            SmartPointer<UnitValues> values(new (std::nothrow) UnitValues(*current));

            values->SetAttribute(upgrade.attribute, value);
            values->UpdateVersion();
            values->MarkAsNotInUse();

            team_info->team_units->SetCurrentUnitValues(type, *values);
        }
    }

    supplies.team_gold = static_cast<uint16_t>(gold);
    team_info->stats_gold_spent_on_upgrades += upgrade_gold;

    SDL_Log("AI loadout: team %i uses \"%s\": %i units, %i upgrade steps, %i of %i credits%s%s.", team + 1,
            loadout.name.c_str(), units_bought, upgrade_steps, budget - gold, budget, cut ? ", left out from " : "",
            cut ? cut_at.c_str() : "");

    return true;
}
