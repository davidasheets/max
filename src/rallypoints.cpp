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

#include "rallypoints.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <map>
#include <nlohmann/json.hpp>

namespace {

struct RallyEntry {
    int32_t team;
    Point square;
};

struct RallyClaims {
    int32_t turn;
    std::vector<Point> squares;
};

/* by factory id, so that the order of the ids is the order of the saved list */
std::map<uint16_t, RallyEntry> RallyPoints_Entries;
std::map<uint16_t, RallyClaims> RallyPoints_ClaimedSquares;

bool RallyPoints_IsSquareValid(Point square) {
    return square.x >= 0 && square.y >= 0 && square.x < 1000 && square.y < 1000;
}

int64_t RallyPoints_GetDistance(Point square, int32_t factory_x2, int32_t factory_y2) {
    const int64_t dx = 2 * static_cast<int64_t>(square.x) + 1 - factory_x2;
    const int64_t dy = 2 * static_cast<int64_t>(square.y) + 1 - factory_y2;

    return dx * dx + dy * dy;
}

}  // namespace

void RallyPoints_Clear() {
    RallyPoints_Entries.clear();
    RallyPoints_ClaimedSquares.clear();
}

bool RallyPoints_Set(int32_t team, uint16_t factory_id, Point square) {
    if (team < 0 || team >= RALLY_TEAM_COUNT || !RallyPoints_IsSquareValid(square)) {
        return false;
    }

    RallyPoints_Entries[factory_id] = {team, square};

    return true;
}

bool RallyPoints_Remove(uint16_t factory_id) {
    RallyPoints_ClaimedSquares.erase(factory_id);

    return RallyPoints_Entries.erase(factory_id) > 0;
}

std::optional<Point> RallyPoints_Get(uint16_t factory_id) {
    const auto it = RallyPoints_Entries.find(factory_id);

    if (it == RallyPoints_Entries.end()) {
        return std::nullopt;
    }

    return it->second.square;
}

std::optional<int32_t> RallyPoints_GetTeam(uint16_t factory_id) {
    const auto it = RallyPoints_Entries.find(factory_id);

    if (it == RallyPoints_Entries.end()) {
        return std::nullopt;
    }

    return it->second.team;
}

int32_t RallyPoints_Count() { return static_cast<int32_t>(RallyPoints_Entries.size()); }

std::vector<uint16_t> RallyPoints_GetFactories() {
    std::vector<uint16_t> result;

    result.reserve(RallyPoints_Entries.size());

    for (const auto& entry : RallyPoints_Entries) {
        result.push_back(entry.first);
    }

    return result;
}

int32_t RallyPoints_Prune(const std::function<bool(uint16_t factory_id, int32_t team)>& is_valid) {
    int32_t removed = 0;

    for (auto it = RallyPoints_Entries.begin(); it != RallyPoints_Entries.end();) {
        if (is_valid(it->first, it->second.team)) {
            ++it;

        } else {
            RallyPoints_ClaimedSquares.erase(it->first);
            it = RallyPoints_Entries.erase(it);
            ++removed;
        }
    }

    return removed;
}

void RallyPoints_Claim(uint16_t factory_id, int32_t turn, Point square) {
    auto& claims = RallyPoints_ClaimedSquares[factory_id];

    if (claims.turn != turn) {
        claims.turn = turn;
        claims.squares.clear();
    }

    claims.squares.push_back(square);
}

std::vector<Point> RallyPoints_GetClaims(uint16_t factory_id, int32_t turn) {
    const auto it = RallyPoints_ClaimedSquares.find(factory_id);

    if (it == RallyPoints_ClaimedSquares.end() || it->second.turn != turn) {
        return {};
    }

    return it->second.squares;
}

std::optional<Point> RallyPoints_FindTarget(Point rally, int32_t factory_x2, int32_t factory_y2,
                                            const RallySquareFree& is_free, const std::vector<Point>& taken,
                                            int32_t max_ring) {
    for (int32_t ring = 0; ring <= max_ring; ++ring) {
        std::optional<Point> best;
        int64_t best_distance = 0;

        for (int32_t y = rally.y - ring; y <= rally.y + ring; ++y) {
            for (int32_t x = rally.x - ring; x <= rally.x + ring; ++x) {
                /* only the squares of this ring, the inside was looked at before */
                if (std::max(std::abs(x - rally.x), std::abs(y - rally.y)) != ring || x < 0 || y < 0) {
                    continue;
                }

                const Point square(x, y);

                if (std::find(taken.begin(), taken.end(), square) != taken.end() || !is_free(x, y)) {
                    continue;
                }

                const int64_t distance = RallyPoints_GetDistance(square, factory_x2, factory_y2);

                /* the rows and columns are visited from the upper left, so an equal distance keeps the first */
                if (!best || distance < best_distance) {
                    best = square;
                    best_distance = distance;
                }
            }
        }

        if (best) {
            return best;
        }
    }

    return std::nullopt;
}

std::optional<Point> RallyPoints_FindExit(int32_t grid_x, int32_t grid_y, int32_t size, Point rally,
                                          const RallySquareFree& is_free) {
    std::optional<Point> best;
    int64_t best_distance = 0;

    for (int32_t y = grid_y - 1; y <= grid_y + size; ++y) {
        for (int32_t x = grid_x - 1; x <= grid_x + size; ++x) {
            const bool inside = x >= grid_x && x < grid_x + size && y >= grid_y && y < grid_y + size;

            if (inside || x < 0 || y < 0 || !is_free(x, y)) {
                continue;
            }

            const int64_t dx = x - rally.x;
            const int64_t dy = y - rally.y;
            const int64_t distance = dx * dx + dy * dy;

            if (!best || distance < best_distance) {
                best = Point(x, y);
                best_distance = distance;
            }
        }
    }

    return best;
}

std::string RallyPoints_SaveState() {
    nlohmann::json data = nlohmann::json::array();

    for (const auto& entry : RallyPoints_Entries) {
        nlohmann::json item = nlohmann::json::object();

        item["factory"] = entry.first;
        item["team"] = entry.second.team;
        item["x"] = entry.second.square.x;
        item["y"] = entry.second.square.y;

        data.push_back(item);
    }

    return data.dump();
}

void RallyPoints_LoadState(const std::string& text) {
    RallyPoints_Clear();

    try {
        const auto data = nlohmann::json::parse(text);

        if (!data.is_array()) {
            return;
        }

        for (const auto& item : data) {
            if (!item.is_object() || !item.value("factory", nlohmann::json()).is_number_integer() ||
                !item.value("team", nlohmann::json()).is_number_integer() ||
                !item.value("x", nlohmann::json()).is_number_integer() ||
                !item.value("y", nlohmann::json()).is_number_integer()) {
                continue;
            }

            const int32_t factory = item["factory"].get<int32_t>();

            const int32_t x = item["x"].get<int32_t>();
            const int32_t y = item["y"].get<int32_t>();

            if (factory < 0 || factory > UINT16_MAX || x < 0 || x >= 1000 || y < 0 || y >= 1000) {
                continue;
            }

            (void)RallyPoints_Set(item["team"].get<int32_t>(), static_cast<uint16_t>(factory), Point(x, y));
        }

    } catch (const std::exception& e) {
        SDL_Log("The rally points of the save file are damaged (%s).", e.what());

        RallyPoints_Clear();
    }
}
