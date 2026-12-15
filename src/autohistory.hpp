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

#ifndef AUTOHISTORY_HPP
#define AUTOHISTORY_HPP

#include <cstdint>
#include <functional>
#include <string>

#include "attackhistory.hpp"
#include "point.hpp"

class UnitInfo;

/* Item 165: the attack history of the auto units of human players, the game side of attackhistory.hpp.
 *
 * With the preferences "auto_units_avoid_danger" and "auto_units_attack_history" on, each human team keeps an entry for
 * every place its units were attacked for "auto_units_attack_history_turns" turns. Auto units do not pick targets in
 * the area of an entry and their paths go round it, until the entry expires or the area is seen again without enemies.
 * Computer players keep no history.
 */

/* both preferences are on (and the Original game setting is off) */
[[nodiscard]] bool AutoHistory_IsOn();

/* the number of turns an attack stays in the history, 2 to 100 */
[[nodiscard]] int32_t AutoHistory_GetTurns();

/* \p attacker hit \p target (UnitInfo::AttackUnit, next to the attack marks of the minimap): records the attack when
 * the target belongs to a human team of this game, the attacker does not, and the history is on
 */
void AutoHistory_Record(UnitInfo* target, UnitInfo* attacker);

/* \p unit was destroyed (UnitInfo::AttackUnit, next to the record of the attack): a human team that saw it die forgets
 * the areas it was the known attacker of
 */
void AutoHistory_Destroyed(UnitInfo* unit);

/* the turn of \p team starts (GameManager_ProgressBuildState): old entries go, the areas that are in view again with
 * no enemy are dropped; a history that is switched off is dropped
 */
void AutoHistory_StartTurn(uint16_t team);

/* every tick of the game: the history of a human team is checked when what the team sees changed (or a quarter of a
 * second passed since the last check), and dropped when the preferences are off
 */
void AutoHistory_Tick();

/* the unit avoids danger, the history is on, and a square of its footprint at \p square (a building's upper left
 * square) lies in the area of an entry that applies to it: auto units do not pick a target there (item 165)
 */
[[nodiscard]] bool AutoHistory_IsSquareAvoided(UnitInfo* unit, Point square);

/* Calls function(x, first_y, last_y) for the columns of the areas of the history of the unit's team that the paths of
 * the unit have to avoid: the entries that apply to the unit, except those whose area holds the unit's own square (it
 * may drive out of or through the area it stands in). Nothing is called when the unit does not avoid danger.
 */
void AutoHistory_ForEachAvoidedColumn(UnitInfo* unit, const std::function<void(int32_t, int32_t, int32_t)>& function);

/* the history of a team */
[[nodiscard]] const AttackHistory& AutoHistory_Get(uint16_t team);

/* an entry of a known attacker of \p attacker_type applies to \p unit: the attacker can fire at the unit's type */
[[nodiscard]] bool AutoHistory_EntryAppliesTo(const UnitInfo* unit, int32_t attacker_type);

/* no team has a history (a new game, a load without the block, the rule is switched off) */
void AutoHistory_Clear();

/* the histories go into the save file extension "attack_history" */
std::string AutoHistory_SaveState();

bool AutoHistory_LoadState(const std::string& text);

/* ---- the debug display "[AUTOHIS]" ---- */

/* The text typed on the map is the command: toggles the display of the history of the player's team (the areas the
 * auto units avoid, in purple) and says so. True if it was the command, in upper or lower
 * case.
 */
bool AutoHistory_ProcessCommand(const std::string& text);

[[nodiscard]] bool AutoHistory_IsDisplayOn();

/* the display ends with the game */
void AutoHistory_ClearDisplay();

#endif /* AUTOHISTORY_HPP */
