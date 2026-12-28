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

#ifndef TRANSFERPROXY_HPP
#define TRANSFERPROXY_HPP

#include <vector>

#include "unit.hpp"

class UnitInfo;

/* Transfers through units in between (issue 8, setting "transfer_proxy"): X-fer, Fill and Empty also reach a partner
 * that does not stand next to the unit when own units that carry the same cargo stand between the two without a gap.
 * These units are like connectors: the order is one between the two ends, what the units in between carry stays as it
 * is.
 *
 * For human players only and not in network games, where every computer has to resolve the order the same way. The
 * automatic transfers (Auto transfer, fill on arrival, auto units) look for a store next to the unit as before.
 */

/* the setting is on and the unit belongs to a human player */
[[nodiscard]] bool TransferProxy_IsOnFor(const UnitInfo* unit);

/* the units of the team of \p unit that pass on \p cargo_type and stand next to the unit, its complex or each other */
[[nodiscard]] std::vector<UnitInfo*> TransferProxy_GetChain(const UnitInfo* unit, Unit::CargoType cargo_type);

/* units in between connect \p unit or its complex to \p target or its complex */
[[nodiscard]] bool TransferProxy_Reaches(const UnitInfo* unit, const UnitInfo* target);

#endif /* TRANSFERPROXY_HPP */
