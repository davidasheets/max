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

#ifndef BUILDWAIT_HPP
#define BUILDWAIT_HPP

#include <cstdint>
#include <functional>

class UnitInfo;

/* A build command for a builder that is still moving (the Build button, the build keys) is held until the builder has
 * finished its move, then it runs as if the player gave it there. One command waits at a time, a newer one takes its
 * place. It is dropped without a word when the player selects another unit, sends the builder elsewhere or ends the
 * turn, and when the builder is lost, disabled or taken aboard. A builder that does not come to rest in time, and one
 * that stopped before the place where a key was to build, give a message instead.
 */
enum BuildWaitCommand : uint8_t {
    /* opens the build menu, where the builder stands: nothing is built yet */
    BUILD_WAIT_MENU,
    /* builds at once, which only makes sense where the player sent the builder */
    BUILD_WAIT_BUILD
};

enum BuildWaitResult : uint8_t {
    BUILD_WAIT_WAITS,
    BUILD_WAIT_RUNS,
    BUILD_WAIT_DROPPED,
    BUILD_WAIT_STOPPED_SHORT,
    BUILD_WAIT_TIMED_OUT
};

/* the ticks of the game (24 per second) that a command waits at most; a move takes a few seconds */
constexpr int32_t BUILD_WAIT_MAX_TICKS{24 * 10};
/* the ticks that a builder stands still before the command runs: it may go on to its next waypoint or fill up first */
constexpr int32_t BUILD_WAIT_REST_TICKS{2};

/* Holds the command when the builder is moving. False when it stands still: the caller runs the command itself. */
bool BuildWait_Hold(UnitInfo* unit, BuildWaitCommand kind, std::function<void(UnitInfo*)> command);

/* Runs or drops the command that waits. Outside of the game tick, as the command may open a menu. \p is_tick: a tick of
 * the game has passed.
 */
void BuildWait_Process(bool is_tick);

/* what BuildWait_Process() does with the command that waits, BUILD_WAIT_DROPPED without one */
[[nodiscard]] BuildWaitResult BuildWait_Update(bool is_tick);

[[nodiscard]] bool BuildWait_IsWaiting();
void BuildWait_Clear();

#endif /* BUILDWAIT_HPP */
