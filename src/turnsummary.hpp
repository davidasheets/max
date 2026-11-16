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

#ifndef TURNSUMMARY_HPP
#define TURNSUMMARY_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "enums.hpp"

/* The turn overview of item 57: the change of a team's gold, material and fuel stores, what it built and lost,
 * upgrades and research over the last turn. Recorded once at the end of every game turn from per-team totals and the
 * counters of the reports screen; nothing here draws.
 *
 * The deltas are per team, so in turn-based and simultaneous games each human team sees its own turn.
 */

struct TurnSummaryValues {
    bool valid{false};

    int32_t turn{-1};

    int32_t credits_delta{0};
    int32_t credits_now{0};
    int32_t material_delta{0};
    int32_t material_now{0};
    int32_t fuel_delta{0};
    int32_t fuel_now{0};

    int32_t units_built{0};
    int32_t buildings_built{0};
    int32_t factories_built{0};
    int32_t mines_built{0};
    int32_t units_lost{0};
    int32_t buildings_lost{0};

    int32_t upgrades_gold{0};

    int32_t research_finished{0};
    int32_t research_underway{0};

    int32_t score_delta{0};
    int32_t score_now{0};
    int32_t rank{0};
    int32_t team_count{0};
};

/* Called once at the end of every game turn, before the turn counter grows; the first call after a game start only
 * stores the baseline. */
void TurnSummary_RecordTurn(int32_t turn);

/* The summaries are empty, new games start with this. */
void TurnSummary_Clear();

/* The summary of the team's last turn, false when the team is out of the game or no turn has ended yet. */
bool TurnSummary_GetSummary(uint16_t team, TurnSummaryValues& summary);

/* The totals of the same counters since the game started (the second page of the overview, the deltas against the
 * first recorded turn); false when nothing has been recorded yet. */
bool TurnSummary_GetTotals(uint16_t team, TurnSummaryValues& totals);

/* The snapshots and summaries as JSON text, to be saved with the game. Loading tolerates damaged text (the summaries
 * are empty then; the next turn rebuilds them from new baselines). */
std::string TurnSummary_SaveState();
bool TurnSummary_LoadState(const std::string& text);

#endif /* TURNSUMMARY_HPP */
