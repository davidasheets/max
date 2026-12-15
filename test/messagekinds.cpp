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

#include "messagekinds.hpp"

#include <gtest/gtest.h>

TEST(MessageKinds, DeriveFromWhatAnEntryHolds) {
    /* chat texts and the production messages of a complex have an icon and no position */
    EXPECT_EQ(MessageKinds_Derive(true, false, false, false, false), MESSAGE_KIND_CHAT);
    EXPECT_EQ(MessageKinds_Derive(false, true, false, false, false), MESSAGE_KIND_PRODUCTION);
    EXPECT_EQ(MessageKinds_Derive(false, false, false, false, false), MESSAGE_KIND_OTHER);

    /* an alert of an enemy unit is radar (spotted), of a unit that is gone combat, any other alert is other */
    EXPECT_EQ(MessageKinds_Derive(false, false, true, true, false), MESSAGE_KIND_RADAR);
    EXPECT_EQ(MessageKinds_Derive(false, false, true, true, true), MESSAGE_KIND_COMBAT);
    EXPECT_EQ(MessageKinds_Derive(false, false, true, false, true), MESSAGE_KIND_COMBAT);
    EXPECT_EQ(MessageKinds_Derive(false, false, true, false, false), MESSAGE_KIND_OTHER);
}

TEST(MessageKinds, MaskBits) {
    uint32_t mask = MESSAGE_KIND_MASK_ALL;

    EXPECT_EQ(mask, 0x1Fu);

    for (int32_t kind = 0; kind < MESSAGE_KIND_COUNT; ++kind) {
        EXPECT_TRUE(MessageKinds_IsShown(mask, static_cast<MessageKind>(kind)));
    }

    mask = MessageKinds_Toggle(mask, MESSAGE_KIND_PRODUCTION);
    EXPECT_FALSE(MessageKinds_IsShown(mask, MESSAGE_KIND_PRODUCTION));
    EXPECT_TRUE(MessageKinds_IsShown(mask, MESSAGE_KIND_COMBAT));
    EXPECT_EQ(MessageKinds_Toggle(mask, MESSAGE_KIND_PRODUCTION), MESSAGE_KIND_MASK_ALL);

    /* what is not a kind is neither shown nor toggled */
    EXPECT_FALSE(MessageKinds_IsShown(MESSAGE_KIND_MASK_ALL, MESSAGE_KIND_DERIVE));
    EXPECT_EQ(MessageKinds_Toggle(mask, MESSAGE_KIND_DERIVE), mask);
}

TEST(MessageKinds, SanitizeTheSetting) {
    EXPECT_EQ(MessageKinds_Sanitize(31), MESSAGE_KIND_MASK_ALL);
    EXPECT_EQ(MessageKinds_Sanitize(5), 5u);
    EXPECT_EQ(MessageKinds_Sanitize(0), 0u);
    EXPECT_EQ(MessageKinds_Sanitize(0xFF), MESSAGE_KIND_MASK_ALL);
    EXPECT_EQ(MessageKinds_Sanitize(-1), MESSAGE_KIND_MASK_ALL);
}

TEST(MessageKinds, SanitizeAMaskFromBeforeRadar) {
    /* the 4 kinds of before: radar goes with combat, which held the spotted enemies */
    EXPECT_EQ(MessageKinds_Sanitize(15, 4), MESSAGE_KIND_MASK_ALL);
    EXPECT_EQ(MessageKinds_Sanitize(14, 4), 14u);
    EXPECT_EQ(MessageKinds_Sanitize(1, 4), 1u | (1u << MESSAGE_KIND_RADAR));
    /* a written mask of 5 kinds is taken as it is */
    EXPECT_EQ(MessageKinds_Sanitize(1, 5), 1u);
    EXPECT_EQ(MessageKinds_Sanitize(16, 5), 16u);
}
