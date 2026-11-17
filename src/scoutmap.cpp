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

#include "scoutmap.hpp"

#include <algorithm>
#include <cmath>

ScoutMap::ScoutMap(int32_t width_, int32_t height_)
    : width(std::max(width_, 0)),
      height(std::max(height_, 0)),
      last_seen(static_cast<size_t>(width) * static_cast<size_t>(height), 0) {}

void ScoutMap::Clear() { std::fill(last_seen.begin(), last_seen.end(), 0); }

uint16_t ScoutMap::GetLastSeen(int32_t x, int32_t y) const {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return 0;
    }

    return last_seen[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];
}

void ScoutMap::MarkSeen(int32_t x, int32_t y, int32_t turn) {
    if (x < 0 || y < 0 || x >= width || y >= height) {
        return;
    }

    last_seen[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] =
        static_cast<uint16_t>(std::clamp(turn, 1, 65535));
}

int64_t ScoutMap::GetWeight(uint16_t last_seen_turn, int32_t turn) {
    if (last_seen_turn == 0) {
        return std::max(turn, 0) + 10;
    }

    return std::max(turn - static_cast<int32_t>(last_seen_turn), 0);
}

namespace {

/* half the width of the row of a circle that is dy rows from its center: the squares with dx * dx + dy * dy <= r * r */
int32_t ScoutMap_GetHalfWidth(int32_t radius, int32_t dy) {
    const int32_t rest = radius * radius - dy * dy;

    if (rest < 0) {
        return -1;
    }

    int32_t half = static_cast<int32_t>(std::sqrt(static_cast<double>(rest)));

    while (half * half > rest) {
        --half;
    }

    while ((half + 1) * (half + 1) <= rest) {
        ++half;
    }

    return half;
}

}  // namespace

int64_t ScoutMap::GetGain(Point center, int32_t radius, int32_t turn, const ScoutArea& area) const {
    int64_t gain{0};

    for (int32_t y = std::max({0, area.y0, center.y - radius}); y <= std::min({height - 1, area.y1, center.y + radius});
         ++y) {
        for (int32_t x = std::max({0, area.x0, center.x - radius});
             x <= std::min({width - 1, area.x1, center.x + radius}); ++x) {
            const int32_t dx = x - center.x;
            const int32_t dy = y - center.y;

            if (dx * dx + dy * dy <= radius * radius) {
                gain += GetWeight(GetLastSeen(x, y), turn);
            }
        }
    }

    return gain;
}

std::vector<ScoutCandidate> ScoutMap::RankCandidates(Point from, int32_t radius, int32_t turn, int32_t step,
                                                     const std::vector<ScoutClaim>& claims,
                                                     const ScoutArea& area_) const {
    std::vector<ScoutCandidate> result;

    if (width <= 0 || height <= 0 || radius < 0) {
        return result;
    }

    const ScoutArea area{std::max(area_.x0, 0), std::max(area_.y0, 0), std::min(area_.x1, width - 1),
                         std::min(area_.y1, height - 1)};

    if (area.x0 > area.x1 || area.y0 > area.y1) {
        return result;
    }

    step = std::max(step, 1);

    /* prefix sums of the weights of each row, row[y][x] is the sum of the squares before x */
    const size_t stride = static_cast<size_t>(width) + 1;
    std::vector<int64_t> prefix(stride * static_cast<size_t>(height), 0);

    for (int32_t y = 0; y < height; ++y) {
        int64_t* const row = &prefix[static_cast<size_t>(y) * stride];

        for (int32_t x = 0; x < width; ++x) {
            const bool inside = x >= area.x0 && x <= area.x1 && y >= area.y0 && y <= area.y1;

            row[x + 1] = row[x] + (inside ? GetWeight(GetLastSeen(x, y), turn) : 0);
        }
    }

    /* the half widths of the rows of the circle */
    std::vector<int32_t> half_widths(static_cast<size_t>(radius) + 1);

    for (int32_t dy = 0; dy <= radius; ++dy) {
        half_widths[static_cast<size_t>(dy)] = ScoutMap_GetHalfWidth(radius, dy);
    }

    /* the grid of the area, an area smaller than the grid has its center */
    const auto grid = [step](int32_t first, int32_t last) {
        std::vector<int32_t> values;

        for (int32_t value = first + step / 2; value <= last; value += step) {
            values.push_back(value);
        }

        if (values.empty()) {
            values.push_back((first + last) / 2);
        }

        return values;
    };
    const std::vector<int32_t> grid_x = grid(area.x0, area.x1);
    const std::vector<int32_t> grid_y = grid(area.y0, area.y1);

    for (const int32_t y : grid_y) {
        for (const int32_t x : grid_x) {
            if (x == from.x && y == from.y) {
                continue;
            }

            int64_t gain{0};

            for (int32_t dy = -radius; dy <= radius; ++dy) {
                const int32_t row_y = y + dy;

                if (row_y < 0 || row_y >= height) {
                    continue;
                }

                const int32_t half = half_widths[static_cast<size_t>(dy < 0 ? -dy : dy)];
                const int32_t x0 = std::max(0, x - half);
                const int32_t x1 = std::min(width - 1, x + half);
                const int64_t* const row = &prefix[static_cast<size_t>(row_y) * stride];

                gain += row[x1 + 1] - row[x0];
            }

            if (gain <= 0) {
                continue;
            }

            const Point square(x, y);
            bool claimed = false;

            for (const auto& claim : claims) {
                if (ScoutMap_OverlapsMoreThanHalf(square, radius, claim.center, claim.radius)) {
                    claimed = true;

                    break;
                }
            }

            if (claimed) {
                continue;
            }

            const double dx = static_cast<double>(x - from.x);
            const double dy = static_cast<double>(y - from.y);
            const double distance = std::sqrt(dx * dx + dy * dy);

            result.push_back({square, gain, static_cast<double>(gain) / (1.0 + distance / 10.0)});
        }
    }

    std::sort(result.begin(), result.end(), [](const ScoutCandidate& a, const ScoutCandidate& b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }

        return a.square.y != b.square.y ? a.square.y < b.square.y : a.square.x < b.square.x;
    });

    return result;
}

bool ScoutMap_OverlapsMoreThanHalf(Point center1, int32_t radius1, Point center2, int32_t radius2) {
    constexpr double pi = 3.14159265358979323846;
    const double r1 = radius1;
    const double r2 = radius2;
    const double dx = static_cast<double>(center1.x - center2.x);
    const double dy = static_cast<double>(center1.y - center2.y);
    const double d = std::sqrt(dx * dx + dy * dy);
    const double smaller = std::min(r1, r2);

    if (smaller <= 0.0 || d >= r1 + r2) {
        return false;
    }

    double overlap;

    if (d <= std::abs(r1 - r2)) {
        /* one circle lies inside the other */
        overlap = pi * smaller * smaller;

    } else {
        const double a1 = std::clamp((d * d + r1 * r1 - r2 * r2) / (2.0 * d * r1), -1.0, 1.0);
        const double a2 = std::clamp((d * d + r2 * r2 - r1 * r1) / (2.0 * d * r2), -1.0, 1.0);

        overlap = r1 * r1 * std::acos(a1) + r2 * r2 * std::acos(a2) -
                  0.5 * std::sqrt((-d + r1 + r2) * (d + r1 - r2) * (d - r1 + r2) * (d + r1 + r2));
    }

    return overlap > 0.5 * pi * smaller * smaller;
}
