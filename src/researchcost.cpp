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

#include "researchcost.hpp"

#include <algorithm>
#include <cmath>

int32_t ResearchCost_GetLevelCost(int32_t level, int32_t factor) {
    if (factor <= 0 || level < 0) {
        return 0;
    }

    /* the expression of ResearchMenu_UpdateResearchProgress, the double is truncated when it is stored */
    const double base = (static_cast<double>(level) / 10.0) + 1.0;

    return static_cast<int32_t>(((std::pow(base + 0.1, 7.5) * 256.0) / static_cast<double>(factor)) -
                                ((std::pow(base, 7.5) * 256.0) / static_cast<double>(factor)));
}

int32_t ResearchCost_GetTurnsLeft(int32_t level, int32_t turns_left, int32_t factor) {
    return turns_left > 0 ? turns_left : ResearchCost_GetLevelCost(level, factor);
}

int64_t ResearchCost_GetTotalSpent(int32_t level, int32_t turns_left, int32_t factor) {
    int64_t total = 0;

    for (int32_t finished = 0; finished < level; ++finished) {
        total += ResearchCost_GetLevelCost(finished, factor);
    }

    /* a level that was not started has no progress; a count that is over the cost cannot give a negative progress */
    if (turns_left > 0) {
        total += std::max<int32_t>(0, ResearchCost_GetLevelCost(level, factor) - turns_left);
    }

    return total;
}
