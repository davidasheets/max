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

#ifndef BUILDERJOBS_HPP
#define BUILDERJOBS_HPP

#include <cstdint>

/* Item 369: a constructor or engineer of a computer player that drives to a building site can lose its job in two ways.
 * A builder that becomes free takes the job over when it is nearer to the site, by one square already, and a more urgent
 * order for a building takes the nearest builder, on its way or not. The builder has driven for nothing then, and
 * often does the same to the next one. These rules let it finish more of its ways. This file knows nothing of the game
 * state.
 */

/* what the test switch builder_jobs adds up */
enum BuilderJobRule : int32_t {
    /* a free builder takes over the job of another one only when that saves BUILDER_JOBS_LEAST_SAVING squares */
    BUILDER_JOBS_WORTHWHILE = 0x01,
    /* a new order for a building does not take a builder that is driving to another site with the material for it */
    BUILDER_JOBS_KEEP_DRIVERS = 0x02,

    /* as before */
    BUILDER_JOBS_NONE = 0x00,
    BUILDER_JOBS_ALL = 0x03,
};

/* the squares a swap has to save, about what a builder drives in one turn */
constexpr int32_t BUILDER_JOBS_LEAST_SAVING{6};

/* Whether a free builder \p new_way squares from the site takes over the job of the one on its way, which still has
 * \p old_way squares to go.
 */
[[nodiscard]] bool BuilderJobs_IsSwapWorth(int32_t rules, int32_t old_way, int32_t new_way);

/* Whether a new order for a building may take a builder of a less urgent one. \p is_driving is true for a builder on its
 * way to its site with the material on board.
 */
[[nodiscard]] bool BuilderJobs_IsTakenFromJob(int32_t rules, bool is_driving);

#endif /* BUILDERJOBS_HPP */
