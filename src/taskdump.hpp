/* Copyright (c) 2022 M.A.X. Port Team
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

#ifndef TASKDUMP_HPP
#define TASKDUMP_HPP

#include "pathrequest.hpp"
#include "task_manager.hpp"
#include "tasktransport.hpp"

/* the transporter's search for a square to unload found none in this turn: no new search until the next turn */
[[nodiscard]] bool TaskDump_HasFailedThisTurn(const UnitInfo* transporter);

class TaskDump : public Task {
    SmartPointer<TaskMove> task_move;
    SmartPointer<UnitInfo> transporter_unit;
    int16_t steps_limit;
    int16_t direction;
    int16_t steps_counter;
    Point destination;
    bool keep_searching;
    /* destinations tried without a path; the search gives up after TaskDump_MaxFailedPaths of them (the original
     * spiralled over the whole map, a path request per square, when the transporter could reach none)
     */
    int32_t failed_paths;

    static void TaskDump_PathResultCallback(Task* task, PathRequest* request, Point destination, GroundPath* path,
                                            uint8_t result);
    static void TaskDump_PathCancelCallback(Task* task, PathRequest* request);

    void Search();
    void RemoveTask();

public:
    TaskDump(TaskTransport* task_transport, TaskMove* task_move, UnitInfo* transporter);
    ~TaskDump();

    std::string WriteStatusLog() const;
    uint8_t GetType() const;
    void Init();
    void RemoveSelf();
    void RemoveUnit(UnitInfo& unit);
};

#endif /* TASKDUMP_HPP */
