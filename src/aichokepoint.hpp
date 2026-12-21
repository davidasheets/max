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

#ifndef AICHOKEPOINT_HPP
#define AICHOKEPOINT_HPP

#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

/* Scores how strongly (x, y) forms a two-sided land chokepoint perpendicular to the direction toward
 * (target_x, target_y). Returns 0 for open ground, single-sided coasts, impassable/out-of-bounds cells,
 * or (x, y) == (target_x, target_y). Narrower pinches score higher (1..3). */
int32_t AiChokepoint_ScoreCell(int32_t x, int32_t y, int32_t target_x, int32_t target_y, int32_t map_w, int32_t map_h,
                               const std::function<bool(int32_t, int32_t)>& is_passable);

/* True when (site_x, site_y) lies on the side of (anchor_x, anchor_y) facing (target_x, target_y). */
bool AiChokepoint_IsForwardFacing(int32_t site_x, int32_t site_y, int32_t anchor_x, int32_t anchor_y,
                                  int32_t target_x, int32_t target_y);

/* Extra site value bonus for rich land mining deposits when holding rich ground. */
int32_t AiChokepoint_RichSiteBonus(int32_t raw, int32_t fuel, int32_t gold, bool is_land);

/* True when a surveyed deposit is rich enough to claim proactively on land. */
bool AiChokepoint_IsRichClaimSite(int32_t raw, int32_t fuel, int32_t gold, bool is_land);

/* 8-directional BFS from \p seeds up to \p max_steps through cells where \p is_walkable is true.
 * Seeds are always marked reachable and expand into walkable neighbours even if occupied by a building. */
std::vector<uint8_t> AiChokepoint_BuildLandReachableMask(
    int32_t map_w, int32_t map_h, const std::vector<std::pair<int32_t, int32_t>>& seeds, int32_t max_steps,
    const std::function<bool(int32_t, int32_t)>& is_walkable);

#endif /* AICHOKEPOINT_HPP */
