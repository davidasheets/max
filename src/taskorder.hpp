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

#ifndef TASKORDER_HPP
#define TASKORDER_HPP

#include <cstdint>
#include <vector>

/* The groups of the Tasks panel, in the order of the panel (see the checklist section of game_manager.cpp). */
enum TaskGroup : int32_t {
    TASK_GROUP_UNITS,
    TASK_GROUP_BUILDINGS,
    TASK_GROUP_PROBLEMS,
    TASK_GROUP_COUNT
};

/* a line of the panel: a kind of task, or the heading of its group */
struct TaskLine {
    TaskGroup group;
    /* the index of the kind, -1 for the heading */
    int32_t row;

    [[nodiscard]] bool operator==(const TaskLine& other) const = default;
};

/* The lines of the panel from top to bottom for kinds of the groups \p groups with the counts \p counts: every group
 * has its heading and then its kinds in the order given, those with nothing to do last. A group without kinds has no
 * heading.
 */
[[nodiscard]] std::vector<TaskLine> TaskOrder_GetLines(const std::vector<TaskGroup>& groups,
                                                       const std::vector<int32_t>& counts);

#endif /* TASKORDER_HPP */
