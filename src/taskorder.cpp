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

#include <algorithm>

std::vector<TaskLine> TaskOrder_GetLines(const std::vector<TaskGroup>& groups, const std::vector<int32_t>& counts) {
    const auto row_count = static_cast<int32_t>(std::min(groups.size(), counts.size()));
    std::vector<TaskLine> lines;

    for (int32_t index = 0; index < TASK_GROUP_COUNT; ++index) {
        const auto group = static_cast<TaskGroup>(index);

        if (std::find(groups.begin(), groups.begin() + row_count, group) == groups.begin() + row_count) {
            continue;
        }

        lines.push_back({group, -1});

        for (const bool is_empty : {false, true}) {
            for (int32_t row = 0; row < row_count; ++row) {
                if (groups[row] == group && (counts[row] <= 0) == is_empty) {
                    lines.push_back({group, row});
                }
            }
        }
    }

    return lines;
}
