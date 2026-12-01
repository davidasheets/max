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

#ifndef RESEARCHBALANCE_HPP
#define RESEARCHBALANCE_HPP

#include <array>
#include <cstdint>
#include <string>

/* The research helpers of the human players (items 141 and 157): the default topic of research centers that are
 * switched on, and the Points and Turns buttons of the Research Topics screen that spread the research centers over
 * the topics being researched. This file knows nothing of the game state: the allocations and the turns are passed in,
 * the units are only ids.
 */

constexpr int32_t RESEARCH_BALANCE_TOPIC_COUNT = 8;

/* the number of research centers per topic, in the order of the Research Topics screen */
using ResearchBalance_Allocation = std::array<int32_t, RESEARCH_BALANCE_TOPIC_COUNT>;

enum ResearchBalanceMode : uint8_t {
    /* the allocation is set by hand */
    RESEARCH_BALANCE_OFF,
    /* the centers are spread evenly over the topics being researched */
    RESEARCH_BALANCE_POINTS,
    /* the centers are spread so that the topics finish their level on the same turn, as far as possible */
    RESEARCH_BALANCE_TURNS
};

/* The turns a topic needs for its level when \p centers research it: the \p turns_left of the level in progress spread
 * over the centers, rounded up as the Research Topics screen shows it. 0 for a topic without centers.
 */
[[nodiscard]] int32_t ResearchBalance_GetTurns(int32_t turns_left, int32_t centers);

/* Points: the centers of \p current are spread evenly over the topics that have at least one; the remainder goes to
 * the first of those topics in the order of the screen. The allocation is returned as it is when it has fewer centers
 * than topics being researched (every topic keeps at least one center, so nothing can be spread).
 */
[[nodiscard]] ResearchBalance_Allocation ResearchBalance_Points(const ResearchBalance_Allocation& current);

/* Turns: the centers of \p current are spread over the topics that have at least one so that the topics finish their
 * level on turns as close together as possible: the allocation with the smallest difference between the first and the
 * last topic to finish, and among those the one whose last topic finishes first. Every topic keeps at least one center.
 * \p turns_left is, per topic, what the level in progress still needs (the number the screen divides by the centers).
 * The allocation is returned as it is when it has fewer centers than topics being researched.
 */
[[nodiscard]] ResearchBalance_Allocation ResearchBalance_Turns(const ResearchBalance_Allocation& current,
                                                               const ResearchBalance_Allocation& turns_left);

/* Forgets the choices of all teams (a new game, a game that is loaded). */
void ResearchBalance_Clear();

/* The default topic of the research centers of \p team that are switched on without a topic, -1 for none. */
[[nodiscard]] int32_t ResearchBalance_GetDefaultTopic(int32_t team);
void ResearchBalance_SetDefaultTopic(int32_t team, int32_t topic);

/* The state of the Points and Turns buttons of \p team. */
[[nodiscard]] ResearchBalanceMode ResearchBalance_GetMode(int32_t team);
void ResearchBalance_SetMode(int32_t team, ResearchBalanceMode mode);

/* The research centers (unit ids) that were built and not switched on yet: they have no topic. A center that was
 * switched on once keeps its topic when it is switched off and on again, and so does every center of a game that was
 * saved before these helpers existed.
 */
void ResearchBalance_MarkNew(int32_t team, uint16_t unit_id);
[[nodiscard]] bool ResearchBalance_IsNew(int32_t team, uint16_t unit_id);
void ResearchBalance_ForgetNew(int32_t team, uint16_t unit_id);

/* The choices for the save file, a JSON text, and the load of it; a text that does not fit leaves the defaults. */
[[nodiscard]] std::string ResearchBalance_SaveState();
void ResearchBalance_LoadState(const std::string& text);

#endif /* RESEARCHBALANCE_HPP */
