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

#ifndef TOWERCHAIN_HPP
#define TOWERCHAIN_HPP

#include <cstdint>
#include <vector>

#include "point.hpp"

/* The tower chain of the Creeper (docs/plans/ai-range.md): where the next tower stands, whether its surroundings are in
 * view, and which connectors link it to the base. This file knows nothing of the game state: the caller fills a grid
 * with what the team knows (see tasktowerchain.hpp).
 */

enum TowerChainCell : uint8_t {
    /* land units can cross the square */
    TOWERCHAIN_PASSABLE = 0x01,
    /* a tower or a connector can be built on the square */
    TOWERCHAIN_BUILDABLE = 0x02,
    /* in view now or in the last few turns */
    TOWERCHAIN_SEEN = 0x04,
    /* within the reach of a known enemy */
    TOWERCHAIN_DANGER = 0x08,
    /* part of a base with a store */
    TOWERCHAIN_CONNECTED = 0x10,
    /* an own connector or tower without a connection, standing or planned: a route may use it for nothing */
    TOWERCHAIN_LINK = 0x20,
};

/* distances count 2 for a step to a side and 3 for a diagonal one */
constexpr int32_t TOWERCHAIN_STEP{2};
constexpr int32_t TOWERCHAIN_FAR{INT32_MAX};

struct TowerChainGrid {
    int32_t width;
    int32_t height;
    std::vector<uint8_t> cells;

    TowerChainGrid(int32_t width, int32_t height)
        : width(width), height(height), cells(static_cast<size_t>(width) * height, 0) {}

    [[nodiscard]] bool IsInside(int32_t x, int32_t y) const { return x >= 0 && y >= 0 && x < width && y < height; }
    [[nodiscard]] size_t GetIndex(int32_t x, int32_t y) const { return static_cast<size_t>(y) * width + x; }
    /* \p flag is set for the square, never outside the map */
    [[nodiscard]] bool Has(int32_t x, int32_t y, uint8_t flag) const {
        return IsInside(x, y) && (cells[GetIndex(x, y)] & flag) != 0;
    }
    void Set(int32_t x, int32_t y, uint8_t flag) {
        if (IsInside(x, y)) {
            cells[GetIndex(x, y)] |= flag;
        }
    }
    void Clear(int32_t x, int32_t y, uint8_t flag) {
        if (IsInside(x, y)) {
            cells[GetIndex(x, y)] &= static_cast<uint8_t>(~flag);
        }
    }
    /* safe, seen ground to build on */
    [[nodiscard]] bool IsBuildSite(int32_t x, int32_t y) const {
        return IsInside(x, y) &&
               (cells[GetIndex(x, y)] & (TOWERCHAIN_BUILDABLE | TOWERCHAIN_SEEN | TOWERCHAIN_DANGER)) ==
                   (TOWERCHAIN_BUILDABLE | TOWERCHAIN_SEEN);
    }
};

/* a missile turret whose cover the chain can grow from */
struct TowerChainCover {
    Point position;
    int32_t range;
};

struct TowerChainRules {
    /* the ground this far around a site has to be seen, to sight_percent of its squares */
    int32_t sight_radius;
    int32_t sight_percent;
    /* a new site is at least this much closer to the enemy than every turret there is */
    int32_t least_gain;
};

struct TowerChainSite {
    /* the upper left square of the 2 x 2 block, and the square of the missile turret in it */
    Point block;
    Point turret;
    /* the connectors to build, from the connected end on */
    std::vector<Point> route;
};

enum TowerChainSearch : int32_t {
    TOWERCHAIN_SEARCH_FOUND,
    /* no free ground at the edge of the cover that is safe, reachable and closer to the enemy */
    TOWERCHAIN_SEARCH_NO_SITE,
    /* there is such ground, but too little of what surrounds it is in view (look_at of the search) */
    TOWERCHAIN_SEARCH_NO_VIEW,
    /* there is such ground in view, but no connectors can reach it */
    TOWERCHAIN_SEARCH_NO_ROUTE,
};

/* what a tower costs an engineer, in turns and material */
struct TowerChainPrice {
    int32_t turns;
    int32_t raw;
};

/* The price of a tower of \p turns (at x1) for an engineer that builds at \p rate (1, 2 or 4) as far as its \p load
 * pays for it, by the rules of the build menu: two turns become one at x2 for 4 more material, and two of those one at
 * x4 for 8 more.
 */
[[nodiscard]] TowerChainPrice TowerChain_GetPrice(int32_t turns, int32_t rate, int32_t load);

/* The way over land from every square to the nearest of \p targets, TOWERCHAIN_FAR where there is none. Ground within
 * enemy reach counts four times, so that the chain prefers a way around.
 */
[[nodiscard]] std::vector<int32_t> TowerChain_GetDistances(const TowerChainGrid& grid,
                                                           const std::vector<Point>& targets);

/* at least rules.sight_percent of the squares within rules.sight_radius of \p site are seen; the part of the circle
 * outside the map does not count
 */
[[nodiscard]] bool TowerChain_IsInView(const TowerChainGrid& grid, Point site, const TowerChainRules& rules);

/* The shortest line of connectors from a connected square to a square next to \p turret, that keeps off the other
 * squares of the 2 x 2 block at \p block and uses unconnected links on its way. \p route gets the squares that still need a
 * connector, from the connected end on (none when links do already). False when there is no way.
 */
[[nodiscard]] bool TowerChain_FindRoute(const TowerChainGrid& grid, Point block, Point turret,
                                        std::vector<Point>& route);

/* The next turret of the chain: the block whose turret is closest to the enemy (\p distances) just inside the cover of
 * one of \p covers. \p look_at gets the best site that only lacks the view.
 */
[[nodiscard]] TowerChainSearch TowerChain_FindSite(const TowerChainGrid& grid,
                                                   const std::vector<TowerChainCover>& covers,
                                                   const std::vector<int32_t>& distances, const TowerChainRules& rules,
                                                   TowerChainSite& site, Point& look_at);

#endif /* TOWERCHAIN_HPP */
