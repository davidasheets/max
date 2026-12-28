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

#include <algorithm>
#include <array>

#include "input.h"
#include "resource_manager.hpp"
#include "settings.hpp"

static const char* const Hotkeys_SettingKeys[HOTKEY_COUNT] = {
    "hotkey_own_ground_range", "hotkey_own_air_range",    "hotkey_own_scan_range", "hotkey_enemy_ground_range",
    "hotkey_enemy_air_range",  "hotkey_enemy_scan_range", "hotkey_survey_toggle",  "hotkey_bug_report",
    "hotkey_group_store",      "hotkey_group_select",     "hotkey_key_list",       "hotkey_building_set",
    "hotkey_watch_ai",         "hotkey_fast_ai",          "hotkey_paths_toggle",
    "hotkey_events_panel",
};

static std::array<int32_t, HOTKEY_COUNT> Hotkeys_Keys;
static bool Hotkeys_Loaded;

const char* Hotkeys_GetSettingKey(int32_t action) {
    return Hotkeys_SettingKeys[std::clamp(action, 0, HOTKEY_COUNT - 1)];
}

const char* Hotkeys_GetActionName(int32_t action) {
    switch (action) {
        case HOTKEY_OWN_GROUND_RANGE:
            return _(d75a);
        case HOTKEY_OWN_AIR_RANGE:
            return _(d75b);
        case HOTKEY_OWN_SCAN_RANGE:
            return _(d75c);
        case HOTKEY_ENEMY_GROUND_RANGE:
            return _(d75d);
        case HOTKEY_ENEMY_AIR_RANGE:
            return _(d75e);
        case HOTKEY_ENEMY_SCAN_RANGE:
            return _(d75f);
        case HOTKEY_SURVEY_TOGGLE:
            return _(d760);
        case HOTKEY_BUG_REPORT:
            return _(de16);
        case HOTKEY_GROUP_STORE:
            return _(de5a);
        case HOTKEY_GROUP_SELECT:
            return _(de5b);
        case HOTKEY_KEY_LIST:
            return _(dec8);
        case HOTKEY_BUILDING_SET:
            return _(df15);
        case HOTKEY_WATCH_AI:
            return _(df2f);
        case HOTKEY_FAST_AI:
            return _(df31);
        case HOTKEY_PATHS_TOGGLE:
            return _(e2b2);
        case HOTKEY_EVENTS_PANEL:
            return _(e304);
        default:
            return "";
    }
}

void Hotkeys_Reload() {
    for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
        const int32_t scancode = ResourceManager_GetSettings()->GetNumericValue(Hotkeys_SettingKeys[action]);

        Hotkeys_Keys[action] = Hotkeys_IsAllowed(scancode) ? Hotkeys_Normalize(scancode) : 0;
    }

    Hotkeys_Loaded = true;
}

int32_t Hotkeys_GetKey(int32_t action) {
    if (!Hotkeys_Loaded) {
        Hotkeys_Reload();
    }

    return Hotkeys_Keys[std::clamp(action, 0, HOTKEY_COUNT - 1)];
}

void Hotkeys_SetKey(int32_t action, int32_t scancode) {
    scancode = Hotkeys_IsAllowed(scancode) ? Hotkeys_Normalize(scancode) : 0;

    ResourceManager_GetSettings()->SetNumericValue(Hotkeys_GetSettingKey(action), scancode);

    Hotkeys_Reload();
}

static bool Hotkeys_IsKeyActive(int32_t scancode, bool at_input) {
    switch (scancode) {
        case SDL_SCANCODE_UNKNOWN:
            return false;

        case SDL_SCANCODE_LSHIFT:
            return at_input ? input_is_shift_pressed_at_input() : input_is_shift_pressed();

        case SDL_SCANCODE_LCTRL:
            return at_input ? input_is_ctrl_pressed_at_input() : input_is_ctrl_pressed();

        case SDL_SCANCODE_LALT:
            return at_input ? input_is_alt_pressed_at_input() : input_is_alt_pressed();

        case SDL_SCANCODE_CAPSLOCK:
            return (SDL_GetModState() & SDL_KMOD_CAPS) != 0;

        case SDL_SCANCODE_NUMLOCKCLEAR:
            return (SDL_GetModState() & SDL_KMOD_NUM) != 0;

        case SDL_SCANCODE_SCROLLLOCK:
            return (SDL_GetModState() & SDL_KMOD_SCROLL) != 0;

        default:
            return at_input ? input_is_scancode_pressed_at_input(scancode) : input_is_scancode_pressed(scancode);
    }
}

bool Hotkeys_IsActive(int32_t action) { return Hotkeys_IsKeyActive(Hotkeys_GetKey(action), false); }

bool Hotkeys_IsActiveAtInput(int32_t action) { return Hotkeys_IsKeyActive(Hotkeys_GetKey(action), true); }

int32_t Hotkeys_Normalize(int32_t scancode) {
    switch (scancode) {
        case SDL_SCANCODE_RSHIFT:
            return SDL_SCANCODE_LSHIFT;

        case SDL_SCANCODE_RCTRL:
            return SDL_SCANCODE_LCTRL;

        case SDL_SCANCODE_RALT:
            return SDL_SCANCODE_LALT;

        default:
            return scancode;
    }
}

bool Hotkeys_IsAllowed(int32_t scancode) {
    if (scancode <= SDL_SCANCODE_UNKNOWN || scancode >= SDL_SCANCODE_COUNT) {
        /* 0 is no key, which is always fine */
        return scancode == SDL_SCANCODE_UNKNOWN;
    }

    /* letters (unit menu shortcuts) and digits (unit menu positions, groups) */
    if ((scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z) ||
        (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0)) {
        return false;
    }

    /* the keypad scrolls the map and zooms, and its digits stand in for the arrows */
    if (scancode >= SDL_SCANCODE_KP_DIVIDE && scancode <= SDL_SCANCODE_KP_PERIOD) {
        return scancode == SDL_SCANCODE_KP_DIVIDE || scancode == SDL_SCANCODE_KP_MULTIPLY;
    }

    switch (scancode) {
        /* dialogs, end of turn, chat, cheats, zoom and help */
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_BACKSPACE:
        case SDL_SCANCODE_SPACE:
        case SDL_SCANCODE_EQUALS:
        case SDL_SCANCODE_LEFTBRACKET:
        case SDL_SCANCODE_SLASH:
        /* map scrolling */
        case SDL_SCANCODE_UP:
        case SDL_SCANCODE_DOWN:
        case SDL_SCANCODE_LEFT:
        case SDL_SCANCODE_RIGHT:
        /* help, saved positions and quitting network games */
        case SDL_SCANCODE_F1:
        case SDL_SCANCODE_F2:
        case SDL_SCANCODE_F3:
        case SDL_SCANCODE_F4:
        case SDL_SCANCODE_F5:
        case SDL_SCANCODE_F6:
        case SDL_SCANCODE_F7:
        case SDL_SCANCODE_F8:
        case SDL_SCANCODE_F10:
        /* keys the operating system takes */
        case SDL_SCANCODE_LGUI:
        case SDL_SCANCODE_RGUI:
        case SDL_SCANCODE_APPLICATION:
        case SDL_SCANCODE_PRINTSCREEN: {
            return false;
        }

        default: {
            return true;
        }
    }
}

std::string Hotkeys_GetKeyName(int32_t scancode) {
    switch (Hotkeys_Normalize(scancode)) {
        case SDL_SCANCODE_UNKNOWN:
            return _(d761);

        case SDL_SCANCODE_LSHIFT:
            return "Shift";

        case SDL_SCANCODE_LCTRL:
            return "Ctrl";

        case SDL_SCANCODE_LALT:
            return "Alt";

        default: {
            const char* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode));

            return (name && *name) ? std::string(name) : std::string(_(d761));
        }
    }
}
