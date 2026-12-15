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

#include "debugcommands.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <format>
#include <functional>
#include <sstream>
#include <vector>

#include "access.hpp"
#include "behaviordefaults.hpp"
#include "bugreport.hpp"
#include "cargo.hpp"
#include "complex.hpp"
#include "constructorseries.hpp"
#include "debuginspect.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "hash.hpp"
#include "message_manager.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "researchmenu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "task.hpp"
#include "unit.hpp"
#include "units_manager.hpp"
#include "unitstate.hpp"

#if !defined(NDEBUG)

namespace {

void DebugCommands_Message(const std::string& text) {
    SDL_Log("Test command: %s", text.c_str());

    MessageManager_DrawMessage(text.c_str(), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);
}

bool DebugCommands_ParseInt(const std::string& token, int32_t& value) {
    if (token.empty()) {
        return false;
    }

    char* end = nullptr;
    const long parsed = std::strtol(token.c_str(), &end, 10);

    if (!end || *end != '\0') {
        return false;
    }

    value = static_cast<int32_t>(parsed);

    return true;
}

UnitInfo* DebugCommands_FindUnit(uint16_t id) {
    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits,
                       &UnitsManager_GroundCoverUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            if ((*it).GetId() == id) {
                return it->Get();
            }
        }
    }

    return nullptr;
}

std::string DebugCommands_UnitName(const UnitInfo* unit) {
    return std::format("{} {} (team {})", ResourceManager_ResourceIdList[unit->GetUnitType()], unit->GetId(),
                       unit->team);
}

bool DebugCommands_IsMouseOnMap() {
    return GameManager_MousePosition.x >= 0 && GameManager_MousePosition.y >= 0 &&
           GameManager_MousePosition.x < ResourceManager_MapSize.x &&
           GameManager_MousePosition.y < ResourceManager_MapSize.y;
}

/* the game rules of the Rules dialog that a running game keeps, by their settings name */
struct DebugCommands_Rule {
    const char* name;
    std::function<void(bool)> set;
    std::function<bool()> get;
};

const std::vector<DebugCommands_Rule>& DebugCommands_Rules() {
    static const std::vector<DebugCommands_Rule> rules = {
        {"REPAIR_UPGRADES", RepairUpgrade_SetOn, RepairUpgrade_IsOn},
        {"SUPPLY_BUSY_BUILDERS", BuilderSupply_SetOn, BuilderSupply_IsOn},
        {"TARGET_CLEARING_BULLDOZERS", ClearingTarget_SetOn, ClearingTarget_IsOn},
        {"LINE_BUILDERS_WAIT", LineBuilders_SetOn, LineBuilders_IsOn},
        {"TRANSPORT_BUILDERS", TransportBuilders_SetOn, TransportBuilders_IsOn},
        {"FACTORY_KEEPS_PROGRESS", FactoryProgress_SetOn, FactoryProgress_IsOn},
        {"MINING_SPARE_CAPACITY", MiningSpare_SetOn, MiningSpare_IsOn},
        {"TURRETS_ABORT_ATTACK", TurretsAbortAttack_SetOn, TurretsAbortAttack_IsOn},
        {"TURRETS_TARGET_BUILDINGS", TurretsTargetBuildings_SetOn, TurretsTargetBuildings_IsOn},
        {"UNITS_TARGET_BUILDINGS", UnitsTargetBuildings_SetOn, UnitsTargetBuildings_IsOn},
        {"BUILDING_ATTACK_BUTTON", BuildingAttackButton_SetOn, BuildingAttackButton_IsOn},
        {"AUTO_TRANSFER", AutoTransfer_SetOn, AutoTransfer_IsOn},
        {"AUTO_TRANSFER_BUTTON", AutoTransferButton_SetOn, AutoTransferButton_IsOn},
        {"CONSTRUCTOR_ROADS", ConstructorRoads_SetOn, ConstructorRoads_IsOn},
        {"CONSTRUCTOR_PLATFORMS", ConstructorPlatforms_SetOn, ConstructorPlatforms_IsOn},
        {"CONSTRUCTOR_BRIDGES", ConstructorBridges_SetOn, ConstructorBridges_IsOn},
        {"SMALL_MINING_STATION", SmallMiningStation_SetOn, SmallMiningStation_IsOn},
        {"AUTO_BULLDOZERS", AutoBulldozers_SetOn, AutoBulldozers_IsOn},
        {"AUTO_REPAIR", AutoRepair_SetOn, AutoRepair_IsOn},
        {"AUTO_SUPPLY", AutoSupply_SetOn, AutoSupply_IsOn},
        {"AUTO_SCOUTING", AutoScouting_SetOn, AutoScouting_IsOn},
        {"SURVEYOR_COVERAGE", SurveyorCoverage_SetOn, SurveyorCoverage_IsOn},
        {"ORIGINAL_GAME", OriginalGame_SetOn, OriginalGame_IsOn},
        {"mark_lost_production",
         [](bool value) { ResourceManager_GetSettings()->SetNumericValue("mark_lost_production", value ? 1 : 0); },
         []() { return ResourceManager_GetSettings()->GetNumericValue("mark_lost_production") != 0; }},
        {"mark_full_storage",
         [](bool value) { ResourceManager_GetSettings()->SetNumericValue("mark_full_storage", value ? 1 : 0); },
         []() { return ResourceManager_GetSettings()->GetNumericValue("mark_full_storage") != 0; }},
        {"end_turn_checklist",
         [](bool value) { ResourceManager_GetSettings()->SetNumericValue("end_turn_checklist", value ? 1 : 0); },
         []() { return ResourceManager_GetSettings()->GetNumericValue("end_turn_checklist") != 0; }},
        {"move_units_button",
         [](bool value) { ResourceManager_GetSettings()->SetNumericValue("move_units_button", value ? 1 : 0); },
         []() { return ResourceManager_GetSettings()->GetNumericValue("move_units_button") != 0; }},
        {"end_turn_confirm",
         [](bool value) { ResourceManager_GetSettings()->SetNumericValue("end_turn_confirm", value ? 1 : 0); },
         []() { return ResourceManager_GetSettings()->GetNumericValue("end_turn_confirm") != 0; }},
    };

    return rules;
}

void DebugCommands_Help() {
    DebugCommands_Message(
        "Test commands: [POS (x y)] [GOTO x y] [SELECT id] [LOG (id)] [WHY (id)] [TARGETS (id)] [PATH id x y] "
        "[DANGER (x y (id))] [CLAIMS (ON/OFF)] [LANES (ON/OFF)] [TRACE id/OFF] [OSC] [DUMP] [AILOG ...] "
        "[DEBRIS n] [DEBRISL n] [UNIT TYPE team] [MAKE TYPE] [CARGO n] [HITS n] [AMMO id n] [SPEED id n] [KILL id] "
        "[REVEAL] [SAVE n] [RULE name 0/1] [RULES] [ENDTURN (n)] [SURVEY x y r] [MARKS] [FILLCOMPLEX] [CENTER id] "
        "[SERIES dx dy n] [BUGREPORT] [RESEARCH] [AUTOSURVEY]; [AUTOHIS] in all builds");
}

void DebugCommands_Pos(const Point* given = nullptr) {
    if (!given && !DebugCommands_IsMouseOnMap()) {
        DebugCommands_Message("The mouse is not on the map.");

        return;
    }

    const Point square = given ? *given : GameManager_MousePosition;
    std::string text = std::format("Square {},{} (shown as {},{}):", square.x, square.y, square.x + 1, square.y + 1);
    const auto units = Hash_MapHash[square];

    if (units) {
        for (auto it = units->Begin(), it_end = units->End(); it != it_end; ++it) {
            text += " " + DebugCommands_UnitName(it->Get());
        }
    }

    DebugCommands_Message(text);
}

/* Prints the cargo resources in the 3x3 area around a map square, like a mine would see them.
 */
void DebugCommands_Survey(int32_t grid_x, int32_t grid_y, int32_t radius) {
    int16_t raw = 0;
    int16_t gold = 0;
    int16_t fuel = 0;

    radius = std::clamp(radius, 0, 8);

    for (int32_t x = std::max(0, grid_x - radius); x <= std::min(ResourceManager_MapSize.x - 1, grid_x + radius); ++x) {
        for (int32_t y = std::max(0, grid_y - radius); y <= std::min(ResourceManager_MapSize.y - 1, grid_y + radius);
             ++y) {
            uint32_t value = ResourceManager_CargoMap[ResourceManager_MapSize.x * y + x];

            if ((value & CARGO_GOLD)) {
                gold += std::min<int32_t>(value & CARGO_MASK, 16);
            } else if ((value & CARGO_FUEL)) {
                fuel += std::min<int32_t>(value & CARGO_MASK, 16);
            } else if ((value & CARGO_MATERIALS)) {
                raw += std::min<int32_t>(value & CARGO_MASK, 16);
            }
        }
    }

    DebugCommands_Message(std::format("Square {},{} (shown as {},{}) radius {}: raw {} fuel {} gold {}.", grid_x,
                                      grid_y, grid_x + 1, grid_y + 1, radius, raw, fuel, gold));
}

/* Prints the store, the capacity and the net production of the complex of the selected unit, the conditions the
 * cargo marks of item 48 draw from.
 */
void DebugCommands_Marks() {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugCommands_Message("No unit is selected.");

        return;
    }

    Complex* complex = unit->GetComplex();

    if (!complex) {
        DebugCommands_Message(std::format("{} has no complex.", DebugCommands_UnitName(unit)));

        return;
    }

    Cargo materials;
    Cargo capacity;
    const Cargo net = Cargo_GetNetProduction(unit, false);

    complex->GetCargoInfo(materials, capacity);

    DebugCommands_Message(std::format("{}: store {}/{}/{}/{} capacity {}/{}/{}/{} net {}/{}/{}/{} flags {:x}.",
                                      DebugCommands_UnitName(unit), materials.raw, materials.fuel, materials.gold,
                                      materials.life, capacity.raw, capacity.fuel, capacity.gold, capacity.life,
                                      net.raw, net.fuel, net.gold, net.life, unit->flags));
}

/* Fills the store of every building of the selected unit's complex, to see the cargo marks of item 48 on a full
 * store without waiting for the production to fill it.
 */
void DebugCommands_FillComplex() {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugCommands_Message("No unit is selected.");

        return;
    }

    Complex* complex = unit->GetComplex();

    if (!complex) {
        DebugCommands_Message(std::format("{} has no complex.", DebugCommands_UnitName(unit)));

        return;
    }

    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* building = it->Get();

        if (building->GetComplex() == complex && building->GetBaseValues()->GetAttribute(ATTRIB_STORAGE) > 0) {
            building->storage = building->GetBaseValues()->GetAttribute(ATTRIB_STORAGE);
        }
    }

    Access_UpdateResourcesTotal(complex);

    DebugCommands_Message(std::format("The stores of {} are full.", DebugCommands_UnitName(unit)));
}

/* Centers the map view on a unit by id, to look at a specific building or unit without searching it by hand.
 */
void DebugCommands_Center(int32_t id) {
    for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
         ++it) {
        UnitInfo* unit = it->Get();

        if (unit->GetId() == static_cast<uint32_t>(id)) {
            GameManager_UpdateMainMapView(MAP_VIEW_CENTER, unit->grid_x, unit->grid_y);
            GameManager_UpdateDrawBounds();
            DebugCommands_Message(std::format("Centered on {} at {},{} (shown as {},{}).", DebugCommands_UnitName(unit),
                                              unit->grid_x, unit->grid_y, unit->grid_x + 1, unit->grid_y + 1));

            return;
        }
    }

    DebugCommands_Message(std::format("No stationary unit with id {}.", id));
}

void DebugCommands_Goto(int32_t x, int32_t y) {
    /* as the game shows them, 1-based */
    x = std::clamp(x - 1, 0, ResourceManager_MapSize.x - 1);
    y = std::clamp(y - 1, 0, ResourceManager_MapSize.y - 1);

    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, x, y);

    DebugCommands_Message(std::format("View centered on {},{}.", x + 1, y + 1));
}

void DebugCommands_Select(int32_t id) {
    UnitInfo* unit = DebugCommands_FindUnit(static_cast<uint16_t>(id));

    if (!unit) {
        DebugCommands_Message(std::format("No unit with id {}.", id));

        return;
    }

    GameManager_UpdateMainMapView(MAP_VIEW_CENTER, unit->grid_x, unit->grid_y);

    if (unit->team == GameManager_PlayerTeam && (unit->flags & SELECTABLE)) {
        GameManager_MenuUnitSelect(unit);
    }

    DebugCommands_Message(std::format("{} at {},{} (shown as {},{}).", DebugCommands_UnitName(unit), unit->grid_x,
                                      unit->grid_y, unit->grid_x + 1, unit->grid_y + 1));
}

/* [SERIES dx dy n]: the selected constructor, waiting in the 2x2 block it finished, goes on with a series of n more
 * blocks of the same kind, each 2 squares further by (dx, dy), as if the block had been the first of a series
 * (item 230 test).
 */
void DebugCommands_Series(int32_t dx, int32_t dy, int32_t count) {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (!unit || unit->GetUnitType() != CONSTRCT || !unit->GetParent()) {
        DebugCommands_Message("Select a constructor that waits in the block it built.");

        return;
    }

    const UnitInfo* const block = unit->GetParent();
    std::vector<SeriesSite> sites;

    for (int32_t i = 0; i <= count; ++i) {
        sites.push_back({block->grid_x + 2 * dx * i, block->grid_y + 2 * dy * i});
    }

    ConstructorSeries_Begin(unit, block->GetUnitType(), unit->GetBuildRate(), sites);

    DebugCommands_Message(
        std::format("Series of {} from {},{} by {},{}.", count, block->grid_x, block->grid_y, dx, dy));
}

/* [LOG] the selected unit, [LOG id] any unit of any team (with its weapon state) */
void DebugCommands_Log(int32_t id = -1) {
    UnitInfo* unit = id >= 0 ? DebugCommands_FindUnit(static_cast<uint16_t>(id)) : GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugCommands_Message(id >= 0 ? std::format("No unit with id {}.", id) : std::string("No unit is selected."));

        return;
    }

    const auto task = unit->GetTask();
    const std::string area_text = unit->area_set ? std::format("[{},{} to {},{}]", unit->area_x0 + 1, unit->area_y0 + 1,
                                                               unit->area_x1 + 1, unit->area_y1 + 1)
                                                 : std::string("none");
    const std::string text = std::format(
        "{} | x,y {},{} | hits {} | cargo {}/{} | speed {} | build rate {} | task {} | auto survey {} | auto "
        "bulldozer {} | auto repair {} | auto upgr {} | auto supply {} | auto scout {} | area {} | {}",
        DebugCommands_UnitName(unit), unit->x, unit->y, unit->hits, unit->storage,
        unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE), unit->speed, unit->GetBuildRate(),
        task ? task->WriteStatusLog() : std::string("none"), unit->auto_survey, unit->auto_bulldozer, unit->auto_repair,
        unit->auto_upgrade, unit->auto_supply, unit->auto_scout, area_text, UnitState_Describe(*unit));

    if (unit->GetBaseValues()->GetAttribute(ATTRIB_ATTACK) > 0) {
        const UnitInfo* const enemy = unit->GetEnemy();

        SDL_Log("Test command: %s weapon | range %d | ammo %d/%d | shots %d/%d | enemy %s", DebugCommands_UnitName(unit).c_str(),
                unit->GetBaseValues()->GetAttribute(ATTRIB_RANGE), unit->ammo,
                unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO), unit->shots,
                unit->GetBaseValues()->GetAttribute(ATTRIB_ROUNDS),
                enemy ? std::format("{} at {},{}", DebugCommands_UnitName(enemy), enemy->grid_x + 1, enemy->grid_y + 1).c_str()
                      : "none");
    }

    /* the full line goes to stdout.txt, the message box shows the beginning */
    DebugCommands_Message(text);
}

void DebugCommands_Debris(ResourceID type, int32_t amount) {
    if (!DebugCommands_IsMouseOnMap()) {
        DebugCommands_Message("The mouse is not on the map.");

        return;
    }

    const Point square = GameManager_MousePosition;

    if (type == LRGRUBLE && (square.x + 1 >= ResourceManager_MapSize.x || square.y + 1 >= ResourceManager_MapSize.y)) {
        DebugCommands_Message("Large debris needs the square right and below the mouse too.");

        return;
    }

    SmartPointer<UnitInfo> rubble =
        UnitsManager_DeployUnit(type, GameManager_PlayerTeam, nullptr, square.x, square.y, 0);

    rubble->storage = std::max(0, amount);

    GameManager_UpdateDrawBounds();

    DebugCommands_Message(std::format("{} worth {} at {},{} (shown as {},{}).", DebugCommands_UnitName(&*rubble),
                                      rubble->storage, square.x, square.y, square.x + 1, square.y + 1));
}

void DebugCommands_Unit(const std::string& name, int32_t team, bool made = false) {
    if (!DebugCommands_IsMouseOnMap()) {
        DebugCommands_Message("The mouse is not on the map.");

        return;
    }

    const ResourceID type = ResourceManager_GetResourceID(name);

    if (type == INVALID_ID || type >= UNIT_END) {
        DebugCommands_Message(std::format("Unknown unit type {} (use the resource name, e.g. SPLYTRCK).", name));

        return;
    }

    if (team < 0 || team >= PLAYER_TEAM_MAX || UnitsManager_TeamInfo[team].team_type == TEAM_TYPE_NONE) {
        DebugCommands_Message(std::format("Team {} is not in the game.", team));

        return;
    }

    const Point square = GameManager_MousePosition;

    GameManager_DeployUnit(static_cast<uint16_t>(team), type, square.x, square.y);
    GameManager_UpdateDrawBounds();

    /* [MAKE TYPE]: the unit counts as made by a factory or a builder, it gets the team's default mode of its type
     * (item 229) when it first waits for orders
     */
    if (made) {
        UnitInfo* newest = nullptr;

        for (SmartList<UnitInfo>* list :
             {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits}) {
            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                if ((*it).team == team && (*it).GetUnitType() == type && (*it).grid_x == square.x &&
                    (*it).grid_y == square.y && (!newest || (*it).GetId() > newest->GetId())) {
                    newest = it->Get();
                }
            }
        }

        BehaviorDefaults_MarkNew(newest);
    }

    DebugCommands_Message(std::format("{} for team {} at {},{} (shown as {},{}).", name, team, square.x, square.y,
                                      square.x + 1, square.y + 1));
}

void DebugCommands_Cargo(int32_t amount) {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugCommands_Message("No unit is selected.");

        return;
    }

    unit->storage = std::clamp(amount, 0, unit->GetBaseValues()->GetAttribute(ATTRIB_STORAGE));

    GameManager_UpdateInfoDisplay(unit);

    DebugCommands_Message(std::format("{} cargo {}.", DebugCommands_UnitName(unit), unit->storage));
}

void DebugCommands_Hits(int32_t hits) {
    UnitInfo* unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        DebugCommands_Message("No unit is selected.");

        return;
    }

    unit->hits = std::clamp(hits, 1, unit->GetBaseValues()->GetAttribute(ATTRIB_HITS));

    GameManager_UpdateInfoDisplay(unit);
    GameManager_UpdateDrawBounds();

    DebugCommands_Message(std::format("{} hits {}.", DebugCommands_UnitName(unit), unit->hits));
}

void DebugCommands_ShowRules() {
    std::string text = "Rules:";

    for (const auto& rule : DebugCommands_Rules()) {
        text += std::format(" {} {}", rule.name, rule.get() ? 1 : 0);
    }

    DebugCommands_Message(text);
}

void DebugCommands_Rule(const std::string& name, int32_t value) {
    for (const auto& rule : DebugCommands_Rules()) {
        if (strcasecmp(name.c_str(), rule.name) == 0) {
            rule.set(value != 0);

            DebugCommands_Message(std::format("Rule {} is now {}.", rule.name, rule.get() ? 1 : 0));

            return;
        }
    }

    DebugCommands_Message(std::format("Unknown rule {}, [RULES] lists them.", name));
}

}  // namespace

bool DebugCommands_Process(const std::string& text) {
    if (text.size() < 2 || text.front() != '[' || text.back() != ']') {
        return false;
    }

    std::vector<std::string> tokens;
    std::istringstream stream(text.substr(1, text.size() - 2));

    for (std::string token; stream >> token;) {
        tokens.push_back(token);
    }

    if (tokens.empty()) {
        return false;
    }

    const std::string& command = tokens[0];
    static const std::vector<std::string> commands = {
        "HELP",   "POS",       "GOTO",     "SELECT", "LOG",     "DEBRIS",    "DEBRISL", "UNIT",
        "CARGO",  "HITS",      "RULE",     "RULES",  "ENDTURN", "SURVEY",    "MARKS",   "FILLCOMPLEX",
        "CENTER", "BUGREPORT", "RESEARCH", "SERIES", "MAKE",    "AUTOSURVEY", "AMMO",
        "WHY",    "TARGETS",   "PATH",     "DANGER", "CLAIMS",  "LANES",      "TRACE",   "OSC",
        "DUMP",   "AILOG",     "SPEED",    "KILL",   "REVEAL",  "SAVE"};

    if (std::find(commands.begin(), commands.end(), command) == commands.end()) {
        /* the cheat codes and anything else */
        return false;
    }

    if (Remote_IsNetworkGame) {
        DebugCommands_Message("Test commands are off in network games.");

        return true;
    }

    int32_t a = 0;
    int32_t b = 0;
    int32_t c = 0;
    const bool has_a = tokens.size() > 1 && DebugCommands_ParseInt(tokens[1], a);
    const bool has_b = tokens.size() > 2 && DebugCommands_ParseInt(tokens[2], b);
    const bool has_c = tokens.size() > 3 && DebugCommands_ParseInt(tokens[3], c);

    if (command == "HELP") {
        DebugCommands_Help();

    } else if (command == "POS") {
        /* [POS x y] names the square instead of the mouse (game coordinates minus 1, as the map hash has them) */
        if (has_a && has_b) {
            const Point square(a, b);

            DebugCommands_Pos(&square);

        } else {
            DebugCommands_Pos();
        }

    } else if (command == "GOTO" && has_a && has_b) {
        DebugCommands_Goto(a, b);

    } else if (command == "SELECT" && has_a) {
        DebugCommands_Select(a);

    } else if (command == "LOG") {
        DebugCommands_Log(has_a ? a : -1);

    } else if (command == "DEBRIS" || command == "DEBRISL") {
        DebugCommands_Debris(command == "DEBRIS" ? SMLRUBLE : LRGRUBLE, has_a ? a : 10);

    } else if (command == "UNIT" && tokens.size() > 1) {
        int32_t team = GameManager_PlayerTeam;

        if (tokens.size() > 2 && !DebugCommands_ParseInt(tokens[2], team)) {
            DebugCommands_Message("[UNIT TYPE team]: the team is a number.");

            return true;
        }

        DebugCommands_Unit(tokens[1], team);

    } else if (command == "AMMO" && has_a && has_b) {
        /* the ammunition of any unit of any team (item 269 tests) */
        UnitInfo* const unit = DebugCommands_FindUnit(static_cast<uint16_t>(a));

        if (unit) {
            unit->ammo = static_cast<uint8_t>(std::clamp(b, 0, unit->GetBaseValues()->GetAttribute(ATTRIB_AMMO)));
            DebugCommands_Message(std::format("{} ammo {}.", DebugCommands_UnitName(unit), unit->ammo));

        } else {
            DebugCommands_Message(std::format("No unit with id {}.", a));
        }

    } else if (command == "AUTOSURVEY") {
        /* the selected surveyor of the player surveys on its own (item 258 tests) */
        UnitInfo* const unit = GameManager_SelectedUnit.Get();

        if (unit && unit->team == GameManager_PlayerTeam && unit->GetUnitType() == SURVEYOR) {
            UnitsManager_SetAutoSurvey(unit, true);
            DebugCommands_Message("Auto survey on.");

        } else {
            DebugCommands_Message("[AUTOSURVEY]: select a surveyor of the player first.");
        }

    } else if (command == "MAKE" && tokens.size() > 1) {
        DebugCommands_Unit(tokens[1], GameManager_PlayerTeam, true);

    } else if (command == "CARGO" && has_a) {
        DebugCommands_Cargo(a);

    } else if (command == "HITS" && has_a) {
        DebugCommands_Hits(a);

    } else if (command == "SERIES" && has_a && has_b) {
        DebugCommands_Series(a, b, has_c ? c : 1);

    } else if (command == "CENTER" && has_a) {
        DebugCommands_Center(a);

    } else if (command == "FILLCOMPLEX") {
        DebugCommands_FillComplex();

    } else if (command == "MARKS") {
        DebugCommands_Marks();

    } else if (command == "SURVEY" && has_a && has_b) {
        DebugCommands_Survey(a - 1, b - 1, has_c ? c : 1);

    } else if (command == "ENDTURN") {
        if (GameManager_ActiveTurnTeam != GameManager_PlayerTeam) {
            DebugCommands_Message("The computers are processing their turns.");

            return true;
        }

        /* [ENDTURN n]: the next n-1 turns of the player end on their own as well (item 292) */
        DebugInspect_SetPendingEndTurns(has_a ? a - 1 : 0);

        GameManager_DebugEndTurn();

        DebugCommands_Message(has_a && a > 1 ? std::format("Turn ended, {} more to end.", a - 1) : "Turn ended.");

    } else if (command == "BUGREPORT") {
        if (BugReport_IsAvailable()) {
            BugReport_Create();

        } else {
            DebugCommands_Message("A bug report needs a game on the map.");
        }

    } else if (command == "RESEARCH") {
        /* the Research Topics screen of the player, as the Research button of a research center opens it */
        UnitInfo* center{nullptr};

        for (auto it = UnitsManager_StationaryUnits.Begin(), it_end = UnitsManager_StationaryUnits.End(); it != it_end;
             ++it) {
            if ((*it).team == GameManager_PlayerTeam && (*it).GetUnitType() == RESEARCH) {
                center = it->Get();
                break;
            }
        }

        if (center) {
            ResearchMenu_Menu(center);

        } else {
            DebugCommands_Message("The player has no research center.");
        }

    } else if (command == "RULES") {
        DebugCommands_ShowRules();

    } else if (command == "RULE" && tokens.size() > 2 && has_b) {
        DebugCommands_Rule(tokens[1], b);

    } else if (!DebugInspect_Process(tokens)) {
        DebugCommands_Help();
    }

    return true;
}

#else

bool DebugCommands_Process([[maybe_unused]] const std::string& text) { return false; }

#endif /* !defined(NDEBUG) */
