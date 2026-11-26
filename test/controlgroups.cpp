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

#include "controlgroups.hpp"

#include <gtest/gtest.h>

#include <set>

namespace {

using Units = std::vector<uint16_t>;

class ControlGroupsTest : public ::testing::Test {
protected:
    void SetUp() override { ControlGroups_Clear(); }
};

TEST_F(ControlGroupsTest, StoreReplacesTheGroupAndKeepsTheOrder) {
    EXPECT_EQ(ControlGroups_Store(0, 3, {7, 5, 9}), 3);
    EXPECT_EQ(ControlGroups_Get(0, 3), (Units{7, 5, 9}));

    EXPECT_EQ(ControlGroups_Store(0, 3, {4}), 1);
    EXPECT_EQ(ControlGroups_Get(0, 3), (Units{4}));
}

TEST_F(ControlGroupsTest, StoreDropsDoublesAndEmptyClears) {
    EXPECT_EQ(ControlGroups_Store(1, 1, {2, 3, 2, 3, 4}), 3);
    EXPECT_EQ(ControlGroups_Get(1, 1), (Units{2, 3, 4}));

    EXPECT_EQ(ControlGroups_Store(1, 1, {}), 0);
    EXPECT_TRUE(ControlGroups_Get(1, 1).empty());
}

TEST_F(ControlGroupsTest, TeamsAndGroupsAreSeparate) {
    (void)ControlGroups_Store(0, 1, {1});
    (void)ControlGroups_Store(1, 1, {2});
    (void)ControlGroups_Store(0, 2, {3});

    EXPECT_EQ(ControlGroups_Get(0, 1), (Units{1}));
    EXPECT_EQ(ControlGroups_Get(1, 1), (Units{2}));
    EXPECT_EQ(ControlGroups_Get(0, 2), (Units{3}));
    EXPECT_TRUE(ControlGroups_Get(2, 1).empty());
}

TEST_F(ControlGroupsTest, OutOfRangeNumbersDoNothing) {
    EXPECT_EQ(ControlGroups_Store(-1, 1, {1}), 0);
    EXPECT_EQ(ControlGroups_Store(0, 0, {1}), 0);
    EXPECT_EQ(ControlGroups_Store(0, 10, {1}), 0);
    EXPECT_EQ(ControlGroups_Store(CONTROL_GROUP_TEAM_COUNT, 1, {1}), 0);
    EXPECT_TRUE(ControlGroups_Get(0, 10).empty());
    EXPECT_TRUE(ControlGroups_Resolve(0, 0, [](uint16_t) { return CONTROL_GROUP_UNIT_READY; }).empty());
}

TEST_F(ControlGroupsTest, ResolvePrunesTheGoneAndKeepsTheHidden) {
    (void)ControlGroups_Store(0, 5, {10, 11, 12, 13, 14});

    const std::set<uint16_t> gone{11, 14};
    const std::set<uint16_t> hidden{12};

    const auto ready = ControlGroups_Resolve(0, 5, [&](uint16_t id) {
        return gone.count(id) ? CONTROL_GROUP_UNIT_GONE
                              : (hidden.count(id) ? CONTROL_GROUP_UNIT_HIDDEN : CONTROL_GROUP_UNIT_READY);
    });

    /* the recall order is the order of the store, the leader is the first that is still there */
    EXPECT_EQ(ready, (Units{10, 13}));
    EXPECT_EQ(ControlGroups_Get(0, 5), (Units{10, 12, 13}));

    /* the hidden unit comes back once it is on the map again */
    const auto later = ControlGroups_Resolve(0, 5, [](uint16_t) { return CONTROL_GROUP_UNIT_READY; });

    EXPECT_EQ(later, (Units{10, 12, 13}));
}

TEST_F(ControlGroupsTest, SaveAndLoadKeepTheGroups) {
    (void)ControlGroups_Store(0, 1, {1, 2});
    (void)ControlGroups_Store(3, 9, {65535});

    const auto text = ControlGroups_SaveState();

    ControlGroups_Clear();
    EXPECT_TRUE(ControlGroups_Get(0, 1).empty());

    ControlGroups_LoadState(text);

    EXPECT_EQ(ControlGroups_Get(0, 1), (Units{1, 2}));
    EXPECT_EQ(ControlGroups_Get(3, 9), (Units{65535}));
    EXPECT_TRUE(ControlGroups_Get(0, 2).empty());
}

TEST_F(ControlGroupsTest, DamagedStateLeavesNoGroups) {
    (void)ControlGroups_Store(0, 1, {1});

    ControlGroups_LoadState("[[0, 1, [2, 3]], [0, 2");

    EXPECT_TRUE(ControlGroups_Get(0, 1).empty());
    EXPECT_TRUE(ControlGroups_Get(0, 2).empty());

    ControlGroups_LoadState("[[0, 1, \"x\"]]");

    EXPECT_TRUE(ControlGroups_Get(0, 1).empty());
}

}  // namespace
