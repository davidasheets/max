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

#include "autoplayduel.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <map>
#include <vector>

#include "access.hpp"
#include "aiplayer.hpp"
#include "complex.hpp"
#include "ctinfo.hpp"
#include "elimination.hpp"
#include "enums.hpp"
#include "menu.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "spottedunit.hpp"
#include "unit.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct Item {
    ResourceID type;
    Point position;
    bool is_building;
    bool is_powered;
    int32_t hits;
    int32_t ammo;
    int32_t storage;
    int32_t experience;
    int32_t raw_mining;
    int32_t fuel_mining;
    int32_t gold_mining;
    uint8_t research_topic;
    uint8_t angle;
    SmartPointer<UnitValues> values;
};

/* the unit values of one team copied for another: units that share them share the copy, as in a normal game */
class ValueCopies {
public:
    UnitValues* Get(UnitValues* values) {
        SmartPointer<UnitValues>& copy = copies[values];

        if (!copy) {
            copy = new (std::nothrow) UnitValues(*values);
        }

        return copy.Get();
    }

private:
    std::map<UnitValues*, SmartPointer<UnitValues>> copies;
};

}  // namespace

/* how far a tower or radar may be moved when the ground of its square does not suit it */
static constexpr int32_t AutoplayDuel_MoveDistance{3};

static bool AutoplayDuel_IsCopied(ResourceID unit_type) {
    switch (unit_type) {
        case LRGRUBLE:
        case SMLRUBLE:
        case LRGTAPE:
        case SMLTAPE:
        case LRGCONES:
        case SMLCONES: {
            return false;
        }

        default: {
            return true;
        }
    }
}

static bool AutoplayDuel_IsArmyType(ResourceID unit_type) {
    switch (unit_type) {
        case CONSTRCT:
        case ENGINEER:
        case SURVEYOR:
        case BULLDOZR:
        case MINELAYR:
        case COMMANDO: {
            return false;
        }

        default: {
            return true;
        }
    }
}

/* the units of the team in the order they can be placed in: ground cover, buildings, mobile units */
static std::vector<Item> AutoplayDuel_Collect(uint16_t team, bool is_army) {
    std::vector<Item> result;
    std::vector<const UnitInfo*> seen;

    for (SmartList<UnitInfo>* list : {&UnitsManager_GroundCoverUnits, &UnitsManager_StationaryUnits,
                                      &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        const bool is_mobile = list == &UnitsManager_MobileLandSeaUnits || list == &UnitsManager_MobileAirUnits;

        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            const UnitInfo& unit = *it;
            const ResourceID unit_type = unit.GetUnitType();

            /* a unit inside another one (order idle, with a parent) stays out; bridges can be in two lists */
            if (unit.team != team || unit.hits <= 0 || unit.GetId() == UnitInfo::NO_ID ||
                (unit.flags & (EXPLODING | MISSILE_UNIT)) || !AutoplayDuel_IsCopied(unit_type) ||
                (is_mobile && unit.GetOrder() == ORDER_IDLE && unit.GetParent()) ||
                (is_army && (!is_mobile || !AutoplayDuel_IsArmyType(unit_type))) ||
                std::find(seen.begin(), seen.end(), &unit) != seen.end()) {
                continue;
            }

            seen.push_back(&unit);
            result.push_back({unit_type, Point(unit.grid_x, unit.grid_y), (unit.flags & BUILDING) != 0,
                              unit.GetOrder() == ORDER_POWER_ON, unit.hits, unit.ammo, unit.storage, unit.experience,
                              unit.raw_mining, unit.fuel_mining, unit.gold_mining, unit.research_topic,
                              static_cast<uint8_t>(unit.angle),
                              SmartPointer<UnitValues>(unit.GetBaseValues())});
        }
    }

    return result;
}

static Point AutoplayDuel_Turn(Point position, bool is_building) {
    const int32_t size = is_building ? 2 : 1;

    return Point(ResourceManager_MapSize.x - size - position.x, ResourceManager_MapSize.y - size - position.y);
}

static bool AutoplayDuel_IsFree(const Item& item, uint16_t team, Point site) {
    const int32_t size = item.is_building ? 2 : 1;

    if (site.x < 0 || site.y < 0 || site.x + size > ResourceManager_MapSize.x ||
        site.y + size > ResourceManager_MapSize.y) {
        return false;
    }

    const bool is_paving = item.type == ROAD || item.type == SMLSLAB || item.type == LRGSLAB;

    for (int32_t y = site.y; y < site.y + size; ++y) {
        for (int32_t x = site.x; x < site.x + size; ++x) {
            const uint8_t surface = Access_GetSurfaceType(x, y);

            if (item.type == BRIDGE || item.type == WTRPLTFM) {
                if (surface != SURFACE_TYPE_WATER && surface != SURFACE_TYPE_COAST) {
                    return false;
                }

            } else if (surface == SURFACE_TYPE_AIR ||
                       (is_paving && (surface == SURFACE_TYPE_WATER || surface == SURFACE_TYPE_COAST))) {
                return false;
            }
        }
    }

    if (item.type == BRIDGE || item.type == WTRPLTFM || item.type == ROAD || item.type == SMLSLAB ||
        item.type == LRGSLAB) {
        return true;
    }

    return Access_IsAccessible(item.type, team, site.x, site.y, AccessModifier_SameClassBlocks) != 0 &&
           (!item.is_building ||
            (Access_IsAccessible(item.type, team, site.x + 1, site.y, AccessModifier_SameClassBlocks) != 0 &&
             Access_IsAccessible(item.type, team, site.x, site.y + 1, AccessModifier_SameClassBlocks) != 0 &&
             Access_IsAccessible(item.type, team, site.x + 1, site.y + 1, AccessModifier_SameClassBlocks) != 0));
}

/* the free square nearest to \p site within \p distance */
static bool AutoplayDuel_FindSite(const Item& item, uint16_t team, Point& site, int32_t distance) {
    for (int32_t ring = 0; ring <= distance; ++ring) {
        for (int32_t y = -ring; y <= ring; ++y) {
            for (int32_t x = -ring; x <= ring; ++x) {
                const Point square(site.x + x, site.y + y);

                if (std::max(std::abs(x), std::abs(y)) == ring && AutoplayDuel_IsFree(item, team, square)) {
                    site = square;

                    return true;
                }
            }
        }
    }

    return false;
}

/* the ground is not the same on both sides: where the turned paving meets water, a water platform carries it, as a
 * player would build it
 */
static bool AutoplayDuel_PlacePlatforms(const Item& item, uint16_t team, Point site) {
    const int32_t size = item.is_building ? 2 : 1;
    bool is_placed = false;

    for (int32_t y = site.y; y < site.y + size; ++y) {
        for (int32_t x = site.x; x < site.x + size; ++x) {
            const uint8_t surface = Access_GetSurfaceType(x, y);

            if (surface == SURFACE_TYPE_WATER || surface == SURFACE_TYPE_COAST) {
                UnitsManager_DeployUnit(WTRPLTFM, team, nullptr, x, y, 0);

                is_placed = true;
            }
        }
    }

    return is_placed;
}

static void AutoplayDuel_Place(const Item& item, uint16_t team, Point site, ValueCopies& copies) {
    SmartPointer<UnitInfo> unit = UnitsManager_DeployUnit(item.type, team, nullptr, site.x, site.y, item.angle);

    unit->SetBaseValues(copies.Get(item.values.Get()));
    unit->GetBaseValues()->MarkAsInUse();
    unit->hits = item.hits;
    unit->ammo = item.ammo;
    unit->experience = item.experience;

    if (unit->IsComplexMember()) {
        UnitsManager_UpdateConnectors(unit.Get());
    }

    if (UnitsManager_IsMiningStation(item.type)) {
        unit->raw_mining = item.raw_mining;
        unit->fuel_mining = item.fuel_mining;
        unit->gold_mining = item.gold_mining;
        unit->total_mining = item.raw_mining + item.fuel_mining + item.gold_mining;
    }

    /* a transport, hangar or depot counts the units inside, and those are not copied */
    switch (item.type) {
        case HANGAR:
        case DEPOT:
        case DOCK:
        case BARRACKS:
        case AIRPLT:
        case SEATRANS:
        case AIRTRANS:
        case CLNTRANS: {
            unit->storage = 0;
        } break;

        default: {
            unit->storage = item.storage;
        } break;
    }

    if (item.is_powered && item.type == RESEARCH) {
        /* a lab that works already: it counts for its topic */
        unit->research_topic = item.research_topic;
        unit->SetOrder(ORDER_POWER_ON);
        unit->SetOrderState(ORDER_STATE_EXECUTING_ORDER);
        unit->DrawSpriteFrame(unit->image_base + 1);

        ResearchMenu_UpdateResearchProgress(team, item.research_topic, 1);

    } else if (item.is_powered) {
        unit->SetOrder(ORDER_POWER_ON);
        unit->SetOrderState(ORDER_STATE_INIT);
    }
}

/* the ground of the half of \p from, seen from the middle of its base, also on the other side */
static void AutoplayDuel_TurnResources(uint16_t from, uint16_t to, Point base) {
    const uint32_t from_bit = UnitsManager_TeamInfo[from].team_units->hash_team_id;
    const uint32_t to_bit = UnitsManager_TeamInfo[to].team_units->hash_team_id;
    const Point other = AutoplayDuel_Turn(base, false);
    const int32_t cells = ResourceManager_MapSize.x * ResourceManager_MapSize.y;
    const auto distance = [](Point a, Point b) {
        return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
    };

    for (int32_t i = 0; i < cells; ++i) {
        ResourceManager_CargoMap[i] &= ~to_bit;
    }

    for (int32_t i = 0; i < cells; ++i) {
        const Point square(i % ResourceManager_MapSize.x, i / ResourceManager_MapSize.x);

        if (distance(square, base) < distance(square, other)) {
            const uint32_t value = ResourceManager_CargoMap[i];

            ResourceManager_CargoMap[cells - 1 - i] = (value & 0xFF) | ((value & from_bit) ? to_bit : 0);
        }
    }
}

bool AutoplayDuel_Build(uint16_t from, uint16_t to, int32_t army) {
    if (from == to || from >= PLAYER_TEAM_ALIEN || to >= PLAYER_TEAM_ALIEN || army == from ||
        army >= PLAYER_TEAM_ALIEN || UnitsManager_TeamInfo[from].team_type == TEAM_TYPE_NONE ||
        UnitsManager_TeamInfo[to].team_type == TEAM_TYPE_NONE) {
        return false;
    }

    const auto settings = ResourceManager_GetSettings();
    const std::vector<Item> base = AutoplayDuel_Collect(from, false);
    const std::vector<Item> force = army >= 0 ? AutoplayDuel_Collect(army, true) : std::vector<Item>();
    CTInfo& source = UnitsManager_TeamInfo[from];
    CTInfo& target = UnitsManager_TeamInfo[to];
    ValueCopies target_values;
    int64_t sum_x{0};
    int64_t sum_y{0};
    int32_t buildings{0};

    for (const Item& item : base) {
        if (item.is_building && item.type != LRGSLAB) {
            sum_x += item.position.x;
            sum_y += item.position.y;
            ++buildings;
        }
    }

    if (buildings == 0) {
        return false;
    }

    /* the upgrades of the army for the types it has: read before the teams go */
    std::map<ResourceID, SmartPointer<UnitValues>> army_values;

    for (const Item& item : force) {
        army_values[item.type] = UnitsManager_GetCurrentUnitValues(&UnitsManager_TeamInfo[army], item.type);
    }

    for (uint16_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        if (team == from || UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_NONE) {
            continue;
        }

        Elimination_DestroyTeam(team);
        AiPlayer_Teams[team].Init(team);

        if (team != to) {
            UnitsManager_TeamInfo[team].team_type = TEAM_TYPE_NONE;
            settings->SetNumericValue(menu_team_player_setting[team], TEAM_TYPE_NONE);
        }
    }

    target.team_type = TEAM_TYPE_COMPUTER;
    target.team_clan = source.team_clan;
    target.team_points = source.team_points;
    target.stats_gold_spent_on_upgrades = source.stats_gold_spent_on_upgrades;
    target.team_units->SetGold(source.team_units->GetGold());

    for (int32_t topic = 0; topic < RESEARCH_TOPIC_COUNT; ++topic) {
        target.research_topics[topic] = source.research_topics[topic];
        target.research_topics[topic].allocation = 0;
    }

    for (int32_t i = 0; i < UNIT_END; ++i) {
        const ResourceID unit_type = static_cast<ResourceID>(i);

        if (UnitValues* const values = source.team_units->GetBaseUnitValues(unit_type)) {
            target.team_units->SetBaseUnitValues(unit_type, *target_values.Get(values));
        }

        if (UnitValues* const values = source.team_units->GetCurrentUnitValues(unit_type)) {
            target.team_units->SetCurrentUnitValues(unit_type, *target_values.Get(values));
        }
    }

    const Point middle(static_cast<int32_t>(sum_x / buildings), static_cast<int32_t>(sum_y / buildings));

    AutoplayDuel_TurnResources(from, to, middle);

    UnitsManager_TeamMissionSupplies[to].starting_position =
        AutoplayDuel_Turn(UnitsManager_TeamMissionSupplies[from].starting_position, false);

    int32_t placed{0};
    int32_t moved{0};
    int32_t left_out{0};
    int32_t platforms{0};

    for (const Item& item : base) {
        const Point turned = AutoplayDuel_Turn(item.position, item.is_building);
        Point site = turned;
        const bool is_ground = item.type == ROAD || item.type == SMLSLAB || item.type == LRGSLAB ||
                               item.type == BRIDGE || item.type == WTRPLTFM;
        const bool is_mobile =
            (ResourceManager_GetUnit(item.type).GetFlags() & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) != 0;
        const bool is_alone = item.type == GUNTURRT || item.type == ANTIMSSL || item.type == ANTIAIR ||
                              item.type == ARTYTRRT || item.type == RADAR;

        if (!AutoplayDuel_FindSite(item, to, site, is_mobile ? 20 : is_alone ? AutoplayDuel_MoveDistance : 0)) {
            if (item.type == ROAD || item.type == SMLSLAB || item.type == LRGSLAB) {
                platforms += AutoplayDuel_PlacePlatforms(item, to, turned) ? 1 : 0;
            }

            left_out += is_ground ? 0 : 1;

            continue;
        }

        AutoplayDuel_Place(item, to, site, target_values);

        ++placed;
        moved += site != turned ? 1 : 0;
    }

    /* the same army for both */
    ValueCopies army_copies[2];
    int32_t army_count{0};

    for (int32_t side = 0; side < 2; ++side) {
        const uint16_t team = side == 0 ? from : to;
        CTInfo& info = UnitsManager_TeamInfo[team];

        for (auto& [unit_type, values] : army_values) {
            info.team_units->SetCurrentUnitValues(unit_type, *army_copies[side].Get(values.Get()));
        }

        for (const Item& item : force) {
            /* the army starts where its team had it when that is the corner of the new base, turned otherwise */
            Point site = item.position;
            const Point corner = team == from ? middle : AutoplayDuel_Turn(middle, false);
            const Point turned = AutoplayDuel_Turn(site, false);

            if (Access_GetSquaredDistance(corner, turned) < Access_GetSquaredDistance(corner, site)) {
                site = turned;
            }

            if (AutoplayDuel_FindSite(item, team, site, 40)) {
                AutoplayDuel_Place(item, team, site, army_copies[side]);

                ++army_count;
            }
        }
    }

    for (const uint16_t team : {from, to}) {
        UnitsManager_TeamInfo[team].team_units->OptimizeComplexes(team);
    }

    /* both know where the base of the other is, as after a hundred turns of scouting */
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if (((*it).team == from || (*it).team == to) && !((*it).flags & GROUND_COVER)) {
            const uint16_t team = (*it).team == from ? to : from;

            AiPlayer_Teams[team].GetSpottedUnits().PushBack(
                *SmartPointer<SpottedUnit>(new (std::nothrow) SpottedUnit(it->Get(), team)));
        }
    }

    SDL_Log("Autoplay duel: team %i has the base of team %i turned by 180 degrees: %i units placed, %i of them moved, "
            "%i left out, %i on platforms, %i army units for both.",
            to + 1, from + 1, placed, moved, left_out, platforms, army_count);

    return true;
}
