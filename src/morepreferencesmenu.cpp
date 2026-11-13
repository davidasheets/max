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
#include <vector>

#include "aisettingsmenu.hpp"
#include "button.hpp"
#include "colorpickermenu.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "image.hpp"
#include "input.h"
#include "menu.hpp"
#include "mouse.h"
#include "mouseevent.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the PREFSPIC frame of the preferences: the map markings, the warnings and the buttons of the other
 * dialogs, each with a title, and a description at the bottom.
 */
constexpr int32_t MorePreferences_Left{25};
constexpr int32_t MorePreferences_Column{210};
constexpr int32_t MorePreferences_MarkingsUly{45};
constexpr int32_t MorePreferences_WarningsUly{195};
constexpr int32_t MorePreferences_OptionsUly{245};
constexpr int32_t MorePreferences_RowHeight{20};
constexpr int32_t MorePreferences_FieldLrx{370};
constexpr int32_t MorePreferences_LabelWidth{180};
constexpr int32_t MorePreferences_InfoUly{345};
constexpr int32_t MorePreferences_InfoHeight{30};
constexpr int32_t MorePreferences_ButtonsUly{383};

/* The buttons of the other dialogs: five do not fit in a row, so three and two are centered in the frame, a button
 * is 100 wide and 30 high.
 */
constexpr int32_t MorePreferences_OptionCount{5};
constexpr int32_t MorePreferences_OptionWidth{100};
constexpr int32_t MorePreferences_OptionHeight{30};
constexpr int32_t MorePreferences_OptionGap{10};
constexpr int32_t MorePreferences_OptionsFirstRowUly{270};
constexpr int32_t MorePreferences_OptionsSecondRowUly{305};
constexpr int32_t MorePreferences_OptionsFirstRowCount{3};

/* key values of the controls, plain integers as they are added to the row and action numbers */
constexpr int32_t MORE_PREFERENCES_KEY_DONE{1000};
constexpr int32_t MORE_PREFERENCES_KEY_CANCEL{1001};
constexpr int32_t MORE_PREFERENCES_KEY_GRID{1102};
constexpr int32_t MORE_PREFERENCES_KEY_OPTION{1110};
constexpr int32_t MORE_PREFERENCES_KEY_MARKING{1200};

/* the buttons in the order they are shown */
enum MorePreferencesOption : int32_t {
    MORE_PREFERENCES_OPTION_COLORS,
    MORE_PREFERENCES_OPTION_ACTIONS,
    MORE_PREFERENCES_OPTION_TOGGLES,
    MORE_PREFERENCES_OPTION_RULES,
    MORE_PREFERENCES_OPTION_AI,
};

struct MarkingCheckbox {
    const char* setting_key;
    int32_t ulx;
    /* the title the row is below: the markings or the warnings */
    int32_t section_uly;
    int32_t row;
};

constexpr std::array<MarkingCheckbox, 11> MorePreferences_Markings{{
    {"mark_off_buildings", MorePreferences_Left, MorePreferences_MarkingsUly, 0},
    {"mark_off_generators", MorePreferences_Column, MorePreferences_MarkingsUly, 0},
    {"mark_rubble", MorePreferences_Left, MorePreferences_MarkingsUly, 1},
    {"show_rubble_material", MorePreferences_Column, MorePreferences_MarkingsUly, 1},
    {"mark_upgradable_buildings", MorePreferences_Left, MorePreferences_MarkingsUly, 2},
    {"mark_upgradable_units", MorePreferences_Column, MorePreferences_MarkingsUly, 2},
    {"mark_idle_constructors", MorePreferences_Left, MorePreferences_MarkingsUly, 3},
    {"mark_idle_engineers", MorePreferences_Column, MorePreferences_MarkingsUly, 3},
    {"mark_idle_surveyors", MorePreferences_Left, MorePreferences_MarkingsUly, 4},
    {"warn_trapped_builder", MorePreferences_Left, MorePreferences_WarningsUly, 0},
    {"warn_debris_overflow", MorePreferences_Column, MorePreferences_WarningsUly, 0},
}};

/* the grid lines control takes the row after the markings, its values are those of "grid_emphasis" */
constexpr int32_t MorePreferences_GridRow{5};
constexpr int32_t MorePreferences_GridValues{3};

/* the debris material count only works with the debris marking */
constexpr size_t MorePreferences_MarkRubble{2};
constexpr size_t MorePreferences_ShowRubbleMaterial{3};

[[nodiscard]] int32_t MorePreferences_GetMarkingUly(size_t index) {
    const auto& marking = MorePreferences_Markings[index];

    return marking.section_uly + (marking.row + 1) * MorePreferences_RowHeight;
}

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
            return _(dd6a);
        case 8:
            return _(dd6f);
        case 9:
            return _(d772);
        default:
            return _(d773);
    }
}

const char* MorePreferences_GetMarkingDescription(size_t index) {
    switch (index) {
        case 0:
            return _(d85c);
        case 1:
            return _(d85d);
        case 2:
            return _(d85e);
        case 3:
            return _(d85f);
        case 4:
            return _(d860);
        case 5:
            return _(d861);
        case 6:
            return _(d862);
        case 7:
            return _(dd6b);
        case 8:
            return _(dd70);
        case 9:
            return _(d863);
        default:
            return _(d864);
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

const char* MorePreferences_GetOptionName(int32_t option) {
    switch (option) {
        case MORE_PREFERENCES_OPTION_COLORS:
            return _(d78c);
        case MORE_PREFERENCES_OPTION_ACTIONS:
            return _(d830);
        case MORE_PREFERENCES_OPTION_TOGGLES:
            return _(d853);
        case MORE_PREFERENCES_OPTION_RULES:
            return _(d854);
        default:
            return _(d855);
    }
}

const char* MorePreferences_GetOptionDescription(int32_t option) {
    switch (option) {
        case MORE_PREFERENCES_OPTION_COLORS:
            return _(d866);
        case MORE_PREFERENCES_OPTION_ACTIONS:
            return _(d867);
        case MORE_PREFERENCES_OPTION_TOGGLES:
            return _(d868);
        case MORE_PREFERENCES_OPTION_RULES:
            return _(d869);
        default:
            return _(d86a);
    }
}

[[nodiscard]] Rect MorePreferences_GetOptionBounds(int32_t option, int32_t window_width) {
    const bool first_row = option < MorePreferences_OptionsFirstRowCount;
    const int32_t count = first_row ? MorePreferences_OptionsFirstRowCount
                                    : MorePreferences_OptionCount - MorePreferences_OptionsFirstRowCount;
    const int32_t index = first_row ? option : option - MorePreferences_OptionsFirstRowCount;
    const int32_t total = count * MorePreferences_OptionWidth + (count - 1) * MorePreferences_OptionGap;
    const int32_t ulx = (window_width - total) / 2 + index * (MorePreferences_OptionWidth + MorePreferences_OptionGap);
    const int32_t uly = first_row ? MorePreferences_OptionsFirstRowUly : MorePreferences_OptionsSecondRowUly;

    return {ulx, uly, ulx + MorePreferences_OptionWidth, uly + MorePreferences_OptionHeight};
}

/* the part of the frame that shows a description when the mouse is over it */
struct MorePreferencesHoverArea {
    Rect bounds;
    const char* text;
};

class MorePreferencesMenu : public Window {
    WindowInfo window;
    bool in_game;
    Button* button_done{nullptr};
    Button* button_cancel{nullptr};
    Button* button_help{nullptr};
    Button* button_grid{nullptr};
    std::array<Button*, MORE_PREFERENCES_OPTION_AI + 1> option_buttons{};
    int32_t grid_emphasis{0};
    std::array<Button*, MorePreferences_Markings.size()> marking_buttons{};
    std::unique_ptr<Image> material_label_background;
    int32_t material_label_state{-1};
    std::unique_ptr<uint8_t[]> info_background;
    std::vector<MorePreferencesHoverArea> hover_areas;
    int32_t hover_area{-1};
    bool exit_menu{false};
    bool accepted{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx, bool can_disable = false);
    [[nodiscard]] Rect GetGridField() const;
    void DrawGrid();
    void DrawInfo(const char* text);
    void ProcessHover();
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

    /* the titles of the sections */
    Text_TextBox(&window, _(d758), MorePreferences_Left, MorePreferences_MarkingsUly, window.width, 20, false, true,
                 Fonts_GoldColor);
    Text_TextBox(&window, _(d850), MorePreferences_Left, MorePreferences_WarningsUly, window.width, 20, false, true,
                 Fonts_GoldColor);
    Text_TextBox(&window, _(d851), MorePreferences_Left, MorePreferences_OptionsUly, window.width, 20, false, true,
                 Fonts_GoldColor);

    for (size_t i = 0; i < MorePreferences_Markings.size(); ++i) {
        const auto& marking = MorePreferences_Markings[i];
        const int32_t uly = MorePreferences_GetMarkingUly(i);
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

        hover_areas.push_back({{marking.ulx, uly - 2, marking.ulx + MorePreferences_LabelWidth, uly + 18},
                               MorePreferences_GetMarkingDescription(i)});
    }

    /* the grid lines, a label and a field that is clicked to cycle through the values */
    const Rect grid_field = GetGridField();

    Text_TextBox(&window, _(d852), MorePreferences_Left, grid_field.uly - 2,
                 MorePreferences_Column - MorePreferences_Left, MorePreferences_RowHeight, false, true);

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

    hover_areas.push_back(
        {{MorePreferences_Left, grid_field.uly - 2, grid_field.lrx, grid_field.uly + MorePreferences_RowHeight - 2},
         _(d865)});

    /* the other dialogs, each keeps its changes by itself */
    for (int32_t option = 0; option < MorePreferences_OptionCount; ++option) {
        const Rect bounds = MorePreferences_GetOptionBounds(option, window.width);
        const bool can_disable = option == MORE_PREFERENCES_OPTION_RULES || option == MORE_PREFERENCES_OPTION_AI;

        option_buttons[option] =
            CreateButton(SBLNK_UP, SBLNK_DN, bounds.ulx, bounds.uly, MorePreferences_GetOptionName(option),
                         MORE_PREFERENCES_KEY_OPTION + option, KCARG0, can_disable);

        hover_areas.push_back({bounds, MorePreferences_GetOptionDescription(option)});
    }

    /* keep the background of the description, it changes with what the mouse is over */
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

    /* network games keep the original rules and the computer player settings */
    if (Remote_IsNetworkGame) {
        option_buttons[MORE_PREFERENCES_OPTION_RULES]->Disable(false);
        option_buttons[MORE_PREFERENCES_OPTION_AI]->Disable(false);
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
    delete button_grid;

    for (auto button : option_buttons) {
        delete button;
    }

    for (auto button : marking_buttons) {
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

Rect MorePreferencesMenu::GetGridField() const {
    const int32_t uly = MorePreferences_MarkingsUly + (MorePreferences_GridRow + 1) * MorePreferences_RowHeight;

    return {MorePreferences_Column, uly, MorePreferences_FieldLrx, uly + MorePreferences_RowHeight - 4};
}

void MorePreferencesMenu::DrawGrid() {
    const Rect field = GetGridField();

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, MorePreferences_GetGridName(grid_emphasis), field.ulx, field.uly,
                 field.lrx - field.ulx, field.lry - field.uly, 0xA2, true);
}

void MorePreferencesMenu::DrawInfo(const char* text) {
    const int32_t width = window.width - 2 * MorePreferences_Left;

    buf_to_buf(info_background.get(), width, MorePreferences_InfoHeight, width,
               &window.buffer[MorePreferences_InfoUly * window.width + MorePreferences_Left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, MorePreferences_Left, MorePreferences_InfoUly, width,
                 MorePreferences_InfoHeight, COLOR_YELLOW, true);
}

/* Describes what the mouse is over, the general text when it is over nothing. Draws only when that changes. */
void MorePreferencesMenu::ProcessHover() {
    int32_t x;
    int32_t y;

    mouse_get_position(&x, &y);

    /* the mouse is in screen coordinates, the window rectangle of WindowInfo starts at 0 */
    x -= ulx;
    y -= uly;

    int32_t area = -1;

    for (size_t i = 0; i < hover_areas.size(); ++i) {
        const Rect& bounds = hover_areas[i].bounds;

        if (x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry) {
            area = static_cast<int32_t>(i);

            break;
        }
    }

    if (area != hover_area) {
        hover_area = area;

        DrawInfo(area >= 0 ? hover_areas[area].text : _(d763));

        win_draw_rect(window.id, &window.window);
    }
}

void MorePreferencesMenu::Accept() {
    const auto settings = ResourceManager_GetSettings();

    for (size_t i = 0; i < MorePreferences_Markings.size(); ++i) {
        settings->SetNumericValue(MorePreferences_Markings[i].setting_key,
                                  win_button_down(marking_buttons[i]->GetId()) ? 1 : 0);
    }

    settings->SetNumericValue("grid_emphasis", grid_emphasis);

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

        ProcessHover();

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
                } else if (value >= MORE_PREFERENCES_KEY_OPTION &&
                           value < MORE_PREFERENCES_KEY_OPTION + MorePreferences_OptionCount) {
                    option_buttons[value - MORE_PREFERENCES_KEY_OPTION]->PlaySound();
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

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_COLORS: {
                ColorPickerMenu_Menu(in_game);
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_ACTIONS: {
                ActionsMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_TOGGLES: {
                TogglesMenu_Edit();
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_RULES: {
                if (!Remote_IsNetworkGame) {
                    EliminationMenu_Edit(in_game);
                }
            } break;

            case MORE_PREFERENCES_KEY_OPTION + MORE_PREFERENCES_OPTION_AI: {
                if (!Remote_IsNetworkGame) {
                    AiPreferencesMenu_Menu(in_game);
                }
            } break;

            case MORE_PREFERENCES_KEY_GRID: {
                /* Off, Even, Odd, the map shows it once the dialog is accepted */
                grid_emphasis = (grid_emphasis + 1) % MorePreferences_GridValues;

                DrawGrid();

                win_draw_rect(window.id, &window.window);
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
