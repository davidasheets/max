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
#include "autoreason.hpp"

#include <SDL3/SDL.h>

#include <algorithm>

#include "autounits.hpp"
#include "resource_manager.hpp"
#include "task.hpp"
#include "taskautobulldozer.hpp"
#include "taskautorepair.hpp"
#include "taskautoscout.hpp"
#include "taskautosupply.hpp"
#include "taskautosurvey.hpp"
#include "unitinfo.hpp"

AutoReason AutoReason_Evaluate(const AutoReasonState& state) {
    if (state.moving) {
        return AUTO_REASON_ON_THE_WAY;
    }

    if (state.working) {
        return AUTO_REASON_NONE;
    }

    if (!state.has_jobs) {
        if (state.found_nothing) {
            return AUTO_REASON_NOTHING_TO_DO;
        }

        if (!state.may_pick) {
            return AUTO_REASON_END_OF_TURN;
        }

        return state.has_moves ? AUTO_REASON_NONE : AUTO_REASON_NO_MOVES;
    }

    const auto count = [&state](AutoJobState job) {
        return std::count(state.jobs.begin(), state.jobs.end(), job);
    };

    if (count(AUTO_JOB_FREE) > 0 || count(AUTO_JOB_CARGO) > 0 || state.unloads) {
        if (!state.may_pick) {
            return AUTO_REASON_END_OF_TURN;
        }

        if (count(AUTO_JOB_FREE) == 0 && !state.unloads) {
            return AUTO_REASON_NO_MATERIAL;
        }

        if (!state.has_moves) {
            return AUTO_REASON_NO_MOVES;
        }

        return count(AUTO_JOB_FREE) == 0 && state.no_store ? AUTO_REASON_NO_ROOM : AUTO_REASON_NONE;
    }

    if (state.jobs.empty()) {
        return AUTO_REASON_NOTHING_TO_DO;
    }

    /* no job is open to it: the reason most of them share, the first one of the list on a tie */
    const struct {
        int64_t jobs;
        AutoReason reason;
    } reasons[] = {{count(AUTO_JOB_UNREACHABLE) + count(AUTO_JOB_DANGEROUS), AUTO_REASON_OUT_OF_REACH},
                   {count(AUTO_JOB_OUTSIDE_AREA), AUTO_REASON_OUTSIDE_AREA},
                   {count(AUTO_JOB_CLAIMED), AUTO_REASON_CLAIMED}};
    const auto* best = &reasons[0];

    for (const auto& entry : reasons) {
        if (entry.jobs > best->jobs) {
            best = &entry;
        }
    }

    return best->reason;
}

void AutoReason_SetOrders(AutoReasonState& state, UnitInfo* unit, const UnitInfo* target) {
    const bool waits = unit->GetOrder() == ORDER_AWAIT && unit->GetOrderState() == ORDER_STATE_EXECUTING_ORDER;

    state.moving = unit->GetOrder() == ORDER_MOVE || (waits && unit->path != nullptr);
    state.working = !waits && !state.moving;
    state.may_pick = AutoUnits_MayPickJob(unit);
    state.has_moves = unit->speed > 0;
    state.target = target;
}

/* "nothing to do" in the words of the kind of work */
static const char* AutoReason_GetNothingText(uint8_t task_type) {
    switch (task_type) {
        case TaskType_TaskAutoRepair:
            return _(dfc6);
        case TaskType_TaskAutoSupply:
            return _(dfc7);
        case TaskType_TaskAutoBulldozer:
            return _(dfc8);
        default:
            return _(dfc9);
    }
}

std::string AutoReason_GetMessage(UnitInfo* unit) {
    AutoReasonState state;
    uint8_t task_type{0};
    bool found = false;

    if (!unit || !AutoUnits_IsAuto(unit) || unit->IsDisabled()) {
        return {};
    }

    for (auto it = unit->GetTasks().Begin(), it_end = unit->GetTasks().End();
         it != it_end && !found; ++it) {
        Task* const task = it->Get();

        found = true;
        task_type = task->GetType();

        switch (task_type) {
            case TaskType_TaskAutoSupply: {
                state = static_cast<TaskAutoSupply*>(task)->GetReasonState();
            } break;

            case TaskType_TaskAutoBulldozer: {
                state = static_cast<TaskAutoBulldozer*>(task)->GetReasonState();
            } break;

            case TaskType_TaskAutoRepair: {
                state = static_cast<TaskAutoRepair*>(task)->GetReasonState();
            } break;

            case TaskType_TaskAutoScout: {
                state = static_cast<TaskAutoScout*>(task)->GetReasonState();
            } break;

            case TaskType_TaskAutoSurvey: {
                state = static_cast<TaskAutoSurvey*>(task)->GetReasonState();
            } break;

            default: {
                found = false;
            } break;
        }
    }

    if (!found) {
        return {};
    }

    const char* text{nullptr};

    switch (AutoReason_Evaluate(state)) {
        case AUTO_REASON_ON_THE_WAY: {
            if (state.target) {
                char line[300];

                SDL_snprintf(line, sizeof(line), _(dfc0),
                             ResourceManager_GetUnit(state.target->GetUnitType()).GetSingularName().data(),
                             state.target->grid_x + 1, state.target->grid_y + 1);

                return line;
            }

            text = _(dfc1);
        } break;

        case AUTO_REASON_END_OF_TURN: {
            text = _(dfc2);
        } break;

        case AUTO_REASON_NO_MOVES: {
            text = _(dfc3);
        } break;

        case AUTO_REASON_NO_MATERIAL: {
            text = _(dfc4);
        } break;

        case AUTO_REASON_NO_ROOM: {
            text = _(dfc5);
        } break;

        case AUTO_REASON_NOTHING_TO_DO: {
            text = AutoReason_GetNothingText(task_type);
        } break;

        case AUTO_REASON_OUT_OF_REACH: {
            text = _(dfca);
        } break;

        case AUTO_REASON_OUTSIDE_AREA: {
            text = _(dfcb);
        } break;

        case AUTO_REASON_CLAIMED: {
            text = _(dfcc);
        } break;

        default: {
        } break;
    }

    return text ? text : std::string();
}
