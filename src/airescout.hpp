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

#ifndef AIRESCOUT_HPP
#define AIRESCOUT_HPP

#include <cstdint>

#include "point.hpp"

/* Re-scouting of computer players (item 232). Since the klei1984/max merge computer players attack only what their
 * records hold, and records of units out of sight are forgotten; their exploring (TaskExplore) only visits squares
 * never explored, so once the map is explored their scouts stop and what they know of the enemy fades.
 *
 * With rescout turns N > 0 the explore task first explores as in the original game; when its search finds nothing
 * left to explore it keeps the unit and re-scouts: a square then counts as visited only if the team saw it (its heat
 * map, the squares in scan range) in the last N turns, so the task keeps sending its scouts to the nearest squares not
 * seen for N turns (TaskSearchDestination spirals out from the scout and keeps out of known enemy fire), and asks for
 * a scout again every turn it has none. N = 0 is the explore task of the original game.
 *
 * N is per team: the autoplay key "rescout" of an entry, otherwise the setting "ai_rescout_turns" (0). The last seen
 * turns are not saved; a loaded game counts the explored squares as not seen.
 */

void AiRescout_Init();

/* the turns autoplay set for a team (AiRescout_SetTurns) stay through AiRescout_Init until they are cleared here */
void AiRescout_ClearConfigured();
void AiRescout_SetTurns(uint16_t team, int32_t turns);
[[nodiscard]] int32_t AiRescout_GetTurns(uint16_t team);

/* marks the squares the team sees now as seen in this turn */
void AiRescout_Update(uint16_t team);

/* re-scouting is on for the team and the square was not seen in the last rescout turns */
[[nodiscard]] bool AiRescout_IsStale(uint16_t team, Point square);

#endif /* AIRESCOUT_HPP */
