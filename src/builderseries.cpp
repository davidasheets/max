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

#include "builderseries.hpp"

#include <algorithm>
#include <cstdlib>

std::vector<SeriesSite> BuilderSeries_GetLine(int32_t builder_x, int32_t builder_y, int32_t mouse_x, int32_t mouse_y) {
    std::vector<SeriesSite> sites;
    const int32_t distance_x = mouse_x - builder_x;
    const int32_t distance_y = mouse_y - builder_y;
    const bool along_x = std::abs(distance_x) >= std::abs(distance_y);

    /* the position of the line across its direction, and of its first site along it */
    const int32_t builder_across = along_x ? builder_y : builder_x;
    const int32_t builder_along = along_x ? builder_x : builder_y;
    const int32_t mouse_across = along_x ? mouse_y : mouse_x;
    const int32_t mouse_along = along_x ? mouse_x : mouse_y;

    if (std::abs(mouse_across - builder_across) > 1) {
        return sites;
    }

    const int32_t across = (mouse_across < builder_across) ? builder_across - 1 : builder_across;
    /* The mouse square is the far edge of the last site, so the sites keep the parity of the mouse and the first one
     * covers the constructor's square from one side or the other (item 189): from 133 towards 131 the first site is
     * 133-134, towards 130 it is 132-133. With the mouse on the constructor's square the site starts there.
     */
    const auto first_with_parity_of = [builder_along](int32_t lower_edge) {
        return ((builder_along - lower_edge) % 2 == 0) ? builder_along : builder_along - 1;
    };
    int32_t count;
    int32_t step;
    int32_t first;

    if (mouse_along == builder_along) {
        first = builder_along;
        step = 2;
        count = 1;

    } else if (mouse_along > builder_along) {
        const int32_t last = mouse_along - 1;

        first = first_with_parity_of(last);
        step = 2;
        count = (last - first) / 2 + 1;

    } else {
        first = first_with_parity_of(mouse_along);
        step = -2;
        count = (first - mouse_along) / 2 + 1;
    }

    count = std::min(count, BUILDERSERIES_MAX_LINE);

    for (int32_t i = 0; i < count; ++i) {
        const int32_t along = first + step * i;

        sites.push_back(along_x ? SeriesSite{along, across} : SeriesSite{across, along});
    }

    return sites;
}

std::vector<SeriesSite> BuilderSeries_GetChainLine(const SeriesSite& last, int32_t mouse_x, int32_t mouse_y) {
    std::vector<SeriesSite> sites;

    /* how far the mouse is beyond the two columns and the two rows of the last site */
    const auto beyond = [](int32_t mouse, int32_t first) {
        return (mouse > first + 1) ? mouse - (first + 1) : (mouse < first ? first - mouse : 0);
    };
    const int32_t beyond_x = beyond(mouse_x, last.x);
    const int32_t beyond_y = beyond(mouse_y, last.y);

    if (beyond_x == 0 && beyond_y == 0) {
        return sites;
    }

    const bool along_x = beyond_x >= beyond_y;

    /* the mouse has to be in the rows (columns) of the line, one more on either side is still the line */
    if ((along_x ? beyond_y : beyond_x) > 1) {
        return sites;
    }

    const int32_t along_mouse = along_x ? mouse_x : mouse_y;
    const int32_t along_last = along_x ? last.x : last.y;
    const int32_t step = (along_mouse > along_last) ? 2 : -2;
    const int32_t count = std::min((std::max(beyond_x, beyond_y) + 1) / 2, BUILDERSERIES_MAX_LINE);

    for (int32_t i = 1; i <= count; ++i) {
        sites.push_back(along_x ? SeriesSite{last.x + step * i, last.y} : SeriesSite{last.x, last.y + step * i});
    }

    return sites;
}

std::vector<SeriesSite> BuilderSeries_GetSquare(int32_t builder_x, int32_t builder_y, int32_t mouse_x,
                                                int32_t mouse_y) {
    std::vector<SeriesSite> sites;

    if (std::abs(mouse_x - builder_x) > 3 || std::abs(mouse_y - builder_y) > 3) {
        return sites;
    }

    /* the mouse is a corner of the block, which holds the constructor's square anywhere in it; a mouse in the
     * constructor's row or column puts the block on the side of the larger coordinates
     */
    const auto block_start = [](int32_t builder, int32_t mouse) {
        return (mouse > builder) ? mouse - 3 : (mouse < builder ? mouse : builder);
    };
    const int32_t block_x = block_start(builder_x, mouse_x);
    const int32_t block_y = block_start(builder_y, mouse_y);

    /* the first site is the quarter of the block with the constructor's square, the others go round from it */
    const bool right = builder_x >= block_x + 2;
    const bool lower = builder_y >= block_y + 2;
    const int32_t first_x = block_x + (right ? 2 : 0);
    const int32_t first_y = block_y + (lower ? 2 : 0);
    const int32_t other_x = block_x + (right ? 0 : 2);
    const int32_t other_y = block_y + (lower ? 0 : 2);

    sites.push_back({first_x, first_y});
    sites.push_back({other_x, first_y});
    sites.push_back({other_x, other_y});
    sites.push_back({first_x, other_y});

    return sites;
}

bool BuilderSeries_Covers(const std::vector<SeriesSite>& sites, int32_t grid_x, int32_t grid_y) {
    return std::any_of(sites.begin(), sites.end(), [&](const SeriesSite& site) {
        return grid_x >= site.x && grid_x <= site.x + 1 && grid_y >= site.y && grid_y <= site.y + 1;
    });
}

SeriesSite BuilderSeries_GetExit(const SeriesSite& built, const SeriesSite& next, int32_t builder_x,
                                 int32_t builder_y) {
    if (next.x != built.x) {
        /* along x: the column of the next site that touches the building, in the constructor's row */
        return {(next.x > built.x) ? next.x : next.x + 1, std::clamp(builder_y, next.y, next.y + 1)};
    }

    return {std::clamp(builder_x, next.x, next.x + 1), (next.y > built.y) ? next.y : next.y + 1};
}

int32_t AutoTransfer_GetAmount(int32_t cost, int32_t storage, int32_t capacity, int32_t available) {
    return std::max(0, std::min({cost - storage, capacity - storage, available}));
}
