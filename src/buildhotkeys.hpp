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


#ifndef BUILDHOTKEYS_HPP
#define BUILDHOTKEYS_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "resourcetable.hpp"

class UnitInfo;

/* Item 243: keys that start a build of an engineer or a constructor as if the building had just been chosen in its
 * build menu, with the build mode (Done, Path or Square) and the build speed (x1, x2, x4) the key was set with. A key is
 * set in the build menu (the Hotkey button, then Done, Path or Square, then the key). Roads, bridges, water platforms
 * and Road/Bridge are kept by type, so a key set on an engineer works on a constructor that builds the same type (and
 * the other way round).
 *
 * The keys are a letter the game does not use (not F, G, the first letters of the unit menus' buttons or the quick
 * action keys of the Keys dialog), Alt with a letter the map does not use, or a number key alone or with Shift, Alt or
 * Ctrl (it is then no unit menu button and no control group key while it is set). They are kept for all games in the setting
 * "build_hotkeys"; the setting "build_hotkeys_on" switches them off, "build_hotkeys_clear" (Keys dialog) clears them.
 */

/* item 243: a number key (with Shift, Alt or Ctrl) as a build hotkey: BUILD_HOTKEY_DIGIT_BASE + modifier * 16 + digit */
constexpr int32_t BUILD_HOTKEY_DIGIT_BASE = 0x10000;

enum : int32_t {
    BUILD_HOTKEY_MODIFIER_NONE,
    BUILD_HOTKEY_MODIFIER_SHIFT,
    BUILD_HOTKEY_MODIFIER_ALT,
    BUILD_HOTKEY_MODIFIER_CTRL,
};

struct BuildHotkey {
    /* an upper-case letter, GNW_KB_KEY_LALT_A ... for Alt with a letter, or BUILD_HOTKEY_DIGIT_BASE + ... */
    int32_t key{0};
    ResourceID unit_type{INVALID_ID};
    /* the Road/Bridge entry (item 186); unit_type is ROAD then */
    bool road_bridge{false};
    /* BuildMode of buildmenu.cpp: 0 one site (Done), 1 Path, 2 Square */
    int32_t build_mode{0};
    /* 1, 2 or 4 */
    int32_t build_rate{1};
};

/* the keys are on (the Hotkey button shows, the keys work) */
[[nodiscard]] bool BuildHotkeys_IsOn();

[[nodiscard]] const std::vector<BuildHotkey>& BuildHotkeys_Get();

/* the key of a key press for a build hotkey (letters upper case, number keys with the modifier held), 0 when it cannot
 * be one
 */
[[nodiscard]] int32_t BuildHotkeys_NormalizeKey(int32_t key);

/* a number key: it builds instead of pressing a unit menu button or storing and recalling a control group */
[[nodiscard]] bool BuildHotkeys_IsDigitKey(int32_t key);

/* why \p key (normalized) cannot be a build hotkey, empty when it can */
[[nodiscard]] std::string BuildHotkeys_CheckKey(int32_t key);

/* sets the key of \p hotkey; a key that was set for another build is taken from it */
void BuildHotkeys_Assign(const BuildHotkey& hotkey);

/* takes the keys of the build (type, Road/Bridge, mode, speed) away; returns how many there were */
int32_t BuildHotkeys_Remove(ResourceID unit_type, bool road_bridge, int32_t build_mode, int32_t build_rate);

[[nodiscard]] const BuildHotkey* BuildHotkeys_Find(int32_t key);

/* the keys set for a build of \p unit_type (any mode and speed), as "Alt+M (Path, x2)", joined by ", " */
[[nodiscard]] std::string BuildHotkeys_DescribeKeysOf(ResourceID unit_type, bool road_bridge);

[[nodiscard]] std::string BuildHotkeys_GetKeyName(int32_t key);
/* "Mining Station", "Path, x2" */
[[nodiscard]] std::string BuildHotkeys_GetUnitName(const BuildHotkey& hotkey);
[[nodiscard]] std::string BuildHotkeys_GetHowName(const BuildHotkey& hotkey);
/* "Mining Station (Path, x2)" */
[[nodiscard]] std::string BuildHotkeys_GetBuildName(const BuildHotkey& hotkey);

#endif /* BUILDHOTKEYS_HPP */
