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

#ifndef RESEARCHCOST_HPP
#define RESEARCHCOST_HPP

#include <cstdint>

/* What the research of a topic costs, in the research center turns the game counts (item 120). The game stores the
 * research level of a topic and the turns that are left for the level in progress (ResearchTopic), not what was spent;
 * the cost of every level follows from the level and the factor of the topic, so the spent turns are computed.
 */

/* The research center turns the level \p level to \p level + 1 takes, as the game computes it when it starts that level
 * (the turns, truncated); \p factor is the game setting of the topic (attack_factor, ...). 0 for a factor that is not
 * positive.
 */
[[nodiscard]] int32_t ResearchCost_GetLevelCost(int32_t level, int32_t factor);

/* The turns still needed for the level in progress: the \p turns_left the game stores, or the whole cost of the level
 * while it was not started (nothing stored).
 */
[[nodiscard]] int32_t ResearchCost_GetTurnsLeft(int32_t level, int32_t turns_left, int32_t factor);

/* All the turns spent on the topic so far: the cost of the finished levels and the progress in the level in progress
 * (its cost less the turns left).
 */
[[nodiscard]] int64_t ResearchCost_GetTotalSpent(int32_t level, int32_t turns_left, int32_t factor);

#endif /* RESEARCHCOST_HPP */
