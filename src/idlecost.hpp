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
#ifndef IDLECOST_HPP
#define IDLECOST_HPP

#include <cstdint>
#include <string>

/* Item 342: what a turn left unused: builders and factories without work when it ended, and the material and fuel the
 * mines dug that no store had room for. The numbers are kept in the history of the economy report, a line about the
 * last turn goes into the "Begin turn" message (setting "idle_cost_message"). Units the player marked as ignored do
 * not count.
 */

struct IdleCost {
    int32_t builders{0};
    int32_t factories{0};
};

/* the constructors, engineers and factories of the team that have nothing to do now */
[[nodiscard]] IdleCost IdleCost_Count(uint16_t team);

/* Called when the production of the team was put into its stores: what is left over in its complexes is lost and goes
 * into the history of the turn that ended.
 */
void IdleCost_RecordLoss(uint16_t team, int32_t ended_turn);

/* the line about the last turn, empty if nothing was idle or lost, or without a history of that turn */
[[nodiscard]] std::string IdleCost_GetMessage(uint16_t team, int32_t turn);

#endif /* IDLECOST_HPP */
