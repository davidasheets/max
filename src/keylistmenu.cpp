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

#include "keylistmenu.hpp"

#include <algorithm>
#include <cctype>
#include <memory>
#include <new>

#include "button.hpp"
#include "cursor.hpp"
#include "fonts.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "hotkeys.hpp"
#include "input.h"
#include "mouse.h"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "remote.hpp"
#include "buildhotkeys.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the PREFSPIC frame of the preferences: the list, a scroll bar right of it, and the Done button. */
constexpr int32_t KeyList_Left{30};
constexpr int32_t KeyList_ListUly{48};
constexpr int32_t KeyList_RowHeight{18};
constexpr int32_t KeyList_RowCount{17};
constexpr int32_t KeyList_ScrollWidth{20};
constexpr int32_t KeyList_ScrollGap{6};
constexpr int32_t KeyList_KeyColumn{0};
constexpr int32_t KeyList_ButtonsUly{383};
constexpr int32_t KeyList_LabelIndent{8};
/* the scroll bar is as wide as the arrow buttons, its track is the part between them */
constexpr int32_t KeyList_TrackWidth{6};
constexpr int32_t KeyList_WheelRows{3};

constexpr int32_t KEY_LIST_KEY_DONE{1000};
constexpr int32_t KEY_LIST_KEY_UP{1001};
constexpr int32_t KEY_LIST_KEY_DOWN{1002};

KeyListEntry KeyList_Header(const char* label) { return {true, label, ""}; }

KeyListEntry KeyList_Fixed(const char* label, const char* key) { return {false, label, key}; }

/* a quick action key of the Controls dialog: a letter, or None when it is not set or its switch is off */
std::string KeyList_GetQuickKey(const char* setting, const char* switch_setting) {
    const int32_t key = ResourceManager_GetSettings()->GetNumericValue(setting);

    if (key <= 0 || key >= 256 || ResourceManager_GetSettings()->GetNumericValue(switch_setting, 1) == 0) {
        return _(d761);
    }

    return std::string(1, static_cast<char>(std::toupper(key)));
}

std::string KeyList_GetHotkey(int32_t action) { return Hotkeys_GetKeyName(Hotkeys_GetKey(action)); }

/* the key held with a digit, None when it is not set */
std::string KeyList_GetGroupKey(int32_t action) {
    return Hotkeys_GetKey(action) == 0 ? std::string(_(d761)) : KeyList_GetHotkey(action) + " + 1-9";
}

class KeyListMenu : public Window {
    WindowInfo window;
    bool in_game;
    std::vector<KeyListEntry> entries;
    int32_t first_row{0};
    int32_t list_width{0};
    int32_t key_ulx{0};
    Button* button_done{nullptr};
    Button* button_up{nullptr};
    Button* button_down{nullptr};
    std::unique_ptr<uint8_t[]> list_background;
    bool exit_menu{false};

    [[nodiscard]] int32_t GetMaxFirstRow() const {
        return std::max(0, static_cast<int32_t>(entries.size()) - KeyList_RowCount);
    }

    void Scroll(int32_t rows);
    void DrawList();

public:
    explicit KeyListMenu(bool in_game);
    ~KeyListMenu() override;

    void Run();
};

KeyListMenu::KeyListMenu(bool in_game)
    : Window(PREFSPIC, GameManager_GetDialogWindowCenterMode()), in_game(in_game), entries(KeyListMenu_GetEntries()) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(decc), 108, 12, 184, 17, COLOR_GREEN, true, true);

    auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(BLDUP__U));
    const int32_t arrow_width = arrow ? arrow->width : KeyList_ScrollWidth;
    const int32_t arrow_height = arrow ? arrow->height : KeyList_ScrollWidth;
    const int32_t right = window.width - KeyList_Left;
    const int32_t scroll_ulx = right - arrow_width;
    const int32_t list_height = KeyList_RowCount * KeyList_RowHeight;

    list_width = scroll_ulx - KeyList_ScrollGap - KeyList_Left;
    key_ulx = KeyList_Left + (list_width * 55) / 100 + KeyList_KeyColumn;

    list_background = std::make_unique<uint8_t[]>(list_width * list_height);

    buf_to_buf(&window.buffer[KeyList_ListUly * window.width + KeyList_Left], list_width, list_height, window.width,
               list_background.get(), list_width);

    /* the track of the scroll bar between the arrows, drawn by DrawList() */
    button_up = new (std::nothrow) Button(BLDUP__U, BLDUP__D, scroll_ulx, KeyList_ListUly);
    button_up->SetRValue(KEY_LIST_KEY_UP);
    button_up->SetPValue(GNW_INPUT_PRESS + KEY_LIST_KEY_UP);
    button_up->SetSfx(KCARG0);
    button_up->RegisterButton(window.id);

    button_down =
        new (std::nothrow) Button(BLDDWN_U, BLDDWN_D, scroll_ulx, KeyList_ListUly + list_height - arrow_height);
    button_down->SetRValue(KEY_LIST_KEY_DOWN);
    button_down->SetPValue(GNW_INPUT_PRESS + KEY_LIST_KEY_DOWN);
    button_down->SetSfx(KCARG0);
    button_down->RegisterButton(window.id);

    button_done = new (std::nothrow) Button(PRFDNE_U, PRFDNE_D, 215, KeyList_ButtonsUly);
    button_done->SetCaption(_(6907));
    button_done->SetRValue(KEY_LIST_KEY_DONE);
    button_done->SetPValue(GNW_INPUT_PRESS + KEY_LIST_KEY_DONE);
    button_done->SetSfx(NDONE0);
    button_done->RegisterButton(window.id);

    DrawList();
}

KeyListMenu::~KeyListMenu() {
    delete button_done;
    delete button_up;
    delete button_down;

    MouseEvent::Clear();
}

void KeyListMenu::Scroll(int32_t rows) {
    const int32_t row = std::clamp(first_row + rows, 0, GetMaxFirstRow());

    if (row != first_row) {
        first_row = row;

        DrawList();
    }
}

void KeyListMenu::DrawList() {
    const int32_t list_height = KeyList_RowCount * KeyList_RowHeight;

    buf_to_buf(list_background.get(), list_width, list_height, list_width,
               &window.buffer[KeyList_ListUly * window.width + KeyList_Left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);

    for (int32_t i = 0; i < KeyList_RowCount; ++i) {
        const int32_t index = first_row + i;

        if (index >= static_cast<int32_t>(entries.size())) {
            break;
        }

        const KeyListEntry& entry = entries[index];
        const int32_t uly = KeyList_ListUly + i * KeyList_RowHeight;

        if (entry.is_header) {
            Text_TextBox(window.buffer, window.width, entry.label.c_str(), KeyList_Left, uly, list_width,
                         KeyList_RowHeight, COLOR_YELLOW, false);

        } else {
            Text_TextBox(window.buffer, window.width, entry.label.c_str(), KeyList_Left + KeyList_LabelIndent, uly,
                         key_ulx - KeyList_Left - KeyList_LabelIndent - 4, KeyList_RowHeight, GNW_TEXT_OUTLINE | 0xFF,
                         false);
            Text_TextBox(window.buffer, window.width, entry.key.c_str(), key_ulx, uly,
                         KeyList_Left + list_width - key_ulx, KeyList_RowHeight, 0xA2, false);
        }
    }

    /* the scroll bar: a track between the arrows with a thumb that shows where the visible rows are */
    {
        auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(BLDUP__U));
        const int32_t arrow_width = arrow ? arrow->width : KeyList_ScrollWidth;
        const int32_t arrow_height = arrow ? arrow->height : KeyList_ScrollWidth;
        const int32_t track_ulx = window.width - KeyList_Left - arrow_width + (arrow_width - KeyList_TrackWidth) / 2;
        const int32_t track_uly = KeyList_ListUly + arrow_height + 2;
        const int32_t track_height = list_height - 2 * arrow_height - 4;
        const int32_t count = static_cast<int32_t>(entries.size());

        buf_fill(&window.buffer[track_uly * window.width + track_ulx], KeyList_TrackWidth, track_height, window.width,
                 COLOR_BLACK);

        if (count > KeyList_RowCount && track_height > 0) {
            const int32_t thumb_height = std::max(8, (track_height * KeyList_RowCount) / count);
            const int32_t thumb_uly =
                track_uly + ((track_height - thumb_height) * first_row) / std::max(1, GetMaxFirstRow());

            buf_fill(&window.buffer[thumb_uly * window.width + track_ulx], KeyList_TrackWidth, thumb_height,
                     window.width, COLOR_ROMAN_SILVER);
        }
    }

    win_draw_rect(window.id, &window.window);
}

void KeyListMenu::Run() {
    bool event_release = false;

    MouseWheel_Reset();

    while (!exit_menu) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (in_game && Remote_IsNetworkGame) {
            if (GameManager_RequestMenuExit) {
                key = KEY_LIST_KEY_DONE;
            }

            GameManager_ProcessState(true);
        }

        const int32_t notches = MouseWheel_TakeNotches();

        if (notches != 0 && MouseWheel_IsOver(ulx, uly, width, height)) {
            Scroll(-notches * KeyList_WheelRows);
            MouseWheel_Reset();
        }

        if (key >= GNW_INPUT_PRESS) {
            const int32_t value = key - GNW_INPUT_PRESS;

            if (!event_release) {
                if (value == KEY_LIST_KEY_DONE) {
                    button_done->PlaySound();
                } else if (value == KEY_LIST_KEY_UP) {
                    button_up->PlaySound();
                } else if (value == KEY_LIST_KEY_DOWN) {
                    button_down->PlaySound();
                }
            }

            event_release = true;

            continue;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN:
            case GNW_KB_KEY_ESCAPE:
            case KEY_LIST_KEY_DONE: {
                exit_menu = true;
            } break;

            case GNW_KB_KEY_UP:
            case KEY_LIST_KEY_UP: {
                Scroll(-1);
            } break;

            case GNW_KB_KEY_DOWN:
            case KEY_LIST_KEY_DOWN: {
                Scroll(1);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                Scroll(-(KeyList_RowCount - 1));
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                Scroll(KeyList_RowCount - 1);
            } break;

            case GNW_KB_KEY_HOME: {
                Scroll(-GetMaxFirstRow());
            } break;

            case GNW_KB_KEY_END: {
                Scroll(GetMaxFirstRow());
            } break;

            default:
                break;
        }
    }

    MouseWheel_Reset();
}

}  // namespace

std::vector<KeyListEntry> KeyListMenu_GetEntries() {
    std::vector<KeyListEntry> entries;

    /* the keys of the original game that cannot be changed, see GameManager_ProcessKey() */
    entries.push_back(KeyList_Header(_(decd)));
    entries.push_back(KeyList_Fixed(_(ded0), _(ded1)));
    entries.push_back(KeyList_Fixed(_(ded2), "= / Keypad +"));
    entries.push_back(KeyList_Fixed(_(ded3), "Keypad -"));
    entries.push_back(KeyList_Fixed(_(ded4), "F"));
    entries.push_back(KeyList_Fixed(_(ded5), "G"));
    entries.push_back(KeyList_Fixed(_(ded6), "F1"));
    entries.push_back(KeyList_Fixed(_(ded7), "F5 - F8"));
    entries.push_back(KeyList_Fixed(_(ded8), "Alt + F5 - F8"));

    entries.push_back(KeyList_Header(_(dece)));
    entries.push_back(KeyList_Fixed(_(ded9), "Enter"));
    entries.push_back(KeyList_Fixed(_(deda), "Alt + F"));
    entries.push_back(KeyList_Fixed(_(dedb), "Alt + S"));
    entries.push_back(KeyList_Fixed(_(dedc), "Alt + L"));
    entries.push_back(KeyList_Fixed(_(dedd), "Alt + P"));
    entries.push_back(KeyList_Fixed(_(dede), "Alt + X"));
    entries.push_back(KeyList_Fixed(_(dedf), "Shift + /"));
    /* the keys of the Keys dialog: what the settings say now */
    entries.push_back(KeyList_Fixed(_(dec8), KeyList_GetHotkey(HOTKEY_KEY_LIST).c_str()));
    entries.push_back(KeyList_Fixed(_(de16), KeyList_GetHotkey(HOTKEY_BUG_REPORT).c_str()));
    entries.push_back(KeyList_Fixed(_(df2f), KeyList_GetHotkey(HOTKEY_WATCH_AI).c_str()));
    entries.push_back(KeyList_Fixed(_(df31), KeyList_GetHotkey(HOTKEY_FAST_AI).c_str()));

    entries.push_back(KeyList_Header(_(decf)));
    entries.push_back(KeyList_Fixed(_(dee0), _(dee1)));
    entries.push_back(KeyList_Fixed(_(d834), KeyList_GetQuickKey("key_fill", "quick_fill_empty").c_str()));
    entries.push_back(KeyList_Fixed(_(d836), KeyList_GetQuickKey("key_empty", "quick_fill_empty").c_str()));
    entries.push_back(KeyList_Fixed(_(d83a), KeyList_GetQuickKey("key_repeat_build", "quick_repeat_build").c_str()));
    entries.push_back(KeyList_Fixed(_(df7c), KeyList_GetQuickKey("key_clone_build", "quick_clone_build").c_str()));
    entries.push_back(KeyList_Fixed(_(de5a), KeyList_GetGroupKey(HOTKEY_GROUP_STORE).c_str()));
    entries.push_back(KeyList_Fixed(_(de5b), KeyList_GetGroupKey(HOTKEY_GROUP_SELECT).c_str()));
    entries.push_back(KeyList_Fixed(_(dee2), _(dee3)));

    if (ResourceManager_GetSettings()->GetNumericValue("map_middle_drag") != 0) {
        entries.push_back(KeyList_Fixed(_(df86), _(df88)));
    }

    /* item 243: the build hotkeys set in the build menus */
    if (BuildHotkeys_IsOn() && !BuildHotkeys_Get().empty()) {
        entries.push_back(KeyList_Header(_(e24f)));

        for (const BuildHotkey& hotkey : BuildHotkeys_Get()) {
            entries.push_back({false, BuildHotkeys_GetUnitName(hotkey),
                               BuildHotkeys_GetKeyName(hotkey.key) + " (" + BuildHotkeys_GetHowName(hotkey) + ")"});
        }
    }

    entries.push_back(KeyList_Header(_(de05)));

    for (const int32_t action :
         {HOTKEY_OWN_GROUND_RANGE, HOTKEY_OWN_AIR_RANGE, HOTKEY_OWN_SCAN_RANGE, HOTKEY_ENEMY_GROUND_RANGE,
          HOTKEY_ENEMY_AIR_RANGE, HOTKEY_ENEMY_SCAN_RANGE, HOTKEY_SURVEY_TOGGLE, HOTKEY_PATHS_TOGGLE,
          HOTKEY_EVENTS_PANEL}) {
        entries.push_back(KeyList_Fixed(Hotkeys_GetActionName(action), KeyList_GetHotkey(action).c_str()));
    }

    return entries;
}

bool KeyListMenu_IsAvailable() { return ResourceManager_GetSettings()->GetNumericValue("key_reference", 1) != 0; }

void KeyListMenu_Menu(bool in_game) {
    KeyListMenu menu(in_game);

    menu.Run();
}
