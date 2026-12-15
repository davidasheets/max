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

#ifndef UNITDUMP_HPP
#define UNITDUMP_HPP

#include <filesystem>
#include <string>

class UnitInfo;

/* Item 291: a table of every unit on the map, one row per unit, for reading a bug report or a test without loading its
 * save and asking unit by unit. Written by the debug command [DUMP] and into every bug report (units.csv).
 *
 * Columns: id, type, team, x, y (as the game shows them, 1-based), order, state, task (the unit's first task and its
 * parents), hits, max hits, ammo, shots, speed, cargo, auto (the auto modes), claim (of an auto unit), enemy (id of
 * the target), parent (id of the builder or transport), name.
 */

/* the header line of the table */
[[nodiscard]] std::string UnitDump_GetHeader();

/* the line of one unit */
[[nodiscard]] std::string UnitDump_GetLine(UnitInfo& unit);

/* the task of the unit and its parents, "TaskA < TaskB", empty if it has none */
[[nodiscard]] std::string UnitDump_GetTaskChain(UnitInfo& unit);

/* writes the table of all units to \p path; false on a write error */
bool UnitDump_Write(const std::filesystem::path& path);

#endif /* UNITDUMP_HPP */
