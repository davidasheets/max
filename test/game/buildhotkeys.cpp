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

#include "buildhotkeys.hpp"

#include "gametest.hpp"
#include "input.h"
#include "resource_manager.hpp"
#include "settings.hpp"

namespace {

class BuildHotkeysTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        SetKeys("[]");
    }

    static void SetKeys(const std::string& text) {
        ResourceManager_GetSettings()->SetStringValue("build_hotkeys", text);
    }
};

TEST_F(BuildHotkeysTest, AKeyHasOneBuildAndABuildOneKey) {
    BuildHotkeys_Assign({'Z', RADAR, false, 0, 1});
    BuildHotkeys_Assign({'Z', GUNTURRT, false, 0, 1});

    ASSERT_NE(BuildHotkeys_Find('Z'), nullptr);
    EXPECT_EQ(BuildHotkeys_Find('Z')->unit_type, GUNTURRT);

    BuildHotkeys_Assign({'V', GUNTURRT, false, 0, 1});
    EXPECT_EQ(BuildHotkeys_Find('Z'), nullptr);
    ASSERT_NE(BuildHotkeys_Find('V'), nullptr);

    /* another speed is another build */
    BuildHotkeys_Assign({'Z', GUNTURRT, false, 0, 4});
    EXPECT_NE(BuildHotkeys_Find('V'), nullptr);
    EXPECT_EQ(BuildHotkeys_Get().size(), 2u);
}

TEST_F(BuildHotkeysTest, RemoveTakesTheBuildThatMatches) {
    BuildHotkeys_Assign({'Z', RADAR, false, 0, 1});

    EXPECT_EQ(BuildHotkeys_Remove(RADAR, false, 0, 2), 0);
    EXPECT_EQ(BuildHotkeys_Remove(RADAR, false, 0, 1), 1);
    EXPECT_TRUE(BuildHotkeys_Get().empty());
}

TEST_F(BuildHotkeysTest, TheKeysAreKeptInTheSettings) {
    BuildHotkeys_Assign({GNW_KB_KEY_LALT_Q, RADAR, false, 1, 2});

    const std::string text = ResourceManager_GetSettings()->GetStringValue("build_hotkeys");

    SetKeys("[]");
    EXPECT_TRUE(BuildHotkeys_Get().empty());

    SetKeys(text);
    ASSERT_EQ(BuildHotkeys_Get().size(), 1u);
    EXPECT_EQ(BuildHotkeys_Get()[0].key, GNW_KB_KEY_LALT_Q);
    EXPECT_EQ(BuildHotkeys_Get()[0].unit_type, RADAR);
    EXPECT_EQ(BuildHotkeys_Get()[0].build_mode, 1);
    EXPECT_EQ(BuildHotkeys_Get()[0].build_rate, 2);
}

TEST_F(BuildHotkeysTest, EntriesThatMakeNoSenseAreLeftOut) {
    SetKeys(R"([{"key": 90, "unit": "RADAR", "rate": 3}, {"key": 90, "unit": "NOSUCHUNIT"},
                {"key": 33, "unit": "RADAR"}, {"unit": "RADAR"}, 5, {"key": 90, "unit": "RADAR"},
                {"key": 90, "unit": "GUNTURRT"}])");

    ASSERT_EQ(BuildHotkeys_Get().size(), 1u);
    EXPECT_EQ(BuildHotkeys_Get()[0].unit_type, RADAR);

    SetKeys("not a list");
    EXPECT_TRUE(BuildHotkeys_Get().empty());
}

TEST_F(BuildHotkeysTest, TheClearSwitchRemovesAllOnce) {
    BuildHotkeys_Assign({'Z', RADAR, false, 0, 1});
    Set("build_hotkeys_clear", 1);

    EXPECT_TRUE(BuildHotkeys_Get().empty());
    EXPECT_EQ(ResourceManager_GetSettings()->GetNumericValue("build_hotkeys_clear"), 0);

    BuildHotkeys_Assign({'Z', RADAR, false, 0, 1});
    EXPECT_EQ(BuildHotkeys_Get().size(), 1u);
}

TEST_F(BuildHotkeysTest, KeyNames) {
    EXPECT_EQ(BuildHotkeys_GetKeyName('Z'), "Z");
    EXPECT_EQ(BuildHotkeys_GetKeyName(GNW_KB_KEY_LALT_Q), "Alt+Q");
    EXPECT_EQ(BuildHotkeys_GetKeyName(BUILD_HOTKEY_DIGIT_BASE + 7), "7");
    EXPECT_EQ(BuildHotkeys_GetKeyName(BUILD_HOTKEY_DIGIT_BASE + BUILD_HOTKEY_MODIFIER_CTRL * 16 + 3), "Ctrl+3");
}

TEST_F(BuildHotkeysTest, LettersAreUpperCase) {
    EXPECT_EQ(BuildHotkeys_NormalizeKey('z'), 'Z');
    EXPECT_EQ(BuildHotkeys_NormalizeKey('Z'), 'Z');
    EXPECT_EQ(BuildHotkeys_NormalizeKey('5'), BUILD_HOTKEY_DIGIT_BASE + 5);
    EXPECT_EQ(BuildHotkeys_NormalizeKey('?'), 0);
}

}  // namespace
