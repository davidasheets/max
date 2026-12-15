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


#ifndef IGNOREDUNITS_HPP
#define IGNOREDUNITS_HPP

#include <cstdint>
#include <string>

class UnitInfo;

/* Item 262: units and buildings the player marked as ignored (the "i" button above the cycle buttons or the Ignore
 * key). The cycle arrows, the lines of the Tasks list and the end of turn prompt pass them over; the cycle category
 * "Ignored units" lists them, so that they can be found and taken back. Kept in the save (extension "ignored_units").
 */

[[nodiscard]] bool IgnoredUnits_IsIgnored(const UnitInfo* unit);

/* marks or unmarks \p unit; returns whether it is ignored now */
bool IgnoredUnits_Toggle(const UnitInfo* unit);

/* a new game: nothing is ignored */
void IgnoredUnits_Clear();

[[nodiscard]] std::string IgnoredUnits_SaveState();
void IgnoredUnits_LoadState(const std::string& text);

#endif /* IGNOREDUNITS_HPP */
