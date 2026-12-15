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

#include "unitdump.hpp"

#include <format>
#include <fstream>

#include "autounits.hpp"
#include "order_log.hpp"
#include "resource_manager.hpp"
#include "task.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

/* a field of the table: quoted when it holds a comma or a quote */
std::string UnitDump_Field(const std::string& text) {
    if (text.find_first_of(",\"\n") == std::string::npos) {
        return text;
    }

    std::string quoted = "\"";

    for (const char c : text) {
        quoted += c;

        if (c == '"') {
            quoted += '"';
        }
    }

    return quoted + "\"";
}

std::string UnitDump_AutoModes(const UnitInfo& unit) {
    std::string modes;

    const auto add = [&modes](bool on, const char* name) {
        if (on) {
            modes += modes.empty() ? name : std::string(" ") + name;
        }
    };

    add(unit.auto_survey, "survey");
    add(unit.auto_bulldozer, "bulldozer");
    add(unit.auto_repair, "repair");
    add(unit.auto_upgrade, "upgrade");
    add(unit.auto_supply, "supply");
    add(unit.auto_scout, "scout");

    return modes;
}

}  // namespace

std::string UnitDump_GetHeader() {
    return "id,type,team,x,y,order,state,task,hits,max_hits,ammo,shots,speed,cargo,auto,claim,enemy,parent,name";
}

std::string UnitDump_GetTaskChain(UnitInfo& unit) {
    std::string chain;
    int32_t depth = 0;

    for (Task* task = unit.GetTask(); task && depth < 8; task = task->GetParent(), ++depth) {
        if (!chain.empty()) {
            chain += " < ";
        }

        chain += task->WriteStatusLog();
    }

    return chain;
}

std::string UnitDump_GetLine(UnitInfo& unit) {
    char name[64] = {};

    unit.GetDisplayName(name, sizeof(name));

    const UnitInfo* const enemy = unit.GetEnemy();
    const UnitInfo* const parent = unit.GetParent();

    return std::format("{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}", unit.GetId(),
                       ResourceManager_ResourceIdList[unit.GetUnitType()], unit.team, unit.grid_x + 1, unit.grid_y + 1,
                       OrderLog_GetOrderName(unit.GetOrder()), OrderLog_GetStateName(unit.GetOrderState()),
                       UnitDump_Field(UnitDump_GetTaskChain(unit)), unit.hits,
                       unit.GetBaseValues()->GetAttribute(ATTRIB_HITS), unit.ammo, unit.shots, unit.speed,
                       unit.storage, UnitDump_AutoModes(unit), UnitDump_Field(AutoUnits_DescribeClaim(unit.GetId())),
                       enemy ? std::to_string(enemy->GetId()) : std::string(),
                       parent ? std::to_string(parent->GetId()) : std::string(), UnitDump_Field(name));
}

bool UnitDump_Write(const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);

    if (!file) {
        return false;
    }

    file << UnitDump_GetHeader() << "\n";

    for (auto* list : {&UnitsManager_MobileLandSeaUnits, &UnitsManager_MobileAirUnits, &UnitsManager_StationaryUnits,
                       &UnitsManager_GroundCoverUnits}) {
        for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
            file << UnitDump_GetLine(*it) << "\n";
        }
    }

    return file.good();
}
