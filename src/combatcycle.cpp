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


#include "combatcycle.hpp"

#include <algorithm>
#include <array>

#include "unitinfo.hpp"
#include "units_manager.hpp"

namespace {

struct CombatCycleTeam {
    std::vector<CombatCycleEntry> attackers;
    std::vector<CombatCycleEntry> victims;
};

std::array<CombatCycleTeam, PLAYER_TEAM_MAX> CombatCycle_Teams;

const std::vector<CombatCycleEntry> CombatCycle_None;

void CombatCycle_Note(std::vector<CombatCycleEntry>& list, const UnitInfo* unit, bool destroyed) {
    const auto entry = std::find_if(list.begin(), list.end(),
                                    [unit](const CombatCycleEntry& other) { return other.id == unit->GetId(); });
    CombatCycleEntry& note = entry != list.end() ? *entry : list.emplace_back();

    note.id = unit->GetId();
    note.x = static_cast<int16_t>(unit->grid_x);
    note.y = static_cast<int16_t>(unit->grid_y);
    note.destroyed = note.destroyed || destroyed;
    note.age = 0;
}

}  // namespace

void CombatCycle_Record(const UnitInfo* target, const UnitInfo* attacker, bool destroyed) {
    if (!target || !attacker || target->team >= PLAYER_TEAM_MAX || attacker->team == target->team) {
        return;
    }

    CombatCycleTeam& team = CombatCycle_Teams[target->team];

    CombatCycle_Note(team.victims, target, destroyed);

    if (attacker->IsVisibleToTeam(target->team)) {
        CombatCycle_Note(team.attackers, attacker, false);
    }
}

void CombatCycle_StartTurn(uint16_t team) {
    if (team >= PLAYER_TEAM_MAX) {
        return;
    }

    for (auto* list : {&CombatCycle_Teams[team].attackers, &CombatCycle_Teams[team].victims}) {
        std::erase_if(*list, [](const CombatCycleEntry& entry) { return entry.age > 0; });

        for (CombatCycleEntry& entry : *list) {
            entry.age = 1;
        }
    }
}

void CombatCycle_Clear() {
    for (CombatCycleTeam& team : CombatCycle_Teams) {
        team.attackers.clear();
        team.victims.clear();
    }
}

const std::vector<CombatCycleEntry>& CombatCycle_GetAttackers(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? CombatCycle_Teams[team].attackers : CombatCycle_None;
}

const std::vector<CombatCycleEntry>& CombatCycle_GetVictims(uint16_t team) {
    return team < PLAYER_TEAM_MAX ? CombatCycle_Teams[team].victims : CombatCycle_None;
}
