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

#include "behaviordefaults.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <nlohmann/json.hpp>
#include <set>
#include <vector>

#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "sentryfire.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct BehaviorKindInfo {
    ResourceID unit_type;
    const char* key;  // the name in the save and in settings.json
};

constexpr std::array<BehaviorKindInfo, BEHAVIOR_KIND_COUNT> BehaviorDefaults_Kinds{{
    {REPAIR, "repair"},
    {BULLDOZR, "bulldozer"},
    {SPLYTRCK, "supply"},
    {SURVEYOR, "surveyor"},
    {SCOUT, "scout"},
    {AWAC, "awac"},
    {FASTBOAT, "fastboat"},
    {GUNTURRT, "gun_turret"},
    {ANTIAIR, "anti_air"},
    {ANTIMSSL, "missile_turret"},
    {ARTYTRRT, "artillery_turret"},
    {BOMBER, "attack_plane"},
}};

/* the setting with the last defaults chosen, for new games */
constexpr const char* BehaviorDefaults_SettingKey = "behavior_defaults";

std::array<std::array<BehaviorMode, BEHAVIOR_KIND_COUNT>, PLAYER_TEAM_MAX> BehaviorDefaults_Modes{};

/* the units made by a factory or a builder that wait for their default, by unit id */
std::set<uint32_t> BehaviorDefaults_Pending;

bool BehaviorDefaults_IsTurret(BehaviorKind kind) {
    return kind == BEHAVIOR_GUN_TURRET || kind == BEHAVIOR_ANTI_AIR || kind == BEHAVIOR_MISSILE_TURRET ||
           kind == BEHAVIOR_ARTILLERY_TURRET;
}

/* item 300: the kinds with the sentry modes: the turrets and the ground attack planes */
bool BehaviorDefaults_HasSentryModes(BehaviorKind kind) {
    return BehaviorDefaults_IsTurret(kind) || kind == BEHAVIOR_ATTACK_PLANE;
}

/* the mode a new unit of the kind has without the panel: turrets start on sentry against units
 * (UnitsManager_DeployUnit), the others wait for orders
 */
BehaviorMode BehaviorDefaults_GetUsualMode(BehaviorKind kind) {
    return BehaviorDefaults_IsTurret(kind) ? BEHAVIOR_MODE_SENTRY_UNITS : BEHAVIOR_MODE_WAIT;
}

bool BehaviorDefaults_FindKind(ResourceID unit_type, BehaviorKind* kind) {
    for (int32_t index = 0; index < BEHAVIOR_KIND_COUNT; ++index) {
        if (BehaviorDefaults_Kinds[index].unit_type == unit_type) {
            *kind = static_cast<BehaviorKind>(index);

            return true;
        }
    }

    return false;
}

/* the rule of the Auto mode of a kind is on */
bool BehaviorDefaults_IsAutoOn(BehaviorKind kind) {
    switch (kind) {
        case BEHAVIOR_REPAIR:
            return AutoRepair_IsOn();

        case BEHAVIOR_BULLDOZER:
            return AutoBulldozers_IsOn();

        case BEHAVIOR_SUPPLY:
            return AutoSupply_IsOn();

        case BEHAVIOR_SURVEYOR:
            return true;

        case BEHAVIOR_SCOUT:
        case BEHAVIOR_AWAC:
        case BEHAVIOR_FASTBOAT:
            return AutoScouting_IsOn();

        default:
            return false;
    }
}

/* the units of the kind can be put on sentry against buildings (rules 145 or 146, and 147; not anti aircraft
 * turrets); the ground attack planes go with the mobile units (146)
 */
bool BehaviorDefaults_HasBuildingModes(BehaviorKind kind) {
    const bool rule = kind == BEHAVIOR_ATTACK_PLANE ? UnitsTargetBuildings_IsOn() : TurretsTargetBuildings_IsOn();

    return kind != BEHAVIOR_ANTI_AIR && BuildingAttackButton_IsOn() && rule && SentryFire_IsAvailable();
}

bool BehaviorDefaults_IsModeAvailable(BehaviorKind kind, BehaviorMode mode) {
    BehaviorMode modes[BEHAVIOR_MODE_COUNT]{};
    const int32_t count = BehaviorDefaults_GetModes(kind, modes);

    for (int32_t index = 0; index < count; ++index) {
        if (modes[index] == mode) {
            return true;
        }
    }

    return false;
}

std::string BehaviorDefaults_WriteModes(const std::array<BehaviorMode, BEHAVIOR_KIND_COUNT>& modes) {
    nlohmann::json json = nlohmann::json::object();

    for (int32_t index = 0; index < BEHAVIOR_KIND_COUNT; ++index) {
        json[BehaviorDefaults_Kinds[index].key] = static_cast<int32_t>(modes[index]);
    }

    return json.dump();
}

void BehaviorDefaults_ReadModes(const nlohmann::json& json, std::array<BehaviorMode, BEHAVIOR_KIND_COUNT>& modes) {
    for (int32_t index = 0; index < BEHAVIOR_KIND_COUNT; ++index) {
        modes[index] = BehaviorDefaults_GetUsualMode(static_cast<BehaviorKind>(index));
    }

    if (!json.is_object()) {
        return;
    }

    for (int32_t index = 0; index < BEHAVIOR_KIND_COUNT; ++index) {
        const auto entry = json.find(BehaviorDefaults_Kinds[index].key);

        if (entry != json.end() && entry->is_number_integer()) {
            const int32_t value = entry->get<int32_t>();

            if (value >= 0 && value < BEHAVIOR_MODE_COUNT) {
                modes[index] = static_cast<BehaviorMode>(value);
            }
        }
    }
}

}  // namespace

bool BehaviorDefaults_IsAvailable() { return !Remote_IsNetworkGame; }

ResourceID BehaviorDefaults_GetUnitType(BehaviorKind kind) { return BehaviorDefaults_Kinds[kind].unit_type; }

const char* BehaviorDefaults_GetKindName(BehaviorKind kind) {
    return ResourceManager_GetUnit(BehaviorDefaults_Kinds[kind].unit_type).GetSingularName().data();
}

const char* BehaviorDefaults_GetModeName(BehaviorMode mode) {
    switch (mode) {
        case BEHAVIOR_MODE_WAIT:
            return _(df3f);

        case BEHAVIOR_MODE_AUTO:
            return _(0286);

        case BEHAVIOR_MODE_REPAIR:
            return _(1196);

        case BEHAVIOR_MODE_UPGRADE:
            return _(7ec0);

        case BEHAVIOR_MODE_REPAIR_UPGRADE:
            return _(df1d);

        case BEHAVIOR_MODE_SENTRY_UNITS:
            return _(df40);

        case BEHAVIOR_MODE_SENTRY_BUILDINGS:
            return _(df41);

        case BEHAVIOR_MODE_SENTRY_BOTH:
            return _(df42);

        default:
            return "";
    }
}

int32_t BehaviorDefaults_GetModes(BehaviorKind kind, BehaviorMode* modes) {
    int32_t count = 0;

    modes[count++] = BEHAVIOR_MODE_WAIT;

    if (BehaviorDefaults_HasSentryModes(kind)) {
        modes[count++] = BEHAVIOR_MODE_SENTRY_UNITS;

        if (BehaviorDefaults_HasBuildingModes(kind)) {
            modes[count++] = BEHAVIOR_MODE_SENTRY_BUILDINGS;
            modes[count++] = BEHAVIOR_MODE_SENTRY_BOTH;
        }

    } else if (kind == BEHAVIOR_REPAIR) {
        if (AutoRepair_IsOn()) {
            modes[count++] = BEHAVIOR_MODE_REPAIR;

            if (RepairUpgrade_IsOn()) {
                modes[count++] = BEHAVIOR_MODE_UPGRADE;
                modes[count++] = BEHAVIOR_MODE_REPAIR_UPGRADE;
            }
        }

    } else if (BehaviorDefaults_IsAutoOn(kind)) {
        modes[count++] = BEHAVIOR_MODE_AUTO;
    }

    return count;
}

BehaviorMode BehaviorDefaults_GetMode(uint16_t team, BehaviorKind kind) {
    if (team >= PLAYER_TEAM_MAX || kind < 0 || kind >= BEHAVIOR_KIND_COUNT) {
        return BEHAVIOR_MODE_WAIT;
    }

    return BehaviorDefaults_Modes[team][kind];
}

void BehaviorDefaults_SetMode(uint16_t team, BehaviorKind kind, BehaviorMode mode) {
    if (team >= PLAYER_TEAM_MAX || kind < 0 || kind >= BEHAVIOR_KIND_COUNT) {
        return;
    }

    BehaviorDefaults_Modes[team][kind] = mode;

    /* the last defaults chosen are those of the next new game */
    ResourceManager_GetSettings()->SetStringValue(BehaviorDefaults_SettingKey,
                                                  BehaviorDefaults_WriteModes(BehaviorDefaults_Modes[team]));
    (void)ResourceManager_GetSettings()->Save();
}

void BehaviorDefaults_MarkNew(UnitInfo* unit) {
    BehaviorKind kind;

    /* item 235: mark every newly built player unit of a supported kind even when its current default is the usual mode,
     * so changing the Behavior panel default while the unit still waits in its factory (or while its builder has not
     * left a finished turret yet) applies the updated default once the unit enters service on the map.
     */
    if (!unit || !BehaviorDefaults_IsAvailable() || unit->team >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER ||
        !BehaviorDefaults_FindKind(unit->GetUnitType(), &kind)) {
        return;
    }

    BehaviorDefaults_Pending.insert(unit->GetId());
}

void BehaviorDefaults_Unmark(const UnitInfo* unit) {
    if (!BehaviorDefaults_Pending.empty() && unit) {
        BehaviorDefaults_Pending.erase(unit->GetId());
    }
}

bool BehaviorDefaults_IsPending(const UnitInfo* unit) {
    return !BehaviorDefaults_Pending.empty() && unit &&
           BehaviorDefaults_Pending.find(unit->GetId()) != BehaviorDefaults_Pending.end();
}

void BehaviorDefaults_ApplyIfPending(UnitInfo* unit) {
    if (BehaviorDefaults_Pending.empty() || !unit) {
        return;
    }

    if ((unit->GetOrder() != ORDER_AWAIT && unit->GetOrder() != ORDER_SENTRY) ||
        unit->GetOrderState() != ORDER_STATE_EXECUTING_ORDER) {
        return;
    }

    const auto entry = BehaviorDefaults_Pending.find(unit->GetId());

    if (entry == BehaviorDefaults_Pending.end()) {
        return;
    }

    BehaviorDefaults_Pending.erase(entry);

    BehaviorKind kind;

    if (!BehaviorDefaults_IsAvailable() || unit->hits <= 0 || unit->team >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER ||
        !BehaviorDefaults_FindKind(unit->GetUnitType(), &kind)) {
        return;
    }

    BehaviorMode mode = BehaviorDefaults_Modes[unit->team][kind];

    /* a rule switched off since the default was chosen takes the mode away: a turret against buildings then stands on
     * sentry against units, the other modes are not applied
     */
    if (!BehaviorDefaults_IsModeAvailable(kind, mode)) {
        if (!BehaviorDefaults_IsTurret(kind)) {
            return;
        }

        mode = BEHAVIOR_MODE_SENTRY_UNITS;
    }

    if (mode == BehaviorDefaults_GetUsualMode(kind)) {
        return;
    }

    switch (mode) {
        case BEHAVIOR_MODE_WAIT: {
            /* a turret off sentry, as the Off button of the Sentry menu takes it off */
            (void)SentryFire_SentryButtonClick(unit);
            unit->path = nullptr;
            unit->disabled_reaction_fire = false;

            UnitsManager_SetNewOrder(unit, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
        } break;

        case BEHAVIOR_MODE_AUTO: {
            switch (kind) {
                case BEHAVIOR_BULLDOZER: {
                    UnitsManager_SetAutoBulldozer(unit, true);
                } break;

                case BEHAVIOR_SUPPLY: {
                    UnitsManager_SetAutoSupply(unit, true);
                } break;

                case BEHAVIOR_SURVEYOR: {
                    UnitsManager_SetAutoSurvey(unit, true);
                } break;

                default: {
                    UnitsManager_SetAutoScout(unit, true);
                } break;
            }
        } break;

        case BEHAVIOR_MODE_REPAIR: {
            UnitsManager_SetAutoRepair(unit, true);
        } break;

        case BEHAVIOR_MODE_UPGRADE: {
            UnitsManager_SetAutoUpgrade(unit, true);
        } break;

        case BEHAVIOR_MODE_REPAIR_UPGRADE: {
            UnitsManager_SetAutoRepair(unit, true);
            UnitsManager_SetAutoUpgrade(unit, true);
        } break;

        case BEHAVIOR_MODE_SENTRY_UNITS: {
            SentryFire_SetMode(unit, SENTRY_MODE_UNITS, false);
        } break;

        case BEHAVIOR_MODE_SENTRY_BUILDINGS: {
            SentryFire_SetMode(unit, SENTRY_MODE_BUILDINGS, false);
        } break;

        case BEHAVIOR_MODE_SENTRY_BOTH: {
            SentryFire_SetMode(unit, SENTRY_MODE_BOTH, false);
        } break;

        default: {
        } break;
    }
}

/* item 234: puts an existing unit into \p mode, switching off what it did before (an Auto mode, sentry) */
static bool BehaviorDefaults_ApplyModeToUnit(UnitInfo* unit, BehaviorKind kind, BehaviorMode mode) {
    if (BehaviorDefaults_HasSentryModes(kind)) {
        switch (mode) {
            case BEHAVIOR_MODE_WAIT: {
                if (unit->GetOrder() != ORDER_SENTRY) {
                    return false;
                }

                (void)SentryFire_SentryButtonClick(unit);
                unit->disabled_reaction_fire = false;

                UnitsManager_SetNewOrder(unit, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
            } break;

            case BEHAVIOR_MODE_SENTRY_UNITS:
            case BEHAVIOR_MODE_SENTRY_BUILDINGS:
            case BEHAVIOR_MODE_SENTRY_BOTH: {
                const SentryFireMode sentry_mode = mode == BEHAVIOR_MODE_SENTRY_BUILDINGS ? SENTRY_MODE_BUILDINGS
                                                   : mode == BEHAVIOR_MODE_SENTRY_BOTH    ? SENTRY_MODE_BOTH
                                                                                          : SENTRY_MODE_UNITS;

                if (unit->GetOrder() == ORDER_SENTRY && SentryFire_GetMode(unit) == sentry_mode) {
                    return false;
                }

                SentryFire_SetMode(unit, sentry_mode, false);
            } break;

            default: {
                return false;
            }
        }

        return true;
    }

    const bool want_auto = mode == BEHAVIOR_MODE_AUTO;
    const bool want_repair = mode == BEHAVIOR_MODE_REPAIR || mode == BEHAVIOR_MODE_REPAIR_UPGRADE;
    const bool want_upgrade = mode == BEHAVIOR_MODE_UPGRADE || mode == BEHAVIOR_MODE_REPAIR_UPGRADE;
    bool changed = false;

    const auto set = [&changed, unit](bool is_on, bool want, void (*function)(UnitInfo*, bool)) {
        if (is_on != want) {
            function(unit, want);
            changed = true;
        }
    };

    switch (kind) {
        case BEHAVIOR_REPAIR: {
            /* off first, so that the task of the mode left is gone before the new one starts */
            if (!want_repair) {
                set(unit->auto_repair, false, UnitsManager_SetAutoRepair);
            }

            if (!want_upgrade) {
                set(unit->auto_upgrade, false, UnitsManager_SetAutoUpgrade);
            }

            if (want_repair) {
                set(unit->auto_repair, true, UnitsManager_SetAutoRepair);
            }

            if (want_upgrade) {
                set(unit->auto_upgrade, true, UnitsManager_SetAutoUpgrade);
            }
        } break;

        case BEHAVIOR_BULLDOZER: {
            set(unit->auto_bulldozer, want_auto, UnitsManager_SetAutoBulldozer);
        } break;

        case BEHAVIOR_SUPPLY: {
            set(unit->auto_supply, want_auto, UnitsManager_SetAutoSupply);
        } break;

        case BEHAVIOR_SURVEYOR: {
            set(unit->auto_survey, want_auto, UnitsManager_SetAutoSurvey);
        } break;

        default: {
            set(unit->auto_scout, want_auto, UnitsManager_SetAutoScout);
        } break;
    }

    return changed;
}

int32_t BehaviorDefaults_ApplyToAll(uint16_t team, BehaviorKind kind) {
    if (!BehaviorDefaults_IsAvailable() || team >= PLAYER_TEAM_MAX || kind < 0 || kind >= BEHAVIOR_KIND_COUNT ||
        UnitsManager_TeamInfo[team].team_type != TEAM_TYPE_PLAYER) {
        return 0;
    }

    const ResourceID unit_type = BehaviorDefaults_Kinds[kind].unit_type;
    const BehaviorMode mode = BehaviorDefaults_Modes[team][kind];

    if (!BehaviorDefaults_IsModeAvailable(kind, mode)) {
        return 0;
    }

    SmartList<UnitInfo>* const lists[] = {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits,
                                          &UnitsManager_StationaryUnits};
    std::vector<SmartPointer<UnitInfo>> units;
    int32_t count = 0;

    for (SmartList<UnitInfo>* const list : lists) {
        for (auto it = list->Begin(), end = list->End(); it != end; ++it) {
            UnitInfo* const unit = it->Get();

            if (unit->team == team && unit->GetUnitType() == unit_type && unit->hits > 0 &&
                unit->GetOrder() != ORDER_IDLE && unit->GetOrder() != ORDER_DISABLE &&
                unit->GetOrder() != ORDER_EXPLODE && !BehaviorDefaults_IsPending(unit)) {
                units.emplace_back(unit);
            }
        }
    }

    /* the modes start and remove tasks, which may change the lists: the units are taken first */
    for (const SmartPointer<UnitInfo>& unit : units) {
        if (BehaviorDefaults_ApplyModeToUnit(&*unit, kind, mode)) {
            ++count;
        }
    }

    return count;
}

bool BehaviorDefaults_ApplyTurretDefault(UnitInfo* unit) {
    BehaviorKind kind;

    if (!unit || !BehaviorDefaults_IsAvailable() || unit->hits <= 0 || unit->team >= PLAYER_TEAM_MAX ||
        UnitsManager_TeamInfo[unit->team].team_type != TEAM_TYPE_PLAYER ||
        !BehaviorDefaults_FindKind(unit->GetUnitType(), &kind) || !BehaviorDefaults_IsTurret(kind)) {
        return false;
    }

    BehaviorMode mode = BehaviorDefaults_Modes[unit->team][kind];

    if (!BehaviorDefaults_IsModeAvailable(kind, mode)) {
        mode = BEHAVIOR_MODE_SENTRY_UNITS;
    }

    switch (mode) {
        case BEHAVIOR_MODE_WAIT: {
            (void)SentryFire_SentryButtonClick(unit);
            unit->path = nullptr;
            unit->disabled_reaction_fire = false;

            UnitsManager_SetNewOrder(unit, ORDER_AWAIT, ORDER_STATE_EXECUTING_ORDER);
        } break;

        case BEHAVIOR_MODE_SENTRY_BUILDINGS: {
            SentryFire_SetMode(unit, SENTRY_MODE_BUILDINGS, false);
        } break;

        case BEHAVIOR_MODE_SENTRY_BOTH: {
            SentryFire_SetMode(unit, SENTRY_MODE_BOTH, false);
        } break;

        case BEHAVIOR_MODE_SENTRY_UNITS:
        default: {
            SentryFire_SetMode(unit, SENTRY_MODE_UNITS, false);
        } break;
    }

    return true;
}

void BehaviorDefaults_Init() {
    std::array<BehaviorMode, BEHAVIOR_KIND_COUNT> modes;

    try {
        BehaviorDefaults_ReadModes(
            nlohmann::json::parse(ResourceManager_GetSettings()->GetStringValue(BehaviorDefaults_SettingKey, "{}")),
            modes);

    } catch (const std::exception&) {
        BehaviorDefaults_ReadModes(nlohmann::json::object(), modes);
    }

    BehaviorDefaults_Modes.fill(modes);
    BehaviorDefaults_Pending.clear();
}

std::string BehaviorDefaults_SaveState() {
    nlohmann::json json;
    nlohmann::json teams = nlohmann::json::array();

    for (int32_t team = 0; team < PLAYER_TEAM_MAX; ++team) {
        teams.push_back(nlohmann::json::parse(BehaviorDefaults_WriteModes(BehaviorDefaults_Modes[team])));
    }

    json["teams"] = teams;
    json["pending"] = BehaviorDefaults_Pending;

    return json.dump();
}

void BehaviorDefaults_LoadState(const std::string& text) {
    BehaviorDefaults_Init();

    try {
        const nlohmann::json json = nlohmann::json::parse(text);
        const auto teams = json.find("teams");

        if (teams != json.end() && teams->is_array()) {
            for (int32_t team = 0; team < PLAYER_TEAM_MAX && team < static_cast<int32_t>(teams->size()); ++team) {
                BehaviorDefaults_ReadModes((*teams)[team], BehaviorDefaults_Modes[team]);
            }
        }

        const auto pending = json.find("pending");

        if (pending != json.end() && pending->is_array()) {
            for (const auto& id : *pending) {
                if (id.is_number_integer()) {
                    BehaviorDefaults_Pending.insert(id.get<uint32_t>());
                }
            }
        }

    } catch (const std::exception& e) {
        SDL_Log("BehaviorDefaults: the saved defaults are damaged (%s).", e.what());
    }
}
