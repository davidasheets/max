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
 * and radars count as units. The rule is off when the number of units is 0 and in every game but custom, hot seat and
 * network games. New games take the values from the settings (section OPTIONS), saved games bring their own. In a
 * network game every computer counts the units of all teams at the end of the turn and removes the same teams; the
 * values are the host's, sent with the game settings (networkrules.hpp).
 */

#define ELIMINATION_MAX_UNITS 10
#define ELIMINATION_MAX_TURNS 10

/* New game: reads the settings in custom, hot seat and network games, otherwise the rule is off. The turn counters
 * start at 0.
 */
void Elimination_Init();

/* The rule is off, used by saved games from before it existed. */
void Elimination_InitOff();
/// A game saved before the rule existed: the rule takes its default (off) and a custom game can change it.
void Elimination_InitDefaults();

/* Removes every unit of a team at once, without explosions; the team type stays. */
void Elimination_DestroyTeam(uint16_t team);

/* Called once at the end of every game turn. */
void Elimination_EndTurn();

/// The rule is on: it has units above 0 and "Original game" (repairupgrade.hpp) is off.
[[nodiscard]] bool Elimination_IsOn();

/* The rule can be changed in the running game: it is a custom or hot seat game that keeps the rule in its save file.
 * Campaign and scenario games, saved games from before the rule existed and network games (all players keep the
 * host's values) have it locked.
 */
[[nodiscard]] bool Elimination_IsAvailable();

[[nodiscard]] int32_t Elimination_GetUnits();
[[nodiscard]] int32_t Elimination_GetTurns();
[[nodiscard]] bool Elimination_GetHumans();

/* Changes the rule of the running game (the Rules dialog), it applies from the next end of turn. The values are
 * clamped. The turn counters are kept, except that they restart when the rule is switched off: a team that is already
 * out of units for the new number of turns or more is eliminated at the next end of turn.
 */
void Elimination_SetRules(int32_t units, int32_t turns, bool humans);

/* The values and counters of a game as JSON text, to be saved with the game. */
[[nodiscard]] std::string Elimination_SaveState();
bool Elimination_LoadState(const std::string& text);

#endif /* ELIMINATION_HPP */
