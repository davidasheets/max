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

#ifndef ELIMINATION_HPP
#define ELIMINATION_HPP

#include <cstdint>
#include <string>

/* Eliminating a nearly dead team: a team that has no real buildings, no constructors or engineers and at most a few
 * units for a number of turns in a row is out of the game. Computer players are always eliminated this way, human
 * players only when the option for them is on.
 *
 * Real buildings are the buildings of a team without roads, bridges, platforms, connectors, slabs and mines. Turrets
 * and radars count as units. The rule is off when the number of units is 0, in network games, and in every game but
 * custom and hot seat games. New games take the values from the settings (section OPTIONS), saved games bring their
 * own.
 */

#define ELIMINATION_MAX_UNITS 10
#define ELIMINATION_MAX_TURNS 10

/* New game: reads the settings in custom and hot seat games, otherwise the rule is off. The turn counters start at 0.
 */
void Elimination_Init();

/* The rule is off, used by saved games from before it existed. */
void Elimination_InitOff();

/* Called once at the end of every game turn. */
void Elimination_EndTurn();

[[nodiscard]] bool Elimination_IsOn();

/* The values and counters of a game as JSON text, to be saved with the game. */
[[nodiscard]] std::string Elimination_SaveState();
bool Elimination_LoadState(const std::string& text);

#endif /* ELIMINATION_HPP */
