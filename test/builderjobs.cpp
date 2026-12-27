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

#include "builderjobs.hpp"

#include <gtest/gtest.h>

TEST(BuilderJobs, WithoutTheRulesEverythingIsAsBefore) {
    EXPECT_TRUE(BuilderJobs_IsSwapWorth(BUILDER_JOBS_NONE, 5, 4));
    EXPECT_TRUE(BuilderJobs_IsSwapWorth(BUILDER_JOBS_NONE, 5, 5));
    EXPECT_TRUE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_NONE, true));
    EXPECT_TRUE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_NONE, false));
}

TEST(BuilderJobs, SwapHasToSaveAFewSquares) {
    for (const int32_t rules : {BUILDER_JOBS_WORTHWHILE, BUILDER_JOBS_ALL}) {
        EXPECT_FALSE(BuilderJobs_IsSwapWorth(rules, 10, 9));
        EXPECT_FALSE(BuilderJobs_IsSwapWorth(rules, 10, 11 - BUILDER_JOBS_LEAST_SAVING));
        EXPECT_TRUE(BuilderJobs_IsSwapWorth(rules, 10, 10 - BUILDER_JOBS_LEAST_SAVING));
        EXPECT_TRUE(BuilderJobs_IsSwapWorth(rules, 30, 0));
    }

    /* each rule is on its own */
    EXPECT_TRUE(BuilderJobs_IsSwapWorth(BUILDER_JOBS_KEEP_DRIVERS, 10, 9));
}

TEST(BuilderJobs, DrivingBuilderIsNotTakenFromItsJob) {
    EXPECT_FALSE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_KEEP_DRIVERS, true));
    EXPECT_FALSE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_ALL, true));
    EXPECT_TRUE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_KEEP_DRIVERS, false));
    EXPECT_TRUE(BuilderJobs_IsTakenFromJob(BUILDER_JOBS_WORTHWHILE, true));
}
