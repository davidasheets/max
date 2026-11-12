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

#ifndef AILOADOUT_HPP
#define AILOADOUT_HPP

#include <cstdint>
#include <string>

class TeamMissionSupplies;

/* Saved loadouts (see loadout.hpp) for computer players. The Custom Game Menu's Loadouts dialog stores a loadout
 * file name per team in "<color>_team_computer_loadout" (empty: the computer player buys for its strategy, as before).
 *
 * When the computer player picks its starting units, the loadout replaces its own shopping: first the extra cargo of
 * the free units (if the loadout was saved with the same free units), then the bought units in their order, then the
 * upgrades in their order. Whatever no longer fits into the team's credits is left out from that point on: a unit
 * whose price fits gets as much of its cargo as is left. Unspent credits stay with the team. Units the team cannot
 * build are skipped. Network games ignore the loadouts (the files are local to each computer).
 */

[[nodiscard]] std::string AiLoadout_GetSettingKey(int32_t team);

/* The loadout file name chosen for \p team, empty for none. */
[[nodiscard]] std::string AiLoadout_GetSelected(int32_t team);

/* Uses the team's loadout for its starting purchase. Returns false (nothing changed) if the team has none or it
 * cannot be read; the caller then buys as usual.
 */
bool AiLoadout_Apply(int32_t team, TeamMissionSupplies& supplies);

#endif /* AILOADOUT_HPP */
