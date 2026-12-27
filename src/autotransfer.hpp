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

#ifndef AUTOTRANSFER_HPP
#define AUTOTRANSFER_HPP

#include <cstdint>
#include <string>

#include "footprint.hpp"
#include "resourcetable.hpp"

class UnitInfo;

/* Auto transfer of the builders (items 149 and 149a, rule "auto_transfer" in OPTIONS, see AutoTransfer_IsOn()).
 *
 * An engineer that builds a line or a square (Path and Square build) and has not the material for the next item, and
 * a constructor that has finished a building of a series (constructorseries.hpp), takes what the next item needs from
 * the complex it stands next to, with the transfer of the X-fer dialog (GameManager_StartTransfer: the storage building
 * of the complex gives to the builder, so the economy and the reports see an ordinary transfer), and goes on. If the
 * complex has no material or the builder stands next to none, it stops as it does without the rule.
 *
 * Rule "auto_transfer_button" (149a): the build menu of the builder has a button for this one unit; without the rule
 * every builder does it. The units that have it switched off are kept in the saves (extension "auto_transfer").
 * Computer players are not affected.
 */

/* The builder (engineer or constructor of a human player) takes part: the rule is on and, with the button rule on,
 * the unit has not switched it off.
 */
[[nodiscard]] bool AutoTransfer_IsEnabledFor(const UnitInfo* builder);

/* the per unit switch of the button (the default of a unit is on) */
[[nodiscard]] bool AutoTransfer_GetUnitSwitch(const UnitInfo* builder);
void AutoTransfer_SetUnitSwitch(const UnitInfo* builder, bool on);

/* The material the builder needs to build \p unit_type at its build rate, in one go: what the item costs at that rate
 * with enough material to the end, at most a full load.
 */
[[nodiscard]] int32_t AutoTransfer_GetItemCost(UnitInfo* builder, ResourceID unit_type);

enum AutoTransferResult : uint8_t {
    /* no transfer is possible (the rule is off for the builder, no complex next to it, the complex is empty) */
    AUTO_TRANSFER_NONE,
    /* a transfer is under way or was just ordered, or the finished building next to the builder is about to join its
     * complex: the builder waits for it
     */
    AUTO_TRANSFER_PENDING
};

/* Takes the material the builder lacks for an item that costs \p cost, from the complex next to it, or next to
 * \p site: the 2x2 site a constructor is about to build on while it stands on one square of it (item 230).
 */
[[nodiscard]] AutoTransferResult AutoTransfer_Request(UnitInfo* builder, int32_t cost, const Footprint* site = nullptr);

void AutoTransfer_Clear();
[[nodiscard]] std::string AutoTransfer_SaveState();
[[nodiscard]] bool AutoTransfer_LoadState(const std::string& text);

#endif /* AUTOTRANSFER_HPP */
