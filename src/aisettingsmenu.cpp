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

#include "aisettingsmenu.hpp"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "button.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "mouseevent.hpp"
#include "resource_manager.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* What one of the dialogs edits: a list of rows, each a number or a choice, and the description of the row in use. */
class AiSettingsModel {
public:
    virtual ~AiSettingsModel() = default;

    [[nodiscard]] virtual const char* GetTitle() const = 0;
    [[nodiscard]] virtual int32_t GetRowCount() const = 0;
    [[nodiscard]] virtual const char* GetLabel(int32_t row) const = 0;
    [[nodiscard]] virtual std::string GetText(int32_t row) const = 0;
    [[nodiscard]] virtual const char* GetDescription(int32_t row) const = 0;
    [[nodiscard]] virtual int32_t GetValue(int32_t row) const = 0;
    /* clamps to the range of the row */
    virtual void SetValue(int32_t row, int32_t value) = 0;
    /* choices cycle through their values and cannot be typed in */
    [[nodiscard]] virtual bool IsChoice(int32_t row) const = 0;
    /* inactive rows are shown dimmed */
    [[nodiscard]] virtual bool IsActive(int32_t row) const { return true; }
    virtual void Step(int32_t row, int32_t direction) = 0;
    virtual void RestoreDefaults(bool in_game) = 0;
};

class AiTargetingModel : public AiSettingsModel {
public:
    AiTargetingConfig edited;

    explicit AiTargetingModel(const AiTargetingConfig& config) : edited(AiTargeting_Clamp(config)) {}

    [[nodiscard]] const char* GetTitle() const override { return _(d700); }
    [[nodiscard]] int32_t GetRowCount() const override { return AI_WEIGHT_COUNT + 1; }

    [[nodiscard]] const char* GetLabel(int32_t row) const override {
        return row == 0 ? _(d714) : AiTargeting_GetWeightName(row - 1);
    }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        return row == 0 ? std::string(AiTargeting_GetModeName(edited.mode))
                        : std::format("{}", edited.weights[row - 1]);
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override {
        if (row == 0) {
            return edited.mode == AI_TARGETING_BALANCED       ? _(d715)
                   : edited.mode == AI_TARGETING_FREE_FOR_ALL ? _(d716)
                                                              : _(d718);
        }

        return AiTargeting_GetWeightDescription(row - 1);
    }

    [[nodiscard]] int32_t GetValue(int32_t row) const override {
        return row == 0 ? edited.mode : edited.weights[row - 1];
    }

    void SetValue(int32_t row, int32_t value) override {
        if (row == 0) {
            edited.mode = std::clamp(value, 0, AI_TARGETING_MODE_COUNT - 1);

        } else {
            const auto& info = AiTargeting_GetWeightInfo(row - 1);

            edited.weights[row - 1] = std::clamp(value, info.minimum, info.maximum);
        }
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return row == 0; }

    /* the weights do nothing in classic games */
    [[nodiscard]] bool IsActive(int32_t row) const override { return row == 0 || edited.mode != AI_TARGETING_CLASSIC; }

    void Step(int32_t row, int32_t direction) override {
        if (row == 0) {
            edited.mode = (edited.mode + direction + AI_TARGETING_MODE_COUNT) % AI_TARGETING_MODE_COUNT;

        } else {
            SetValue(row, edited.weights[row - 1] + direction * AiTargeting_GetWeightInfo(row - 1).step);
        }
    }

    void RestoreDefaults(bool in_game) override {
        const int32_t mode = edited.mode;

        /* the mode stays, the weights go back to the settings (in a game) or to the built-in values */
        edited = in_game ? AiTargeting_GetSettingsConfig() : AiTargeting_GetDefaultConfig();
        edited.mode = mode;
    }
};

class AiEconomyModel : public AiSettingsModel {
public:
    AiEconomyConfig edited;

    explicit AiEconomyModel(const AiEconomyConfig& config) : edited(AiEconomy_Clamp(config)) {}

    [[nodiscard]] const char* GetTitle() const override { return _(d730); }
    [[nodiscard]] int32_t GetRowCount() const override { return AI_ECONOMY_COUNT; }
    [[nodiscard]] const char* GetLabel(int32_t row) const override { return AiEconomy_GetValueName(row); }

    [[nodiscard]] std::string GetText(int32_t row) const override {
        return AiEconomy_GetValueText(row, edited.values[row]);
    }

    [[nodiscard]] const char* GetDescription(int32_t row) const override { return AiEconomy_GetValueDescription(row); }

    [[nodiscard]] int32_t GetValue(int32_t row) const override { return edited.values[row]; }

    void SetValue(int32_t row, int32_t value) override {
        const auto& info = AiEconomy_GetValueInfo(row);

        edited.values[row] = std::clamp(value, info.minimum, info.maximum);
    }

    [[nodiscard]] bool IsChoice(int32_t row) const override { return row == AI_ECONOMY_FIRST; }

    void Step(int32_t row, int32_t direction) override {
        const auto& info = AiEconomy_GetValueInfo(row);

        if (IsChoice(row)) {
            const int32_t count = info.maximum - info.minimum + 1;

            edited.values[row] = info.minimum + (edited.values[row] - info.minimum + direction + count) % count;

        } else {
            SetValue(row, edited.values[row] + direction * info.step);
        }
    }

    void RestoreDefaults(bool in_game) override {
        edited = in_game ? AiEconomy_GetSettingsConfig() : AiEconomy_GetDefaultConfig();
    }
};

/* Where things go in the dialog frame. Short lists use the frame of the game's message boxes, longer ones the frame of
 * the preferences.
 */
struct AiSettingsLayout {
    ResourceID frame;
    int32_t left;
    int32_t right;
    Rect title;
    int32_t rows_uly;
    int32_t row_height;
    int32_t label_width;
    int32_t info_uly;
    int32_t info_height;
    int32_t buttons_uly;
    int32_t buttons_ulx[3];
};

constexpr AiSettingsLayout AiSettingsMenu_SmallLayout{HELPFRAM, 20, 285, {20, 10, 285, 22}, 25, 16, 112,
                                                      170,      22, 193, {45, 115, 185}};
constexpr AiSettingsLayout AiSettingsMenu_LargeLayout{PREFSPIC, 30, 370, {108, 12, 292, 29}, 50, 20, 150,
                                                      290,      80, 383, {95, 168, 241}};
constexpr int32_t AiSettingsMenu_SmallLayoutRows{9};
constexpr int32_t AiSettingsMenu_MaxRows{20};

enum : int32_t {
    AI_SETTINGS_MENU_KEY_DEFAULTS = 1000,
    AI_SETTINGS_MENU_KEY_PREVIOUS = 1100,
    AI_SETTINGS_MENU_KEY_NEXT = AI_SETTINGS_MENU_KEY_PREVIOUS + AiSettingsMenu_MaxRows,
    AI_SETTINGS_MENU_KEY_FIELD = AI_SETTINGS_MENU_KEY_NEXT + AiSettingsMenu_MaxRows,
};

class AiSettingsMenu : public Window {
    AiSettingsModel& model;
    const AiSettingsLayout& layout;
    WindowInfo window;
    bool in_game;
    int32_t row_count;
    int32_t arrow_width;
    int32_t arrow_height;
    int32_t info_row{0};
    Button* button_ok{nullptr};
    Button* button_cancel{nullptr};
    Button* button_defaults{nullptr};
    std::vector<Button*> row_buttons;
    TextEdit* text_edit{nullptr};
    int32_t edit_row{-1};
    char edit_buffer[12]{};
    std::unique_ptr<uint8_t[]> info_background;
    bool event_done{false};
    bool event_cancel{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    [[nodiscard]] int32_t GetRowUly(int32_t row) const { return layout.rows_uly + row * layout.row_height; }
    [[nodiscard]] Rect GetFieldBounds(int32_t row) const;
    void DrawRow(int32_t row);
    void DrawRows();
    void DrawInfo();
    void Step(int32_t row, int32_t direction);
    void StartEdit(int32_t row);
    void FinishEdit(bool accept);

public:
    AiSettingsMenu(AiSettingsModel& model, bool in_game);
    ~AiSettingsMenu() override;

    bool Run();
};

AiSettingsMenu::AiSettingsMenu(AiSettingsModel& model, bool in_game)
    : Window(model.GetRowCount() <= AiSettingsMenu_SmallLayoutRows ? AiSettingsMenu_SmallLayout.frame
                                                                   : AiSettingsMenu_LargeLayout.frame,
             GameManager_GetDialogWindowCenterMode()),
      model(model),
      layout(model.GetRowCount() <= AiSettingsMenu_SmallLayoutRows ? AiSettingsMenu_SmallLayout
                                                                   : AiSettingsMenu_LargeLayout),
      in_game(in_game),
      row_count(std::min(model.GetRowCount(), AiSettingsMenu_MaxRows)) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UPGLFT_U));

    arrow_width = arrow ? arrow->width : 18;
    arrow_height = arrow ? arrow->height : 17;

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, model.GetTitle(), layout.title.ulx, layout.title.uly,
                 layout.title.lrx - layout.title.ulx, layout.title.lry - layout.title.uly, COLOR_GREEN, true);

    /* keep the background of the description, it changes with the row in use */
    const int32_t info_width = layout.right - layout.left;

    info_background = std::make_unique<uint8_t[]>(info_width * layout.info_height);

    buf_to_buf(&window.buffer[layout.info_uly * window.width + layout.left], info_width, layout.info_height,
               window.width, info_background.get(), info_width);

    for (int32_t row = 0; row < row_count; ++row) {
        const int32_t uly = GetRowUly(row);
        const int32_t arrow_uly = uly + std::max(0, (layout.row_height - arrow_height) / 2);
        const Rect field = GetFieldBounds(row);

        Text_TextBox(window.buffer, window.width, model.GetLabel(row), layout.left, uly, layout.label_width,
                     layout.row_height, GNW_TEXT_OUTLINE | 0xFF, false);

        Button* previous = new (std::nothrow) Button(UPGLFT_U, UPGLFT_D, field.ulx - arrow_width - 2, arrow_uly);
        Button* next = new (std::nothrow) Button(UPGRGT_U, UPGRGT_D, field.lrx + 2, arrow_uly);
        Button* value = new (std::nothrow) Button(field.ulx, field.uly, field.lrx - field.ulx, field.lry - field.uly);

        const int32_t r_values[] = {AI_SETTINGS_MENU_KEY_PREVIOUS + row, AI_SETTINGS_MENU_KEY_NEXT + row,
                                    AI_SETTINGS_MENU_KEY_FIELD + row};
        Button* const buttons[] = {previous, next, value};

        for (int32_t i = 0; i < 3; ++i) {
            buttons[i]->SetRValue(r_values[i]);
            buttons[i]->SetPValue(GNW_INPUT_PRESS + r_values[i]);
            buttons[i]->SetSfx(KCARG0);

            if (i < 2) {
                buttons[i]->Copy(window.id);
            }

            buttons[i]->RegisterButton(window.id);

            row_buttons.push_back(buttons[i]);
        }
    }

    DrawRows();

    button_defaults = CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[0], layout.buttons_uly, _(d717),
                                   AI_SETTINGS_MENU_KEY_DEFAULTS, KCARG0);
    button_cancel =
        CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[1], layout.buttons_uly, _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok =
        CreateButton(HELPOK_U, HELPOK_D, layout.buttons_ulx[2], layout.buttons_uly, _(da62), GNW_KB_KEY_RETURN, NDONE0);

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

AiSettingsMenu::~AiSettingsMenu() {
    if (text_edit) {
        text_edit->LeaveTextEditField();
        delete text_edit;
    }

    delete button_ok;
    delete button_cancel;
    delete button_defaults;

    for (auto button : row_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* AiSettingsMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
                                     int32_t r_value, ResourceID sfx) {
    Button* button = new (std::nothrow) Button(up, down, ulx, uly);

    if (caption) {
        button->SetCaption(caption, 2, 2);
    }

    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(sfx);
    button->RegisterButton(window.id);

    return button;
}

Rect AiSettingsMenu::GetFieldBounds(int32_t row) const {
    const int32_t uly = GetRowUly(row);
    const int32_t height = std::min(layout.row_height - 3, 15);
    const int32_t top = uly + (layout.row_height - height) / 2;
    const int32_t ulx = layout.left + layout.label_width + arrow_width + 4;
    const int32_t lrx = layout.right - arrow_width - 2;

    return {ulx, top, lrx, top + height};
}

void AiSettingsMenu::DrawRow(int32_t row) {
    const Rect field = GetFieldBounds(row);
    const int32_t width = field.lrx - field.ulx;
    const int32_t height = field.lry - field.uly;
    const std::string text = model.GetText(row);

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], width, height, window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text.c_str(), field.ulx, field.uly, width, height,
                 model.IsActive(row) ? 0xA2 : COLOR_ROMAN_SILVER, true);
}

void AiSettingsMenu::DrawRows() {
    for (int32_t row = 0; row < row_count; ++row) {
        DrawRow(row);
    }
}

void AiSettingsMenu::DrawInfo() {
    const int32_t width = layout.right - layout.left;

    buf_to_buf(info_background.get(), width, layout.info_height, width,
               &window.buffer[layout.info_uly * window.width + layout.left], window.width);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, model.GetDescription(info_row), layout.left, layout.info_uly, width,
                 layout.info_height, COLOR_YELLOW, true);
}

void AiSettingsMenu::Step(int32_t row, int32_t direction) {
    info_row = row;

    model.Step(row, direction);

    /* a choice can change how the other rows are shown */
    DrawRows();
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::StartEdit(int32_t row) {
    const Rect field = GetFieldBounds(row);

    info_row = row;
    edit_row = row;

    SDL_snprintf(edit_buffer, sizeof(edit_buffer), "%i", model.GetValue(row));

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], field.lrx - field.ulx, field.lry - field.uly,
             window.width, COLOR_BLACK);

    /* string mode, the number mode does not take a minus sign */
    text_edit =
        new (std::nothrow) TextEdit(&window, edit_buffer, 7, field.ulx + 3, field.uly + 1, field.lrx - field.ulx - 6,
                                    field.lry - field.uly - 1, 0xA2, GNW_TEXT_FONT_5);
    text_edit->SetMode(TEXTEDIT_MODE_STR);
    text_edit->LoadBgImage();
    text_edit->SetEditedText(edit_buffer);
    text_edit->DrawFullText();
    text_edit->EnterTextEditField();

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiSettingsMenu::FinishEdit(bool accept) {
    if (!text_edit) {
        return;
    }

    if (accept) {
        const char* text = text_edit->GetEditedText();
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);

        if (end != text) {
            model.SetValue(edit_row, static_cast<int32_t>(value));
        }
    }

    text_edit->LeaveTextEditField();

    delete text_edit;
    text_edit = nullptr;

    DrawRow(edit_row);

    edit_row = -1;

    win_draw_rect(window.id, &window.window);
}

bool AiSettingsMenu::Run() {
    bool event_release = false;

    while (!event_done && !event_cancel) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (text_edit) {
            if (key == GNW_KB_KEY_RETURN) {
                FinishEdit(true);
                continue;
            }

            if (key == GNW_KB_KEY_ESCAPE) {
                FinishEdit(false);
                continue;
            }

            /* also keeps the cursor blinking */
            if (text_edit->ProcessKeyPress(key)) {
                continue;
            }

            /* a click anywhere else takes the typed value and goes on to whatever was clicked */
            if (key > 0) {
                FinishEdit(true);
            }
        }

        if (key >= GNW_INPUT_PRESS) {
            if (!event_release) {
                const int32_t value = key - GNW_INPUT_PRESS;

                if (value == GNW_KB_KEY_RETURN) {
                    button_ok->PlaySound();
                } else if (value == GNW_KB_KEY_ESCAPE) {
                    button_cancel->PlaySound();
                } else if (value == AI_SETTINGS_MENU_KEY_DEFAULTS) {
                    button_defaults->PlaySound();
                } else if (!row_buttons.empty()) {
                    row_buttons[0]->PlaySound();
                }
            }

            event_release = true;
            key = -1;
        }

        if (key == GNW_KB_KEY_RETURN) {
            event_done = true;

        } else if (key == GNW_KB_KEY_ESCAPE) {
            event_cancel = true;

        } else if (key == AI_SETTINGS_MENU_KEY_DEFAULTS) {
            model.RestoreDefaults(in_game);

            DrawRows();
            DrawInfo();

            win_draw_rect(window.id, &window.window);

        } else if (key >= AI_SETTINGS_MENU_KEY_PREVIOUS && key < AI_SETTINGS_MENU_KEY_PREVIOUS + row_count) {
            Step(key - AI_SETTINGS_MENU_KEY_PREVIOUS, -1);

        } else if (key >= AI_SETTINGS_MENU_KEY_NEXT && key < AI_SETTINGS_MENU_KEY_NEXT + row_count) {
            Step(key - AI_SETTINGS_MENU_KEY_NEXT, 1);

        } else if (key >= AI_SETTINGS_MENU_KEY_FIELD && key < AI_SETTINGS_MENU_KEY_FIELD + row_count) {
            const int32_t row = key - AI_SETTINGS_MENU_KEY_FIELD;

            if (model.IsChoice(row)) {
                Step(row, 1);

            } else {
                StartEdit(row);
            }
        }
    }

    return event_done;
}

}  // namespace

bool AiTargetingMenu_Menu(AiTargetingConfig& config, bool in_game) {
    AiTargetingModel model(config);
    bool result;

    {
        AiSettingsMenu menu(model, in_game);

        result = menu.Run();
    }

    if (result) {
        config = AiTargeting_Clamp(model.edited);
    }

    return result;
}

bool AiEconomyMenu_Menu(AiEconomyConfig& config, bool in_game) {
    AiEconomyModel model(config);
    bool result;

    {
        AiSettingsMenu menu(model, in_game);

        result = menu.Run();
    }

    if (result) {
        config = AiEconomy_Clamp(model.edited);
    }

    return result;
}

void AiTargetingMenu_Edit(bool in_game) {
    AiTargetingConfig config = in_game ? AiTargeting_GetConfig() : AiTargeting_GetSettingsConfig();

    if (AiTargetingMenu_Menu(config, in_game)) {
        if (in_game) {
            AiTargeting_SetConfig(config);

        } else {
            AiTargeting_SetSettingsConfig(config);
        }
    }
}

void AiEconomyMenu_Edit(bool in_game) {
    AiEconomyConfig config = in_game ? AiEconomy_GetConfig() : AiEconomy_GetSettingsConfig();

    if (AiEconomyMenu_Menu(config, in_game)) {
        if (in_game) {
            AiEconomy_SetConfig(config);

        } else {
            AiEconomy_SetSettingsConfig(config);
        }
    }
}
