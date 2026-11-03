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

#include <SDL3/SDL.h>

#include <array>
#include <memory>
#include <new>
#include <string>

#include "aisettingsmenu.hpp"
#include "button.hpp"
#include "colorpickermenu.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "hotkeys.hpp"
#include "image.hpp"
#include "input.h"
#include "menu.hpp"
#include "mouseevent.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the PREFSPIC frame of the preferences. */
constexpr int32_t MorePreferences_Left{25};
constexpr int32_t MorePreferences_Column{210};
constexpr int32_t MorePreferences_MarkingsUly{45};
constexpr int32_t MorePreferences_KeysUly{175};
constexpr int32_t MorePreferences_RowHeight{20};
constexpr int32_t MorePreferences_KeyFieldUlx{205};
constexpr int32_t MorePreferences_KeyFieldLrx{370};
constexpr int32_t MorePreferences_InfoUly{345};
constexpr int32_t MorePreferences_InfoHeight{30};
constexpr int32_t MorePreferences_ButtonsUly{383};

/* the Colors button sits at the right end of the Map Markings title line, the bottom row has no room left */
constexpr int32_t MorePreferences_ColorsUlx{270};
constexpr int32_t MorePreferences_ColorsUly{35};

/* the Actions button sits at the right end of the Keys title line, the same way */
constexpr int32_t MorePreferences_ActionsUlx{270};
constexpr int32_t MorePreferences_ActionsUly{165};

/* key values of the controls, plain integers as they are added to the row and action numbers */
constexpr int32_t MORE_PREFERENCES_KEY_DONE{1000};
constexpr int32_t MORE_PREFERENCES_KEY_CANCEL{1001};
constexpr int32_t MORE_PREFERENCES_KEY_AI_TARGETING{1100};
constexpr int32_t MORE_PREFERENCES_KEY_AI_ECONOMY{1101};
constexpr int32_t MORE_PREFERENCES_KEY_GRID{1102};
constexpr int32_t MORE_PREFERENCES_KEY_COLORS{1103};
constexpr int32_t MORE_PREFERENCES_KEY_ACTIONS{1104};
constexpr int32_t MORE_PREFERENCES_KEY_MARKING{1200};
constexpr int32_t MORE_PREFERENCES_KEY_HOTKEY{1300};

struct MarkingCheckbox {
    const char* setting_key;
    int32_t ulx;
    int32_t row;
};

constexpr std::array<MarkingCheckbox, 9> MorePreferences_Markings{{
    {"mark_off_buildings", MorePreferences_Left, 0},
    {"mark_off_generators", MorePreferences_Column, 0},
    {"mark_rubble", MorePreferences_Left, 1},
    {"show_rubble_material", MorePreferences_Column, 1},
    {"mark_upgradable_buildings", MorePreferences_Left, 2},
    {"mark_upgradable_units", MorePreferences_Column, 2},
    {"mark_idle_builders", MorePreferences_Left, 3},
    {"warn_trapped_builder", MorePreferences_Left, 4},
    {"warn_debris_overflow", MorePreferences_Column, 4},
}};

/* the grid lines control takes the place next to the last checkbox, its values are those of "grid_emphasis" */
constexpr int32_t MorePreferences_GridRow{3};
constexpr int32_t MorePreferences_GridValues{3};

/* the debris material count only works with the debris marking */
constexpr size_t MorePreferences_MarkRubble{2};
constexpr size_t MorePreferences_ShowRubbleMaterial{3};

const char* MorePreferences_GetMarkingName(size_t index) {
    switch (index) {
        case 0:
            return _(d74b);
        case 1:
            return _(d74e);
        case 2:
            return _(d755);
        case 3:
            return _(d766);
        case 4:
            return _(d76c);
        case 5:
            return _(d76d);
        case 6:
            return _(d76e);
        case 7:
            return _(d772);
        default:
            return _(d773);
    }
}

const char* MorePreferences_GetGridName(int32_t value) {
    switch (value) {
        case 1:
            return _(d770);
        case 2:
            return _(d771);
        default:
            return _(d76f);
    }
}

class MorePreferencesMenu : public Window {
    WindowInfo window;
    bool in_game;
    Button* button_done{nullptr};
    Button* button_cancel{nullptr};
    Button* button_help{nullptr};
    Button* button_ai_targeting{nullptr};
    Button* button_ai_economy{nullptr};
    Button* button_grid{nullptr};
    Button* button_colors{nullptr};
    Button* button_actions{nullptr};
    int32_t grid_emphasis{0};
    std::array<Button*, MorePreferences_Markings.size()> marking_buttons{};
    std::unique_ptr<Image> material_label_background;
    int32_t material_label_state{-1};
    std::array<Button*, HOTKEY_COUNT> key_buttons{};
    std::array<int32_t, HOTKEY_COUNT> keys{};
    std::unique_ptr<uint8_t[]> info_background;
    std::array<bool, SDL_SCANCODE_COUNT> held_keys{};
    int32_t capture_action{-1};
    bool exit_menu{false};
    bool accepted{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    [[nodiscard]] Rect GetKeyField(int32_t action) const;
    [[nodiscard]] Rect GetGridField() const;
    void DrawKey(int32_t action);
    void DrawGrid();
    void DrawInfo(const char* text);
    void StartCapture(int32_t action);
    void FinishCapture(int32_t scancode);
    void ProcessCapture(int32_t key);
    void Accept();
    void UpdateMaterialCheckbox();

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

    /* the map markings */
    Text_TextBox(&window, _(d758), MorePreferences_Left, MorePreferences_MarkingsUly, window.width, 20, false, true,
                 Fonts_GoldColor);

    /* the colors of the overlays, a dialog of its own that keeps its changes by itself */
    button_colors = CreateButton(SBLNK_UP, SBLNK_DN, MorePreferences_ColorsUlx, MorePreferences_ColorsUly, _(d78c),
                                 MORE_PREFERENCES_KEY_COLORS, KCARG0);

    for (size_t i = 0; i < MorePreferences_Markings.size(); ++i) {
        const auto& marking = MorePreferences_Markings[i];
        const int32_t uly = MorePreferences_MarkingsUly + (marking.row + 1) * MorePreferences_RowHeight;
        Button* button = new (std::nothrow) Button(UNCHKED, CHECKED, marking.ulx, uly);

        button->Copy(window.id);
        button->SetFlags(1);
        button->SetPValue(GNW_INPUT_PRESS + MORE_PREFERENCES_KEY_MARKING + i);
        button->SetRValue(GNW_INPUT_PRESS + MORE_PREFERENCES_KEY_MARKING + i);
        button->SetSfx(MBUTT0);
        button->RegisterButton(window.id);

        marking_buttons[i] = button;

        if (i == MorePreferences_ShowRubbleMaterial) {
            /* drawn greyed out while debris is not marked, it keeps its state */
            button->CopyUpDisabled(UNCHKED);
            button->CopyDownDisabled(CHECKED);

            material_label_background = std::make_unique<Image>(marking.ulx + 25, uly - 2, 155, 24);
            material_label_background->Copy(&window);

        } else {
            Text_TextBox(&window, MorePreferences_GetMarkingName(i), marking.ulx + 25, uly - 2, 155, 24, false, true);
        }
    }

    /* the grid lines, drawn like the keys below: a field that is clicked to cycle through the values */
    const Rect grid_field = GetGridField();

    grid_emphasis = static_cast<int32_t>(ResourceManager_GetSettings()->GetNumericValue("grid_emphasis"));

    if (grid_emphasis < 0 || grid_emphasis >= MorePreferences_GridValues) {
        grid_emphasis = 0;
    }

    button_grid = new (std::nothrow)
        Button(grid_field.ulx, grid_field.uly, grid_field.lrx - grid_field.ulx, grid_field.lry - grid_field.uly);
    button_grid->SetPValue(MORE_PREFERENCES_KEY_GRID);
    button_grid->SetSfx(MBUTT0);
    button_grid->RegisterButton(window.id);

    DrawGrid();

    /* the keys of the map displays */
    Text_TextBox(&window, _(d759), MorePreferences_Left, MorePreferences_KeysUly, window.width, 20, false, true,
                 Fonts_GoldColor);

    /* the switches of the quick actions and extra displays and the keys of the quick actions, a dialog of its own that
     * keeps its changes by itself
     */
    button_actions = CreateButton(SBLNK_UP, SBLNK_DN, MorePreferences_ActionsUlx, MorePreferences_ActionsUly, _(d830),
                                  MORE_PREFERENCES_KEY_ACTIONS, KCARG0);

    for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
        const Rect field = GetKeyField(action);

        keys[action] = Hotkeys_GetKey(action);

        Text_TextBox(&window, Hotkeys_GetActionName(action), MorePreferences_Left, field.uly - 2,
                     MorePreferences_KeyFieldUlx - MorePreferences_Left - 5, MorePreferences_RowHeight, false, true);

        key_buttons[action] =
            new (std::nothrow) Button(field.ulx, field.uly, field.lrx - field.ulx, field.lry - field.uly);
        key_buttons[action]->SetPValue(MORE_PREFERENCES_KEY_HOTKEY + action);
        key_buttons[action]->SetSfx(MBUTT0);
        key_buttons[action]->RegisterButton(window.id);

        DrawKey(action);
    }

    /* keep the background of the description, it changes with what is being done */
    const int32_t info_width = window.width - 2 * MorePreferences_Left;

    info_background = std::make_unique<uint8_t[]>(info_width * MorePreferences_InfoHeight);

    buf_to_buf(&window.buffer[MorePreferences_InfoUly * window.width + MorePreferences_Left], info_width,
               MorePreferences_InfoHeight, window.width, info_background.get(), info_width);

    DrawInfo(_(d763));

    button_cancel =
        CreateButton(PRFCAN_U, PRFCAN_D, 125, MorePreferences_ButtonsUly, _(3fda), MORE_PREFERENCES_KEY_CANCEL, NCANC0);
    button_help =
        CreateButton(PRFHLP_U, PRFHLP_D, 188, MorePreferences_ButtonsUly, nullptr, GNW_KB_KEY_SHIFT_DIVIDE, MBUTT0);
    button_done =
        CreateButton(PRFDNE_U, PRFDNE_D, 215, MorePreferences_ButtonsUly, _(6907), MORE_PREFERENCES_KEY_DONE, NDONE0);

    /* the computer player settings, network games keep the original rules */
    if (!Remote_IsNetworkGame) {
        button_ai_targeting = CreateButton(SBLNK_UP, SBLNK_DN, 18, MorePreferences_ButtonsUly - 4, _(d700),
                                           MORE_PREFERENCES_KEY_AI_TARGETING, KCARG0);
        button_ai_economy = CreateButton(SBLNK_UP, SBLNK_DN, 282, MorePreferences_ButtonsUly - 4, _(d730),
                                         MORE_PREFERENCES_KEY_AI_ECONOMY, KCARG0);
    }

    win_draw_rect(window.id, &window.window);

    for (size_t i = 0; i < MorePreferences_Markings.size(); ++i) {
        marking_buttons[i]->SetRestState(
            ResourceManager_GetSettings()->GetNumericValue(MorePreferences_Markings[i].setting_key) != 0);
    }

    UpdateMaterialCheckbox();
}

void MorePreferencesMenu::UpdateMaterialCheckbox() {
    const bool enabled = win_button_down(marking_buttons[MorePreferences_MarkRubble]->GetId()) != 0;

    if (material_label_state == static_cast<int32_t>(enabled)) {
        return;
    }

    material_label_state = enabled;

    Button* button = marking_buttons[MorePreferences_ShowRubbleMaterial];

    material_label_background->Write(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(&window, MorePreferences_GetMarkingName(MorePreferences_ShowRubbleMaterial),
                 material_label_background->GetULX(), material_label_background->GetULY(),
                 material_label_background->GetWidth(), material_label_background->GetHeight(), false, true,
                 enabled ? Fonts_GoldColor : Fonts_DarkGrayColor);

    if (enabled) {
        button->Enable();

    } else {
        button->Disable();
    }

    win_draw_rect(window.id, &window.window);
}

MorePreferencesMenu::~MorePreferencesMenu() {
    delete button_done;
    delete button_cancel;
    delete button_help;
    delete button_ai_targeting;
    delete button_ai_economy;
    delete button_grid;
    delete button_colors;
    delete button_actions;

    for (auto button : marking_buttons) {
        delete button;
    }

    for (auto button : key_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* MorePreferencesMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                          int32_t r_value, ResourceID sfx) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    if (caption) {
        button->SetCaption(caption);
    }

    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

Rect MorePreferencesMenu::GetKeyField(int32_t action) const {
    const int32_t uly = MorePreferences_KeysUly + (action + 1) * MorePreferences_RowHeight + 2;

    return {MorePreferences_KeyFieldUlx, uly, MorePreferences_KeyFieldLrx, uly + MorePreferences_RowHeight - 4};
}

Rect MorePreferencesMenu::GetGridField() const {
    const int32_t uly = MorePreferences_MarkingsUly + (MorePreferences_GridRow + 1) * MorePreferences_RowHeight;

    return {MorePreferences_Column, uly, MorePreferences_KeyFieldLrx, uly + MorePreferences_RowHeight - 4};
}

void MorePreferencesMenu::DrawGrid() {
    const Rect field = GetGridField();

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, MorePreferences_GetGridName(grid_emphasis), field.ulx, field.uly,
                 field.lrx - field.ulx, field.lry - field.uly, 0xA2, true);
}

void MorePreferencesMenu::DrawKey(int32_t action) {
    const Rect field = GetKeyField(action);
    const std::string text = action == capture_action ? std::string(_(d762)) : Hotkeys_GetKeyName(keys[action]);

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text.c_str(), field.ulx, field.uly, field.lrx - field.ulx,
                 field.lry - field.uly, action == capture_action ? COLOR_YELLOW : 0xA2, true);
}

void MorePreferencesMenu::DrawInfo(const char* text) {
    const int32_t width = window.width - 2 * MorePreferences_Left;

    buf_to_buf(info_background.get(), width, MorePreferences_InfoHeight, width,
               &window.buffer[MorePreferences_InfoUly * window.width + MorePreferences_Left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, MorePreferences_Left, MorePreferences_InfoUly, width,
                 MorePreferences_InfoHeight, COLOR_YELLOW, true);
}

void MorePreferencesMenu::StartCapture(int32_t action) {
    const int32_t previous = capture_action;

    capture_action = action;

    /* only keys pressed from now on count */
    for (int32_t scancode = 0; scancode < SDL_SCANCODE_COUNT; ++scancode) {
        held_keys[scancode] = input_is_scancode_pressed(scancode);
    }

    if (previous >= 0) {
        DrawKey(previous);
    }

    DrawKey(action);
    DrawInfo(_(d764));

    win_draw_rect(window.id, &window.window);
}

/* \p scancode -1 keeps the key the action had */
void MorePreferencesMenu::FinishCapture(int32_t scancode) {
    const int32_t action = capture_action;

    if (action < 0) {
        return;
    }

    if (scancode >= 0) {
        keys[action] = Hotkeys_Normalize(scancode);
    }

    capture_action = -1;

    DrawKey(action);
    DrawInfo(_(d763));

    win_draw_rect(window.id, &window.window);
}

void MorePreferencesMenu::ProcessCapture(int32_t key) {
    if (key == GNW_KB_KEY_ESCAPE) {
        FinishCapture(-1);

        return;
    }

    if (key == GNW_KB_KEY_BACKSPACE) {
        FinishCapture(SDL_SCANCODE_UNKNOWN);

        return;
    }

    for (int32_t scancode = SDL_SCANCODE_UNKNOWN + 1; scancode < SDL_SCANCODE_COUNT; ++scancode) {
        const bool is_held = input_is_scancode_pressed(scancode);

        if (is_held && !held_keys[scancode]) {
            if (scancode == SDL_SCANCODE_ESCAPE) {
                FinishCapture(-1);

            } else if (scancode == SDL_SCANCODE_BACKSPACE) {
                FinishCapture(SDL_SCANCODE_UNKNOWN);

            } else if (Hotkeys_IsAllowed(scancode)) {
                FinishCapture(scancode);

            } else {
                DrawInfo(_(d765));

                win_draw_rect(window.id, &window.window);
            }

            held_keys[scancode] = true;

            return;
        }

        held_keys[scancode] = is_held;
    }
}

void MorePreferencesMenu::Accept() {
    const auto settings = ResourceManager_GetSettings();

    for (size_t i = 0; i < MorePreferences_Markings.size(); ++i) {
        settings->SetNumericValue(MorePreferences_Markings[i].setting_key,
                                  win_button_down(marking_buttons[i]->GetId()) ? 1 : 0);
    }

    settings->SetNumericValue("grid_emphasis", grid_emphasis);

    for (int32_t action = 0; action < HOTKEY_COUNT; ++action) {
        Hotkeys_SetKey(action, keys[action]);
    }

    (void)settings->Save();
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
                key = MORE_PREFERENCES_KEY_CANCEL;
            }

            GameManager_ProcessState(true);
        }

        if (capture_action >= 0) {
            /* a click on anything else ends the capture and goes on to what was clicked */
            const bool is_control =
                key >= MORE_PREFERENCES_KEY_DONE && key < MORE_PREFERENCES_KEY_HOTKEY + HOTKEY_COUNT;

            if (key >= GNW_INPUT_PRESS || (is_control && key != MORE_PREFERENCES_KEY_HOTKEY + capture_action)) {
                FinishCapture(-1);

            } else {
                ProcessCapture(key);

                continue;
            }
        }

        if (key >= GNW_INPUT_PRESS) {
            const int32_t value = key - GNW_INPUT_PRESS;

            if (value >= MORE_PREFERENCES_KEY_MARKING &&
                value < MORE_PREFERENCES_KEY_MARKING + static_cast<int32_t>(MorePreferences_Markings.size())) {
                /* the checkboxes switch on their own */
                UpdateMaterialCheckbox();

                continue;
            }

            if (!event_release) {
                if (value == MORE_PREFERENCES_KEY_DONE) {
                    button_done->PlaySound();
                } else if (value == MORE_PREFERENCES_KEY_CANCEL) {
                    button_cancel->PlaySound();
                } else if (value == GNW_KB_KEY_SHIFT_DIVIDE) {
                    button_help->PlaySound();
                } else if (value == MORE_PREFERENCES_KEY_AI_TARGETING && button_ai_targeting) {
                    button_ai_targeting->PlaySound();
                } else if (value == MORE_PREFERENCES_KEY_AI_ECONOMY && button_ai_economy) {
                    button_ai_economy->PlaySound();
                } else if (value == MORE_PREFERENCES_KEY_COLORS) {
                    button_colors->PlaySound();
                } else if (value == MORE_PREFERENCES_KEY_ACTIONS) {
                    button_actions->PlaySound();
                }
            }

            event_release = true;

            continue;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN:
            case MORE_PREFERENCES_KEY_DONE: {
                Accept();

                accepted = true;
                exit_menu = true;
            } break;

            case GNW_KB_KEY_ESCAPE:
            case MORE_PREFERENCES_KEY_CANCEL: {
                exit_menu = true;
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE: {
                HelpMenu_Menu("MORE_PREFS_SETUP", WINDOW_MAIN_WINDOW, in_game && !Remote_IsNetworkGame);
            } break;

            case MORE_PREFERENCES_KEY_AI_TARGETING: {
                if (button_ai_targeting) {
                    AiTargetingMenu_Edit(in_game);
                }
            } break;

            case MORE_PREFERENCES_KEY_AI_ECONOMY: {
                if (button_ai_economy) {
                    AiEconomyMenu_Edit(in_game);
                }
            } break;

            case MORE_PREFERENCES_KEY_COLORS: {
                ColorPickerMenu_Menu(in_game);
            } break;

            case MORE_PREFERENCES_KEY_ACTIONS: {
                ActionsMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_GRID: {
                /* Off, Even, Odd, the map shows it once the dialog is accepted */
                grid_emphasis = (grid_emphasis + 1) % MorePreferences_GridValues;

                DrawGrid();

                win_draw_rect(window.id, &window.window);
            } break;

            default: {
                if (key >= MORE_PREFERENCES_KEY_HOTKEY && key < MORE_PREFERENCES_KEY_HOTKEY + HOTKEY_COUNT) {
                    StartCapture(key - MORE_PREFERENCES_KEY_HOTKEY);
                }
            } break;
        }
    }
}

}  // namespace

void MorePreferencesMenu_Menu(bool in_game) {
    MorePreferencesMenu menu(in_game);

    menu.Run();
}
