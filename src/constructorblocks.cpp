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

#include "constructorblocks.hpp"

#include <nlohmann/json.hpp>
#include <set>

#include "access.hpp"
#include "builder.hpp"
#include "hash.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

bool ConstructorBlocks_IsBlockType(ResourceID unit_type) {
    return (unit_type == ROAD && ConstructorRoads_IsOn()) || (unit_type == WTRPLTFM && ConstructorPlatforms_IsOn()) ||
           (unit_type == BRIDGE && ConstructorBridges_IsOn());
}

bool ConstructorBlocks_IsBlock(const UnitInfo* builder, ResourceID unit_type) {
    return builder->GetUnitType() == CONSTRCT && ConstructorBlocks_IsBlockType(unit_type) &&
           UnitsManager_TeamInfo[builder->team].team_type == TEAM_TYPE_PLAYER;
}

int32_t ConstructorBlocks_GetTurnsFactor(ResourceID builder_type, ResourceID unit_type, uint16_t team) {
    return builder_type == CONSTRCT && ConstructorBlocks_IsBlockType(unit_type) &&
                   UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_PLAYER
               ? CONSTRUCTORBLOCKS_SQUARES
               : 1;
}

bool ConstructorBlocks_IsLargeSite(const UnitInfo* builder, ResourceID unit_type) {
    return (ResourceManager_GetUnit(unit_type).GetFlags() & BUILDING) || ConstructorBlocks_IsBlock(builder, unit_type);
}

bool ConstructorBlocks_IsWaitingInBlock(const UnitInfo* builder) {
    const UnitInfo* const block = builder->GetParent();

    return builder->GetUnitType() == CONSTRCT && builder->GetOrder() == ORDER_BUILD &&
           builder->GetOrderState() == ORDER_STATE_UNIT_READY && !builder->path && block &&
           (block->GetUnitType() == ROAD || block->GetUnitType() == BRIDGE || block->GetUnitType() == WTRPLTFM);
}

bool ConstructorBlocks_CanLeaveTo(UnitInfo* builder, int32_t grid_x, int32_t grid_y) {
    if (!ConstructorBlocks_IsWaitingInBlock(builder)) {
        return false;
    }

    const UnitInfo* const block = builder->GetParent();

    if (grid_x < block->grid_x - 1 || grid_x > block->grid_x + 2 || grid_y < block->grid_y - 1 ||
        grid_y > block->grid_y + 2 || grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x ||
        grid_y >= ResourceManager_MapSize.y) {
        return false;
    }

    Hash_MapHash.Remove(builder);

    const bool result =
        Access_IsAccessible(builder->GetUnitType(), builder->team, grid_x, grid_y, AccessModifier_SameClassBlocks);

    Hash_MapHash.Add(builder);

    return result;
}

namespace {
std::set<uint16_t> AutoRoadBridge_Units;
}

bool AutoRoadBridge_IsAvailable(const UnitInfo* builder) {
    if (!builder || UnitsManager_TeamInfo[builder->team].team_type != TEAM_TYPE_PLAYER) {
        return false;
    }

    if (!Builder_IsBuildable(builder->team, ROAD) || !Builder_IsBuildable(builder->team, BRIDGE)) {
        return false;
    }

    if (builder->GetUnitType() == ENGINEER) {
        return true;
    }

    if (builder->GetUnitType() == CONSTRCT) {
        return ConstructorRoads_IsOn() && ConstructorBridges_IsOn();
    }

    return false;
}

void AutoRoadBridge_SetActive(const UnitInfo* builder, bool active) {
    if (!builder) {
        return;
    }

    if (active) {
        AutoRoadBridge_Units.insert(builder->GetId());
    } else {
        AutoRoadBridge_Units.erase(builder->GetId());
    }
}

bool AutoRoadBridge_IsActive(const UnitInfo* builder) {
    return builder && AutoRoadBridge_Units.find(builder->GetId()) != AutoRoadBridge_Units.end();
}

void AutoRoadBridge_Clear() { AutoRoadBridge_Units.clear(); }

ResourceID AutoRoadBridge_GetTypeForSquare(int32_t grid_x, int32_t grid_y) {
    const uint8_t surface = Access_GetModifiedSurfaceType(grid_x, grid_y);

    if (surface & ResourceManager_GetUnit(ROAD).GetLandType()) {
        return ROAD;
    }

    if (surface & ResourceManager_GetUnit(BRIDGE).GetLandType()) {
        return BRIDGE;
    }

    return ROAD;
}

bool AutoRoadBridge_IsSquareAccessible(uint16_t team, int32_t grid_x, int32_t grid_y) {
    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return false;
    }

    if (Access_GetModifiedSurfaceType(grid_x, grid_y) == SURFACE_TYPE_AIR) {
        return false;
    }

    return Access_IsAccessible(ROAD, team, grid_x, grid_y, AccessModifier_SameClassBlocks) ||
           Access_IsAccessible(BRIDGE, team, grid_x, grid_y, AccessModifier_SameClassBlocks);
}

bool AutoRoadBridge_IsSiteAccessible(uint16_t team, int32_t grid_x, int32_t grid_y) {
    if (grid_x < 0 || grid_y < 0 || grid_x > ResourceManager_MapSize.x - 2 || grid_y > ResourceManager_MapSize.y - 2) {
        return false;
    }

    return AutoRoadBridge_IsSquareAccessible(team, grid_x, grid_y) &&
           AutoRoadBridge_IsSquareAccessible(team, grid_x + 1, grid_y) &&
           AutoRoadBridge_IsSquareAccessible(team, grid_x, grid_y + 1) &&
           AutoRoadBridge_IsSquareAccessible(team, grid_x + 1, grid_y + 1);
}

std::string AutoRoadBridge_SaveState() {
    nlohmann::json arr = nlohmann::json::array();

    for (const uint16_t id : AutoRoadBridge_Units) {
        arr.push_back(id);
    }

    return arr.dump();
}

bool AutoRoadBridge_LoadState(const std::string& text) {
    AutoRoadBridge_Clear();

    try {
        const auto arr = nlohmann::json::parse(text);

        if (!arr.is_array()) {
            return false;
        }

        for (const auto& entry : arr) {
            if (entry.is_number_integer()) {
                AutoRoadBridge_Units.insert(static_cast<uint16_t>(entry.get<int32_t>()));
            }
        }
    } catch (...) {
        return false;
    }

    return true;
}
