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

#include "repairupgrade.hpp"

#include <nlohmann/json.hpp>

#include "access.hpp"
#include "ai.hpp"
#include "aidifficulty.hpp"
#include "elimination.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

using json = nlohmann::json;

static bool RepairUpgrade_On;
static bool BuilderSupply_On;
static bool BulldozerFix_On;
static bool ClearingTarget_On;
static bool LineBuilders_On;
static bool TransportBuilders_On;
static bool FactoryProgress_On;
static bool MiningSpare_On;
static bool TurretsAbortAttack_On;
static bool TurretsTargetBuildings_On;
static bool UnitsTargetBuildings_On;
static bool BuildingAttackButton_On;
static bool AutoTransfer_On;
static bool AutoTransferButton_On;
static bool ConstructorRoads_On;
static bool ConstructorPlatforms_On;
static bool ConstructorBridges_On;
static bool SmallMiningStation_On;
static bool AutoBulldozers_On;
static bool AutoRepair_On;
static bool AutoSupply_On;
static bool AutoScouting_On;
static bool SurveyorCoverage_On;
static bool OriginalGame_On;
/* the game has the rules in its state, Init() and a loaded save file with the rules set it */
static bool RepairUpgrade_HasState;

/* the defaults of the rules, as in settings.cpp: a save from before a rule existed takes its default */
static constexpr bool RepairUpgrade_DefaultOn{false};
static constexpr bool BuilderSupply_DefaultOn{true};
static constexpr bool BulldozerFix_DefaultOn{true};
static constexpr bool ClearingTarget_DefaultOn{true};
static constexpr bool LineBuilders_DefaultOn{true};
static constexpr bool TransportBuilders_DefaultOn{true};
static constexpr bool FactoryProgress_DefaultOn{true};
static constexpr bool MiningSpare_DefaultOn{true};
static constexpr bool TurretsAbortAttack_DefaultOn{false};
static constexpr bool TurretsTargetBuildings_DefaultOn{false};
static constexpr bool UnitsTargetBuildings_DefaultOn{false};
static constexpr bool BuildingAttackButton_DefaultOn{false};
static constexpr bool AutoTransfer_DefaultOn{false};
static constexpr bool AutoTransferButton_DefaultOn{false};
static constexpr bool ConstructorRoads_DefaultOn{false};
static constexpr bool ConstructorPlatforms_DefaultOn{false};
static constexpr bool ConstructorBridges_DefaultOn{false};
static constexpr bool SmallMiningStation_DefaultOn{false};
static constexpr bool AutoBulldozers_DefaultOn{true};
static constexpr bool AutoRepair_DefaultOn{true};
static constexpr bool AutoSupply_DefaultOn{true};
static constexpr bool AutoScouting_DefaultOn{true};
static constexpr bool SurveyorCoverage_DefaultOn{false};
static constexpr bool OriginalGame_DefaultOn{false};

bool Rules_AreFromSettings() { return Remote_IsNetworkGame || Ai_IsCustomGameSetup(); }

void RepairUpgrade_InitOff() {
    RepairUpgrade_HasState = false;
    RepairUpgrade_On = false;
    BuilderSupply_On = false;
    BulldozerFix_On = false;
    ClearingTarget_On = false;
    LineBuilders_On = false;
    TransportBuilders_On = false;
    FactoryProgress_On = false;
    MiningSpare_On = false;
    TurretsAbortAttack_On = false;
    TurretsTargetBuildings_On = false;
    UnitsTargetBuildings_On = false;
    BuildingAttackButton_On = false;
    AutoTransfer_On = false;
    AutoTransferButton_On = false;
    ConstructorRoads_On = false;
    ConstructorPlatforms_On = false;
    ConstructorBridges_On = false;
    SmallMiningStation_On = false;
    OriginalGame_On = OriginalGame_DefaultOn;
    /* not rules of the game but helps for the player: every game can have them, see the IsAvailable() functions */
    AutoBulldozers_On = AutoBulldozers_DefaultOn;
    AutoRepair_On = AutoRepair_DefaultOn;
    AutoSupply_On = AutoSupply_DefaultOn;
    AutoScouting_On = AutoScouting_DefaultOn;
    SurveyorCoverage_On = SurveyorCoverage_DefaultOn;
}

void RepairUpgrade_InitDefaults() {
    RepairUpgrade_InitOff();

    /* a campaign or scenario game has the rules off, as a new one does; so has a network game loaded from a save that
     * has none (the rules of a new network game are those of the host's settings, see Init())
     */
    if (Ai_IsCustomGameSetup()) {
        RepairUpgrade_HasState = true;
        RepairUpgrade_On = RepairUpgrade_DefaultOn;
        BuilderSupply_On = BuilderSupply_DefaultOn;
        BulldozerFix_On = BulldozerFix_DefaultOn;
        ClearingTarget_On = ClearingTarget_DefaultOn;
        LineBuilders_On = LineBuilders_DefaultOn;
        TransportBuilders_On = TransportBuilders_DefaultOn;
        FactoryProgress_On = FactoryProgress_DefaultOn;
        MiningSpare_On = MiningSpare_DefaultOn;
        TurretsAbortAttack_On = TurretsAbortAttack_DefaultOn;
        TurretsTargetBuildings_On = TurretsTargetBuildings_DefaultOn;
        UnitsTargetBuildings_On = UnitsTargetBuildings_DefaultOn;
        BuildingAttackButton_On = BuildingAttackButton_DefaultOn;
        AutoTransfer_On = AutoTransfer_DefaultOn;
        AutoTransferButton_On = AutoTransferButton_DefaultOn;
        ConstructorRoads_On = ConstructorRoads_DefaultOn;
        ConstructorPlatforms_On = ConstructorPlatforms_DefaultOn;
        ConstructorBridges_On = ConstructorBridges_DefaultOn;
        SmallMiningStation_On = SmallMiningStation_DefaultOn;
    }
}

void RepairUpgrade_Init() {
    RepairUpgrade_InitOff();

    RepairUpgrade_HasState = true;

    /* a network game plays by the rules of the host: the game settings packet put them in the settings of every
     * computer, see Remote_SendNetPacket_17()
     */
    if (Rules_AreFromSettings()) {
        RepairUpgrade_On = ResourceManager_GetSettings()->GetNumericValue("repair_upgrades") != 0;
        BuilderSupply_On = ResourceManager_GetSettings()->GetNumericValue("supply_busy_builders") != 0;
        BulldozerFix_On = ResourceManager_GetSettings()->GetNumericValue("bulldozer_pile_fix") != 0;
        ClearingTarget_On = ResourceManager_GetSettings()->GetNumericValue("target_clearing_bulldozers") != 0;
        LineBuilders_On = ResourceManager_GetSettings()->GetNumericValue("line_builders_wait") != 0;
        TransportBuilders_On = ResourceManager_GetSettings()->GetNumericValue("transport_builders") != 0;
        FactoryProgress_On = ResourceManager_GetSettings()->GetNumericValue("factory_keeps_progress") != 0;
        MiningSpare_On = ResourceManager_GetSettings()->GetNumericValue("mining_spare_capacity") != 0;
        TurretsAbortAttack_On = ResourceManager_GetSettings()->GetNumericValue("turrets_abort_attack") != 0;
        TurretsTargetBuildings_On = ResourceManager_GetSettings()->GetNumericValue("turrets_target_buildings") != 0;
        UnitsTargetBuildings_On = ResourceManager_GetSettings()->GetNumericValue("units_target_buildings") != 0;
        BuildingAttackButton_On = ResourceManager_GetSettings()->GetNumericValue("building_attack_button") != 0;
        AutoTransfer_On = ResourceManager_GetSettings()->GetNumericValue("auto_transfer") != 0;
        AutoTransferButton_On = ResourceManager_GetSettings()->GetNumericValue("auto_transfer_button") != 0;
        ConstructorRoads_On = ResourceManager_GetSettings()->GetNumericValue("constructor_roads") != 0;
        ConstructorPlatforms_On = ResourceManager_GetSettings()->GetNumericValue("constructor_platforms") != 0;
        ConstructorBridges_On = ResourceManager_GetSettings()->GetNumericValue("constructor_bridges") != 0;
        SmallMiningStation_On = ResourceManager_GetSettings()->GetNumericValue("small_mining_station") != 0;
        OriginalGame_On = ResourceManager_GetSettings()->GetNumericValue("original_game") != 0;
    }

    AutoBulldozers_On = ResourceManager_GetSettings()->GetNumericValue("auto_bulldozers") != 0;
    AutoRepair_On = ResourceManager_GetSettings()->GetNumericValue("auto_repair") != 0;
    AutoSupply_On = ResourceManager_GetSettings()->GetNumericValue("auto_supply") != 0;
    AutoScouting_On = ResourceManager_GetSettings()->GetNumericValue("auto_scouting") != 0;
    SurveyorCoverage_On = ResourceManager_GetSettings()->GetNumericValue("surveyor_coverage") != 0;
}

bool OriginalGame_IsOn() { return OriginalGame_On; }

bool OriginalGame_IsAvailable() { return !Remote_IsNetworkGame; }

void OriginalGame_SetOn(bool on) { OriginalGame_On = on; }

int32_t Rules_GetOriginalValue(const char* key) {
    /* the elimination turns only count while the units are above 0 */
    return SDL_strcmp(key, "eliminate_turns") == 0 ? 2 : 0;
}

int32_t Rules_GetValue(const char* key, int32_t default_value) {
    return OriginalGame_IsOn() ? Rules_GetOriginalValue(key)
                               : ResourceManager_GetSettings()->GetNumericValue(key, default_value);
}

bool Rules_GetStoredSwitch(const char* key) {
    struct Switch {
        const char* key;
        const bool* value;
    };

    static const Switch switches[] = {{"repair_upgrades", &RepairUpgrade_On},
                                      {"supply_busy_builders", &BuilderSupply_On},
                                      {"bulldozer_pile_fix", &BulldozerFix_On},
                                      {"target_clearing_bulldozers", &ClearingTarget_On},
                                      {"line_builders_wait", &LineBuilders_On},
                                      {"transport_builders", &TransportBuilders_On},
                                      {"factory_keeps_progress", &FactoryProgress_On},
                                      {"mining_spare_capacity", &MiningSpare_On},
                                      {"turrets_abort_attack", &TurretsAbortAttack_On},
                                      {"turrets_target_buildings", &TurretsTargetBuildings_On},
                                      {"units_target_buildings", &UnitsTargetBuildings_On},
                                      {"building_attack_button", &BuildingAttackButton_On},
                                      {"auto_transfer", &AutoTransfer_On},
                                      {"auto_transfer_button", &AutoTransferButton_On},
                                      {"constructor_roads", &ConstructorRoads_On},
                                      {"constructor_platforms", &ConstructorPlatforms_On},
                                      {"constructor_bridges", &ConstructorBridges_On},
                                      {"small_mining_station", &SmallMiningStation_On},
                                      {"auto_bulldozers", &AutoBulldozers_On},
                                      {"auto_repair", &AutoRepair_On},
                                      {"auto_supply", &AutoSupply_On},
                                      {"auto_scouting", &AutoScouting_On},
                                      {"surveyor_coverage", &SurveyorCoverage_On}};

    for (const auto& entry : switches) {
        if (SDL_strcmp(entry.key, key) == 0) {
            return *entry.value;
        }
    }

    return false;
}

int32_t Rules_GetStateValue(const char* key) {
    if (SDL_strcmp(key, "eliminate_units") == 0) {
        return Elimination_GetUnits();
    }

    if (SDL_strcmp(key, "eliminate_turns") == 0) {
        return Elimination_GetTurns();
    }

    if (SDL_strcmp(key, "eliminate_humans") == 0) {
        return Elimination_GetHumans() ? 1 : 0;
    }

    if (SDL_strcmp(key, "original_game") == 0) {
        return OriginalGame_On ? 1 : 0;
    }

    /* what the computer players of this game cheat with, kept by aidifficulty.cpp */
    if (SDL_strcmp(key, "computer_cheating") == 0) {
        return AiDifficulty_GetGameCheating();
    }

    return Rules_GetStoredSwitch(key) ? 1 : 0;
}

/* a rule is on when the game has it on and "Original game" is off */
static bool Rules_IsOn(bool stored) { return stored && !OriginalGame_On; }

bool RepairUpgrade_IsOn() { return Rules_IsOn(RepairUpgrade_On); }

bool BuilderSupply_IsOn() { return Rules_IsOn(BuilderSupply_On); }

bool BulldozerFix_IsOn() { return Rules_IsOn(BulldozerFix_On); }

bool ClearingTarget_IsOn() { return Rules_IsOn(ClearingTarget_On); }

bool LineBuilders_IsOn() { return Rules_IsOn(LineBuilders_On); }

bool TransportBuilders_IsOn() { return Rules_IsOn(TransportBuilders_On); }

bool FactoryProgress_IsOn() { return Rules_IsOn(FactoryProgress_On); }

bool MiningSpare_IsOn() { return Rules_IsOn(MiningSpare_On); }

bool TurretsAbortAttack_IsOn() { return Rules_IsOn(TurretsAbortAttack_On); }

bool TurretsTargetBuildings_IsOn() { return Rules_IsOn(TurretsTargetBuildings_On); }

bool UnitsTargetBuildings_IsOn() { return Rules_IsOn(UnitsTargetBuildings_On); }

bool BuildingAttackButton_IsOn() { return Rules_IsOn(BuildingAttackButton_On); }

/* the transfers run by the builders themselves are not part of the orders a network game sends: off there */
bool AutoTransfer_IsOn() { return Rules_IsOn(AutoTransfer_On) && !Remote_IsNetworkGame; }

bool AutoTransferButton_IsOn() { return AutoTransfer_IsOn() && Rules_IsOn(AutoTransferButton_On); }

bool ConstructorRoads_IsOn() { return Rules_IsOn(ConstructorRoads_On); }

bool ConstructorPlatforms_IsOn() { return Rules_IsOn(ConstructorPlatforms_On); }

bool ConstructorBridges_IsOn() { return Rules_IsOn(ConstructorBridges_On); }

bool SmallMiningStation_IsOn() { return Rules_IsOn(SmallMiningStation_On); }

bool AutoBulldozers_IsOn() { return Rules_IsOn(AutoBulldozers_On); }

bool AutoBulldozers_IsAvailable() { return !Remote_IsNetworkGame; }

bool AutoRepair_IsOn() { return Rules_IsOn(AutoRepair_On); }

bool AutoRepair_IsAvailable() { return !Remote_IsNetworkGame; }

bool AutoSupply_IsOn() { return Rules_IsOn(AutoSupply_On); }

bool AutoSupply_IsAvailable() { return !Remote_IsNetworkGame; }

void AutoSupply_SetOn(bool on) { AutoSupply_On = on; }

bool AutoScouting_IsOn() { return Rules_IsOn(AutoScouting_On); }

bool AutoScouting_IsAvailable() { return !Remote_IsNetworkGame; }

void AutoScouting_SetOn(bool on) { AutoScouting_On = on; }

bool SurveyorCoverage_IsOn() { return Rules_IsOn(SurveyorCoverage_On); }

void SurveyorCoverage_SetOn(bool on) { SurveyorCoverage_On = on; }

void AutoRepair_SetOn(bool on) { AutoRepair_On = on; }

bool RepairUpgrade_AreRulesAvailable() { return RepairUpgrade_HasState && Ai_IsCustomGameSetup(); }

void RepairUpgrade_SetOn(bool on) { RepairUpgrade_On = on; }

void BuilderSupply_SetOn(bool on) { BuilderSupply_On = on; }

void BulldozerFix_SetOn(bool on) { BulldozerFix_On = on; }

void ClearingTarget_SetOn(bool on) { ClearingTarget_On = on; }

void LineBuilders_SetOn(bool on) { LineBuilders_On = on; }

void TransportBuilders_SetOn(bool on) { TransportBuilders_On = on; }

void FactoryProgress_SetOn(bool on) { FactoryProgress_On = on; }

void MiningSpare_SetOn(bool on) { MiningSpare_On = on; }

void TurretsAbortAttack_SetOn(bool on) { TurretsAbortAttack_On = on; }

void TurretsTargetBuildings_SetOn(bool on) { TurretsTargetBuildings_On = on; }

void UnitsTargetBuildings_SetOn(bool on) { UnitsTargetBuildings_On = on; }

void BuildingAttackButton_SetOn(bool on) { BuildingAttackButton_On = on; }

void AutoTransfer_SetOn(bool on) { AutoTransfer_On = on; }

void AutoTransferButton_SetOn(bool on) { AutoTransferButton_On = on; }

void ConstructorRoads_SetOn(bool on) { ConstructorRoads_On = on; }

void ConstructorPlatforms_SetOn(bool on) { ConstructorPlatforms_On = on; }

void ConstructorBridges_SetOn(bool on) { ConstructorBridges_On = on; }

void SmallMiningStation_SetOn(bool on) { SmallMiningStation_On = on; }

void AutoBulldozers_SetOn(bool on) { AutoBulldozers_On = on; }

bool RepairUpgrade_CanUpgrade(UnitInfo* repair_unit, UnitInfo* unit) {
    if (!RepairUpgrade_IsOn() || !repair_unit || !unit || repair_unit == unit || repair_unit->GetUnitType() != REPAIR ||
        unit->team != repair_unit->team || unit->hits <= 0) {
        return false;
    }

    /* buildings upgrade from their complex, aircraft at a hangar or landing pad */
    if ((unit->flags & (STATIONARY | MOBILE_AIR_UNIT)) || !(unit->flags & (MOBILE_LAND_UNIT | MOBILE_SEA_UNIT))) {
        return false;
    }

    /* stored units are upgraded by their depot, hangar or dock */
    if (unit->GetOrder() == ORDER_IDLE && unit->GetParent()) {
        return false;
    }

    /* item 177: allow upgrading from adjacent to any of the four squares of a 2x2 building constructor or clearing
     * bulldozer, matching Access_GetUnitFootprint() and Task_IsAdjacent() */
    if (!Access_IsNextToUnit(unit, repair_unit)) {
        return false;
    }

    return unit->HasUpgradeableAttributes();
}

std::string RepairUpgrade_SaveState() {
    json data;

    data["on"] = RepairUpgrade_On ? 1 : 0;
    data["supply_busy_builders"] = BuilderSupply_On ? 1 : 0;
    data["bulldozer_pile_fix"] = BulldozerFix_On ? 1 : 0;
    data["target_clearing_bulldozers"] = ClearingTarget_On ? 1 : 0;
    data["line_builders_wait"] = LineBuilders_On ? 1 : 0;
    data["transport_builders"] = TransportBuilders_On ? 1 : 0;
    data["factory_keeps_progress"] = FactoryProgress_On ? 1 : 0;
    data["mining_spare_capacity"] = MiningSpare_On ? 1 : 0;
    data["turrets_abort_attack"] = TurretsAbortAttack_On ? 1 : 0;
    data["turrets_target_buildings"] = TurretsTargetBuildings_On ? 1 : 0;
    data["units_target_buildings"] = UnitsTargetBuildings_On ? 1 : 0;
    data["building_attack_button"] = BuildingAttackButton_On ? 1 : 0;
    data["auto_transfer"] = AutoTransfer_On ? 1 : 0;
    data["auto_transfer_button"] = AutoTransferButton_On ? 1 : 0;
    data["constructor_roads"] = ConstructorRoads_On ? 1 : 0;
    data["constructor_platforms"] = ConstructorPlatforms_On ? 1 : 0;
    data["constructor_bridges"] = ConstructorBridges_On ? 1 : 0;
    data["small_mining_station"] = SmallMiningStation_On ? 1 : 0;
    data["auto_bulldozers"] = AutoBulldozers_On ? 1 : 0;
    data["auto_repair"] = AutoRepair_On ? 1 : 0;
    data["auto_supply"] = AutoSupply_On ? 1 : 0;
    data["auto_scouting"] = AutoScouting_On ? 1 : 0;
    data["surveyor_coverage"] = SurveyorCoverage_On ? 1 : 0;
    data["original_game"] = OriginalGame_On ? 1 : 0;

    return data.dump();
}

bool RepairUpgrade_LoadState(const std::string& text) {
    RepairUpgrade_InitOff();

    try {
        const json data = json::parse(text);

        if (data.is_object()) {
            /* a rule that the save does not have yet takes its default */
            const auto read = [&data](const char* key, bool default_on) {
                return data.value(key, default_on ? 1 : 0) != 0;
            };

            RepairUpgrade_On = read("on", RepairUpgrade_DefaultOn);
            BuilderSupply_On = read("supply_busy_builders", BuilderSupply_DefaultOn);
            BulldozerFix_On = read("bulldozer_pile_fix", BulldozerFix_DefaultOn);
            ClearingTarget_On = read("target_clearing_bulldozers", ClearingTarget_DefaultOn);
            LineBuilders_On = read("line_builders_wait", LineBuilders_DefaultOn);
            TransportBuilders_On = read("transport_builders", TransportBuilders_DefaultOn);
            FactoryProgress_On = read("factory_keeps_progress", FactoryProgress_DefaultOn);
            MiningSpare_On = read("mining_spare_capacity", MiningSpare_DefaultOn);
            TurretsAbortAttack_On = read("turrets_abort_attack", TurretsAbortAttack_DefaultOn);
            TurretsTargetBuildings_On = read("turrets_target_buildings", TurretsTargetBuildings_DefaultOn);
            UnitsTargetBuildings_On = read("units_target_buildings", UnitsTargetBuildings_DefaultOn);
            BuildingAttackButton_On = read("building_attack_button", BuildingAttackButton_DefaultOn);
            AutoTransfer_On = read("auto_transfer", AutoTransfer_DefaultOn);
            AutoTransferButton_On = read("auto_transfer_button", AutoTransferButton_DefaultOn);
            ConstructorRoads_On = read("constructor_roads", ConstructorRoads_DefaultOn);
            ConstructorPlatforms_On = read("constructor_platforms", ConstructorPlatforms_DefaultOn);
            ConstructorBridges_On = read("constructor_bridges", ConstructorBridges_DefaultOn);
            SmallMiningStation_On = read("small_mining_station", SmallMiningStation_DefaultOn);
            AutoBulldozers_On = read("auto_bulldozers", AutoBulldozers_DefaultOn);
            AutoRepair_On = read("auto_repair", AutoRepair_DefaultOn);
            AutoSupply_On = read("auto_supply", AutoSupply_DefaultOn);
            AutoScouting_On = read("auto_scouting", AutoScouting_DefaultOn);
            SurveyorCoverage_On = read("surveyor_coverage", SurveyorCoverage_DefaultOn);
            OriginalGame_On = read("original_game", OriginalGame_DefaultOn);
            RepairUpgrade_HasState = true;
        }

    } catch (const std::exception& e) {
        SDL_Log("Repair upgrade state is damaged (%s).", e.what());

        RepairUpgrade_InitOff();

        return false;
    }

    return true;
}
