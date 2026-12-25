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

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <vector>

#include "access.hpp"
#include "builder.hpp"
#include "footprint.hpp"
#include "hash.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

bool ConstructorBlocks_IsBlockUnitType(ResourceID unit_type) {
    return unit_type == ROAD || unit_type == BRIDGE || unit_type == WTRPLTFM;
}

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
    if (!builder) {
        return false;
    }

    const UnitInfo* const block = builder->GetParent();

    return builder->GetUnitType() == CONSTRCT && builder->GetOrder() == ORDER_BUILD &&
           builder->GetOrderState() == ORDER_STATE_UNIT_READY && !builder->path && block &&
           ConstructorBlocks_IsBlockUnitType(block->GetUnitType());
}

static std::vector<UnitInfo*>& ConstructorBlocks_BlockChildren() {
    // left allocated: units are deleted after the static objects at the end of the program
    static auto* const children = new std::vector<UnitInfo*>;

    return *children;
}

void ConstructorBlocks_NoteUnit(UnitInfo* unit) {
    auto& children = ConstructorBlocks_BlockChildren();
    const UnitInfo* const parent = unit->GetParent();
    /* On FileLoad, MobileLandSeaUnits load before a mutually linked ground-cover parent finishes reading its own
     * unit_type, so list any constructor that has a parent; ConstructorBlocks_IsWaitingInBlock checks the parent's
     * block type when queried.
     */
    const bool listed = unit->GetUnitType() == CONSTRCT && parent != nullptr;
    const auto it = std::find(children.begin(), children.end(), unit);

    if (listed && it == children.end()) {
        children.push_back(unit);

    } else if (!listed && it != children.end()) {
        *it = children.back();
        children.pop_back();
    }
}

void ConstructorBlocks_ForgetUnit(UnitInfo* unit) {
    auto& children = ConstructorBlocks_BlockChildren();

    if (const auto it = std::find(children.begin(), children.end(), unit); it != children.end()) {
        *it = children.back();
        children.pop_back();
    }
}

static bool ConstructorBlocks_IsAnyWaiting() {
    for (const UnitInfo* const unit : ConstructorBlocks_BlockChildren()) {
        if (ConstructorBlocks_IsWaitingInBlock(unit)) {
            return true;
        }
    }

    return false;
}

UnitInfo* ConstructorBlocks_GetWaitingBuilder(int32_t grid_x, int32_t grid_y, uint16_t team) {
    // a waiting constructor has a block as its parent, so it is in the list
    if (!ConstructorBlocks_IsAnyWaiting()) {
        return nullptr;
    }

    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return nullptr;
    }

    const auto square_units = Hash_MapHash[Point(grid_x, grid_y)];

    if (!square_units) {
        return nullptr;
    }

    bool has_block_tile = false;

    for (auto it = square_units->Begin(), it_end = square_units->End(); it != it_end; ++it) {
        if ((team >= PLAYER_TEAM_MAX || (*it).team == team) && ConstructorBlocks_IsBlockUnitType((*it).GetUnitType())) {
            has_block_tile = true;
            break;
        }
    }

    if (!has_block_tile) {
        return nullptr;
    }

    const int32_t min_x = std::max(0, grid_x - 1);
    const int32_t max_x = std::min(static_cast<int32_t>(ResourceManager_MapSize.x) - 1, grid_x + 1);
    const int32_t min_y = std::max(0, grid_y - 1);
    const int32_t max_y = std::min(static_cast<int32_t>(ResourceManager_MapSize.y) - 1, grid_y + 1);

    for (int32_t y = min_y; y <= max_y; ++y) {
        for (int32_t x = min_x; x <= max_x; ++x) {
            const auto nearby = Hash_MapHash[Point(x, y)];

            if (!nearby) {
                continue;
            }

            for (auto it = nearby->Begin(), it_end = nearby->End(); it != it_end; ++it) {
                if ((team >= PLAYER_TEAM_MAX || (*it).team == team) && ConstructorBlocks_IsWaitingInBlock(it->Get())) {
                    const UnitInfo* const block = (*it).GetParent();

                    if (Footprint_Contains({block->grid_x, block->grid_y, 2}, grid_x, grid_y)) {
                        return it->Get();
                    }
                }
            }
        }
    }

    return nullptr;
}

std::vector<Point> ConstructorBlocks_GetClosedSquares(const UnitInfo* unit) {
    std::vector<Point> squares;

    for (UnitInfo* const builder : ConstructorBlocks_BlockChildren()) {
        if (builder == unit || !ConstructorBlocks_IsWaitingInBlock(builder) || !builder->IsVisibleToTeam(unit->team)) {
            continue;
        }

        const UnitInfo* const block = builder->GetParent();

        for (int32_t x = block->grid_x; x <= block->grid_x + 1; ++x) {
            for (int32_t y = block->grid_y; y <= block->grid_y + 1; ++y) {
                if (ConstructorBlocks_GetWaitingBuilder(x, y) == builder) {
                    squares.emplace_back(x, y);
                }
            }
        }
    }

    return squares;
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

    const MapHashIgnore ignore{builder};

    return Access_IsAccessible(builder->GetUnitType(), builder->team, grid_x, grid_y, AccessModifier_SameClassBlocks);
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

bool TerrainSkip_IsLineType(ResourceID unit_type) {
    return unit_type == ROAD || unit_type == BRIDGE || unit_type == WTRPLTFM || unit_type == CNCT_4W;
}

bool TerrainSkip_IsSkippable(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x, int32_t grid_y) {
    if ((!auto_rb && !TerrainSkip_IsLineType(unit_type)) || team >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER || grid_x < 0 || grid_y < 0 ||
        grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return false;
    }

    const bool is_road_or_bridge = auto_rb || unit_type == ROAD || unit_type == BRIDGE;

    if (const auto units = Hash_MapHash[Point(grid_x, grid_y)]) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            const ResourceID type = (*it).GetUnitType();

            if ((*it).team == team && (*it).hits > 0 &&
                (is_road_or_bridge ? (type == ROAD || type == BRIDGE) : type == unit_type)) {
                return true;
            }
        }
    }

    /* a water platform or a bridge is not built on land (bug report 059: a Square of bridges on the shore) */
    return !auto_rb && (unit_type == WTRPLTFM || unit_type == BRIDGE) &&
           !(Access_GetModifiedSurfaceType(grid_x, grid_y) & ResourceManager_GetUnit(unit_type).GetLandType());
}

UnitInfo* ConstructorBlocks_GetOwnBlockUnit(uint16_t team, int32_t grid_x, int32_t grid_y) {
    if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
        return nullptr;
    }

    if (const auto units = Hash_MapHash[Point(grid_x, grid_y)]) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).team == team && (*it).hits > 0 && ConstructorBlocks_IsBlockUnitType((*it).GetUnitType())) {
                return it->Get();
            }
        }
    }

    return nullptr;
}

/* the squares of a 2x2 site: -1 when one cannot be built on and has no skip, else the number of squares to build on */
static int32_t ConstructorBlocks_CountBuildable(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                                int32_t grid_y, uint32_t flags, bool check_corner) {
    if (grid_x < 0 || grid_y < 0 || grid_x > ResourceManager_MapSize.x - 2 || grid_y > ResourceManager_MapSize.y - 2) {
        return -1;
    }

    int32_t buildable = 0;

    for (int32_t y = grid_y; y < grid_y + 2; ++y) {
        for (int32_t x = grid_x; x < grid_x + 2; ++x) {
            if (Access_GetModifiedSurfaceType(x, y) == SURFACE_TYPE_AIR) {
                return -1;
            }

            const ResourceID type = auto_rb ? AutoRoadBridge_GetTypeForSquare(x, y) : unit_type;
            const bool is_free = auto_rb ? AutoRoadBridge_IsSquareAccessible(team, x, y)
                                         : Access_IsAccessible(type, team, x, y, flags);

            if (is_free) {
                ++buildable;

            } else if (!TerrainSkip_IsSkippable(team, type, auto_rb, x, y)) {
                return -1;

            } else if (check_corner && x == grid_x && y == grid_y && !ConstructorBlocks_GetOwnBlockUnit(team, x, y)) {
                /* the block is known by its upper left square: it needs a unit there */
                return -1;
            }
        }
    }

    return buildable;
}

bool ConstructorBlocks_IsSiteCovered(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                     int32_t grid_y, uint32_t flags) {
    return ConstructorBlocks_CountBuildable(team, unit_type, auto_rb, grid_x, grid_y, flags, false) == 0;
}

bool ConstructorBlocks_IsSiteBuildable(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                       int32_t grid_y, uint32_t flags) {
    return ConstructorBlocks_CountBuildable(team, unit_type, auto_rb, grid_x, grid_y, flags, true) > 0;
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
