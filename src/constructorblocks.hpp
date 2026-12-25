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

#ifndef CONSTRUCTORBLOCKS_HPP
#define CONSTRUCTORBLOCKS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "enums.hpp"
#include "point.hpp"
#include "resourcetable.hpp"

class UnitInfo;

/* Blocks of roads, water platforms and bridges built by constructors (items 152, 153 and 187, rules
 * "constructor_roads", "constructor_platforms" and "constructor_bridges"). A constructor builds them like a 2x2
 * building: the build menu lists "Road (2x2)", "Bridge (2x2)" and "Water Platform (2x2)", the player picks a 2x2 site
 * (or a line or square of sites, see constructorseries.hpp), the construction tape covers the site, and when the build
 * is done the site holds four ordinary ROAD (BRIDGE, WTRPLTFM) units, one per square, that everything else treats like
 * the roads, bridges and platforms of an engineer.
 *
 * The cost is four times the cost of the engineer's road or platform: the block takes 4 times the build turns of the
 * unit (the constructor and the engineer use material at the same rate per turn), so the build rates x1, x2 and x4 work
 * as for any building. Only constructors of human players build blocks.
 */

constexpr int32_t CONSTRUCTORBLOCKS_SQUARES{4};

/* the unit type is one of the ground/water cover types constructors build in 2x2 blocks */
[[nodiscard]] bool ConstructorBlocks_IsBlockUnitType(ResourceID unit_type);

/* the unit type is built as a block by constructors (it is a road or platform and its rule is on) */
[[nodiscard]] bool ConstructorBlocks_IsBlockType(ResourceID unit_type);

/* the \p builder builds \p unit_type as a block of four */
[[nodiscard]] bool ConstructorBlocks_IsBlock(const UnitInfo* builder, ResourceID unit_type);

/* 4 for a block built by a constructor of the (human) team, else 1: the turns of the unit are multiplied by it */
[[nodiscard]] int32_t ConstructorBlocks_GetTurnsFactor(ResourceID builder_type, ResourceID unit_type, uint16_t team);

/* the site of the builder's building is a 2x2 area: a building, or a block of squares */
[[nodiscard]] bool ConstructorBlocks_IsLargeSite(const UnitInfo* builder, ResourceID unit_type);

/* The constructor has finished a block and waits in the middle of it to be told where to leave (items 183, 190, 197):
 * its parent is the unit on the upper left square of the block.
 */
[[nodiscard]] bool ConstructorBlocks_IsWaitingInBlock(const UnitInfo* builder);

/* Returns the constructor of \p team (or any team when \p team >= PLAYER_TEAM_MAX) waiting inside a finished 2x2 block
 * that covers (\p grid_x, \p grid_y), or nullptr if none (item 197).
 */
[[nodiscard]] UnitInfo* ConstructorBlocks_GetWaitingBuilder(int32_t grid_x, int32_t grid_y,
                                                            uint16_t team = PLAYER_TEAM_MAX);

/* The squares of the blocks that a constructor waits in, as far as \p unit knows them: closed to all but the waiting
 * constructor itself (item 314: the route planner has to close the same squares as Access_IsAccessible).
 */
[[nodiscard]] std::vector<Point> ConstructorBlocks_GetClosedSquares(const UnitInfo* unit);

/* Item 195: the units whose parent is a road, bridge or water platform, the only ones that can wait in a block, are
 * kept in a short list, so the look-ups of ConstructorBlocks_GetWaitingBuilder (on every square of a path search or
 * zone check) end at once while no constructor waits. Called by UnitInfo whenever a unit's parent or type is set
 * (NoteUnit) and when a unit is deleted (ForgetUnit).
 */
void ConstructorBlocks_NoteUnit(UnitInfo* unit);
void ConstructorBlocks_ForgetUnit(UnitInfo* unit);

/* The waiting constructor can leave its block onto the square: one of the four squares of the block or a square next
 * to it, that the constructor can stand on (its own square counts as free).
 */
[[nodiscard]] bool ConstructorBlocks_CanLeaveTo(UnitInfo* builder, int32_t grid_x, int32_t grid_y);

/* item 186 (+ 187 "Road/Bridge (2x2)" label): auto-terrain Road/Bridge build mode for human Engineers and
 * Constructors (when constructor roads and bridges rules are both on). Automatically builds ROAD on land squares and
 * BRIDGE on water squares so a single continuous path/line/square build or 2x2 shoreline block crosses mixed terrain.
 */
[[nodiscard]] bool AutoRoadBridge_IsAvailable(const UnitInfo* builder);
void AutoRoadBridge_SetActive(const UnitInfo* builder, bool active);

/* Item 244: lines, squares and series of roads, bridges, water platforms and connectors skip the squares that need no
 * building (players' builders only).
 */

/* the unit type is one of the items built along lines and squares: road, bridge, water platform, connector */
[[nodiscard]] bool TerrainSkip_IsLineType(ResourceID unit_type);

/* The square needs no \p unit_type (\p auto_rb: the Road/Bridge of item 186): the team has the same item on it (for
 * roads and bridges either of the two), or a water platform or a bridge would go on land. Always false for other
 * unit types.
 */
[[nodiscard]] bool TerrainSkip_IsSkippable(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                           int32_t grid_y);

/* The 2x2 site of a constructor block at (\p grid_x, \p grid_y) can be built: every square can take the item or needs
 * none, at least one can take it, and the upper left square, the one the block is known by, takes it or has the team's
 * own road, bridge or platform. \p auto_rb picks road or bridge per square.
 */
[[nodiscard]] bool ConstructorBlocks_IsSiteBuildable(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                                     int32_t grid_y, uint32_t flags);

/* Item 244: the 2x2 site needs nothing: every square has the item already (or is land under a platform or bridge).
 * A series passes over such a site.
 */
[[nodiscard]] bool ConstructorBlocks_IsSiteCovered(uint16_t team, ResourceID unit_type, bool auto_rb, int32_t grid_x,
                                                   int32_t grid_y, uint32_t flags);

/* the team's own road, bridge or water platform on the square, nullptr if none */
[[nodiscard]] UnitInfo* ConstructorBlocks_GetOwnBlockUnit(uint16_t team, int32_t grid_x, int32_t grid_y);
[[nodiscard]] bool AutoRoadBridge_IsActive(const UnitInfo* builder);
void AutoRoadBridge_Clear();
[[nodiscard]] ResourceID AutoRoadBridge_GetTypeForSquare(int32_t grid_x, int32_t grid_y);
[[nodiscard]] bool AutoRoadBridge_IsSquareAccessible(uint16_t team, int32_t grid_x, int32_t grid_y);
[[nodiscard]] bool AutoRoadBridge_IsSiteAccessible(uint16_t team, int32_t grid_x, int32_t grid_y);
[[nodiscard]] std::string AutoRoadBridge_SaveState();
bool AutoRoadBridge_LoadState(const std::string& text);

#endif /* CONSTRUCTORBLOCKS_HPP */
