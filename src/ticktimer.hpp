/* Copyright (c) 2024 M.A.X. Port Team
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

#ifndef TICKTIMER_HPP
#define TICKTIMER_HPP

#include <cstdint>

[[nodiscard]] bool TickTimer_HaveTimeToThink() noexcept;
[[nodiscard]] bool TickTimer_HaveTimeToThink(uint64_t milliseconds) noexcept;
/* An expensive step of the AI uses up \p checks of the think budget of the tick in autoplay, where the budget is
 * counted in checks and not in time (no effect in normal games, where the time itself counts).
 */
void TickTimer_ChargeChecks(uint32_t checks) noexcept;
void TickTimer_RequestTimeLimitUpdate() noexcept;
void TickTimer_UpdateTimeLimit() noexcept;
[[nodiscard]] uint64_t TickTimer_GetElapsedTime() noexcept;
[[nodiscard]] uint64_t TickTimer_GetLastTimeStamp() noexcept;
void TickTimer_SetLastTimeStamp(const uint64_t time_stamp) noexcept;
/* The clock in milliseconds for waits that decide something in the game (item 313). Autoplay does not run by the clock:
 * there it is the time a normal game takes for the ticks played so far (24 per second), so that a test game ends the same
 * way whatever the speed of the machine.
 */
[[nodiscard]] uint64_t TickTimer_GetGameTime() noexcept;

#endif /* TICKTIMER_HPP */
