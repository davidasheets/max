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
#ifndef AUTOREASON_HPP
#define AUTOREASON_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "point.hpp"

class UnitInfo;

/* Item 341: what an automatic unit of the player (auto repair, supply, bulldozer, scout, survey) is doing or waiting
 * for, in plain words: a click on the unit shows it (setting "auto_unit_reasons"). The debug command [WHY] lists the
 * details behind it.
 */

/* what became of one job the unit looked at, in the order the tasks check them */
enum AutoJobState : int32_t {
    AUTO_JOB_FREE,
    /* the job is open to the unit, but its cargo has too little material (repair, supply) or room (bulldozer) for it */
    AUTO_JOB_CARGO,
    /* passed over this turn: out of reach or in enemy fire */
    AUTO_JOB_UNREACHABLE,
    AUTO_JOB_OUTSIDE_AREA,
    AUTO_JOB_CLAIMED,
    AUTO_JOB_DANGEROUS
};

enum AutoReason : int32_t {
    AUTO_REASON_NONE,
    AUTO_REASON_ON_THE_WAY,
    AUTO_REASON_END_OF_TURN,
    AUTO_REASON_NO_MOVES,
    AUTO_REASON_NO_MATERIAL,
    AUTO_REASON_NO_ROOM,
    AUTO_REASON_NOTHING_TO_DO,
    AUTO_REASON_OUT_OF_REACH,
    AUTO_REASON_OUTSIDE_AREA,
    AUTO_REASON_CLAIMED,
    AUTO_REASON_COUNT
};

/* the state of an automatic unit, collected by its task */
struct AutoReasonState {
    /* it drives somewhere, or has the path of a move that goes on next turn */
    bool moving{false};
    /* it carries out another order (it repairs, clears, transfers): its status line says so */
    bool working{false};
    /* it may pick a job now, false while it waits for the end of the turn (auto move time) */
    bool may_pick{true};
    bool has_moves{true};
    /* a bulldozer with material in its cargo for a complex, and that no complex it can reach has room for it */
    bool unloads{false};
    bool no_store{false};
    /* it looked in this turn and found nothing (scouts, that have no list of jobs) */
    bool found_nothing{false};
    /* the unit has a list of jobs, \p jobs; the others are asked with found_nothing */
    bool has_jobs{true};
    std::vector<AutoJobState> jobs;
    /* the unit or debris it drives to, nullptr if none */
    const UnitInfo* target{nullptr};
};

/* the reason to show, AUTO_REASON_NONE when there is nothing to explain (it works, or is about to start) */
[[nodiscard]] AutoReason AutoReason_Evaluate(const AutoReasonState& state);

/* fills in what the orders of the unit tell: driving, working, waiting for the turn to end or for movement points */
void AutoReason_SetOrders(AutoReasonState& state, UnitInfo* unit, const UnitInfo* target);

/* the sentence for the player about an automatic unit that waits or drives, empty if there is none */
[[nodiscard]] std::string AutoReason_GetMessage(UnitInfo* unit);

#endif /* AUTOREASON_HPP */
