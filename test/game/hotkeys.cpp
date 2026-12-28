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

#include "hotkeys.hpp"

#include <SDL3/SDL.h>

#include "gametest.hpp"

namespace {

class HotkeysTest : public GameTest {
protected:
    void SetUp() override {
        GameTest::SetUp();
        Hotkeys_Reload();
    }
};

TEST_F(HotkeysTest, KeysOfTheGameAreRefused) {
    for (const int32_t key : {SDL_SCANCODE_A, SDL_SCANCODE_Z, SDL_SCANCODE_1, SDL_SCANCODE_0, SDL_SCANCODE_RETURN,
                              SDL_SCANCODE_ESCAPE, SDL_SCANCODE_UP, SDL_SCANCODE_F1, SDL_SCANCODE_KP_5}) {
        EXPECT_FALSE(Hotkeys_IsAllowed(key)) << key;
    }

    for (const int32_t key : {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_F9, SDL_SCANCODE_F12,
                              SDL_SCANCODE_INSERT, SDL_SCANCODE_KP_MULTIPLY}) {
        EXPECT_TRUE(Hotkeys_IsAllowed(key)) << key;
    }

    EXPECT_FALSE(Hotkeys_IsAllowed(-1));
    EXPECT_FALSE(Hotkeys_IsAllowed(SDL_SCANCODE_COUNT));
}

TEST_F(HotkeysTest, TheDefaultsAreAllowedAndDifferent) {
    for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
        const int32_t key = Hotkeys_GetKey(action);

        if (key != SDL_SCANCODE_UNKNOWN) {
            EXPECT_TRUE(Hotkeys_IsAllowed(key)) << Hotkeys_GetSettingKey(action);
        }
    }

    EXPECT_NE(Hotkeys_GetKey(HOTKEY_BUG_REPORT), Hotkeys_GetKey(HOTKEY_KEY_LIST));
    EXPECT_NE(Hotkeys_GetKey(HOTKEY_WATCH_AI), Hotkeys_GetKey(HOTKEY_FAST_AI));

    for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
        if (action != HOTKEY_PATHS_TOGGLE) {
            EXPECT_NE(Hotkeys_GetKey(HOTKEY_PATHS_TOGGLE), Hotkeys_GetKey(action)) << Hotkeys_GetSettingKey(action);
        }
    }
}

TEST_F(HotkeysTest, SetKeyKeepsAllowedKeysOnly) {
    Hotkeys_SetKey(HOTKEY_BUG_REPORT, SDL_SCANCODE_RCTRL);
    EXPECT_EQ(Hotkeys_GetKey(HOTKEY_BUG_REPORT), SDL_SCANCODE_LCTRL);

    Hotkeys_SetKey(HOTKEY_BUG_REPORT, SDL_SCANCODE_A);
    EXPECT_EQ(Hotkeys_GetKey(HOTKEY_BUG_REPORT), SDL_SCANCODE_UNKNOWN);
}

TEST_F(HotkeysTest, NamesOfTheModifiers) {
    EXPECT_EQ(Hotkeys_GetKeyName(SDL_SCANCODE_RSHIFT), "Shift");
    EXPECT_EQ(Hotkeys_GetKeyName(SDL_SCANCODE_LCTRL), "Ctrl");
    EXPECT_EQ(Hotkeys_GetKeyName(SDL_SCANCODE_RALT), "Alt");
    EXPECT_EQ(Hotkeys_GetKeyName(SDL_SCANCODE_F12), "F12");
}

}  // namespace
