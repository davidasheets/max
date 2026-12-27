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

#include "cyclebuttons.hpp"

#include <algorithm>
#include <map>
#include <vector>

#include "access.hpp"
#include "combatcycle.hpp"
#include "drawmap.hpp"
#include "factorystate.hpp"
#include "game_manager.hpp"
#include "ignoredunits.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

bool CycleButtons_IsOn() { return ResourceManager_GetSettings()->GetNumericValue("cycle_buttons", 1) != 0; }

int32_t CycleButtons_GetCategory() {
    const int32_t category = ResourceManager_GetSettings()->GetNumericValue("cycle_category", 0);

    return (category >= 0 && category < CYCLE_CATEGORY_COUNT) ? category : 0;
}

void CycleButtons_SetCategory(int32_t category) {
    const auto settings = ResourceManager_GetSettings();
    const int32_t clamped = std::clamp(category, 0, CYCLE_CATEGORY_COUNT - 1);

    settings->SetNumericValue("cycle_category", clamped);
    settings->SetNumericValue("cycle_category_mask", static_cast<int32_t>(1u << clamped));
    (void)settings->Save();
}

uint32_t CycleButtons_GetCategoryMask() {
    constexpr uint32_t kAllMask = (1u << CYCLE_CATEGORY_COUNT) - 1u;
    const int32_t raw = ResourceManager_GetSettings()->GetNumericValue("cycle_category_mask", 0);
    const uint32_t mask = static_cast<uint32_t>(raw) & kAllMask;

    if (mask != 0) {
        return mask;
    }

    return 1u << CycleButtons_GetCategory();
}

void CycleButtons_SetCategoryMask(uint32_t mask) {
    constexpr uint32_t kAllMask = (1u << CYCLE_CATEGORY_COUNT) - 1u;
    mask &= kAllMask;

    if (mask == 0) {
        mask = 1u;
    }

    int32_t first_cat = 0;

    for (int32_t i = 0; i < CYCLE_CATEGORY_COUNT; ++i) {
        if (mask & (1u << i)) {
            first_cat = i;
            break;
        }
    }

    const auto settings = ResourceManager_GetSettings();
    settings->SetNumericValue("cycle_category", first_cat);
    settings->SetNumericValue("cycle_category_mask", static_cast<int32_t>(mask));
    (void)settings->Save();
}

void CycleButtons_ToggleCategoryInMask(int32_t category) {
    if (category < 0 || category >= CYCLE_CATEGORY_COUNT) {
        return;
    }

    const uint32_t bit = 1u << category;
    uint32_t mask = CycleButtons_GetCategoryMask();

    if (mask & bit) {
        if ((mask & ~bit) != 0) {
            mask &= ~bit;
        }
    } else {
        mask |= bit;
    }

    CycleButtons_SetCategoryMask(mask);
}

const char* CycleButtons_GetMaskLetter(uint32_t mask) {
    int32_t count = 0;
    int32_t single = 0;

    for (int32_t i = 0; i < CYCLE_CATEGORY_COUNT; ++i) {
        if (mask & (1u << i)) {
            single = i;
            ++count;
        }
    }

    return (count <= 1) ? CycleButtons_GetLetter(single) : "M";
}

int32_t CycleButtons_GetNeighbourCategory(int32_t category, int32_t direction) {
    return (category + (direction < 0 ? CYCLE_CATEGORY_COUNT - 1 : 1)) % CYCLE_CATEGORY_COUNT;
}

const char* CycleButtons_GetLetter(int32_t category) {
    switch (category) {
        case CYCLE_CATEGORY_WAITING_BUILDERS:
            return _(dd84);
        case CYCLE_CATEGORY_IDLE_BUILDERS:
            return _(dd85);
        case CYCLE_CATEGORY_IDLE_SURVEYORS:
            return _(dd86);
        case CYCLE_CATEGORY_DAMAGED:
            return _(dd87);
        case CYCLE_CATEGORY_MOVES_LEFT:
            return _(dd88);
        case CYCLE_CATEGORY_OFF_NON_GENERATORS:
            return _(ddf6);
        case CYCLE_CATEGORY_IDLE_FACTORIES:
            return _(de8f);
        case CYCLE_CATEGORY_WAITING_IN_FACTORIES:
            return _(e25a);
        case CYCLE_CATEGORY_STORED_UNITS:
            return _(e25b);
        case CYCLE_CATEGORY_LOADED_TRANSPORTS:
            return _(e25c);
        case CYCLE_CATEGORY_ATTACKERS:
            return _(e25d);
        case CYCLE_CATEGORY_HIT:
            return _(e25e);
        case CYCLE_CATEGORY_IGNORED:
            return _(e25f);
        default:
            return _(dd89);
    }
}

const char* CycleButtons_GetName(int32_t category) {
    switch (category) {
        case CYCLE_CATEGORY_WAITING_BUILDERS:
            return _(dd78);
        case CYCLE_CATEGORY_IDLE_BUILDERS:
            return _(dd79);
        case CYCLE_CATEGORY_IDLE_SURVEYORS:
            return _(dd7a);
        case CYCLE_CATEGORY_DAMAGED:
            return _(dd7b);
        case CYCLE_CATEGORY_MOVES_LEFT:
            return _(dd7c);
        case CYCLE_CATEGORY_OFF_NON_GENERATORS:
            return _(dde4);
        case CYCLE_CATEGORY_IDLE_FACTORIES:
            return _(de90);
        case CYCLE_CATEGORY_WAITING_IN_FACTORIES:
            return _(e254);
        case CYCLE_CATEGORY_STORED_UNITS:
            return _(e255);
        case CYCLE_CATEGORY_LOADED_TRANSPORTS:
            return _(e256);
        case CYCLE_CATEGORY_ATTACKERS:
            return _(e257);
        case CYCLE_CATEGORY_HIT:
            return _(e258);
        case CYCLE_CATEGORY_IGNORED:
            return _(e259);
        default:
            return _(dd7d);
    }
}

const char* CycleButtons_GetEmptyMessage(int32_t category) {
    switch (category) {
        case CYCLE_CATEGORY_WAITING_BUILDERS:
            return _(dd7e);
        case CYCLE_CATEGORY_IDLE_BUILDERS:
            return _(dd7f);
        case CYCLE_CATEGORY_IDLE_SURVEYORS:
            return _(dd80);
        case CYCLE_CATEGORY_DAMAGED:
            return _(dd81);
        case CYCLE_CATEGORY_MOVES_LEFT:
            return _(dd82);
        case CYCLE_CATEGORY_OFF_NON_GENERATORS:
            return _(dde5);
        case CYCLE_CATEGORY_IDLE_FACTORIES:
            return _(de91);
        case CYCLE_CATEGORY_WAITING_IN_FACTORIES:
            return _(e260);
        case CYCLE_CATEGORY_STORED_UNITS:
            return _(e261);
        case CYCLE_CATEGORY_LOADED_TRANSPORTS:
            return _(e262);
        case CYCLE_CATEGORY_ATTACKERS:
            return _(e263);
        case CYCLE_CATEGORY_HIT:
            return _(e264);
        case CYCLE_CATEGORY_IGNORED:
            return _(e265);
        default:
            return _(dd83);
    }
}

/* a unit of the player that is alive and not stored inside a transport, hangar or other building */
static bool CycleButtons_IsOnMap(UnitInfo* unit, uint16_t team) {
    return unit->team == team && unit->hits > 0 && unit->GetOrder() != ORDER_EXPLODE &&
           unit->GetOrderState() != ORDER_STATE_DESTROY &&
           !(unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE);
}

bool CycleButtons_IsInCategory(UnitInfo* unit, int32_t category, uint16_t team) {
    if (!unit || !CycleButtons_IsOnMap(unit, team)) {
        return false;
    }

    /* item 262: an ignored unit is only in the category of the ignored units */
    if (IgnoredUnits_IsIgnored(unit) != (category == CYCLE_CATEGORY_IGNORED)) {
        return false;
    }

    switch (category) {
        case CYCLE_CATEGORY_WAITING_BUILDERS: {
            return (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) &&
                   unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY;
        }

        case CYCLE_CATEGORY_IDLE_BUILDERS: {
            return (unit->GetUnitType() == CONSTRCT || unit->GetUnitType() == ENGINEER) && DrawMap_IsIdleBuilder(unit);
        }

        case CYCLE_CATEGORY_IDLE_SURVEYORS: {
            return unit->GetUnitType() == SURVEYOR && DrawMap_IsIdleBuilder(unit);
        }

        case CYCLE_CATEGORY_DAMAGED: {
            return (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT | STATIONARY)) &&
                   !(unit->flags & GROUND_COVER) && (unit->flags & SELECTABLE) &&
                   unit->hits < unit->GetBaseValues()->GetAttribute(ATTRIB_HITS);
        }

        case CYCLE_CATEGORY_MOVES_LEFT: {
            /* the Next button also stops at units that wait for orders without any moves */
            return (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) && unit->speed > 0 &&
                   Access_IsValidNextUnit(unit);
        }

        case CYCLE_CATEGORY_SWITCHED_OFF: {
            return DrawMap_IsBuildingOff(unit);
        }

        case CYCLE_CATEGORY_OFF_NON_GENERATORS: {
            return unit->GetUnitType() != POWGEN && unit->GetUnitType() != POWERSTN && DrawMap_IsBuildingOff(unit);
        }

        case CYCLE_CATEGORY_IDLE_FACTORIES: {
            return (unit->flags & STATIONARY) && !unit->IsDisabled() &&
                   FactoryState_IsIdle(unit->GetUnitType(), unit->hits, static_cast<UnitOrderType>(unit->GetOrder()),
                                       static_cast<UnitOrderStateType>(unit->GetOrderState()));
        }

        case CYCLE_CATEGORY_WAITING_IN_FACTORIES: {
            return (unit->flags & STATIONARY) && FactoryState_IsFactoryType(unit->GetUnitType()) &&
                   unit->GetOrder() == ORDER_BUILD && unit->GetOrderState() == ORDER_STATE_UNIT_READY;
        }

        case CYCLE_CATEGORY_STORED_UNITS: {
            const ResourceID type = unit->GetUnitType();

            return (type == DEPOT || type == HANGAR || type == DOCK || type == BARRACKS) &&
                   Access_GetStoredUnitCount(unit) > 0;
        }

        case CYCLE_CATEGORY_LOADED_TRANSPORTS: {
            const ResourceID type = unit->GetUnitType();

            return (type == AIRTRANS || type == SEATRANS || type == CLNTRANS) && Access_GetStoredUnitCount(unit) > 0;
        }

        case CYCLE_CATEGORY_IGNORED: {
            return (unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT | STATIONARY)) &&
                   !(unit->flags & GROUND_COVER);
        }

        default: {
            /* the attackers and the units hit are no states of units, see CycleButtons_GetTargets */
            return false;
        }
    }
}

/* the categories that can hold buildings */
static bool CycleButtons_HasBuildings(int32_t category) {
    return category == CYCLE_CATEGORY_DAMAGED || category == CYCLE_CATEGORY_SWITCHED_OFF ||
           category == CYCLE_CATEGORY_OFF_NON_GENERATORS || category == CYCLE_CATEGORY_IDLE_FACTORIES ||
           category == CYCLE_CATEGORY_WAITING_IN_FACTORIES || category == CYCLE_CATEGORY_STORED_UNITS ||
           category == CYCLE_CATEGORY_IGNORED;
}

static void CycleButtons_Collect(SmartList<UnitInfo>& units, int32_t category, uint16_t team,
                                 std::vector<UnitInfo*>& found) {
    for (auto& unit : units) {
        if (CycleButtons_IsInCategory(&unit, category, team)) {
            found.push_back(&unit);
        }
    }
}

static std::vector<UnitInfo*> CycleButtons_GetUnits(int32_t category, uint16_t team) {
    std::vector<UnitInfo*> found;

    CycleButtons_Collect(UnitsManager_MobileLandSeaUnits, category, team, found);
    CycleButtons_Collect(UnitsManager_MobileAirUnits, category, team, found);

    if (CycleButtons_HasBuildings(category)) {
        CycleButtons_Collect(UnitsManager_StationaryUnits, category, team, found);
    }

    std::sort(found.begin(), found.end(), [](const UnitInfo* a, const UnitInfo* b) { return a->GetId() < b->GetId(); });

    return found;
}

static std::vector<CycleTarget> CycleButtons_GetTargetsInMask(uint32_t mask, uint16_t team);

int32_t CycleButtons_Count(int32_t category, uint16_t team) {
    if (category < 0 || category >= CYCLE_CATEGORY_COUNT) {
        return 0;
    }

    return static_cast<int32_t>(CycleButtons_GetTargetsInMask(1u << category, team).size());
}

/* When a factory with a finished unit is placed in exit mode, GameManager_SelectedUnit is the stored unit inside the
 * factory (ORDER_IDLE / ORDER_STATE_STORE, parent = factory) rather than the factory itself; map it back to its
 * container building so the next cycle step and the checklist index advance from that building.
 */
static UnitInfo* CycleButtons_ResolveSelectedUnit(UnitInfo* unit) {
    if (unit && unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE) {
        if (UnitInfo* const parent = unit->GetParent(); parent && parent->team == unit->team) {
            return parent;
        }
    }

    return unit;
}

int32_t CycleButtons_GetIndex(int32_t category, uint16_t team, UnitInfo* unit) {
    unit = CycleButtons_ResolveSelectedUnit(unit);

    const auto found = CycleButtons_GetUnits(category, team);
    const auto position = std::find(found.begin(), found.end(), unit);

    return position == found.end() ? 0 : static_cast<int32_t>(position - found.begin()) + 1;
}

UnitInfo* CycleButtons_FindUnit(int32_t category, uint16_t team, UnitInfo* selected, int32_t direction) {
    selected = CycleButtons_ResolveSelectedUnit(selected);

    const auto found = CycleButtons_GetUnits(category, team);

    if (found.empty()) {
        return nullptr;
    }

    const auto position = std::find(found.begin(), found.end(), selected);
    const int32_t count = static_cast<int32_t>(found.size());

    if (position == found.end()) {
        return direction < 0 ? found.back() : found.front();
    }

    const int32_t index = static_cast<int32_t>(position - found.begin());

    return found[(index + (direction < 0 ? count - 1 : 1)) % count];
}

static std::vector<UnitInfo*> CycleButtons_GetUnitsInMask(uint32_t mask, uint16_t team) {
    std::vector<UnitInfo*> found;

    const auto scan = [&](SmartList<UnitInfo>& list) {
        for (auto& unit : list) {
            for (int32_t cat = 0; cat < CYCLE_CATEGORY_COUNT; ++cat) {
                if ((mask & (1u << cat)) && CycleButtons_IsInCategory(&unit, cat, team)) {
                    found.push_back(&unit);
                    break;
                }
            }
        }
    };

    scan(UnitsManager_MobileLandSeaUnits);
    scan(UnitsManager_MobileAirUnits);

    bool has_buildings = false;

    for (int32_t cat = 0; cat < CYCLE_CATEGORY_COUNT; ++cat) {
        has_buildings = has_buildings || ((mask & (1u << cat)) && CycleButtons_HasBuildings(cat));
    }

    if (has_buildings) {
        scan(UnitsManager_StationaryUnits);
    }

    std::sort(found.begin(), found.end(), [](const UnitInfo* a, const UnitInfo* b) { return a->GetId() < b->GetId(); });

    return found;
}

/* item 261: the enemies that attacked the team (\p attackers) or its units that were hit, see combatcycle.hpp: a unit
 * that is there and in sight, or else the square of the entry; an own unit that is stored or ignored is left out, an
 * own unit that was destroyed is the square where it was destroyed
 */
static void CycleButtons_AddCombatTargets(bool attackers, uint16_t team, std::vector<CycleTarget>& targets) {
    const auto& entries = attackers ? CombatCycle_GetAttackers(team) : CombatCycle_GetVictims(team);

    if (entries.empty()) {
        return;
    }

    std::map<uint32_t, UnitInfo*> units;

    for (const CombatCycleEntry& entry : entries) {
        units[entry.id] = nullptr;
    }

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto& unit : *list) {
            const auto it = units.find(unit.GetId());

            if (it != units.end()) {
                it->second = &unit;
            }
        }
    }

    for (const CombatCycleEntry& entry : entries) {
        UnitInfo* const unit = units[entry.id];
        CycleTarget target;

        target.grid_x = entry.x;
        target.grid_y = entry.y;
        target.id = entry.id;

        if (attackers) {
            if (unit && unit->hits > 0 && unit->team != team && unit->IsVisibleToTeam(team) &&
                !(unit->GetOrder() == ORDER_IDLE && unit->GetOrderState() == ORDER_STATE_STORE)) {
                target.unit = unit;
                target.grid_x = unit->grid_x;
                target.grid_y = unit->grid_y;
            }

        } else if (unit && !entry.destroyed) {
            if (!CycleButtons_IsOnMap(unit, team) || IgnoredUnits_IsIgnored(unit)) {
                continue;
            }

            target.unit = unit;
            target.grid_x = unit->grid_x;
            target.grid_y = unit->grid_y;

        } else if (!entry.destroyed) {
            continue;
        }

        targets.push_back(target);
    }
}

static std::vector<CycleTarget> CycleButtons_GetTargetsInMask(uint32_t mask, uint16_t team) {
    std::vector<CycleTarget> targets;

    for (UnitInfo* const unit : CycleButtons_GetUnitsInMask(mask, team)) {
        CycleTarget target;

        target.unit = unit;
        target.grid_x = unit->grid_x;
        target.grid_y = unit->grid_y;
        target.id = unit->GetId();

        for (int32_t category = 0; category < CYCLE_CATEGORY_COUNT && target.category < 0; ++category) {
            if ((mask & (1u << category)) && CycleButtons_IsInCategory(unit, category, team)) {
                target.category = category;
            }
        }

        targets.push_back(target);
    }

    if (mask & (1u << CYCLE_CATEGORY_ATTACKERS)) {
        const size_t first = targets.size();

        CycleButtons_AddCombatTargets(true, team, targets);

        for (size_t i = first; i < targets.size(); ++i) {
            targets[i].category = CYCLE_CATEGORY_ATTACKERS;
        }
    }

    if (mask & (1u << CYCLE_CATEGORY_HIT)) {
        const size_t first = targets.size();

        CycleButtons_AddCombatTargets(false, team, targets);

        for (size_t i = first; i < targets.size(); ++i) {
            targets[i].category = CYCLE_CATEGORY_HIT;
        }
    }

    std::stable_sort(targets.begin(), targets.end(),
                     [](const CycleTarget& a, const CycleTarget& b) { return a.id < b.id; });

    /* a unit that is in two of the categories once */
    targets.erase(std::unique(targets.begin(), targets.end(),
                              [](const CycleTarget& a, const CycleTarget& b) {
                                  return a.id == b.id && a.unit == b.unit && a.grid_x == b.grid_x &&
                                         a.grid_y == b.grid_y;
                              }),
                  targets.end());

    return targets;
}

int32_t CycleButtons_CountInMask(uint32_t mask, uint16_t team) {
    return static_cast<int32_t>(CycleButtons_GetTargetsInMask(mask, team).size());
}

/* the square the last step went to, and the unit that was selected then: the next step goes on from that square */
static CycleTarget CycleButtons_LastSquare;
static UnitInfo* CycleButtons_LastSquareSelection{nullptr};
static bool CycleButtons_HasLastSquare{false};

bool CycleButtons_FindTargetInMask(uint32_t mask, uint16_t team, UnitInfo* selected, int32_t direction,
                                   CycleTarget* target) {
    const auto targets = CycleButtons_GetTargetsInMask(mask, team);

    if (targets.empty()) {
        return false;
    }

    const int32_t count = static_cast<int32_t>(targets.size());
    int32_t index = -1;

    /* a step to a square (a destroyed unit, an enemy out of sight) leaves the selection as it was: the next step goes
     * on from that square, not from the selected unit, which may be a step before it
     */
    if (CycleButtons_HasLastSquare && CycleButtons_LastSquareSelection == selected) {
        for (int32_t i = 0; i < count && index < 0; ++i) {
            if (!targets[i].unit && targets[i].id == CycleButtons_LastSquare.id &&
                targets[i].grid_x == CycleButtons_LastSquare.grid_x &&
                targets[i].grid_y == CycleButtons_LastSquare.grid_y) {
                index = i;
            }
        }
    }

    UnitInfo* const current = CycleButtons_ResolveSelectedUnit(selected);

    for (int32_t i = 0; i < count && index < 0; ++i) {
        if (current && targets[i].unit == current) {
            index = i;
        }
    }

    const int32_t next = index < 0 ? (direction < 0 ? count - 1 : 0) : (index + (direction < 0 ? count - 1 : 1)) % count;

    *target = targets[next];
    target->index = next + 1;
    target->count = count;

    CycleButtons_HasLastSquare = target->unit == nullptr;
    CycleButtons_LastSquare = *target;
    CycleButtons_LastSquareSelection = selected;

    return true;
}

UnitInfo* CycleButtons_FindUnitInMask(uint32_t mask, uint16_t team, UnitInfo* selected, int32_t direction) {
    selected = CycleButtons_ResolveSelectedUnit(selected);

    const auto found = CycleButtons_GetUnitsInMask(mask, team);

    if (found.empty()) {
        return nullptr;
    }

    const auto position = std::find(found.begin(), found.end(), selected);
    const int32_t count = static_cast<int32_t>(found.size());

    if (position == found.end()) {
        return direction < 0 ? found.back() : found.front();
    }

    const int32_t index = static_cast<int32_t>(position - found.begin());

    return found[(index + (direction < 0 ? count - 1 : 1)) % count];
}
