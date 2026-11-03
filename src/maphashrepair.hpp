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

#ifndef MAPHASHREPAIR_HPP
#define MAPHASHREPAIR_HPP

#include <cstdint>
#include <string>

/* The map hash lists the units on each square. A unit in the middle of a step is listed on its square and on the next
 * one (UnitInfo::MoveInTransitUnitInMapHash). Older versions lost that second entry when a moving unit was picked up
 * or stored, and save files did not keep the in-transit state, so a square could keep an entry of a unit that had
 * left it or no longer existed (a "zero health surveyor").
 */

/* the units in the middle of a step, for the save file extensions */
[[nodiscard]] std::string MapHashRepair_SaveInTransit();
void MapHashRepair_LoadInTransit(const std::string& text);

/* After loading a save: removes map hash entries of units that are not in the game any more, and entries on squares
 * where a unit is not. Only with the setting "repair_lost_units" (OPTIONS) and not in network games. Every removal
 * is logged. Returns the number of entries removed.
 */
int32_t MapHashRepair_Repair();

#endif /* MAPHASHREPAIR_HPP */
