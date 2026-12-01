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

#include "morepreferencesmenu.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <new>
#include <vector>

#include "aisettingsmenu.hpp"
#include "button.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "input.h"
#include "keylistmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "mouseevent.hpp"
#include "remote.hpp"
#include "repairupgrade.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the PREFSPIC frame of the preferences: the buttons of the dialogs with a title, and a description at
 * the bottom.
 */
constexpr int32_t MorePreferences_Left{25};
constexpr int32_t MorePreferences_OptionsUly{140};
constexpr int32_t MorePreferences_InfoUly{345};
constexpr int32_t MorePreferences_InfoHeight{30};
constexpr int32_t MorePreferences_ButtonsUly{383};

/* The buttons of the dialogs: five or six do not fit in a row, so three and two or three are centered in the frame, a
 * button is 100 wide and 30 high. The Key list button (item 162) is the sixth; without it (switch key_reference off)
 * the second row has the Keys and AI buttons only.
 */
constexpr int32_t MorePreferences_OptionCount{6};
constexpr int32_t MorePreferences_OptionWidth{100};
constexpr int32_t MorePreferences_OptionHeight{30};
constexpr int32_t MorePreferences_OptionGap{10};
constexpr int32_t MorePreferences_OptionsFirstRowUly{165};
constexpr int32_t MorePreferences_OptionsSecondRowUly{210};
constexpr int32_t MorePreferences_OptionsFirstRowCount{3};

/* The "Original game" checkbox and its label, centered under the buttons. The mouse over the box or the label shows
 * its description, as a number after the buttons.
 */
constexpr int32_t MorePreferences_OriginalUly{275};
constexpr int32_t MorePreferences_OriginalHeight{24};
constexpr int32_t MorePreferences_OriginalLabelGap{6};
constexpr int32_t MorePreferences_OriginalHover{MorePreferences_OptionCount};

/* key values of the controls, plain integers as they are added to the option numbers */
constexpr int32_t MORE_PREFERENCES_KEY_DONE{1000};
constexpr int32_t MORE_PREFERENCES_KEY_OPTION{1110};
constexpr int32_t MORE_PREFERENCES_KEY_ORIGINAL{1120};

/* the buttons in the order they are shown */
enum MorePreferencesOption : int32_t {
    MORE_PREFERENCES_OPTION_RULES,
    MORE_PREFERENCES_OPTION_DISPLAYS,
    MORE_PREFERENCES_OPTION_CONTROLS,
    MORE_PREFERENCES_OPTION_KEYS,
    MORE_PREFERENCES_OPTION_KEY_LIST,
    MORE_PREFERENCES_OPTION_AI,
};

const char* MorePreferences_GetOptionName(int32_t option) {
    switch (option) {
        case MORE_PREFERENCES_OPTION_RULES:
            return _(d854);
        case MORE_PREFERENCES_OPTION_DISPLAYS:
            return _(de08);
        case MORE_PREFERENCES_OPTION_CONTROLS:
            return _(de09);
        case MORE_PREFERENCES_OPTION_KEYS:
            return _(de0a);
        case MORE_PREFERENCES_OPTION_KEY_LIST:
            return _(dec8);
        default:
            return _(d855);
    }
}

const char* MorePreferences_GetOptionDescription(int32_t option) {
    switch (option) {
        case MorePreferences_OriginalHover:
            return _(de59);
        case MORE_PREFERENCES_OPTION_RULES:
            return _(d869);
        case MORE_PREFERENCES_OPTION_DISPLAYS:
            return _(de0b);
        case MORE_PREFERENCES_OPTION_CONTROLS:
            return _(de0c);
        case MORE_PREFERENCES_OPTION_KEYS:
            return _(de0d);
        case MORE_PREFERENCES_OPTION_KEY_LIST:
            return _(decb);
        default:
            return _(d86a);
    }
}

/* whether the button is there: the Key list button only while the switch key_reference is on */
[[nodiscard]] bool MorePreferences_IsOptionShown(int32_t option) {
    return option != MORE_PREFERENCES_OPTION_KEY_LIST || KeyListMenu_IsAvailable();
}

/* the buttons that are shown, in the order of the options */
[[nodiscard]] int32_t MorePreferences_GetShownCount() {
    int32_t count = 0;

    for (int32_t option = 0; option < MorePreferences_OptionCount; ++option) {
        count += MorePreferences_IsOptionShown(option) ? 1 : 0;
    }

    return count;
}

[[nodiscard]] Rect MorePreferences_GetOptionBounds(int32_t option, int32_t window_width) {
    /* the place of the button among the buttons that are shown */
    int32_t place = 0;

    for (int32_t i = 0; i < option; ++i) {
        place += MorePreferences_IsOptionShown(i) ? 1 : 0;
    }

    const bool first_row = place < MorePreferences_OptionsFirstRowCount;
    const int32_t count = first_row ? MorePreferences_OptionsFirstRowCount
                                    : MorePreferences_GetShownCount() - MorePreferences_OptionsFirstRowCount;
    const int32_t index = first_row ? place : place - MorePreferences_OptionsFirstRowCount;
    const int32_t total = count * MorePreferences_OptionWidth + (count - 1) * MorePreferences_OptionGap;
    const int32_t ulx = (window_width - total) / 2 + index * (MorePreferences_OptionWidth + MorePreferences_OptionGap);
    const int32_t uly = first_row ? MorePreferences_OptionsFirstRowUly : MorePreferences_OptionsSecondRowUly;

    return {ulx, uly, ulx + MorePreferences_OptionWidth, uly + MorePreferences_OptionHeight};
}

/* the hub of the settings dialogs: Rules, Displays, Controls, Keys and AI. Every setting is in one of them, each dialog
 * keeps its values when it is accepted, so there is nothing to keep here, except the checkbox "Original game" that is
 * not in any of the dialogs: it switches the rules of the Rules dialog off without changing them.
 */
class MorePreferencesMenu : public Window {
    WindowInfo window;
    bool in_game;
    Button* button_done{nullptr};
    Button* button_help{nullptr};
    Button* button_original{nullptr};
    /* where the checkbox and its label are, for the mouse */
    Rect original_bounds{0, 0, 0, 0};
    std::array<Button*, MORE_PREFERENCES_OPTION_AI + 1> option_buttons{};
    std::unique_ptr<uint8_t[]> info_background;
    int32_t hover_option{-1};
    bool exit_menu{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx, bool can_disable = false);
    void CreateOriginalGame();
    void ToggleOriginalGame();
    void DrawInfo(const char* text);
    void ProcessHover();

public:
    explicit MorePreferencesMenu(bool in_game);
    ~MorePreferencesMenu() override;

    void Run();
};

MorePreferencesMenu::MorePreferencesMenu(bool in_game)
    : Window(PREFSPIC, GameManager_GetDialogWindowCenterMode()), in_game(in_game) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d756), 108, 12, 184, 17, COLOR_GREEN, true, true);

    /* the title of the buttons */
    Text_TextBox(&window, _(d851), MorePreferences_Left, MorePreferences_OptionsUly, window.width, 20, false, true,
                 Fonts_GoldColor);

    for (int32_t option = 0; option < MorePreferences_OptionCount; ++option) {
        if (!MorePreferences_IsOptionShown(option)) {
            continue;
        }

        const Rect bounds = MorePreferences_GetOptionBounds(option, window.width);
        const bool can_disable = option == MORE_PREFERENCES_OPTION_RULES || option == MORE_PREFERENCES_OPTION_AI;

        option_buttons[option] =
            CreateButton(SBLNK_UP, SBLNK_DN, bounds.ulx, bounds.uly, MorePreferences_GetOptionName(option),
                         MORE_PREFERENCES_KEY_OPTION + option, KCARG0, can_disable);
    }

    /* keep the background of the description, it changes with what the mouse is over */
    const int32_t info_width = window.width - 2 * MorePreferences_Left;

    info_background = std::make_unique<uint8_t[]>(info_width * MorePreferences_InfoHeight);

    buf_to_buf(&window.buffer[MorePreferences_InfoUly * window.width + MorePreferences_Left], info_width,
               MorePreferences_InfoHeight, window.width, info_background.get(), info_width);

    CreateOriginalGame();

    DrawInfo(_(d763));

    button_help =
        CreateButton(PRFHLP_U, PRFHLP_D, 188, MorePreferences_ButtonsUly, nullptr, GNW_KB_KEY_SHIFT_DIVIDE, MBUTT0);
    button_done =
        CreateButton(PRFDNE_U, PRFDNE_D, 215, MorePreferences_ButtonsUly, _(6907), MORE_PREFERENCES_KEY_DONE, NDONE0);

    /* network games play by the rules the host chose, the Rules dialog shows them; there are no computer players */
    if (Remote_IsNetworkGame) {
        option_buttons[MORE_PREFERENCES_OPTION_AI]->Disable(false);
    }

    win_draw_rect(window.id, &window.window);
}

MorePreferencesMenu::~MorePreferencesMenu() {
    delete button_done;
    delete button_help;
    delete button_original;

    for (auto button : option_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* MorePreferencesMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                          int32_t r_value, ResourceID sfx, bool can_disable) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    /* the dimmed look has to be there before the caption is drawn */
    if (can_disable) {
        button->CopyUpDisabled(up);
        button->CopyDownDisabled(down);
    }

    if (caption) {
        button->SetCaption(caption);
    }

    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

/* The checkbox "Original game": every rule of the Rules dialog has the value of the original game while it is on, the
 * choices in the dialog are kept. In a game being played it is a rule of that game, saved with it; otherwise it is the
 * setting that new games take it from. In a network game it is the host's choice, shown dimmed.
 */
void MorePreferencesMenu::CreateOriginalGame() {
    const bool available = !Remote_IsNetworkGame;
    const bool checked =
        in_game ? OriginalGame_IsOn() : ResourceManager_GetSettings()->GetNumericValue("original_game") != 0;

    auto image = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UNCHKED));
    const int32_t box_width = image ? image->width : 20;
    const int32_t box_height = image ? image->height : 20;

    Text_SetFont(GNW_TEXT_FONT_5);

    /* the box and its label are centered together */
    const char* label = _(de58);
    const int32_t label_width = Text_GetWidth(label);
    const int32_t total = box_width + MorePreferences_OriginalLabelGap + label_width;
    const int32_t ulx = std::max(MorePreferences_Left, (window.width - total) / 2);
    const int32_t uly = MorePreferences_OriginalUly + std::max(0, (MorePreferences_OriginalHeight - box_height) / 2);

    original_bounds = {ulx, MorePreferences_OriginalUly, ulx + total,
                       MorePreferences_OriginalUly + MorePreferences_OriginalHeight};

    button_original = new (std::nothrow) Button(UNCHKED, CHECKED, ulx, uly);
    button_original->Copy(window.id);
    button_original->SetFlags(1);
    button_original->SetPValue(MORE_PREFERENCES_KEY_ORIGINAL);
    button_original->SetRValue(MORE_PREFERENCES_KEY_ORIGINAL);
    button_original->SetSfx(MBUTT0);

    /* a disabled box shows the host's choice */
    if (!available) {
        button_original->CopyUpDisabled(checked ? CHECKED : UNCHKED);
        button_original->CopyDownDisabled(checked ? CHECKED : UNCHKED);
    }

    button_original->RegisterButton(window.id);
    button_original->SetRestState(checked);

    Text_TextBox(window.buffer, window.width, label, ulx + box_width + MorePreferences_OriginalLabelGap,
                 MorePreferences_OriginalUly, label_width + 4, MorePreferences_OriginalHeight,
                 available ? COLOR_GREEN : COLOR_ROMAN_SILVER, false, true);

    if (!available) {
        button_original->Disable(false);
    }
}

void MorePreferencesMenu::ToggleOriginalGame() {
    const bool on = win_button_down(button_original->GetId()) != 0;

    if (in_game) {
        OriginalGame_SetOn(on);

    } else {
        ResourceManager_GetSettings()->SetNumericValue("original_game", on ? 1 : 0);
        (void)ResourceManager_GetSettings()->Save();
    }
}

void MorePreferencesMenu::DrawInfo(const char* text) {
    const int32_t width = window.width - 2 * MorePreferences_Left;

    buf_to_buf(info_background.get(), width, MorePreferences_InfoHeight, width,
               &window.buffer[MorePreferences_InfoUly * window.width + MorePreferences_Left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, MorePreferences_Left, MorePreferences_InfoUly, width,
                 MorePreferences_InfoHeight, COLOR_YELLOW, true);
}

/* Describes the button the mouse is over, the general text when it is over none. Draws only when that changes. */
void MorePreferencesMenu::ProcessHover() {
    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    /* the mouse is in screen coordinates, the window rectangle of WindowInfo starts at 0 */
    x -= ulx;
    y -= uly;

    int32_t option = -1;

    for (int32_t i = 0; i < MorePreferences_OptionCount; ++i) {
        if (!MorePreferences_IsOptionShown(i)) {
            continue;
        }

        const Rect bounds = MorePreferences_GetOptionBounds(i, window.width);

        if (x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry) {
            option = i;

            break;
        }
    }

    if (option < 0 && x >= original_bounds.ulx && x < original_bounds.lrx && y >= original_bounds.uly &&
        y < original_bounds.lry) {
        option = MorePreferences_OriginalHover;
    }

    if (option != hover_option) {
        hover_option = option;

        DrawInfo(option >= 0 ? MorePreferences_GetOptionDescription(option) : _(d763));

        win_draw_rect(window.id, &window.window);
    }
}

void MorePreferencesMenu::Run() {
    bool event_release = false;

    while (!exit_menu) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (in_game && Remote_IsNetworkGame) {
            if (GameManager_RequestMenuExit) {
                key = MORE_PREFERENCES_KEY_DONE;
            }

            GameManager_ProcessState(true);
        }

        ProcessHover();

        if (key >= GNW_INPUT_PRESS) {
            const int32_t value = key - GNW_INPUT_PRESS;

            if (!event_release) {
                if (value == MORE_PREFERENCES_KEY_DONE) {
                    button_done->PlaySound();
                } else if (value == GNW_KB_KEY_SHIFT_DIVIDE) {
                    button_help->PlaySound();
                } else if (value >= MORE_PREFERENCES_KEY_OPTION &&
                           value < MORE_PREFERENCES_KEY_OPTION + MorePreferences_OptionCount) {
                    if (option_buttons[value - MORE_PREFERENCES_KEY_OPTION]) {
                        option_buttons[value - MORE_PREFERENCES_KEY_OPTION]->PlaySound();
                    }
                }
            }

            event_release = true;

            continue;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN:
            case GNW_KB_KEY_ESCAPE:
            case MORE_PREFERENCES_KEY_DONE: {
                exit_menu = true;
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE: {
                HelpMenu_Menu(KeyListMenu_IsAvailable() ? "MORE_PREFS_KEY_LIST_SETUP" : "MORE_PREFS_SETUP",
                              WINDOW_MAIN_WINDOW, in_game && !Remote_IsNetworkGame);
            } break;

            case MORE_PREFERENCES_KEY_ORIGINAL: {
                button_original->PlaySound();

                if (!Remote_IsNetworkGame) {
                    ToggleOriginalGame();
                }
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_RULES: {
                EliminationMenu_Edit(in_game);
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_DISPLAYS: {
                DisplaysMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_CONTROLS: {
                ControlsMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_KEYS: {
                KeysMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_KEY_LIST: {
                if (KeyListMenu_IsAvailable()) {
                    KeyListMenu_Menu(in_game);
                }
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_AI: {
                if (!Remote_IsNetworkGame) {
                    AiPreferencesMenu_Menu(in_game);
                }
            } break;

            default:
                break;
        }
    }
}

}  // namespace

void MorePreferencesMenu_Menu(bool in_game) {
    MorePreferencesMenu menu(in_game);

    menu.Run();
}
