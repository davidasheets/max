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


#ifndef COMBATCYCLE_HPP
#define COMBATCYCLE_HPP

#include <cstdint>
#include <vector>

class UnitInfo;

/* Item 261 (d, e): the units that fought a team since the start of its turn before the current one, for the cycle
 * categories "Attacked us last turn" (the enemies, as far as the team saw them when they fired) and "Hit last turn" (the
 * team's own units, with the square where they were destroyed). Not saved: a game that is loaded starts without them,
 * as the "under attack" marks of the minimap (item 114) do.
 */

struct CombatCycleEntry {
    uint32_t id{0};
    /* the square of the enemy when it fired, or of the own unit when it was hit */
    int16_t x{0};
    int16_t y{0};
    /* the own unit was destroyed */
    bool destroyed{false};
    /* 0: since the start of the team's current turn, 1: during the turn before it */
    uint8_t age{0};
};

/* \p target of a team was hit by \p attacker of another team; the attacker is kept only if the team saw it */
void CombatCycle_Record(const UnitInfo* target, const UnitInfo* attacker, bool destroyed);

/* the turn of \p team starts: what happened before the turn before goes */
void CombatCycle_StartTurn(uint16_t team);

void CombatCycle_Clear();

[[nodiscard]] const std::vector<CombatCycleEntry>& CombatCycle_GetAttackers(uint16_t team);
[[nodiscard]] const std::vector<CombatCycleEntry>& CombatCycle_GetVictims(uint16_t team);

#endif /* COMBATCYCLE_HPP */
