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

#ifndef HOTKEYS_HPP
#define HOTKEYS_HPP

#include <cstdint>
#include <string>

/* Keys the player assigns to map displays. A key is stored as its SDL scancode, 0 for none.
 *
 * Shift, Ctrl and Alt count while either of the pair is held, Caps Lock, Num Lock and Scroll Lock while they are on,
 * any other key while it is held. Keys the game uses on the map, such as letters, digits and arrows, cannot be
 * assigned.
 */

enum HotkeyAction : int32_t {
    /* weapon ranges of the player's units that hit ground and sea targets */
    HOTKEY_OWN_GROUND_RANGE,
    /* weapon ranges of the player's units that hit aircraft */
    HOTKEY_OWN_AIR_RANGE,
    /* scan ranges of the player's units */
    HOTKEY_OWN_SCAN_RANGE,
    /* the same for the enemy units the player can see */
    HOTKEY_ENEMY_GROUND_RANGE,
    HOTKEY_ENEMY_AIR_RANGE,
    HOTKEY_ENEMY_SCAN_RANGE,
    /* shows the survey display when the Survey button does not, and hides it when it does */
    HOTKEY_SURVEY_TOGGLE,
    /* writes a bug report (bugreport.hpp) once for every press, F12 by default */
    HOTKEY_BUG_REPORT,
    /* the modifier held with a digit that stores the selection as a control group, Ctrl by default (item 75) */
    HOTKEY_GROUP_STORE,
    /* the modifier held with a digit that selects the control group, Alt by default */
    HOTKEY_GROUP_SELECT,
    /* opens the key list (keylistmenu.hpp) once for every press, F9 by default (item 162) */
    HOTKEY_KEY_LIST,
    /* records a custom building set / blueprint (buildingsets.hpp), F10 by default (item 191) */
    HOTKEY_BUILDING_SET,
    /* switches watching the computer turns once for every press, F11 by default (item 200) */
    HOTKEY_WATCH_AI,
    /* switches the fast computer turns once for every press, Insert by default (item 201) */
    HOTKEY_FAST_AI,
    /* switches the Paths button once for every press, or while the key is held; ` by default */
    HOTKEY_PATHS_TOGGLE,
    /* opens and closes the events panel (eventspanel.hpp) once for every press, Home by default */
    HOTKEY_EVENTS_PANEL,
    HOTKEY_COUNT
};

[[nodiscard]] const char* Hotkeys_GetSettingKey(int32_t action);
[[nodiscard]] const char* Hotkeys_GetActionName(int32_t action);

/* the key of \p action from the settings */
[[nodiscard]] int32_t Hotkeys_GetKey(int32_t action);
void Hotkeys_SetKey(int32_t action, int32_t scancode);

/* Rereads the keys from the settings. */
void Hotkeys_Reload();

/* Whether the key of \p action is held or on. */
[[nodiscard]] bool Hotkeys_IsActive(int32_t action);

/* Whether the key of \p action was held or on when the input that get_input() returned last arrived. */
[[nodiscard]] bool Hotkeys_IsActiveAtInput(int32_t action);

/* The right one of Shift, Ctrl and Alt is stored as the left one, both work the same. */
[[nodiscard]] int32_t Hotkeys_Normalize(int32_t scancode);

/* Whether the player may assign the key, it must not be one the game reacts to on the map. */
[[nodiscard]] bool Hotkeys_IsAllowed(int32_t scancode);

/* the name of the key for the screen, "None" for 0 */
[[nodiscard]] std::string Hotkeys_GetKeyName(int32_t scancode);

#endif /* HOTKEYS_HPP */
