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

#ifndef CONTROLGROUPS_HPP
#define CONTROLGROUPS_HPP

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

/* The control groups of the human players (item 75): nine numbered groups of unit ids per team, stored with one key and
 * recalled with another, see hotkeys.hpp. This file knows nothing of the game state: what became of a unit is told by
 * the caller, and the units are only ids.
 */

constexpr int32_t CONTROL_GROUP_COUNT = 9;
constexpr int32_t CONTROL_GROUP_TEAM_COUNT = 9;

enum ControlGroupUnitState : uint8_t {
    /* destroyed or of another team now, it leaves the group for good */
    CONTROL_GROUP_UNIT_GONE,
    /* alive and the player's, but not on the map (stored in a transport or building): it stays in the group */
    CONTROL_GROUP_UNIT_HIDDEN,
    /* alive, the player's and on the map */
    CONTROL_GROUP_UNIT_READY
};

/* Forgets all groups of all teams. */
void ControlGroups_Clear();

/* Replaces group \p group (1 to 9) of \p team with \p units, in this order and without doubles; an empty list clears
 * the group. Returns the number of units the group has now, 0 if \p team or \p group is out of range.
 */
int32_t ControlGroups_Store(int32_t team, int32_t group, const std::vector<uint16_t>& units);

/* the units of the group, empty if there is none or the numbers are out of range */
[[nodiscard]] std::vector<uint16_t> ControlGroups_Get(int32_t team, int32_t group);

/* Removes the units that are gone from the group and returns those that are ready, in the order of the group. */
[[nodiscard]] std::vector<uint16_t> ControlGroups_Resolve(
    int32_t team, int32_t group, const std::function<ControlGroupUnitState(uint16_t)>& get_state);

/* The groups for the save file, a JSON text, and the load of it; a text that does not fit leaves no groups. */
[[nodiscard]] std::string ControlGroups_SaveState();
void ControlGroups_LoadState(const std::string& text);

#endif /* CONTROLGROUPS_HPP */
