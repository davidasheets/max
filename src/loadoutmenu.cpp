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

#include "loadoutmenu.hpp"

#include <algorithm>
#include <memory>
#include <new>
#include <vector>

#include "button.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "loadout.hpp"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "resource_manager.hpp"
#include "text.hpp"
#include "textedit.hpp"
#include "window.hpp"
#include "window_manager.hpp"

/* Layout inside the HELPFRAM frame, the same frame the game's message boxes use. */
static constexpr int32_t LoadoutMenu_Left{20};
static constexpr int32_t LoadoutMenu_Width{265};
static constexpr int32_t LoadoutMenu_TitleUly{14};
static constexpr int32_t LoadoutMenu_ListUly{30};
static constexpr int32_t LoadoutMenu_RowHeight{12};
static constexpr int32_t LoadoutMenu_InfoUly{164};
static constexpr int32_t LoadoutMenu_InfoHeight{24};
static constexpr int32_t LoadoutMenu_ButtonRowUly{193};

enum : int32_t {
    LOADOUT_MENU_KEY_UP = 1000,
    LOADOUT_MENU_KEY_DOWN = 1001,
    LOADOUT_MENU_KEY_ROW_0 = 1100,
};

class LoadoutMenu : public Window {
    WindowInfo window;
    bool save_mode;
    int32_t row_count;
    std::vector<LoadoutFile> files;
    int32_t first_row{0};
    int32_t selected{-1};
    Button* button_ok{nullptr};
    Button* button_cancel{nullptr};
    Button* button_up{nullptr};
    Button* button_down{nullptr};
    std::vector<Button*> row_buttons;
    TextEdit* text_edit{nullptr};
    char name_buffer[64]{};
    bool event_done{false};
    bool event_cancel{false};

    [[nodiscard]] int32_t GetCount() const { return static_cast<int32_t>(files.size()); }

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    void DrawList();
    void DrawInfo();
    void Select(int32_t index);
    void Scroll(int32_t rows);

public:
    LoadoutMenu(bool save_mode, const std::string& name);
    ~LoadoutMenu() override;

    [[nodiscard]] std::filesystem::path Run(std::string& name);
};

LoadoutMenu::LoadoutMenu(bool save_mode, const std::string& name)
    : Window(HELPFRAM, GameManager_GetDialogWindowCenterMode()), save_mode(save_mode), files(Loadout_List()) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    /* save mode keeps the bottom rows for the name field */
    row_count =
        ((save_mode ? LoadoutMenu_InfoUly - 4 : LoadoutMenu_InfoUly) - LoadoutMenu_ListUly) / LoadoutMenu_RowHeight;

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, save_mode ? _(d7e0) : _(d7e1), LoadoutMenu_Left, LoadoutMenu_TitleUly,
                 LoadoutMenu_Width, 12, COLOR_GREEN, true);

    button_cancel = CreateButton(XFRCAN_U, XFRCAN_D, 85, LoadoutMenu_ButtonRowUly, _(2879), GNW_KB_KEY_ESCAPE, NCANC0);
    button_ok = CreateButton(HELPOK_U, HELPOK_D, 155, LoadoutMenu_ButtonRowUly, save_mode ? _(d7e2) : _(d7e3),
                             GNW_KB_KEY_RETURN, NDONE0);
    button_up = CreateButton(BLDUP__U, BLDUP__D, 20, 197, nullptr, LOADOUT_MENU_KEY_UP, KCARG0);
    button_down = CreateButton(BLDDWN_U, BLDDWN_D, 40, 197, nullptr, LOADOUT_MENU_KEY_DOWN, KCARG0);

    for (int32_t i = 0; i < row_count; ++i) {
        Button* button = new (std::nothrow) Button(LoadoutMenu_Left, LoadoutMenu_ListUly + i * LoadoutMenu_RowHeight,
                                                   LoadoutMenu_Width, LoadoutMenu_RowHeight);

        button->SetRValue(LOADOUT_MENU_KEY_ROW_0 + i);
        button->SetPValue(GNW_INPUT_PRESS + LOADOUT_MENU_KEY_ROW_0 + i);
        button->SetSfx(KCARG0);
        button->RegisterButton(window.id);

        row_buttons.push_back(button);
    }

    if (save_mode) {
        const int32_t label_width = 40;
        const int32_t field_uly = LoadoutMenu_InfoUly + 6;

        Text_TextBox(window.buffer, window.width, _(d7e4), LoadoutMenu_Left, field_uly, label_width, 12,
                     GNW_TEXT_OUTLINE | 0xFF, false);

        buf_fill(&window.buffer[field_uly * window.width + LoadoutMenu_Left + label_width],
                 LoadoutMenu_Width - label_width, 12, window.width, COLOR_BLACK);

        SDL_utf8strlcpy(name_buffer, name.c_str(), sizeof(name_buffer));

        text_edit = new (std::nothrow)
            TextEdit(&window, name_buffer, sizeof(name_buffer) - 1, LoadoutMenu_Left + label_width + 3, field_uly + 1,
                     LoadoutMenu_Width - label_width - 6, 10, 0xA2, GNW_TEXT_FONT_5);
        text_edit->SetMode(TEXTEDIT_MODE_STR);
        text_edit->LoadBgImage();
        text_edit->SetEditedText(name_buffer);
        text_edit->DrawFullText();
        text_edit->EnterTextEditField();

    } else if (GetCount() > 0) {
        selected = 0;
    }

    DrawList();
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

LoadoutMenu::~LoadoutMenu() {
    if (text_edit) {
        text_edit->LeaveTextEditField();
        delete text_edit;
    }

    delete button_ok;
    delete button_cancel;
    delete button_up;
    delete button_down;

    for (auto button : row_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* LoadoutMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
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

void LoadoutMenu::DrawList() {
    const int32_t list_height = row_count * LoadoutMenu_RowHeight + 2;
    uint8_t* list = &window.buffer[(LoadoutMenu_ListUly - 1) * window.width + LoadoutMenu_Left];

    buf_fill(list, LoadoutMenu_Width, list_height, window.width, COLOR_BLACK);

    Text_SetFont(GNW_TEXT_FONT_5);

    if (files.empty()) {
        Text_TextBox(window.buffer, window.width, _(d7e5), LoadoutMenu_Left + 4, LoadoutMenu_ListUly,
                     LoadoutMenu_Width - 8, LoadoutMenu_RowHeight, COLOR_GREEN, false);
    }

    for (int32_t row = 0; row < row_count; ++row) {
        const int32_t index = first_row + row;

        if (index >= GetCount()) {
            row_buttons[row]->Disable(false);
            continue;
        }

        row_buttons[row]->Enable(true, false);

        const int32_t uly = LoadoutMenu_ListUly + row * LoadoutMenu_RowHeight;
        std::string text = files[index].name;

        while (!text.empty() && Text_GetWidth(text.c_str()) > LoadoutMenu_Width - 10) {
            text.pop_back();
        }

        if (index == selected) {
            draw_box(window.buffer, window.width, LoadoutMenu_Left + 1, uly, LoadoutMenu_Left + LoadoutMenu_Width - 2,
                     uly + LoadoutMenu_RowHeight - 1, COLOR_RED);
        }

        Text_TextBox(window.buffer, window.width, text.c_str(), LoadoutMenu_Left + 4, uly, LoadoutMenu_Width - 8,
                     LoadoutMenu_RowHeight, index == selected ? COLOR_YELLOW : COLOR_GREEN, false);
    }

    if (first_row > 0) {
        button_up->Enable(true, false);
    } else {
        button_up->Disable(false);
    }

    if (first_row + row_count < GetCount()) {
        button_down->Enable(true, false);
    } else {
        button_down->Disable(false);
    }
}

void LoadoutMenu::DrawInfo() {
    if (save_mode) {
        return;
    }

    uint8_t* info = &window.buffer[LoadoutMenu_InfoUly * window.width + LoadoutMenu_Left];

    buf_fill(info, LoadoutMenu_Width, LoadoutMenu_InfoHeight, window.width, COLOR_BLACK);

    if (selected < 0 || selected >= GetCount()) {
        return;
    }

    Loadout loadout;
    std::string error;
    char text[200];

    if (Loadout_Load(files[selected].path, loadout, error)) {
        int32_t units = 0;

        for (const auto& unit : loadout.units) {
            units += unit.free ? 0 : 1;
        }

        snprintf(text, sizeof(text), _(d7eb), units, static_cast<int32_t>(loadout.upgrades.size()), loadout.cost);

    } else {
        SDL_utf8strlcpy(text, error.c_str(), sizeof(text));
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, text, LoadoutMenu_Left + 4, LoadoutMenu_InfoUly, LoadoutMenu_Width - 8,
                 LoadoutMenu_InfoHeight, COLOR_GREEN, true);
}

void LoadoutMenu::Select(int32_t index) {
    if (index < 0 || index >= GetCount()) {
        return;
    }

    selected = index;

    if (selected < first_row) {
        first_row = selected;

    } else if (selected >= first_row + row_count) {
        first_row = selected - row_count + 1;
    }

    if (save_mode && text_edit) {
        /* picking a saved loadout replaces it */
        text_edit->SetEditedText(files[selected].name.c_str());
        text_edit->DrawFullText(false);
    }

    DrawList();
    DrawInfo();

    win_draw_rect(window.id, &window.window);
}

void LoadoutMenu::Scroll(int32_t rows) {
    const int32_t last_first_row = std::max(0, GetCount() - row_count);
    const int32_t new_first_row = std::clamp(first_row + rows, 0, last_first_row);

    if (new_first_row != first_row) {
        first_row = new_first_row;

        DrawList();
        win_draw_rect(window.id, &window.window);
    }
}

std::filesystem::path LoadoutMenu::Run(std::string& name) {
    bool event_release = false;

    MouseWheel_Reset();

    while (!event_done && !event_cancel) {
        int32_t key = get_input();

        {
            /* the wheel pages the list like the up and down buttons, without their click sound */
            const int32_t notches = MouseWheel_TakeNotches();
            int32_t x;
            int32_t y;

            GetCursorPosition(x, y);

            if (notches != 0 && x >= window.window.ulx && x < window.window.lrx && y >= window.window.uly &&
                y < window.window.lry) {
                Scroll(-row_count * notches);
            }
        }

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (key >= GNW_INPUT_PRESS) {
            if (!event_release) {
                const int32_t value = key - GNW_INPUT_PRESS;

                if (value == GNW_KB_KEY_RETURN) {
                    button_ok->PlaySound();
                } else if (value == GNW_KB_KEY_ESCAPE) {
                    button_cancel->PlaySound();
                } else if (value == LOADOUT_MENU_KEY_UP || value == LOADOUT_MENU_KEY_DOWN) {
                    button_up->PlaySound();
                } else if (value >= LOADOUT_MENU_KEY_ROW_0) {
                    row_buttons[0]->PlaySound();
                }
            }

            event_release = true;
            key = -1;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN: {
                event_done = true;
            } break;

            case GNW_KB_KEY_ESCAPE: {
                event_cancel = true;
            } break;

            case LOADOUT_MENU_KEY_UP:
            case GNW_KB_KEY_PAGEUP: {
                Scroll(-row_count);
            } break;

            case LOADOUT_MENU_KEY_DOWN:
            case GNW_KB_KEY_PAGEDOWN: {
                Scroll(row_count);
            } break;

            case GNW_KB_KEY_UP: {
                if (!save_mode) {
                    Select(selected - 1);
                }
            } break;

            case GNW_KB_KEY_DOWN: {
                if (!save_mode) {
                    Select(selected + 1);
                }
            } break;

            default: {
                if (key >= LOADOUT_MENU_KEY_ROW_0 && key < LOADOUT_MENU_KEY_ROW_0 + row_count) {
                    Select(first_row + key - LOADOUT_MENU_KEY_ROW_0);

                } else if (text_edit) {
                    /* also keeps the cursor blinking */
                    text_edit->ProcessKeyPress(key);
                }
            } break;
        }

        if (event_done) {
            if (save_mode) {
                text_edit->AcceptEditedText();

                std::string typed = name_buffer;

                typed.erase(0, typed.find_first_not_of(' '));
                typed.erase(typed.find_last_not_of(' ') + 1);

                if (typed.empty()) {
                    /* nothing to save under */
                    event_done = false;
                    text_edit->EnterTextEditField();
                    continue;
                }

                name = typed;

                return Loadout_GetPath(typed);
            }

            if (selected < 0 || selected >= GetCount()) {
                event_done = false;
                continue;
            }

            name = files[selected].name;

            return files[selected].path;
        }

        GameManager_ProcessState(false);
    }

    return {};
}

std::filesystem::path LoadoutMenu_Menu(bool save_mode, std::string& name) {
    LoadoutMenu menu(save_mode, name);

    std::filesystem::path path = menu.Run(name);

    MouseWheel_Reset();

    return path;
}
