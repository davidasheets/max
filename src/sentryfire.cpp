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

#include "sentryfire.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>
#include <unordered_map>
#include <vector>

#include "access.hpp"
#include "behaviordefaults.hpp"
#include "game_manager.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "sentrytargets.hpp"
#include "settings.hpp"
#include "ticktimer.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

namespace {

/* a unit that was ordered to shoot at the end of the turn and has not started after this many milliseconds gives up,
 * so that the end of the turn never waits for ever
 */
constexpr uint64_t SentryFire_PendingLimit{15000};

/* when the pending unit began to wait */
std::unordered_map<uint32_t, uint64_t> SentryFire_PendingSince;
/* item 173: units on sentry targeting enemy buildings only (not mobile enemy units) */
std::set<uint32_t> SentryFire_BuildingsOnly;

bool SentryFire_IsHuman(const UnitInfo* unit) {
    return UnitsManager_TeamInfo[unit->team].team_type == TEAM_TYPE_PLAYER;
}

bool SentryFire_IsTurretType(ResourceID type) {
    return type == GUNTURRT || type == ANTIAIR || type == ARTYTRRT || type == ANTIMSSL;
}

/* a turret of the player that has a weapon */
bool SentryFire_IsTurret(const UnitInfo* unit) {
    return (unit->flags & STATIONARY) && SentryFire_IsTurretType(unit->GetUnitType()) &&
           unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0;
}

/* the units of the other teams that count as enemies of the shots of this file: the teams of the game, not the
 * derelict units of the aliens; mines stay hidden until they are stepped on
 */
bool SentryFire_IsEnemy(const UnitInfo* shooter, const UnitInfo* target) {
    const ResourceID type = target->GetUnitType();

    return target->team != shooter->team && target->team != PLAYER_TEAM_ALIEN &&
           (UnitsManager_TeamInfo[target->team].team_type == TEAM_TYPE_PLAYER ||
            UnitsManager_TeamInfo[target->team].team_type == TEAM_TYPE_COMPUTER ||
            UnitsManager_TeamInfo[target->team].team_type == TEAM_TYPE_REMOTE) &&
           target->hits > 0 && (target->flags & SELECTABLE) && !(target->flags & GROUND_COVER) && type != LANDMINE &&
           type != SEAMINE && target->GetOrder() != ORDER_EXPLODE && target->GetOrderState() != ORDER_STATE_DESTROY &&
           target->GetOrder() != ORDER_IDLE && target->IsVisibleToTeam(shooter->team);
}

/* the target is in range from where the shooter stands, as UnitsManager_PursueEnemy sees it */
bool SentryFire_IsInRange(UnitInfo* shooter, UnitInfo* target, Point& position, int32_t& distance_squared) {
    const int32_t range = shooter->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    position = UnitsManager_GetAttackPosition(shooter, target);
    distance_squared = Access_GetSquaredDistance(shooter, position);

    return distance_squared <= range * range && Access_IsWithinAttackRange(shooter, position.x, position.y, range);
}

/* the enemy unit or building has a unit or building of the shooter's team in its range */
bool SentryFire_Threatens(UnitInfo* building, uint16_t team) {
    const int32_t range = building->GetBaseValues()->GetAttribute(ATTRIB_RANGE);

    for (auto* units :
         {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            UnitInfo* const unit = it->Get();

            if (unit->team == team && unit->hits > 0 && !(unit->flags & GROUND_COVER) &&
                unit->GetOrder() != ORDER_IDLE && Access_IsValidAttackTarget(building, unit) &&
                Access_IsWithinAttackRange(building, unit->grid_x, unit->grid_y, range) &&
                Access_GetSquaredDistance(building, unit) <= range * range) {
                return true;
            }
        }
    }

    return false;
}

/* item 275: taking the connector out of the complex of the enemy cuts a large part of its buildings off (see
 * SentryTargets_IsLargeSplit)
 */
bool SentryFire_SplitsComplex(UnitInfo* connector) {
    Complex* const complex = connector->GetComplex();

    if (!complex) {
        return false;
    }

    std::vector<UnitInfo*> nodes;

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        if ((*it).GetComplex() == complex && (*it).hits > 0) {
            nodes.push_back(it->Get());
        }
    }

    std::vector<std::vector<size_t>> neighbours(nodes.size());
    std::vector<int32_t> weights(nodes.size(), 0);
    int32_t total_weight = 0;
    size_t connector_index = nodes.size();

    for (size_t index = 0; index < nodes.size(); ++index) {
        std::vector<UnitInfo*> connected;

        if (nodes[index] == connector) {
            connector_index = index;
        }

        /* the buildings count, the connectors only hold them together */
        if (nodes[index]->GetUnitType() != CNCT_4W) {
            weights[index] = 1;
            ++total_weight;
        }

        nodes[index]->GetConnectedBuildings(connected);

        for (UnitInfo* const other : connected) {
            const auto found = std::find(nodes.begin(), nodes.end(), other);

            if (found != nodes.end()) {
                neighbours[index].push_back(static_cast<size_t>(found - nodes.begin()));
            }
        }
    }

    return connector_index < nodes.size() && SentryTargets_SplitsGraph(neighbours, connector_index) &&
           SentryTargets_IsLargeSplit(SentryTargets_GetCutOffWeight(neighbours, weights, connector_index),
                                      total_weight);
}

/* item 275: the connector of the shooters' team that cuts a complex apart, one per team and turn: once one is shot at,
 * the other such connectors are connectors like all others until the next turn
 */
struct SentryFire_SplitPick {
    int32_t turn{-1};
    uint32_t id{0};
};

std::unordered_map<uint16_t, SentryFire_SplitPick> SentryFire_SplitPicks;

bool SentryFire_IsSplitAllowed(uint16_t team, uint32_t id) {
    const auto pick = SentryFire_SplitPicks.find(team);

    return pick == SentryFire_SplitPicks.end() || pick->second.turn != GameManager_TurnCounter ||
           pick->second.id == id;
}

struct SentryFire_Entry {
    SentryCandidate candidate;
    UnitInfo* unit;
    Point position;
};

/* what the shooter can hit from where it stands: the enemy units (any) and, when \p buildings, the buildings */
std::vector<SentryFire_Entry> SentryFire_GetEntries(UnitInfo* shooter, bool buildings) {
    std::vector<SentryFire_Entry> entries;
    const int32_t shots = std::min<int32_t>(shooter->shots, shooter->ammo);

    const auto add = [&](UnitInfo* target, SentryTargetClass target_class) {
        Point position;
        int32_t distance_squared;

        if (!SentryFire_IsEnemy(shooter, target) || !Access_IsValidAttackTarget(shooter, target) ||
            !SentryFire_IsInRange(shooter, target, position, distance_squared) ||
            Access_GetAttackTarget(shooter, position.x, position.y) != target) {
            return;
        }

        const bool armed = target->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0;
        const bool threatens = armed && SentryFire_Threatens(target, shooter->team);

        if (target_class == SENTRY_TARGET_UNIT) {
            target_class = SentryTargets_GetUnitClass(armed, threatens);

        } else {
            const bool splits = target->GetUnitType() == CNCT_4W &&
                                SentryFire_IsSplitAllowed(shooter->team, target->GetId()) &&
                                SentryFire_SplitsComplex(target);

            target_class = SentryTargets_GetBuildingClass(target->GetUnitType(), armed, threatens, splits);
        }

        const bool can_destroy = shots * UnitsManager_GetAttackDamage(shooter, target, 0) >= target->hits;

        entries.push_back({{target->GetId(), target_class, can_destroy, target->hits,
                            target->GetBaseValues()->GetAttribute(ATTRIB_HITS), distance_squared},
                           target,
                           position});
    };

    if (!SentryFire_IsBuildingsOnly(shooter)) {
        for (auto* units : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
            for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                add(it->Get(), SENTRY_TARGET_UNIT);
            }
        }
    }

    /* item 275: the buildings take part with the units, a threatening building comes before the other units */
    if (buildings) {
        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            add(it->Get(), SENTRY_TARGET_OTHER);
        }
    }

    return entries;
}

/* the unit stands on sentry and may shoot at the end of the turn (rules 145 to 147) */
bool SentryFire_IsShooter(const UnitInfo* unit) {
    return SentryFire_TakesPart(unit) && unit->IsOnSentry() &&
           unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER && unit->shots > 0 && unit->ammo > 0 &&
           !unit->disabled_reaction_fire;
}

void SentryFire_Shoot(UnitInfo* shooter) {
    std::vector<SentryFire_Entry> entries = SentryFire_GetEntries(shooter, true);

    while (!entries.empty()) {
        std::vector<SentryCandidate> candidates;

        for (const auto& entry : entries) {
            candidates.push_back(entry.candidate);
        }

        const auto index = static_cast<size_t>(SentryTargets_Choose(candidates));
        const SentryFire_Entry entry = entries[index];

        /* only what a click on the target would attack */
        if (Access_GetAttackTarget(shooter, entry.position.x, entry.position.y) == entry.unit) {
            const bool building_mode = shooter->sentry_buildings;
            const bool buildings_only = SentryFire_BuildingsOnly.find(shooter->GetId()) != SentryFire_BuildingsOnly.end();

            if (entry.candidate.target_class == SENTRY_TARGET_SPLIT) {
                SentryFire_SplitPicks[shooter->team] = {GameManager_TurnCounter, entry.unit->GetId()};
            }

            GameManager_OrderAttack(shooter, entry.position.x, entry.position.y);

            shooter->sentry_buildings = building_mode;
            if (buildings_only) {
                SentryFire_BuildingsOnly.insert(shooter->GetId());
            } else {
                SentryFire_BuildingsOnly.erase(shooter->GetId());
            }
            shooter->attack_from_sentry = true;
            shooter->sentry_fire = true;

            return;
        }

        entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

/* ends the attack of the unit and puts it back on sentry */
void SentryFire_BackOnSentry(UnitInfo* unit) {
    unit->path = nullptr;
    unit->SetEnemy(nullptr);
    unit->sentry_fire = false;
    unit->attack_from_sentry = false;

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_38(unit);
    }

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_CLEAR_PATH);
    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_SENTRY, ORDER_STATE_EXECUTING_ORDER);
}

}  // namespace

bool SentryFire_IsAvailable() { return !Remote_IsNetworkGame; }

bool SentryFire_IsStopAvailable(const UnitInfo* unit) {
    return TurretsAbortAttack_IsOn() && SentryFire_IsHuman(unit) && SentryFire_IsTurret(unit) && unit->hits > 0 &&
           unit->GetOrder() == ORDER_MOVE_TO_ATTACK && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;
}

void SentryFire_StopAttack(UnitInfo* unit) {
    const bool to_sentry =
        unit->attack_from_sentry || ResourceManager_GetSettings()->GetNumericValue("auto_sentry_turrets") != 0;

    unit->path = nullptr;
    unit->SetEnemy(nullptr);
    unit->sentry_fire = false;
    unit->attack_from_sentry = false;

    if (Remote_IsNetworkGame) {
        Remote_SendNetPacket_38(unit);
    }

    UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_AWAIT, ORDER_STATE_CLEAR_PATH);

    if (to_sentry) {
        if (!BehaviorDefaults_ApplyTurretDefault(unit)) {
            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_SENTRY, ORDER_STATE_EXECUTING_ORDER);
        }
    }

    GameManager_UpdateInfoDisplay(unit);
}

bool SentryFire_CanAttackBuildings(const UnitInfo* unit) {
    if (unit->hits <= 0 || unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) <= 0 ||
        unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO) <= 0) {
        return false;
    }

    /* item 300: aircraft that can hit the ground (ground attack planes) take part like the mobile land units */
    if (!(unit->flags & (STATIONARY | MOBILE_LAND_UNIT | MOBILE_SEA_UNIT | MOBILE_AIR_UNIT)) ||
        (unit->flags & GROUND_COVER)) {
        return false;
    }

    const ResourceID type = unit->GetUnitType();

    return type != LANDMINE && type != SEAMINE && type != COMMANDO &&
           (Access_GetValidAttackTargetTypes(type) & STATIONARY) != 0 &&
           (!(unit->flags & STATIONARY) || SentryFire_IsTurretType(type));
}

/* the rule of the kind of the unit (rules 145 and 146) is on, in a game that is not a network game */
static bool SentryFire_IsKindOn(const UnitInfo* unit) {
    return SentryFire_IsAvailable() &&
           ((unit->flags & STATIONARY) ? TurretsTargetBuildings_IsOn() : UnitsTargetBuildings_IsOn());
}

bool SentryFire_IsBuildingButtonAvailable(const UnitInfo* unit) {
    return BuildingAttackButton_IsOn() && SentryFire_IsHuman(unit) && SentryFire_IsKindOn(unit) &&
           SentryFire_CanAttackBuildings(unit);
}

bool SentryFire_IsBuildingMode(const UnitInfo* unit) {
    return unit->sentry_buildings && unit->IsOnSentry() && BuildingAttackButton_IsOn() &&
           SentryFire_IsKindOn(unit);
}

bool SentryFire_SentryButtonClick(UnitInfo* unit) {
    const bool was_building_mode = SentryFire_IsBuildingMode(unit);

    unit->sentry_buildings = false;
    SentryFire_BuildingsOnly.erase(unit->GetId());

    return was_building_mode;
}

void SentryFire_BuildingButtonClick(UnitInfo* unit) {
    unit->path = nullptr;
    unit->disabled_reaction_fire = false;

    if (SentryFire_IsBuildingMode(unit)) {
        unit->sentry_buildings = false;
        SentryFire_BuildingsOnly.erase(unit->GetId());

        UnitsManager_LeaveSentry(unit);

        GameManager_UpdateInfoDisplay(unit);

    } else {
        const bool on_sentry = unit->IsOnSentry();

        if (!on_sentry) {
            UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_SENTRY, ORDER_STATE_EXECUTING_ORDER);
        }

        unit->sentry_buildings = true;

        GameManager_UpdateInfoDisplay(unit);

        if (!on_sentry) {
            GameManager_AutoSelectNext(unit);
        }
    }
}

bool SentryFire_TakesPart(const UnitInfo* unit) {
    if (unit->hits <= 0 || !SentryFire_IsHuman(unit) || !SentryFire_IsKindOn(unit) ||
        !SentryFire_CanAttackBuildings(unit)) {
        return false;
    }

    return !BuildingAttackButton_IsOn() || unit->sentry_buildings;
}

void SentryFire_OrderGiven(UnitInfo* unit, bool attacks) {
    const bool from_sentry = attacks && SentryFire_IsAttackFromSentry(unit);

    unit->sentry_buildings = false;
    SentryFire_BuildingsOnly.erase(unit->GetId());
    unit->sentry_fire = false;
    unit->attack_from_sentry = from_sentry;
}

bool SentryFire_IsAttackFromSentry(const UnitInfo* unit) {
    return unit->IsOnSentry() || (unit->GetOrder() == ORDER_MOVE_TO_ATTACK && unit->attack_from_sentry);
}

void SentryFire_RunEndTurnPass(uint16_t team) {
    if (!SentryFire_IsAvailable() || UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER ||
        (!TurretsTargetBuildings_IsOn() && !UnitsTargetBuildings_IsOn())) {
        return;
    }

    /* the order of the units is the order of their ids, the result never depends on the lists */
    std::vector<SmartPointer<UnitInfo>> shooters;

    for (auto* units :
         {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).team == team && SentryFire_IsShooter(it->Get())) {
                shooters.emplace_back(it->Get());
            }
        }
    }

    std::sort(shooters.begin(), shooters.end(),
              [](const SmartPointer<UnitInfo>& first, const SmartPointer<UnitInfo>& second) {
                  return first->GetId() < second->GetId();
              });

    for (auto& shooter : shooters) {
        if (shooter->hits > 0 && SentryFire_IsShooter(shooter.Get())) {
            SentryFire_Shoot(shooter.Get());
        }
    }
}

bool SentryFire_ReturnsToSentry(const UnitInfo* unit) { return unit->sentry_fire; }

void SentryFire_Continue(UnitInfo* unit) {
    /* a unit that shot the shots of its target goes on with the next one: no more than a few targets per turn, so
     * that a target that cannot be hit never keeps the end of the turn waiting
     */
    constexpr int32_t max_targets{8};

    static std::unordered_map<uint16_t, std::pair<int32_t, int32_t>> targets_of_turn;

    auto& [turn, count] = targets_of_turn.try_emplace(unit->GetId(), GameManager_TurnCounter, 0).first->second;

    if (turn != GameManager_TurnCounter) {
        turn = GameManager_TurnCounter;
        count = 0;
    }

    if (count < max_targets && SentryFire_IsShooter(unit)) {
        ++count;

        SentryFire_Shoot(unit);
    }
}

bool SentryFire_IsPending(const UnitInfo& unit) {
    if (!unit.sentry_fire) {
        return false;
    }

    const UnitInfo* const enemy = unit.GetEnemy();
    const bool waiting = unit.hits > 0 && unit.GetOrder() == ORDER_MOVE_TO_ATTACK &&
                         unit.GetOrderState() == ORDER_STATE_EXECUTING_ORDER && unit.shots > 0 && unit.ammo > 0 &&
                         enemy && enemy->hits > 0;

    if (!waiting) {
        SentryFire_PendingSince.erase(unit.GetId());

        return false;
    }

    const uint64_t now = TickTimer_GetGameTime();

    /* item 236: while another unit's shot, missile flight, or reaction is in progress, this unit is only waiting its
     * turn in the queue rather than stalled; refresh its timestamp so long missile volleys never time out later turrets.
     */
    if (UnitsManager_ParticleUnits.GetCount() > 0 || UnitsManager_PendingAttacks.GetCount() > 0 ||
        UnitsManager_CombatEffectsActive || UnitsManager_OrdersPending || UnitsManager_DelayedReactionsPending) {
        SentryFire_PendingSince[unit.GetId()] = now;

        return true;
    }

    const uint64_t since = SentryFire_PendingSince.try_emplace(unit.GetId(), now).first->second;

    if (now - since > SentryFire_PendingLimit) {
        SentryFire_PendingSince.erase(unit.GetId());

        SentryFire_BackOnSentry(const_cast<UnitInfo*>(&unit));

        return false;
    }

    return true;
}

std::string SentryFire_SaveState() {
    json ids = json::array();

    for (auto* units :
         {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            if ((*it).sentry_buildings && (*it).hits > 0 && (*it).IsOnSentry()) {
                ids.push_back((*it).GetId());
            }
        }
    }

    json data = json::object();

    data["units"] = ids;

    json bonly = json::array();

    for (const uint32_t id : SentryFire_BuildingsOnly) {
        bonly.push_back(id);
    }

    data["buildings_only"] = bonly;

    return data.dump();
}

void SentryFire_Clear() {
    SentryFire_PendingSince.clear();
    SentryFire_BuildingsOnly.clear();

    for (auto* units :
         {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            (*it).sentry_buildings = false;
            (*it).attack_from_sentry = false;
            (*it).sentry_fire = false;
        }
    }
}

bool SentryFire_LoadState(const std::string& text) {
    SentryFire_Clear();

    try {
        const json data = json::parse(text);

        if (!data.is_object()) {
            return false;
        }

        const json ids = data.value("units", json::array());

        if (!ids.is_array()) {
            return false;
        }

        for (const auto& entry : ids) {
            if (!entry.is_number_integer()) {
                continue;
            }

            const auto id = static_cast<uint16_t>(entry.get<int32_t>());

            for (auto* units :
                 {&UnitsManager_StationaryUnits, &UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits}) {
                for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
                    if ((*it).GetId() == id && (*it).hits > 0) {
                        (*it).sentry_buildings = true;
                    }
                }
            }
        }

        if (data.contains("buildings_only") && data["buildings_only"].is_array()) {
            for (const auto& entry : data["buildings_only"]) {
                if (entry.is_number_integer()) {
                    SentryFire_BuildingsOnly.insert(static_cast<uint32_t>(entry.get<int32_t>()));
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("Units in the building attack mode of the save file are damaged (%s).", e.what());

        SentryFire_Clear();

        return false;
    }

    return true;
}

bool SentryFire_IsBuildingsOnly(const UnitInfo* unit) {
    return unit && unit->IsOnSentry() &&
           SentryFire_BuildingsOnly.find(unit->GetId()) != SentryFire_BuildingsOnly.end();
}

SentryFireMode SentryFire_GetMode(const UnitInfo* unit) {
    if (!unit || !unit->IsOnSentry() || !unit->sentry_buildings) {
        return SENTRY_MODE_UNITS;
    }

    return SentryFire_IsBuildingsOnly(unit) ? SENTRY_MODE_BUILDINGS : SENTRY_MODE_BOTH;
}

void SentryFire_SetMode(UnitInfo* unit, SentryFireMode mode, bool auto_select) {
    if (!unit) {
        return;
    }

    unit->path = nullptr;
    unit->disabled_reaction_fire = false;

    const bool was_sentry = unit->IsOnSentry();

    if (!was_sentry) {
        UnitsManager_SetNewOrder(unit, ORDER_REQUEST_COMMAND, ORDER_SENTRY, ORDER_STATE_EXECUTING_ORDER);
    }

    if (mode == SENTRY_MODE_UNITS) {
        unit->sentry_buildings = false;
        SentryFire_BuildingsOnly.erase(unit->GetId());
    } else if (mode == SENTRY_MODE_BUILDINGS) {
        unit->sentry_buildings = true;
        SentryFire_BuildingsOnly.insert(unit->GetId());
    } else {
        unit->sentry_buildings = true;
        SentryFire_BuildingsOnly.erase(unit->GetId());
    }

    if (GameManager_SelectedUnit == unit) {
        GameManager_UpdateInfoDisplay(unit);
    }

    if (!was_sentry && auto_select) {
        GameManager_AutoSelectNext(unit);
    }
}
