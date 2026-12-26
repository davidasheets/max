/* Copyright (c) 2022 M.A.X. Port Team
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

#include "accessmap.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <vector>

#include "access.hpp"
#include "ailog.hpp"
#include "aiplayer.hpp"
#include "autohistory.hpp"
#include "constructorblocks.hpp"
#include "enums.hpp"
#include "resource_manager.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "world.hpp"
#include "zonewalker.hpp"

AccessMap::AccessMap(const World* world)
    : m_world(world),
      m_data(static_cast<size_t>(world->GetMapSize().x) * world->GetMapSize().y, 0),
      m_size(world->GetMapSize()) {}

void AccessMap::Fill(uint8_t value) { std::memset(m_data.data(), value, m_data.size()); }

void AccessMap::FillColumn(int32_t x, uint8_t value) { std::memset(&m_data[x * m_size.y], value, m_size.y); }

void AccessMap::FillColumn(int32_t x, int32_t y_start, int32_t count, uint8_t value) {
    std::memset(&m_data[x * m_size.y + y_start], value, count);
}

bool AccessMap::IsProcessed(int32_t grid_x, int32_t grid_y) const {
    if (grid_x >= 0 && grid_x < m_size.x && grid_y >= 0 && grid_y < m_size.y) {
        uint8_t value = (*this)(grid_x, grid_y);

        return value && !(value & 0x80);
    }

    return false;
}

void AccessMap::ProcessStationaryUnits(UnitInfo* unit) {
    const uint16_t team = unit->team;
    uint8_t* const data = m_data.data();
    const int32_t sy = m_size.y;

    UnitsManager_StationaryUnits.ForEachRaw([team, data, sy](UnitInfo& u) {
        if (u.GetUnitType() != CNCT_4W &&
            (u.IsVisibleToTeam(team) || u.IsDetectedByTeam(team) || u.IsBuildSiteVisibleToTeam(team))) {
            const size_t base = static_cast<size_t>(u.grid_x) * sy + u.grid_y;
            data[base] = 0;

            if (u.flags & BUILDING) {
                data[base + sy] = 0;
                data[base + 1] = 0;
                data[base + sy + 1] = 0;
            }
        }
    });
}

void AccessMap::ProcessMobileUnits(SmartList<UnitInfo>* units, UnitInfo* unit, uint8_t flags) {
    const uint16_t team = unit->team;
    const bool is_air_pathfinder = (unit->flags & MOBILE_AIR_UNIT) != 0;
    const bool same_blocks = (flags & AccessModifier_SameClassBlocks) != 0;
    const bool enemy_blocks = (flags & AccessModifier_EnemySameClassBlocks) != 0;
    uint8_t* const data = m_data.data();
    const int32_t sy = m_size.y;

    units->ForEachRaw([team, unit, is_air_pathfinder, same_blocks, enemy_blocks, data, sy](UnitInfo& u) {
        if (!u.IsVisibleToTeam(team)) {
            return;
        }

        const bool is_air = (u.flags & MOBILE_AIR_UNIT) != 0;

        if (u.GetOrder() != ORDER_IDLE) {
            if (same_blocks || (enemy_blocks && u.team != team)) {
                // land unit access maps skip hovering aircraft, but not an air transport lowering a unit
                if (is_air && !is_air_pathfinder && (u.flags & HOVERING) && !UnitsManager_IsLoweringUnit(&u)) {
                    return;
                }

                data[static_cast<size_t>(u.grid_x) * sy + u.grid_y] = 0;

                if (u.path != nullptr && u.GetOrderState() != ORDER_STATE_EXECUTING_ORDER && &u != unit) {
                    const Point position = u.path->GetPosition(&u);
                    data[static_cast<size_t>(position.x) * sy + position.y] = 0;
                }
            }
        }

        // Block landed air units for land/sea unit pathfinding (redundant check but kept for clarity)
        if (!is_air_pathfinder && is_air && !(u.flags & HOVERING) &&
            (u.GetOrder() != ORDER_IDLE || (u.flags & STATIONARY))) {
            data[static_cast<size_t>(u.grid_x) * sy + u.grid_y] = 0;
        }
    });
}

namespace {

constexpr size_t SURFACE_BASE_SLOT_COUNT{64};

struct SurfaceBaseCache {
    const World* world{nullptr};
    Point size{0, 0};
    std::array<std::vector<uint8_t>, SURFACE_BASE_SLOT_COUNT> slots;

    void Reset(const World* new_world, const Point new_size) {
        world = new_world;
        size = new_size;

        for (auto& slot : slots) {
            slot.clear();
            slot.shrink_to_fit();
        }
    }
};

SurfaceBaseCache AccessMap_SurfaceBaseCache;

}  // namespace

/* The cost of a land or coast cell in the paths of a unit that keeps to the water to stay hidden: a water cell costs a
 * third of it.
 */
static constexpr uint8_t AccessMap_HiddenLandValue{12};

/* Whether the unit is a computer's stealth unit that can go on land and hide under water, so its paths keep to the
 * water, as for a personnel carrier.
 */
static bool AccessMap_IsWaterHider(UnitInfo* unit, int32_t surface_types) {
    return UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER &&
           UnitInfo_IsStealthUnitType(unit->GetUnitType()) && (surface_types & SURFACE_TYPE_LAND) &&
           (surface_types & SURFACE_TYPE_WATER);
}

/* The surfaces on which units pass a bridge: land and water while it rises and lowers for them, only the one of its
 * height while that is fixed.
 */
static int32_t AccessMap_GetBridgeSurfaces(const UnitInfo* bridge) {
    int32_t result;

    if (!bridge->IsBridgeHeightFixed()) {
        result = SURFACE_TYPE_LAND | SURFACE_TYPE_WATER;

    } else if (bridge->IsBridgeElevated()) {
        result = SURFACE_TYPE_WATER;

    } else {
        result = SURFACE_TYPE_LAND;
    }

    return result;
}

void AccessMap::ApplySurfaceBase(int32_t surface_types, uint8_t water_value, uint8_t land_value) {
    const size_t key = (static_cast<size_t>(surface_types) & 0x0F) |
                       ((water_value == Access_LandUnitWaterCost) ? 0x10 : 0) |
                       ((land_value == AccessMap_HiddenLandValue) ? 0x20 : 0);

    // A different world or a resized map invalidates every cached base.
    if (AccessMap_SurfaceBaseCache.world != m_world || AccessMap_SurfaceBaseCache.size != m_size) {
        AccessMap_SurfaceBaseCache.Reset(m_world, m_size);
    }

    std::vector<uint8_t>& base = AccessMap_SurfaceBaseCache.slots[key];

    if (base.size() != m_data.size()) {
        base.assign(m_data.size(), 0);

        for (int32_t index_x = 0; index_x < m_size.x; ++index_x) {
            for (int32_t index_y = 0; index_y < m_size.y; ++index_y) {
                const uint8_t surface_type = m_world->GetSurfaceType(index_x, index_y);
                uint8_t value = 0;

                if (surface_type == SURFACE_TYPE_LAND) {
                    if (surface_types & SURFACE_TYPE_LAND) {
                        value = land_value;
                    }

                } else if (surface_type == SURFACE_TYPE_COAST) {
                    if (surface_types & SURFACE_TYPE_COAST) {
                        value = land_value;
                    }

                } else if (surface_type == SURFACE_TYPE_WATER) {
                    if (surface_types & SURFACE_TYPE_WATER) {
                        value = water_value;
                    }
                }

                base[static_cast<size_t>(index_x) * m_size.y + index_y] = value;
            }
        }
    }

    std::memcpy(m_data.data(), base.data(), m_data.size());
}

void AccessMap::ProcessMapSurface(int32_t surface_type, uint8_t value) {
    for (int32_t index_x = 0; index_x < m_size.x; ++index_x) {
        for (int32_t index_y = 0; index_y < m_size.y; ++index_y) {
            if (m_world->GetSurfaceType(index_x, index_y) == surface_type) {
                (*this)(index_x, index_y) = value;
            }
        }
    }
}

void AccessMap::ApplyDamageMask(const int16_t* const* damage_potential_map, int32_t unit_hits) {
    uint8_t* const dst = m_data.data();
    const int32_t sx = m_size.x;
    const int32_t sy = m_size.y;

    for (int32_t i = 0; i < sx; ++i) {
        const int16_t* const row = damage_potential_map[i];
        uint8_t* const col = dst + static_cast<size_t>(i) * sy;

        for (int32_t j = 0; j < sy; ++j) {
            if (row[j] >= unit_hits) {
                col[j] = 0;
            }
        }
    }
}

static bool AccessMap_IsKnownGroundCover(UnitInfo& cover, uint16_t team) {
    if (!(cover.IsVisibleToTeam(team) || cover.IsDetectedByTeam(team))) {
        return false;
    }

    switch (cover.GetUnitType()) {
        case BRIDGE:
        case WTRPLTFM:
        case ROAD:
        case SMLSLAB:
        case LRGSLAB:
        case LRGTAPE:
        case SMLTAPE: {
            return true;
        }

        case LANDMINE:
        case SEAMINE: {
            return cover.team != team && cover.IsDetectedByTeam(team);
        }

        default: {
            return false;
        }
    }
}

/* Item 195: the ground cover units that change the access map of \p team, in the order of the ground cover list. Kept
 * per team while the list and the team's sight of ground cover stay the same (a path search builds an access map, and
 * the walk of every road and platform of the map was a tenth of the late-game computer turns); the units' positions
 * and flags are read when the map is built. MAX_VERIFY_CACHES=1 checks every use against a fresh walk.
 */
static const std::vector<UnitInfo*>& AccessMap_GetKnownGroundCover(uint16_t team) {
    struct KnownCover {
        bool valid{false};
        uint32_t list_version{0};
        uint32_t sight_epoch{0};
        std::vector<UnitInfo*> units;
    };

    static std::array<KnownCover, PLAYER_TEAM_MAX> caches;
    static const bool verify = [] {
        const char* const value = SDL_getenv("MAX_VERIFY_CACHES");

        return value && value[0] == '1';
    }();

    KnownCover& cache = caches[team];
    const uint32_t list_version = UnitsManager_GroundCoverUnits.GetVersion();
    const uint32_t sight_epoch = UnitInfo_GetCoverSightEpoch(team);

    if (cache.valid && cache.list_version == list_version && cache.sight_epoch == sight_epoch) {
        if (verify) {
            std::vector<UnitInfo*> fresh;

            UnitsManager_GroundCoverUnits.ForEachRaw([&fresh, team](UnitInfo& cover) {
                if (AccessMap_IsKnownGroundCover(cover, team)) {
                    fresh.push_back(&cover);
                }
            });

            if (fresh != cache.units) {
                SDL_Log("AccessMap: the known ground cover of team %i is out of date (%i cached, %i now).", team,
                        static_cast<int>(cache.units.size()), static_cast<int>(fresh.size()));
                SDL_assert_release(false);
            }
        }

        return cache.units;
    }

    cache.units.clear();

    UnitsManager_GroundCoverUnits.ForEachRaw([&cache, team](UnitInfo& cover) {
        if (AccessMap_IsKnownGroundCover(cover, team)) {
            cache.units.push_back(&cover);
        }
    });

    cache.valid = true;
    cache.list_version = list_version;
    cache.sight_epoch = sight_epoch;

    return cache.units;
}

/* AiPlayer::IsPassable() for every cell, in one sweep (item 233): a cell is closed where the damage reaches the unit's
 * hits and a mine is suspected; without a mine belief every cell stays open.
 */
void AccessMap::ApplyPassMask(UnitInfo* unit, const int16_t* const* damage_potential_map, int32_t unit_hits) {
    const int8_t* const* const mine_map = AiPlayer_Teams[unit->team].GetMineMap();

    if (!mine_map) {
        return;
    }

    uint8_t* const dst = m_data.data();
    const int32_t sx = m_size.x;
    const int32_t sy = m_size.y;

    for (int32_t i = 0; i < sx; ++i) {
        const int16_t* const damage = damage_potential_map[i];
        const int8_t* const mines = mine_map[i];
        uint8_t* const col = dst + static_cast<size_t>(i) * sy;

        for (int32_t j = 0; j < sy; ++j) {
            if (damage[j] >= unit_hits && mines[j] > 0) {
                col[j] = 0;
            }
        }
    }
}

void AccessMap::ProcessGroundCover(UnitInfo* unit, int32_t surface_type) {
    const uint16_t team = unit->team;
    const bool process_paved =
        (surface_type & SURFACE_TYPE_LAND) && unit->GetLayingState() != 2 && unit->GetLayingState() != 1;
    uint8_t* const data = m_data.data();
    const int32_t sy = m_size.y;

    static std::vector<UnitInfo*> paved_units;
    static std::vector<UnitInfo*> tape_units;
    static std::vector<UnitInfo*> mine_units;

    paved_units.clear();
    tape_units.clear();
    mine_units.clear();

    for (UnitInfo* const unit_cover : AccessMap_GetKnownGroundCover(team)) {
        UnitInfo& cover = *unit_cover;

        switch (cover.GetUnitType()) {
            case BRIDGE: {
                if (surface_type & (SURFACE_TYPE_LAND | SURFACE_TYPE_WATER)) {
                    data[static_cast<size_t>(cover.grid_x) * sy + cover.grid_y] = 4;
                }

                if (process_paved && (surface_type & AccessMap_GetBridgeSurfaces(&cover))) {
                    paved_units.push_back(&cover);
                }
            } break;

            case WTRPLTFM: {
                data[static_cast<size_t>(cover.grid_x) * sy + cover.grid_y] = (surface_type & SURFACE_TYPE_LAND) ? 4 : 0;
            } break;

            case ROAD:
            case SMLSLAB:
            case LRGSLAB: {
                if (process_paved) {
                    paved_units.push_back(&cover);
                }
            } break;

            case LRGTAPE:
            case SMLTAPE: {
                tape_units.push_back(&cover);
            } break;

            case LANDMINE:
            case SEAMINE: {
                mine_units.push_back(&cover);
            } break;
        }
    }

    for (UnitInfo* const cover : paved_units) {
        const size_t base = static_cast<size_t>(cover->grid_x) * sy + cover->grid_y;
        data[base] = 2;

        if (cover->flags & BUILDING) {
            data[base + sy] = 2;
            data[base + 1] = 2;
            data[base + sy + 1] = 2;
        }
    }

    for (UnitInfo* const cover : tape_units) {
        const size_t base = static_cast<size_t>(cover->grid_x) * sy + cover->grid_y;
        data[base] = 0;

        if (cover->flags & BUILDING) {
            data[base + sy] = 0;
            data[base + 1] = 0;
            data[base + sy + 1] = 0;
        }
    }

    // mine fields shall be processed after everything else otherwise the map would overwrite no-go zones
    for (UnitInfo* const cover : mine_units) {
        data[static_cast<size_t>(cover->grid_x) * sy + cover->grid_y] = 0;
    }
}

void AccessMap::ProcessDangers(UnitInfo* unit) {
    const uint16_t team = unit->team;
    const ResourceID target_type = unit->GetUnitType();

    auto check_list = [this, team, target_type](const SmartList<UnitInfo>& list) {
        list.ForEachRaw([this, team, target_type](UnitInfo& u) {
            if (u.team != team && u.IsVisibleToTeam(team) && u.GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0 &&
                !u.IsDisabled() && u.GetOrder() != ORDER_IDLE && u.hits > 0 &&
                Access_IsValidAttackTargetType(u.GetUnitType(), target_type)) {
                ProcessSurface(&u);
            }
        });
    };

    check_list(UnitsManager_StationaryUnits);
    check_list(UnitsManager_MobileLandSeaUnits);
    check_list(UnitsManager_MobileAirUnits);

    /* the places where the team was attacked and its auto units keep away from for a while (item 165): every square of
     * those areas is out of reach, except the areas the unit stands in
     */
    AutoHistory_ForEachAvoidedColumn(
        unit, [this](int32_t x, int32_t first_y, int32_t last_y) { FillColumn(x, first_y, last_y - first_y + 1, 0); });
}

void AccessMap::ProcessSurface(UnitInfo* unit) {
    int32_t range = unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE);
    Point position(unit->grid_x, unit->grid_y);

    if (unit->GetUnitType() == SUBMARNE || unit->GetUnitType() == CORVETTE) {
        ZoneWalker walker(position, range);

        do {
            if (m_world->GetSurfaceType(walker.GetGridX(), walker.GetGridY()) &
                (SURFACE_TYPE_WATER | SURFACE_TYPE_COAST)) {
                (*this)(walker.GetGridX(), walker.GetGridY()) = 0;
            }
        } while (walker.FindNext());

    } else {
        Point point3;
        Point point4;
        int32_t range_square;
        int32_t distance_square;

        range_square = range * range;

        point3.x = std::max(position.x - range, 0);
        point4.x = std::min(position.x + range, m_size.x - 1);

        for (; point3.x <= point4.x; ++point3.x) {
            distance_square = (point3.x - position.x) * (point3.x - position.x);

            for (point3.y = range; point3.y >= 0 && (point3.y * point3.y + distance_square) > range_square;
                 --point3.y) {
            }

            point4.y = std::min(position.y + point3.y, m_size.y - 1);
            point3.y = std::max(position.y - point3.y, 0);

            if (point4.y >= point3.y) {
                FillColumn(point3.x, point3.y, point4.y - point3.y + 1, 0);
            }
        }
    }
}

void AccessMap::Init(UnitInfo* unit, uint8_t flags, int32_t caution_level, bool stop_cells_only) {
    AILOG(log, "Mark cost map for {}.", ResourceManager_GetUnit(unit->GetUnitType()).GetSingularName().data());

    if (unit->flags & MOBILE_AIR_UNIT) {
        Fill(4);

        ProcessMobileUnits(&UnitsManager_MobileAirUnits, unit, flags);

    } else {
        int32_t surface_types = ResourceManager_GetUnit(unit->GetUnitType()).GetLandType();

        if (AccessMap_IsWaterHider(unit, surface_types)) {
            ApplySurfaceBase(surface_types, 4, AccessMap_HiddenLandValue);

        } else {
            const uint8_t water_value =
                ((surface_types & SURFACE_TYPE_LAND) && unit->GetUnitType() != SURVEYOR) ? Access_LandUnitWaterCost : 4;

            ApplySurfaceBase(surface_types, water_value, 4);
        }

        ProcessGroundCover(unit, surface_types);
        ProcessMobileUnits(&UnitsManager_MobileLandSeaUnits, unit, flags);
        ProcessMobileUnits(&UnitsManager_MobileAirUnits, unit, flags);
        ProcessStationaryUnits(unit);

        /* units may not enter a finished block that its constructor still waits in, a way through it leads nowhere */
        for (const Point& square : ConstructorBlocks_GetClosedSquares(unit)) {
            m_data[static_cast<size_t>(square.x) * m_size.y + square.y] = 0;
        }
    }

    if (caution_level > 0) {
        ApplyCautionLevel(unit, caution_level, stop_cells_only);
    }
}

void AccessMap::ApplyCautionLevel(UnitInfo* unit, int32_t caution_level, bool stop_cells_only) {
    if (caution_level > 0) {
        if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER) {
            ProcessDangers(unit);
        }

        if (UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_COMPUTER) {
            int32_t unit_hits = unit->hits;
            int16_t** damage_potential_map;

            if (unit->GetId() == UnitInfo::NO_ID) {
                damage_potential_map =
                    AiPlayer_Teams[unit->team].GetDamagePotentialMap(unit->GetUnitType(), caution_level);

            } else {
                damage_potential_map = AiPlayer_Teams[unit->team].GetDamagePotentialMap(unit, caution_level);
            }

            if (damage_potential_map) {
                if (caution_level == CAUTION_LEVEL_AVOID_ALL_DAMAGE) {
                    unit_hits = 1;
                }

                if (stop_cells_only) {
                    ApplyPassMask(unit, damage_potential_map, unit_hits);

                } else {
                    ApplyDamageMask(damage_potential_map, unit_hits);
                }
            }
        }
    }
}
