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

#ifndef AUTOPLAYDUEL_HPP
#define AUTOPLAYDUEL_HPP

#include <cstdint>

/* Makes a 1 against 1 game out of a loaded one, for test games ("duel" in the autoplay file, see
 * tools/aitest/make_duel.py): team \p from keeps its base, all other teams are removed, and team \p to gets the same
 * base turned by 180 degrees, in the opposite corner of the map: buildings, units, cargo, upgrades, research, credits
 * and the resources in the ground. A building that does not fit the ground there is moved a little if it stands alone
 * and left out otherwise.
 *
 * \p army is a team of the loaded game (-1: none) whose combat units, trucks and repair units both teams get, with its
 * upgrades of them, on its own squares and on the squares turned by 180 degrees.
 *
 * Both computer players know the buildings of the other from the start (they get records of them), not its units.
 *
 * \return false when a team is missing.
 */
bool AutoplayDuel_Build(uint16_t from, uint16_t to, int32_t army);

#endif /* AUTOPLAYDUEL_HPP */
