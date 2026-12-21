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

#include "aichokepoint.hpp"

#include <algorithm>
#include <cstdlib>
#include <queue>

int32_t AiChokepoint_ScoreCell(int32_t x, int32_t y, int32_t target_x, int32_t target_y, int32_t map_w, int32_t map_h,
                               const std::function<bool(int32_t, int32_t)>& is_passable) {
    if (x < 0 || y < 0 || x >= map_w || y >= map_h || !is_passable(x, y)) {
        return 0;
    }

    const int32_t vx = target_x - x;
    const int32_t vy = target_y - y;
    if (vx == 0 && vy == 0) {
        return 0;
    }

    const int32_t abs_vx = std::abs(vx);
    const int32_t abs_vy = std::abs(vy);
    const int32_t dx = (abs_vx * 2 >= abs_vy) ? ((vx > 0) ? 1 : -1) : 0;
    const int32_t dy = (abs_vy * 2 >= abs_vx) ? ((vy > 0) ? 1 : -1) : 0;

    if (dx == 0 && dy == 0) {
        return 0;
    }

    const int32_t px = -dy;
    const int32_t py = dx;

    int32_t left_block = 0;
    int32_t right_block = 0;

    for (int32_t step = 1; step <= 3; ++step) {
        const int32_t lx = x + px * step;
        const int32_t ly = y + py * step;
        if (lx < 0 || ly < 0 || lx >= map_w || ly >= map_h || !is_passable(lx, ly)) {
            left_block = step;
            break;
        }
    }

    for (int32_t step = 1; step <= 3; ++step) {
        const int32_t rx = x - px * step;
        const int32_t ry = y - py * step;
        if (rx < 0 || ry < 0 || rx >= map_w || ry >= map_h || !is_passable(rx, ry)) {
            right_block = step;
            break;
        }
    }

    if (left_block > 0 && right_block > 0) {
        const int32_t span = left_block + right_block - 1;
        return std::clamp(4 - (span / 2), 1, 3);
    }

    return 0;
}

bool AiChokepoint_IsForwardFacing(int32_t site_x, int32_t site_y, int32_t anchor_x, int32_t anchor_y,
                                  int32_t target_x, int32_t target_y) {
    return (site_x - anchor_x) * (target_x - anchor_x) + (site_y - anchor_y) * (target_y - anchor_y) > 0;
}

int32_t AiChokepoint_RichSiteBonus(int32_t raw, int32_t fuel, int32_t gold, bool is_land) {
    if (!is_land) {
        return 0;
    }

    const int32_t total = raw + fuel + gold;
    if (raw >= 12 || total >= 24) {
        return 24 + (raw >= 12 ? raw : 0) + (total >= 24 ? (total - 20) : 0);
    }

    return 0;
}

bool AiChokepoint_IsRichClaimSite(int32_t raw, int32_t fuel, int32_t gold, bool is_land) {
    return is_land && (raw >= 12 || (raw + fuel + gold) >= 24);
}

std::vector<uint8_t> AiChokepoint_BuildLandReachableMask(
    int32_t map_w, int32_t map_h, const std::vector<std::pair<int32_t, int32_t>>& seeds, int32_t max_steps,
    const std::function<bool(int32_t, int32_t)>& is_walkable) {
    if (map_w <= 0 || map_h <= 0) {
        return {};
    }

    std::vector<uint8_t> mask(static_cast<size_t>(map_w) * static_cast<size_t>(map_h), 0);
    struct Node {
        int32_t x;
        int32_t y;
        int32_t steps;
    };
    std::queue<Node> q;

    for (const auto& seed : seeds) {
        const int32_t sx = seed.first;
        const int32_t sy = seed.second;
        if (sx < 0 || sy < 0 || sx >= map_w || sy >= map_h) {
            continue;
        }
        const size_t idx = static_cast<size_t>(sy) * static_cast<size_t>(map_w) + static_cast<size_t>(sx);
        if (!mask[idx]) {
            mask[idx] = 1;
            q.push({sx, sy, 0});
        }
    }

    while (!q.empty()) {
        const Node cur = q.front();
        q.pop();
        if (cur.steps >= max_steps) {
            continue;
        }
        for (int32_t dx = -1; dx <= 1; ++dx) {
            for (int32_t dy = -1; dy <= 1; ++dy) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                const int32_t nx = cur.x + dx;
                const int32_t ny = cur.y + dy;
                if (nx < 0 || ny < 0 || nx >= map_w || ny >= map_h) {
                    continue;
                }
                const size_t nidx = static_cast<size_t>(ny) * static_cast<size_t>(map_w) + static_cast<size_t>(nx);
                if (mask[nidx] || !is_walkable(nx, ny)) {
                    continue;
                }
                mask[nidx] = 1;
                q.push({nx, ny, cur.steps + 1});
            }
        }
    }

    return mask;
}
