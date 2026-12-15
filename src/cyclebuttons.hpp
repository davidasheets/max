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

#ifndef CYCLEBUTTONS_HPP
#define CYCLEBUTTONS_HPP

#include <cstdint>

class UnitInfo;

/* The three buttons next to the unit portrait of the game screen: a category button and previous and next arrows that
 * select the units of the category one after the other (settings "cycle_buttons" and "cycle_category").
 */
enum CycleCategory : int32_t {
    CYCLE_CATEGORY_WAITING_BUILDERS,
    CYCLE_CATEGORY_IDLE_BUILDERS,
    CYCLE_CATEGORY_IDLE_SURVEYORS,
    CYCLE_CATEGORY_DAMAGED,
    CYCLE_CATEGORY_MOVES_LEFT,
    CYCLE_CATEGORY_SWITCHED_OFF,
    /* switched off buildings that are not power generators or power stations, added last: the saved values of the
     * categories before it keep their meaning
     */
    CYCLE_CATEGORY_OFF_NON_GENERATORS,
    /* factories (item 119) that have nothing to build, added last for the same reason */
    CYCLE_CATEGORY_IDLE_FACTORIES,
    /* item 261: factories with a finished unit that waits to leave */
    CYCLE_CATEGORY_WAITING_IN_FACTORIES,
    /* item 261: depots, hangars, docks and barracks that hold units */
    CYCLE_CATEGORY_STORED_UNITS,
    /* item 261: transports that carry units */
    CYCLE_CATEGORY_LOADED_TRANSPORTS,
    /* item 261: enemies that attacked the player since the start of the turn before (combatcycle.hpp); one that is out
     * of sight is its square when it fired
     */
    CYCLE_CATEGORY_ATTACKERS,
    /* item 261: the player's units and buildings hit since the start of the turn before; a destroyed one is the square
     * where it was destroyed
     */
    CYCLE_CATEGORY_HIT,
    /* item 262: the units the player marked as ignored, which no other category has */
    CYCLE_CATEGORY_IGNORED,
    CYCLE_CATEGORY_COUNT
};

/* item 261: what a cycle step goes to: a unit (selected and centered on), or a square without a unit (centered on) */
struct CycleTarget {
    UnitInfo* unit{nullptr};
    int32_t grid_x{0};
    int32_t grid_y{0};
    /* the order of the steps: the unit id, or the id of the unit that was on the square */
    uint32_t id{0};
    /* the category of the mask that the step belongs to (the first one when it is in two) */
    int32_t category{-1};
    /* the place of the step among all the steps of the mask, from 1, and their number */
    int32_t index{0};
    int32_t count{0};
};

/* the buttons are on (setting "cycle_buttons") */
[[nodiscard]] bool CycleButtons_IsOn();

/* the category the arrows go through, kept in the setting "cycle_category" */
[[nodiscard]] int32_t CycleButtons_GetCategory();
void CycleButtons_SetCategory(int32_t category);

/* item 174: multi-select bitmask of active cycle categories (kept in "cycle_category_mask") */
[[nodiscard]] uint32_t CycleButtons_GetCategoryMask();
void CycleButtons_SetCategoryMask(uint32_t mask);
void CycleButtons_ToggleCategoryInMask(int32_t category);
[[nodiscard]] const char* CycleButtons_GetMaskLetter(uint32_t mask);
[[nodiscard]] int32_t CycleButtons_CountInMask(uint32_t mask, uint16_t team);
[[nodiscard]] UnitInfo* CycleButtons_FindUnitInMask(uint32_t mask, uint16_t team, UnitInfo* selected,
                                                    int32_t direction);

/* item 261: the step after (direction > 0) or before the current one among the targets of the categories of the mask:
 * the current one is the square the last step went to while the selection stayed the same, else the selected unit.
 * False if the categories have nothing. The target has its category and its place among the steps.
 */
[[nodiscard]] bool CycleButtons_FindTargetInMask(uint32_t mask, uint16_t team, UnitInfo* selected, int32_t direction,
                                                 CycleTarget* target);

/* the category after (direction > 0) or before the one given, wrapping around */
[[nodiscard]] int32_t CycleButtons_GetNeighbourCategory(int32_t category, int32_t direction);

/* the letter on the category button, the name of the category and the message for a category without units */
[[nodiscard]] const char* CycleButtons_GetLetter(int32_t category);
[[nodiscard]] const char* CycleButtons_GetName(int32_t category);
[[nodiscard]] const char* CycleButtons_GetEmptyMessage(int32_t category);

/* the unit of \p team belongs to \p category */
[[nodiscard]] bool CycleButtons_IsInCategory(UnitInfo* unit, int32_t category, uint16_t team);

/* the number of units of \p team in \p category */
[[nodiscard]] int32_t CycleButtons_Count(int32_t category, uint16_t team);

/* The 1-based position of \p unit among the units of the category in the order of the unit ids (the order
 * CycleButtons_FindUnit steps through), 0 if the unit is not in the category.
 */
[[nodiscard]] int32_t CycleButtons_GetIndex(int32_t category, uint16_t team, UnitInfo* unit);

/* The unit after (\p direction > 0) or before (< 0) \p selected among the units of the category in the order of the
 * unit ids, wrapping around. A selected unit that is not in the category starts at the first (next) or last
 * (previous) unit. nullptr if the category has no units.
 */
[[nodiscard]] UnitInfo* CycleButtons_FindUnit(int32_t category, uint16_t team, UnitInfo* selected, int32_t direction);

#endif /* CYCLEBUTTONS_HPP */
