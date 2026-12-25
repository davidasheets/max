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

#include "towerchain.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <deque>
#include <functional>
#include <queue>
#include <utility>

namespace {

constexpr std::array<std::pair<int32_t, int32_t>, 4> TowerChain_Sides{{{0, -1}, {-1, 0}, {1, 0}, {0, 1}}};

/* the best sites that are tried for a line of connectors before the search gives up */
constexpr int32_t TowerChain_RouteAttempts{12};

struct Candidate {
    int32_t distance;
    Point block;
    Point turret;
};

}  // namespace

TowerChainPrice TowerChain_GetPrice(int32_t turns, int32_t rate, int32_t load) {
    TowerChainPrice result{turns, 2 * turns};

    if (rate >= 2) {
        const int32_t x2_turns = std::clamp((load - result.raw) / 4, 0, turns / 2);

        result.turns -= x2_turns;
        result.raw += 4 * x2_turns;

        if (rate >= 4) {
            const int32_t x4_turns = std::clamp((load - result.raw) / 8, 0, x2_turns / 2);

            result.turns -= x4_turns;
            result.raw += 8 * x4_turns;
        }
    }

    return result;
}

std::vector<int32_t> TowerChain_GetDistances(const TowerChainGrid& grid, const std::vector<Point>& targets) {
    std::vector<int32_t> distances(grid.cells.size(), TOWERCHAIN_FAR);
    using Entry = std::pair<int32_t, size_t>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;

    for (const Point& target : targets) {
        if (grid.IsInside(target.x, target.y)) {
            const size_t index = grid.GetIndex(target.x, target.y);

            distances[index] = 0;
            open.emplace(0, index);
        }
    }

    while (!open.empty()) {
        const auto [distance, index] = open.top();

        open.pop();

        if (distance != distances[index]) {
            continue;
        }

        const int32_t x = static_cast<int32_t>(index % grid.width);
        const int32_t y = static_cast<int32_t>(index / grid.width);

        for (int32_t dy = -1; dy <= 1; ++dy) {
            for (int32_t dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dy == 0) || !grid.Has(x + dx, y + dy, TOWERCHAIN_PASSABLE)) {
                    continue;
                }

                const int32_t step = (dx != 0 && dy != 0) ? TOWERCHAIN_STEP + 1 : TOWERCHAIN_STEP;
                const int32_t next_distance =
                    distance + (grid.Has(x + dx, y + dy, TOWERCHAIN_DANGER) ? 4 * step : step);
                const size_t next = grid.GetIndex(x + dx, y + dy);

                if (next_distance < distances[next]) {
                    distances[next] = next_distance;
                    open.emplace(next_distance, next);
                }
            }
        }
    }

    return distances;
}

bool TowerChain_IsInView(const TowerChainGrid& grid, Point site, const TowerChainRules& rules) {
    int32_t squares{0};
    int32_t seen{0};

    for (int32_t dy = -rules.sight_radius; dy <= rules.sight_radius; ++dy) {
        for (int32_t dx = -rules.sight_radius; dx <= rules.sight_radius; ++dx) {
            if (dx * dx + dy * dy <= rules.sight_radius * rules.sight_radius &&
                grid.IsInside(site.x + dx, site.y + dy)) {
                ++squares;
                seen += grid.Has(site.x + dx, site.y + dy, TOWERCHAIN_SEEN) ? 1 : 0;
            }
        }
    }

    return seen * 100 >= squares * rules.sight_percent;
}

bool TowerChain_FindRoute(const TowerChainGrid& grid, Point block, Point turret, std::vector<Point>& route) {
    const auto is_in_block = [&block](int32_t x, int32_t y) {
        return x >= block.x && x <= block.x + 1 && y >= block.y && y <= block.y + 1;
    };
    /* the search starts at the turret, so the squares come out from the connected end on */
    std::vector<int32_t> costs(grid.cells.size(), TOWERCHAIN_FAR);
    std::vector<size_t> next_squares(grid.cells.size(), 0);
    std::deque<size_t> open;

    route.clear();

    if (!grid.IsInside(turret.x, turret.y)) {
        return false;
    }

    const size_t start = grid.GetIndex(turret.x, turret.y);

    costs[start] = 0;
    open.push_back(start);

    while (!open.empty()) {
        const size_t index = open.front();
        const int32_t x = static_cast<int32_t>(index % grid.width);
        const int32_t y = static_cast<int32_t>(index / grid.width);

        open.pop_front();

        if (grid.Has(x, y, TOWERCHAIN_CONNECTED)) {
            for (size_t square = index; square != start; square = next_squares[square]) {
                if (!(grid.cells[square] & (TOWERCHAIN_CONNECTED | TOWERCHAIN_LINK))) {
                    route.emplace_back(static_cast<int32_t>(square % grid.width),
                                       static_cast<int32_t>(square / grid.width));
                }
            }

            return true;
        }

        for (const auto& [dx, dy] : TowerChain_Sides) {
            const int32_t next_x = x + dx;
            const int32_t next_y = y + dy;

            if (!grid.IsInside(next_x, next_y)) {
                continue;
            }

            const bool is_free = grid.Has(next_x, next_y, TOWERCHAIN_CONNECTED | TOWERCHAIN_LINK);

            if (!is_free && (is_in_block(next_x, next_y) || !grid.IsBuildSite(next_x, next_y))) {
                continue;
            }

            const size_t next = grid.GetIndex(next_x, next_y);
            const int32_t cost = costs[index] + (is_free ? 0 : 1);

            if (cost < costs[next]) {
                costs[next] = cost;
                next_squares[next] = index;

                if (is_free) {
                    open.push_front(next);

                } else {
                    open.push_back(next);
                }
            }
        }
    }

    return false;
}

TowerChainSearch TowerChain_FindSite(const TowerChainGrid& grid, const std::vector<TowerChainCover>& covers,
                                     const std::vector<int32_t>& distances, const TowerChainRules& rules,
                                     TowerChainSite& site, Point& look_at) {
    std::vector<Candidate> candidates;
    std::vector<uint8_t> covered(grid.cells.size(), 0);
    int32_t nearest{TOWERCHAIN_FAR};

    for (const TowerChainCover& cover : covers) {
        /* one square inside the edge, so that the older turret still reaches what stands next to the new one */
        const int32_t reach = std::max(1, cover.range - 1);

        if (!grid.IsInside(cover.position.x, cover.position.y)) {
            continue;
        }

        nearest = std::min(nearest, distances[grid.GetIndex(cover.position.x, cover.position.y)]);

        for (int32_t dy = -reach; dy <= reach; ++dy) {
            for (int32_t dx = -reach; dx <= reach; ++dx) {
                if (dx * dx + dy * dy <= reach * reach && grid.IsInside(cover.position.x + dx, cover.position.y + dy)) {
                    covered[grid.GetIndex(cover.position.x + dx, cover.position.y + dy)] = 1;
                }
            }
        }
    }

    if (nearest == TOWERCHAIN_FAR) {
        return TOWERCHAIN_SEARCH_NO_SITE;
    }

    const auto is_free = [&grid](int32_t x, int32_t y) {
        return (grid.cells[grid.GetIndex(x, y)] & (TOWERCHAIN_BUILDABLE | TOWERCHAIN_DANGER)) == TOWERCHAIN_BUILDABLE;
    };

    /* the squares at the edge of the map stay free, as for all buildings */
    for (int32_t y = 1; y < grid.height - 2; ++y) {
        for (int32_t x = 1; x < grid.width - 2; ++x) {
            if (!is_free(x, y) || !is_free(x + 1, y) || !is_free(x, y + 1) || !is_free(x + 1, y + 1)) {
                continue;
            }

            Candidate best{TOWERCHAIN_FAR, Point(x, y), Point(x, y)};

            for (int32_t i = 0; i < 4; ++i) {
                const Point turret(x + i % 2, y + i / 2);
                const size_t index = grid.GetIndex(turret.x, turret.y);

                if (covered[index] && distances[index] < best.distance) {
                    best.distance = distances[index];
                    best.turret = turret;
                }
            }

            if (best.distance != TOWERCHAIN_FAR && best.distance <= nearest - rules.least_gain) {
                candidates.push_back(best);
            }
        }
    }

    if (candidates.empty()) {
        return TOWERCHAIN_SEARCH_NO_SITE;
    }

    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.distance < b.distance; });

    look_at = candidates.front().turret;

    int32_t attempts{0};
    int32_t found_distance{TOWERCHAIN_FAR};
    std::vector<Point> route;

    for (const Candidate& candidate : candidates) {
        /* of the sites that are equally close to the enemy the one with the shortest line is taken */
        if (candidate.distance > found_distance) {
            break;
        }

        if (!grid.IsBuildSite(candidate.turret.x, candidate.turret.y) ||
            !TowerChain_IsInView(grid, candidate.turret, rules)) {
            continue;
        }

        if (TowerChain_FindRoute(grid, candidate.block, candidate.turret, route)) {
            if (found_distance == TOWERCHAIN_FAR || route.size() < site.route.size()) {
                found_distance = candidate.distance;
                site.block = candidate.block;
                site.turret = candidate.turret;
                site.route = route;
            }

        } else if (found_distance == TOWERCHAIN_FAR && ++attempts >= TowerChain_RouteAttempts) {
            break;
        }
    }

    if (found_distance != TOWERCHAIN_FAR) {
        return TOWERCHAIN_SEARCH_FOUND;
    }

    return attempts > 0 ? TOWERCHAIN_SEARCH_NO_ROUTE : TOWERCHAIN_SEARCH_NO_VIEW;
}
