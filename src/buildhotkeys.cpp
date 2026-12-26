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

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>

#include "game_manager.hpp"
#include "input.h"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "units_manager.hpp"

namespace {

constexpr const char* BuildHotkeys_SettingKey = "build_hotkeys";
constexpr const char* BuildHotkeys_ClearKey = "build_hotkeys_clear";

std::vector<BuildHotkey> BuildHotkeys_List;
/* the setting the list was read from, to see a change made by the Keys dialog */
std::string BuildHotkeys_ReadFrom;
bool BuildHotkeys_IsRead{false};

/* the letters of Alt + letter, by the key get_input() gives */
struct AltLetter {
    int32_t key;
    char letter;
};

constexpr AltLetter BuildHotkeys_AltLetters[] = {
    {GNW_KB_KEY_LALT_Q, 'Q'}, {GNW_KB_KEY_LALT_W, 'W'}, {GNW_KB_KEY_LALT_E, 'E'}, {GNW_KB_KEY_LALT_R, 'R'},
    {GNW_KB_KEY_LALT_T, 'T'}, {GNW_KB_KEY_LALT_Y, 'Y'}, {GNW_KB_KEY_LALT_U, 'U'}, {GNW_KB_KEY_LALT_I, 'I'},
    {GNW_KB_KEY_LALT_O, 'O'}, {GNW_KB_KEY_LALT_P, 'P'}, {GNW_KB_KEY_LALT_A, 'A'}, {GNW_KB_KEY_LALT_S, 'S'},
    {GNW_KB_KEY_LALT_D, 'D'}, {GNW_KB_KEY_LALT_F, 'F'}, {GNW_KB_KEY_LALT_G, 'G'}, {GNW_KB_KEY_LALT_H, 'H'},
    {GNW_KB_KEY_LALT_J, 'J'}, {GNW_KB_KEY_LALT_K, 'K'}, {GNW_KB_KEY_LALT_L, 'L'}, {GNW_KB_KEY_LALT_Z, 'Z'},
    {GNW_KB_KEY_LALT_X, 'X'}, {GNW_KB_KEY_LALT_C, 'C'}, {GNW_KB_KEY_LALT_V, 'V'}, {GNW_KB_KEY_LALT_B, 'B'},
    {GNW_KB_KEY_LALT_N, 'N'}, {GNW_KB_KEY_LALT_M, 'M'}};

/* Alt with these letters does something on the map (GameManager_ProcessKey): files, save, load, pause, quit, ... */
constexpr char BuildHotkeys_UsedAltLetters[] = "FLPSZXTD";

char BuildHotkeys_GetAltLetter(int32_t key) {
    for (const AltLetter& alt : BuildHotkeys_AltLetters) {
        if (alt.key == key) {
            return alt.letter;
        }
    }

    return '\0';
}

bool BuildHotkeys_IsValidRate(int32_t rate) { return rate == 1 || rate == 2 || rate == 4; }

/* a key kept in the setting: a letter, Alt + letter or a number key with its modifier */
bool BuildHotkeys_IsStoredKey(int32_t key) {
    if (key >= BUILD_HOTKEY_DIGIT_BASE && key < BUILD_HOTKEY_DIGIT_BASE + 64) {
        return (key - BUILD_HOTKEY_DIGIT_BASE) % 16 < 10;
    }

    return (key >= 'A' && key <= 'Z') || BuildHotkeys_GetAltLetter(key) != '\0';
}

void BuildHotkeys_Write() {
    nlohmann::json list = nlohmann::json::array();

    for (const BuildHotkey& hotkey : BuildHotkeys_List) {
        list.push_back({{"key", hotkey.key},
                        {"unit", ResourceManager_GetResourceID(hotkey.unit_type)},
                        {"road_bridge", hotkey.road_bridge},
                        {"mode", hotkey.build_mode},
                        {"rate", hotkey.build_rate}});
    }

    BuildHotkeys_ReadFrom = list.dump();

    ResourceManager_GetSettings()->SetStringValue(BuildHotkeys_SettingKey, BuildHotkeys_ReadFrom);
    (void)ResourceManager_GetSettings()->Save();
}

void BuildHotkeys_Read() {
    const auto settings = ResourceManager_GetSettings();

    /* the switch of the Keys dialog that clears them all */
    if (settings->GetNumericValue(BuildHotkeys_ClearKey, 0) != 0) {
        settings->SetNumericValue(BuildHotkeys_ClearKey, 0);
        BuildHotkeys_List.clear();
        BuildHotkeys_IsRead = true;
        BuildHotkeys_Write();

        return;
    }

    const std::string text = settings->GetStringValue(BuildHotkeys_SettingKey, "[]");

    if (BuildHotkeys_IsRead && text == BuildHotkeys_ReadFrom) {
        return;
    }

    BuildHotkeys_IsRead = true;
    BuildHotkeys_ReadFrom = text;
    BuildHotkeys_List.clear();

    const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);

    if (!list.is_array()) {
        return;
    }

    for (const auto& item : list) {
        if (!item.is_object() || !item.contains("key") || !item.contains("unit")) {
            continue;
        }

        BuildHotkey hotkey;

        hotkey.key = item.value("key", 0);
        hotkey.unit_type = ResourceManager_GetResourceID(item.value("unit", std::string()));
        hotkey.road_bridge = item.value("road_bridge", false);
        hotkey.build_mode = std::clamp(item.value("mode", 0), 0, 2);
        hotkey.build_rate = item.value("rate", 1);

        if (hotkey.unit_type == INVALID_ID || !BuildHotkeys_IsValidRate(hotkey.build_rate) ||
            !BuildHotkeys_IsStoredKey(hotkey.key) ||
            std::any_of(BuildHotkeys_List.begin(), BuildHotkeys_List.end(),
                        [&hotkey](const BuildHotkey& other) { return other.key == hotkey.key; })) {
            continue;
        }

        BuildHotkeys_List.push_back(hotkey);
    }
}

}  // namespace

bool BuildHotkeys_IsOn() { return ResourceManager_GetSettings()->GetNumericValue("build_hotkeys_on", 1) != 0; }

const std::vector<BuildHotkey>& BuildHotkeys_Get() {
    BuildHotkeys_Read();

    return BuildHotkeys_List;
}

/* the digit of a key press with a number key, -1 if it is none: the digit itself, Ctrl + 1 to 7 have codes of their
 * own and Shift + digit delivers the shifted character (US layout, as the control groups read it)
 */
static int32_t BuildHotkeys_GetDigit(int32_t key, bool is_shift) {
    if (key >= '0' && key <= '9') {
        return key - '0';
    }

    if (key >= GNW_KB_KEY_CTRL_1 && key <= GNW_KB_KEY_CTRL_7) {
        return key - GNW_KB_KEY_CTRL_1 + 1;
    }

    if (is_shift) {
        constexpr char shifted[] = ")!@#$%^&*(";

        for (int32_t digit = 0; digit < 10; ++digit) {
            if (key == shifted[digit]) {
                return digit;
            }
        }
    }

    return -1;
}

int32_t BuildHotkeys_NormalizeKey(int32_t key) {
    const bool is_shift = input_is_shift_pressed_at_input();
    const int32_t digit = BuildHotkeys_GetDigit(key, is_shift);

    if (digit >= 0) {
        /* item 243: the number keys alone or with Shift, Alt or Ctrl */
        int32_t modifier = BUILD_HOTKEY_MODIFIER_NONE;

        if ((key >= GNW_KB_KEY_CTRL_1 && key <= GNW_KB_KEY_CTRL_7) || input_is_ctrl_pressed_at_input()) {
            modifier = BUILD_HOTKEY_MODIFIER_CTRL;

        } else if (input_is_alt_pressed_at_input()) {
            modifier = BUILD_HOTKEY_MODIFIER_ALT;

        } else if (is_shift) {
            modifier = BUILD_HOTKEY_MODIFIER_SHIFT;
        }

        return BUILD_HOTKEY_DIGIT_BASE + modifier * 16 + digit;
    }

    if (key >= 'a' && key <= 'z') {
        return key - 'a' + 'A';
    }

    if (key >= 'A' && key <= 'Z') {
        return key;
    }

    return BuildHotkeys_GetAltLetter(key) != '\0' ? key : 0;
}

bool BuildHotkeys_IsDigitKey(int32_t key) { return key >= BUILD_HOTKEY_DIGIT_BASE && key < BUILD_HOTKEY_DIGIT_BASE + 64; }

std::string BuildHotkeys_CheckKey(int32_t key) {
    char text[160];

    /* the number keys are taken from the unit menu buttons and the control groups while they build */
    if (BuildHotkeys_IsDigitKey(key)) {
        return {};
    }


    SDL_snprintf(text, sizeof(text), _(e24b), BuildHotkeys_GetKeyName(key).c_str());

    if (key >= 'A' && key <= 'Z') {
        const auto settings = ResourceManager_GetSettings();
        const auto is_quick_key = [&settings, key](const char* setting, const char* switch_setting) {
            return settings->GetNumericValue(switch_setting, 1) != 0 &&
                   std::toupper(settings->GetNumericValue(setting)) == key;
        };

        if (!GameManager_IsQuickKeyAvailable(key) || is_quick_key("key_fill", "quick_fill_empty") ||
            is_quick_key("key_empty", "quick_fill_empty") || is_quick_key("key_repeat_build", "quick_repeat_build") ||
            is_quick_key("key_ignore", "key_ignore") || is_quick_key("key_clone_build", "quick_clone_build")) {
            return text;
        }

        return {};
    }

    const char letter = BuildHotkeys_GetAltLetter(key);

    if (letter == '\0' || SDL_strchr(BuildHotkeys_UsedAltLetters, letter)) {
        return text;
    }

    return {};
}

void BuildHotkeys_Assign(const BuildHotkey& hotkey) {
    BuildHotkeys_Read();

    std::erase_if(BuildHotkeys_List, [&hotkey](const BuildHotkey& other) {
        return other.key == hotkey.key ||
               (other.unit_type == hotkey.unit_type && other.road_bridge == hotkey.road_bridge &&
                other.build_mode == hotkey.build_mode && other.build_rate == hotkey.build_rate);
    });

    BuildHotkeys_List.push_back(hotkey);

    BuildHotkeys_Write();
}

int32_t BuildHotkeys_Remove(ResourceID unit_type, bool road_bridge, int32_t build_mode, int32_t build_rate) {
    BuildHotkeys_Read();

    const auto count = std::erase_if(BuildHotkeys_List, [=](const BuildHotkey& other) {
        return other.unit_type == unit_type && other.road_bridge == road_bridge && other.build_mode == build_mode &&
               other.build_rate == build_rate;
    });

    if (count > 0) {
        BuildHotkeys_Write();
    }

    return static_cast<int32_t>(count);
}

const BuildHotkey* BuildHotkeys_Find(int32_t key) {
    BuildHotkeys_Read();

    for (const BuildHotkey& hotkey : BuildHotkeys_List) {
        if (hotkey.key == key) {
            return &hotkey;
        }
    }

    return nullptr;
}

std::string BuildHotkeys_GetKeyName(int32_t key) {
    if (BuildHotkeys_IsDigitKey(key)) {
        const int32_t offset = key - BUILD_HOTKEY_DIGIT_BASE;
        const char* const modifiers[] = {"", "Shift+", "Alt+", "Ctrl+"};

        return std::string(modifiers[std::clamp(offset / 16, 0, 3)]) + static_cast<char>('0' + offset % 16);
    }

    if (key >= 'A' && key <= 'Z') {
        return std::string(1, static_cast<char>(key));
    }

    const char letter = BuildHotkeys_GetAltLetter(key);

    return letter != '\0' ? std::string("Alt+") + letter : std::string("?");
}

std::string BuildHotkeys_GetHowName(const BuildHotkey& hotkey) {
    const char* const modes[] = {_(11a6), _(62fa), _(d7a9)};

    return std::string(modes[std::clamp(hotkey.build_mode, 0, 2)]) + ", x" + std::to_string(hotkey.build_rate);
}

std::string BuildHotkeys_GetUnitName(const BuildHotkey& hotkey) {
    return hotkey.road_bridge ? std::string(_(df0d))
                              : std::string(ResourceManager_GetUnit(hotkey.unit_type).GetSingularName());
}

std::string BuildHotkeys_GetBuildName(const BuildHotkey& hotkey) {
    return BuildHotkeys_GetUnitName(hotkey) + " (" + BuildHotkeys_GetHowName(hotkey) + ")";
}

std::string BuildHotkeys_DescribeKeysOf(ResourceID unit_type, bool road_bridge) {
    std::string text;

    for (const BuildHotkey& hotkey : BuildHotkeys_Get()) {
        if (hotkey.unit_type == unit_type && hotkey.road_bridge == road_bridge) {
            if (!text.empty()) {
                text += ", ";
            }

            text += BuildHotkeys_GetKeyName(hotkey.key) + " (" + BuildHotkeys_GetHowName(hotkey) + ")";
        }
    }

    return text;
}
