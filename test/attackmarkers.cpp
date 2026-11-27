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

#include "attackmarkers.hpp"

#include <gtest/gtest.h>

#include <vector>

TEST(AttackMarkers, PointsWithinThreeSquaresMerge) {
    AttackMarkerList list;

    list.Add(10, 10, ATTACK_MARKER_HIT);
    list.Add(13, 7, ATTACK_MARKER_HIT); /* 3 squares away in both directions: merged */
    ASSERT_EQ(list.GetMarkers().size(), 1u);
    EXPECT_EQ(list.GetMarkers()[0].x, 13);
    EXPECT_EQ(list.GetMarkers()[0].y, 7);

    list.Add(17, 7, ATTACK_MARKER_HIT); /* 4 squares away: a new point */
    EXPECT_EQ(list.GetMarkers().size(), 2u);

    /* another kind never merges */
    list.Add(17, 7, ATTACK_MARKER_DESTROYED);
    list.Add(17, 8, ATTACK_MARKER_ATTACKER);
    EXPECT_EQ(list.GetMarkers().size(), 4u);
}

TEST(AttackMarkers, MergeKeepsTheNewestAtTheEnd) {
    AttackMarkerList list;

    list.Add(0, 0, ATTACK_MARKER_HIT);
    list.Add(20, 20, ATTACK_MARKER_HIT);
    list.Add(1, 1, ATTACK_MARKER_HIT);

    ASSERT_EQ(list.GetMarkers().size(), 2u);
    EXPECT_EQ(list.GetMarkers()[0].x, 20);
    EXPECT_EQ(list.GetMarkers()[1].x, 1);
}

TEST(AttackMarkers, TheOldestPointsGoAtTheCap) {
    AttackMarkerList list;

    for (int32_t i = 0; i < 40; ++i) {
        list.Add(i * 5, 0, ATTACK_MARKER_HIT);
    }

    ASSERT_EQ(list.GetMarkers().size(), AttackMarkerList::MAX_MARKERS);
    EXPECT_EQ(list.GetMarkers().front().x, 8 * 5);
    EXPECT_EQ(list.GetMarkers().back().x, 39 * 5);
}

TEST(AttackMarkers, TurnStartKeepsOnlyTheTurnBefore) {
    AttackMarkerList list;

    list.Add(5, 5, ATTACK_MARKER_HIT);
    list.StartTurn(); /* the next turn of the team: the point is from the turn before */
    ASSERT_EQ(list.GetMarkers().size(), 1u);
    EXPECT_EQ(list.GetMarkers()[0].age, 1);

    list.Add(30, 30, ATTACK_MARKER_DESTROYED);
    EXPECT_EQ(list.GetMarkers().size(), 2u);

    list.StartTurn(); /* the old one goes, the one of the last turn stays */
    ASSERT_EQ(list.GetMarkers().size(), 1u);
    EXPECT_EQ(list.GetMarkers()[0].x, 30);

    list.StartTurn();
    EXPECT_TRUE(list.GetMarkers().empty());

    /* a hit on a spot of the turn before makes the point current again */
    list.Add(5, 5, ATTACK_MARKER_HIT);
    list.StartTurn();
    list.Add(6, 6, ATTACK_MARKER_HIT);
    ASSERT_EQ(list.GetMarkers().size(), 1u);
    EXPECT_EQ(list.GetMarkers()[0].age, 0);
    list.StartTurn();
    EXPECT_EQ(list.GetMarkers().size(), 1u);
}

TEST(AttackMarkers, ClearAndVersion) {
    AttackMarkerList list;
    const uint32_t v0 = list.GetVersion();

    list.Add(1, 1, ATTACK_MARKER_HIT);
    EXPECT_NE(list.GetVersion(), v0);

    const uint32_t v1 = list.GetVersion();
    list.Clear();
    EXPECT_TRUE(list.GetMarkers().empty());
    EXPECT_NE(list.GetVersion(), v1);

    AttackMarkers_Teams[3].Add(1, 1, ATTACK_MARKER_HIT);
    AttackMarkers_ClearAll();
    EXPECT_TRUE(AttackMarkers_Teams[3].GetMarkers().empty());
}

TEST(AttackMarkers, PlotShapesAndClipping) {
    const int32_t width = 8;
    const int32_t height = 8;
    std::vector<uint8_t> image(width * height, 0);
    AttackMarkerList list;

    list.Add(2, 2, ATTACK_MARKER_HIT);
    AttackMarkers_Plot(list, image.data(), width, height, 9);

    EXPECT_EQ(image[2 * width + 2], 9);
    EXPECT_EQ(image[2 * width + 1], 9);
    EXPECT_EQ(image[1 * width + 2], 9);
    EXPECT_EQ(image[1 * width + 1], 0); /* a cross, not a square */

    list.Clear();
    list.Add(6, 6, ATTACK_MARKER_ATTACKER);
    std::fill(image.begin(), image.end(), 0);
    AttackMarkers_Plot(list, image.data(), width, height, 9);
    EXPECT_EQ(image[6 * width + 6], 0); /* hollow */
    EXPECT_EQ(image[5 * width + 5], 9);

    /* the border of the map: nothing is written outside the image */
    list.Clear();
    list.Add(0, 0, ATTACK_MARKER_DESTROYED);
    list.Add(7, 7, ATTACK_MARKER_HIT);
    std::fill(image.begin(), image.end(), 0);
    AttackMarkers_Plot(list, image.data(), width, height, 9);
    EXPECT_EQ(image[0], 9);
    EXPECT_EQ(image[1 * width + 1], 9);
    EXPECT_EQ(image[7 * width + 7], 9);
}
