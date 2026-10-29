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

#include "aitargetingmenu.hpp"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <new>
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

/* Layout inside the HELPFRAM frame, the same frame the game's message boxes use. Row 0 is the mode, the others are
 * the weights.
 */
static constexpr int32_t AiTargetingMenu_Left{20};
static constexpr int32_t AiTargetingMenu_Right{285};
static constexpr int32_t AiTargetingMenu_TitleUly{10};
static constexpr int32_t AiTargetingMenu_RowsUly{25};
static constexpr int32_t AiTargetingMenu_LabelWidth{112};
static constexpr int32_t AiTargetingMenu_InfoUly{170};
static constexpr int32_t AiTargetingMenu_InfoHeight{22};
static constexpr int32_t AiTargetingMenu_ButtonRowUly{193};
static constexpr int32_t AiTargetingMenu_RowCount{AI_WEIGHT_COUNT + 1};

enum : int32_t {
    AI_TARGETING_MENU_KEY_DEFAULTS = 1000,
    AI_TARGETING_MENU_KEY_PREVIOUS = 1100,
    AI_TARGETING_MENU_KEY_NEXT = 1120,
    AI_TARGETING_MENU_KEY_FIELD = 1140,
};

class AiTargetingMenu : public Window {
    WindowInfo window;
    AiTargetingConfig& config;
    AiTargetingConfig edited;
    bool in_game;
    int32_t row_height;
    int32_t arrow_width;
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
    [[nodiscard]] int32_t GetRowUly(int32_t row) const { return AiTargetingMenu_RowsUly + row * row_height; }
    [[nodiscard]] Rect GetFieldBounds(int32_t row) const;
    void DrawRow(int32_t row);
    void DrawInfo();
    void Step(int32_t row, int32_t direction);
    void StartEdit(int32_t row);
    void FinishEdit(bool accept);

public:
    AiTargetingMenu(AiTargetingConfig& config, bool in_game);
    ~AiTargetingMenu() override;

    bool Run();
};

AiTargetingMenu::AiTargetingMenu(AiTargetingConfig& config, bool in_game)
    : Window(HELPFRAM, GameManager_GetDialogWindowCenterMode()),
      config(config),
      edited(AiTargeting_Clamp(config)),
      in_game(in_game) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UPGLFT_U));

    arrow_width = arrow ? arrow->width : 17;
    row_height = std::min(16, std::max(arrow ? arrow->height + 1 : 16, 15));

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d700), AiTargetingMenu_Left, AiTargetingMenu_TitleUly,
                 AiTargetingMenu_Right - AiTargetingMenu_Left, 12, COLOR_GREEN, true);

    /* keep the background of the description line, it changes with the row in use */
    const int32_t info_width = AiTargetingMenu_Right - AiTargetingMenu_Left;

    info_background = std::make_unique<uint8_t[]>(info_width * AiTargetingMenu_InfoHeight);

    buf_to_buf(&window.buffer[AiTargetingMenu_InfoUly * window.width + AiTargetingMenu_Left], info_width,
               AiTargetingMenu_InfoHeight, window.width, info_background.get(), info_width);

    for (int32_t row = 0; row < AiTargetingMenu_RowCount; ++row) {
        const int32_t uly = GetRowUly(row);
        const Rect field = GetFieldBounds(row);

        Text_TextBox(window.buffer, window.width, row == 0 ? _(d714) : AiTargeting_GetWeightName(row - 1),
                     AiTargetingMenu_Left, uly, AiTargetingMenu_LabelWidth, row_height, GNW_TEXT_OUTLINE | 0xFF, false);

        Button* previous = new (std::nothrow) Button(UPGLFT_U, UPGLFT_D, field.ulx - arrow_width - 2, uly);
        Button* next = new (std::nothrow) Button(UPGRGT_U, UPGRGT_D, field.lrx + 2, uly);
        Button* value = new (std::nothrow) Button(field.ulx, field.uly, field.lrx - field.ulx, field.lry - field.uly);

        const int32_t r_values[] = {AI_TARGETING_MENU_KEY_PREVIOUS + row, AI_TARGETING_MENU_KEY_NEXT + row,
                                    AI_TARGETING_MENU_KEY_FIELD + row};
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

        DrawRow(row);
    }

    button_defaults = CreateButton(HELPOK_U, HELPOK_D, 45, AiTargetingMenu_ButtonRowUly, _(d717),
                                   AI_TARGETING_MENU_KEY_DEFAULTS, KCARG0);
    button_cancel =
        CreateButton(HELPOK_U, HELPOK_D, 115, AiTargetingMenu_ButtonRowUly, _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok = CreateButton(HELPOK_U, HELPOK_D, 185, AiTargetingMenu_ButtonRowUly, _(da62), GNW_KB_KEY_RETURN, NDONE0);

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

AiTargetingMenu::~AiTargetingMenu() {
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

Button* AiTargetingMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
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

Rect AiTargetingMenu::GetFieldBounds(int32_t row) const {
    const int32_t uly = GetRowUly(row);
    const int32_t ulx = AiTargetingMenu_Left + AiTargetingMenu_LabelWidth + arrow_width + 4;
    const int32_t lrx = AiTargetingMenu_Right - arrow_width - 2;

    return {ulx, uly + 1, lrx, uly + row_height - 2};
}

void AiTargetingMenu::DrawRow(int32_t row) {
    const Rect field = GetFieldBounds(row);
    const int32_t width = field.lrx - field.ulx;
    const int32_t height = field.lry - field.uly;
    char text[24];

    buf_fill(&window.buffer[field.uly * window.width + field.ulx], width, height, window.width, COLOR_BLACK);

    if (row == 0) {
        SDL_strlcpy(text, AiTargeting_GetModeName(edited.mode), sizeof(text));

    } else {
        SDL_snprintf(text, sizeof(text), "%i", edited.weights[row - 1]);
    }

    /* the weights do nothing in classic games, show them dimmed */
    const bool active = row == 0 || edited.mode != AI_TARGETING_CLASSIC;

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, field.ulx, field.uly, width, height,
                 active ? 0xA2 : COLOR_ROMAN_SILVER, true);
}

void AiTargetingMenu::DrawInfo() {
    const int32_t width = AiTargetingMenu_Right - AiTargetingMenu_Left;
    const char* text;

    buf_to_buf(info_background.get(), width, AiTargetingMenu_InfoHeight, width,
               &window.buffer[AiTargetingMenu_InfoUly * window.width + AiTargetingMenu_Left], window.width);

    if (info_row == 0) {
        text = edited.mode == AI_TARGETING_BALANCED       ? _(d715)
               : edited.mode == AI_TARGETING_FREE_FOR_ALL ? _(d716)
                                                          : _(d718);

    } else {
        text = AiTargeting_GetWeightDescription(info_row - 1);
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, AiTargetingMenu_Left, AiTargetingMenu_InfoUly, width,
                 AiTargetingMenu_InfoHeight, COLOR_YELLOW, true);
}

void AiTargetingMenu::Step(int32_t row, int32_t direction) {
    info_row = row;

    if (row == 0) {
        edited.mode = (edited.mode + direction + AI_TARGETING_MODE_COUNT) % AI_TARGETING_MODE_COUNT;

        for (int32_t i = 0; i < AiTargetingMenu_RowCount; ++i) {
            DrawRow(i);
        }

    } else {
        const auto& info = AiTargeting_GetWeightInfo(row - 1);

        edited.weights[row - 1] =
            std::clamp(edited.weights[row - 1] + direction * info.step, info.minimum, info.maximum);

        DrawRow(row);
    }

    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void AiTargetingMenu::StartEdit(int32_t row) {
    const Rect field = GetFieldBounds(row);

    info_row = row;
    edit_row = row;

    SDL_snprintf(edit_buffer, sizeof(edit_buffer), "%i", edited.weights[row - 1]);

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

void AiTargetingMenu::FinishEdit(bool accept) {
    if (!text_edit) {
        return;
    }

    if (accept) {
        const char* text = text_edit->GetEditedText();
        char* end = nullptr;
        const long value = std::strtol(text, &end, 10);

        if (end != text) {
            const auto& info = AiTargeting_GetWeightInfo(edit_row - 1);

            edited.weights[edit_row - 1] = std::clamp(static_cast<int32_t>(value), info.minimum, info.maximum);
        }
    }

    text_edit->LeaveTextEditField();

    delete text_edit;
    text_edit = nullptr;

    DrawRow(edit_row);

    edit_row = -1;

    win_draw_rect(window.id, &window.window);
}

bool AiTargetingMenu::Run() {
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
                } else if (value == AI_TARGETING_MENU_KEY_DEFAULTS) {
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

        } else if (key == AI_TARGETING_MENU_KEY_DEFAULTS) {
            const int32_t mode = edited.mode;

            /* the mode stays, the weights go back to the settings (in a game) or to the built-in values */
            edited = in_game ? AiTargeting_GetSettingsConfig() : AiTargeting_GetDefaultConfig();
            edited.mode = mode;

            for (int32_t i = 0; i < AiTargetingMenu_RowCount; ++i) {
                DrawRow(i);
            }

            win_draw_rect(window.id, &window.window);

        } else if (key >= AI_TARGETING_MENU_KEY_PREVIOUS && key < AI_TARGETING_MENU_KEY_PREVIOUS + 20) {
            Step(key - AI_TARGETING_MENU_KEY_PREVIOUS, -1);

        } else if (key >= AI_TARGETING_MENU_KEY_NEXT && key < AI_TARGETING_MENU_KEY_NEXT + 20) {
            Step(key - AI_TARGETING_MENU_KEY_NEXT, 1);

        } else if (key >= AI_TARGETING_MENU_KEY_FIELD && key < AI_TARGETING_MENU_KEY_FIELD + 20) {
            const int32_t row = key - AI_TARGETING_MENU_KEY_FIELD;

            if (row == 0) {
                Step(0, 1);

            } else {
                StartEdit(row);
            }
        }
    }

    if (event_done) {
        config = AiTargeting_Clamp(edited);

        return true;
    }

    return false;
}

bool AiTargetingMenu_Menu(AiTargetingConfig& config, bool in_game) {
    AiTargetingMenu menu(config, in_game);

    return menu.Run();
}
