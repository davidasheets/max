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

#include "taskorder.hpp"

#include <gtest/gtest.h>

static const std::vector<TaskGroup> GROUPS{TASK_GROUP_UNITS, TASK_GROUP_UNITS, TASK_GROUP_UNITS, TASK_GROUP_PROBLEMS};

TEST(TaskOrderTest, KindsStayInOrderWhenAllHaveTasks) {
    EXPECT_EQ(TaskOrder_GetLines(GROUPS, {3, 1, 2, 9}),
              (std::vector<TaskLine>{{TASK_GROUP_UNITS, -1},
                                     {TASK_GROUP_UNITS, 0},
                                     {TASK_GROUP_UNITS, 1},
                                     {TASK_GROUP_UNITS, 2},
                                     {TASK_GROUP_PROBLEMS, -1},
                                     {TASK_GROUP_PROBLEMS, 3}}));
}

TEST(TaskOrderTest, KindsWithoutTasksAreLastInTheirGroup) {
    EXPECT_EQ(TaskOrder_GetLines(GROUPS, {0, 1, 0, 0}),
              (std::vector<TaskLine>{{TASK_GROUP_UNITS, -1},
                                     {TASK_GROUP_UNITS, 1},
                                     {TASK_GROUP_UNITS, 0},
                                     {TASK_GROUP_UNITS, 2},
                                     {TASK_GROUP_PROBLEMS, -1},
                                     {TASK_GROUP_PROBLEMS, 3}}));
}

TEST(TaskOrderTest, NothingToShow) { EXPECT_TRUE(TaskOrder_GetLines({}, {}).empty()); }
