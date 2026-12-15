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


#include "leadalerts.hpp"

#include <gtest/gtest.h>

TEST(LeadAlerts, FirstCheckOnlyTakesNote) {
    LeadEvent event;

    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_UNKNOWN, 3, 5, event), LEAD_COMPUTER);
    EXPECT_EQ(event, LEAD_EVENT_NONE);
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_UNKNOWN, 5, 5, event), LEAD_TIE);
    EXPECT_EQ(event, LEAD_EVENT_NONE);
}

TEST(LeadAlerts, ComputerPullsAhead) {
    LeadEvent event;

    /* the player has 10 eco-spheres, a computer finishes its 11th */
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_PLAYER, 10, 11, event), LEAD_COMPUTER);
    EXPECT_EQ(event, LEAD_EVENT_COMPUTER_AHEAD);
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_TIE, 10, 11, event), LEAD_COMPUTER);
    EXPECT_EQ(event, LEAD_EVENT_COMPUTER_AHEAD);
    /* still ahead: no new message */
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_COMPUTER, 10, 12, event), LEAD_COMPUTER);
    EXPECT_EQ(event, LEAD_EVENT_NONE);
}

TEST(LeadAlerts, PlayerTakesTheLead) {
    LeadEvent event;

    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_COMPUTER, 12, 11, event), LEAD_PLAYER);
    EXPECT_EQ(event, LEAD_EVENT_PLAYER_AHEAD);
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_TIE, 1, 0, event), LEAD_PLAYER);
    EXPECT_EQ(event, LEAD_EVENT_PLAYER_AHEAD);
}

TEST(LeadAlerts, ATieIsNoChangeOfLead) {
    LeadEvent event;

    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_PLAYER, 11, 11, event), LEAD_TIE);
    EXPECT_EQ(event, LEAD_EVENT_NONE);
    EXPECT_EQ(LeadAlerts_Evaluate(LEAD_COMPUTER, 11, 11, event), LEAD_TIE);
    EXPECT_EQ(event, LEAD_EVENT_NONE);
}
