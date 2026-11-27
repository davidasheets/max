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

#ifndef RALLYPOINTS_HPP
#define RALLYPOINTS_HPP

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "point.hpp"

/* The rally points of the factories of the human players (item 118): a map square per factory where the units the
 * factory makes go to. This file knows nothing of the game state: whether a square is free is told by the caller, and
 * the factories are only ids.
 */

/* the most rings around the rally point the search for a free square looks at */
constexpr int32_t RALLY_MAX_RING = 5;

/* the teams a rally point can belong to (PLAYER_TEAM_MAX of the game, 8 players and the neutral team) */
constexpr int32_t RALLY_TEAM_COUNT = 9;

/* whether the unit that looks for a square can stand on the square: it is on the map, passable for the unit and not
 * blocked by another unit or building
 */
using RallySquareFree = std::function<bool(int32_t x, int32_t y)>;

/* Forgets all rally points and the squares claimed. */
void RallyPoints_Clear();

/* Sets the rally point of the factory; false, and nothing changes, if the team or the square is out of range. */
bool RallyPoints_Set(int32_t team, uint16_t factory_id, Point square);

/* Removes the rally point of the factory, true if it had one. */
bool RallyPoints_Remove(uint16_t factory_id);

/* the rally point of the factory, if it has one */
[[nodiscard]] std::optional<Point> RallyPoints_Get(uint16_t factory_id);

/* the team the rally point of the factory was set for */
[[nodiscard]] std::optional<int32_t> RallyPoints_GetTeam(uint16_t factory_id);

/* the number of rally points of all teams */
[[nodiscard]] int32_t RallyPoints_Count();

/* the ids of the factories that have a rally point, in the order of their ids */
[[nodiscard]] std::vector<uint16_t> RallyPoints_GetFactories();

/* Removes the rally points of the factories for which \p is_valid (factory id, team) says no, the destroyed ones and
 * those that changed team; returns the number removed.
 */
int32_t RallyPoints_Prune(const std::function<bool(uint16_t factory_id, int32_t team)>& is_valid);

/* The squares the units of the factory chose in \p turn; a claim of another turn is forgotten. */
void RallyPoints_Claim(uint16_t factory_id, int32_t turn, Point square);
[[nodiscard]] std::vector<Point> RallyPoints_GetClaims(uint16_t factory_id, int32_t turn);

/* Where a unit of the factory stands once it is at the rally point: the rally square itself if it is free, else the
 * nearest free square in rings around it up to \p max_ring squares away (a ring is the squares of the same largest
 * distance in x or y), not one of \p taken; the ties of a ring go to the square nearest to the factory (the factory
 * center is given in doubled square coordinates, x2 = 2 * grid_x + size), then to the upper and left one. No square if
 * the rings have none free.
 */
[[nodiscard]] std::optional<Point> RallyPoints_FindTarget(Point rally, int32_t factory_x2, int32_t factory_y2,
                                                          const RallySquareFree& is_free,
                                                          const std::vector<Point>& taken,
                                                          int32_t max_ring = RALLY_MAX_RING);

/* Where a new unit leaves the factory (its upper left square \p grid_x, \p grid_y, \p size squares wide): the free
 * square among those next to the factory, corners included, that is nearest to \p rally, the ties to the upper and left
 * one. No square if none is free.
 */
[[nodiscard]] std::optional<Point> RallyPoints_FindExit(int32_t grid_x, int32_t grid_y, int32_t size, Point rally,
                                                        const RallySquareFree& is_free);

/* the rally points for the save file, a JSON array of {factory, team, x, y}, and the load of it; a text that does not
 * fit leaves no rally points
 */
[[nodiscard]] std::string RallyPoints_SaveState();
void RallyPoints_LoadState(const std::string& text);

#endif /* RALLYPOINTS_HPP */
