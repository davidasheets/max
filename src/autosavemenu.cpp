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

#include "autosavemenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <new>
#include <string>
#include <vector>

#include "button.hpp"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "input.h"
#include "mouseevent.hpp"
#include "mousewheel.hpp"
#include "resource_manager.hpp"
#include "saveloadmenu.hpp"
#include "text.hpp"
#include "window.hpp"
#include "window_manager.hpp"

namespace {

/* Layout inside the PREFSPIC frame. */
constexpr int32_t AutosaveMenu_Left{30};
constexpr int32_t AutosaveMenu_Right{370};
constexpr int32_t AutosaveMenu_ListUly{45};
constexpr int32_t AutosaveMenu_RowHeight{30};
constexpr int32_t AutosaveMenu_VisibleRows{10};
constexpr int32_t AutosaveMenu_ButtonsUly{383};

constexpr int32_t AUTOSAVE_MENU_KEY_LOAD{1000};
constexpr int32_t AUTOSAVE_MENU_KEY_CANCEL{1001};
constexpr int32_t AUTOSAVE_MENU_KEY_UP{1002};
constexpr int32_t AUTOSAVE_MENU_KEY_DOWN{1003};
constexpr int32_t AUTOSAVE_MENU_KEY_ROW{1100};

struct AutosaveEntry {
    SaveFileInfo info;
    std::string details;
};

/* the first run of digits of the save name is the turn, "Auto-Saved turn 12" */
int32_t AutosaveMenu_GetTurn(const std::string& save_name) {
    const auto begin = save_name.find_first_of("0123456789");

    if (begin == std::string::npos) {
        return -1;
    }

    return std::atoi(save_name.c_str() + begin);
}

std::string AutosaveMenu_GetDetails(const SaveFileInfo& info) {
    std::string result = info.file_name;
    /* the turn read from the save, or the number in the name of the autosave when the save does not tell */
    const int32_t turn = info.turn >= 0 ? info.turn : AutosaveMenu_GetTurn(info.save_name);
    char text[40];
    SDL_PathInfo path_info;
    SDL_DateTime date_time;

    if (turn >= 0) {
        snprintf(text, sizeof(text), _(d784), turn);

        result += "   ";
        result += text;
    }

    if (SDL_GetPathInfo(info.file_path.string().c_str(), &path_info) &&
        SDL_TimeToDateTime(path_info.modify_time, &date_time, true)) {
        snprintf(text, sizeof(text), "   %04d-%02d-%02d %02d:%02d", date_time.year, date_time.month, date_time.day,
                 date_time.hour, date_time.minute);

        result += text;
    }

    return result;
}

/* the autosave and its backups that can be read, the newest first */
std::vector<AutosaveEntry> AutosaveMenu_GetEntries(const MissionCategory mission_category) {
    std::vector<AutosaveEntry> entries;
    const auto save_file_category = SaveLoad_GetSaveFileCategory(mission_category);
    const auto file_name = SaveLoad_GetSaveFileName(save_file_category, SaveLoadMenu_AutosaveSlot);
    const auto save_path = (ResourceManager_FilePathGamePref / file_name).lexically_normal();
    std::error_code ec;

    for (int32_t index = -1; index < SaveLoadMenu_AutosaveBackupsMax; ++index) {
        const auto path = index < 0 ? save_path : SaveLoadMenu_GetAutosaveBackupPath(save_path, index);
        AutosaveEntry entry;

        if (std::filesystem::exists(path, ec) && SaveLoad_GetSaveFileInfo(path, entry.info) &&
            SaveLoad_IsSaveFileFormatSupported(entry.info.version)) {
            entry.details = AutosaveMenu_GetDetails(entry.info);

            entries.push_back(std::move(entry));
        }
    }

    return entries;
}

class AutosaveMenu : public Window {
    WindowInfo window;
    std::vector<AutosaveEntry> entries;
    std::vector<Button*> row_buttons;
    Button* button_up{nullptr};
    Button* button_down{nullptr};
    Button* button_load{nullptr};
    Button* button_cancel{nullptr};
    std::vector<uint8_t> list_background;
    int32_t first_row{0};
    int32_t selected{-1};
    bool exit_menu{false};
    bool accepted{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    [[nodiscard]] int32_t GetVisibleRows() const {
        return std::min(AutosaveMenu_VisibleRows, static_cast<int32_t>(entries.size()) - first_row);
    }
    void DrawList();
    void Scroll(int32_t rows);
    void Select(int32_t entry);

public:
    explicit AutosaveMenu(const MissionCategory mission_category);
    ~AutosaveMenu() override;

    bool Run(SaveFileInfo& save_file_info);
};

AutosaveMenu::AutosaveMenu(const MissionCategory mission_category)
    : Window(PREFSPIC, GameManager_GetDialogWindowCenterMode()), entries(AutosaveMenu_GetEntries(mission_category)) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d782), 108, 12, 184, 17, COLOR_GREEN, true, true);

    /* keep the background of the list, it is drawn again when the selection or the first row changes */
    const int32_t list_width = AutosaveMenu_Right - AutosaveMenu_Left;
    const int32_t list_height = AutosaveMenu_VisibleRows * AutosaveMenu_RowHeight;

    list_background.resize(list_width * list_height);

    buf_to_buf(&window.buffer[AutosaveMenu_ListUly * window.width + AutosaveMenu_Left], list_width, list_height,
               window.width, list_background.data(), list_width);

    for (int32_t i = 0; i < AutosaveMenu_VisibleRows; ++i) {
        Button* button = new (std::nothrow) Button(AutosaveMenu_Left, AutosaveMenu_ListUly + i * AutosaveMenu_RowHeight,
                                                   list_width, AutosaveMenu_RowHeight - 2);

        button->SetPValue(AUTOSAVE_MENU_KEY_ROW + i);
        button->SetSfx(KCARG0);
        button->RegisterButton(window.id);

        row_buttons.push_back(button);
    }

    button_up = CreateButton(MNUUAROU, MNUUAROD, AutosaveMenu_Left, AutosaveMenu_ButtonsUly - 4, nullptr,
                             AUTOSAVE_MENU_KEY_UP, KCARG0);
    button_down = CreateButton(MNUDAROU, MNUDAROD, AutosaveMenu_Left + 32, AutosaveMenu_ButtonsUly - 4, nullptr,
                               AUTOSAVE_MENU_KEY_DOWN, KCARG0);
    button_cancel =
        CreateButton(PRFCAN_U, PRFCAN_D, 125, AutosaveMenu_ButtonsUly, _(3fda), AUTOSAVE_MENU_KEY_CANCEL, NCANC0);
    button_load =
        CreateButton(PRFDNE_U, PRFDNE_D, 215, AutosaveMenu_ButtonsUly, _(f846), AUTOSAVE_MENU_KEY_LOAD, NDONE0);

    if (!entries.empty()) {
        selected = 0;
    }

    DrawList();
}

AutosaveMenu::~AutosaveMenu() {
    for (auto button : row_buttons) {
        delete button;
    }

    delete button_up;
    delete button_down;
    delete button_load;
    delete button_cancel;

    MouseEvent::Clear();
}

Button* AutosaveMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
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

void AutosaveMenu::DrawList() {
    const int32_t list_width = AutosaveMenu_Right - AutosaveMenu_Left;
    const int32_t list_height = AutosaveMenu_VisibleRows * AutosaveMenu_RowHeight;

    buf_to_buf(list_background.data(), list_width, list_height, list_width,
               &window.buffer[AutosaveMenu_ListUly * window.width + AutosaveMenu_Left], window.width);

    if (entries.empty()) {
        Text_SetFont(GNW_TEXT_FONT_5);
        Text_TextBox(window.buffer, window.width, _(d785), AutosaveMenu_Left, AutosaveMenu_ListUly, list_width,
                     AutosaveMenu_RowHeight, COLOR_YELLOW, true);

    } else {
        for (int32_t i = 0; i < GetVisibleRows(); ++i) {
            const auto& entry = entries[first_row + i];
            const bool is_selected = first_row + i == selected;
            const int32_t uly = AutosaveMenu_ListUly + i * AutosaveMenu_RowHeight;
            const int32_t height = AutosaveMenu_RowHeight - 2;
            const int32_t color = is_selected ? COLOR_YELLOW : 0xA2;

            buf_fill(&window.buffer[uly * window.width + AutosaveMenu_Left], list_width, height, window.width,
                     COLOR_BLACK);

            if (is_selected) {
                draw_line(window.buffer, window.width, AutosaveMenu_Left, uly, AutosaveMenu_Right - 1, uly,
                          COLOR_GREEN);
                draw_line(window.buffer, window.width, AutosaveMenu_Left, uly + height - 1, AutosaveMenu_Right - 1,
                          uly + height - 1, COLOR_GREEN);
                draw_line(window.buffer, window.width, AutosaveMenu_Left, uly, AutosaveMenu_Left, uly + height - 1,
                          COLOR_GREEN);
                draw_line(window.buffer, window.width, AutosaveMenu_Right - 1, uly, AutosaveMenu_Right - 1,
                          uly + height - 1, COLOR_GREEN);
            }

            Text_SetFont(GNW_TEXT_FONT_5);
            Text_TextBox(window.buffer, window.width, entry.info.save_name.c_str(), AutosaveMenu_Left + 6, uly + 1,
                         list_width - 12, 14, color, false);

            Text_SetFont(GNW_TEXT_FONT_2);
            Text_TextBox(window.buffer, window.width, entry.details.c_str(), AutosaveMenu_Left + 6, uly + 15,
                         list_width - 12, 12, color, false);
        }
    }

    win_draw_rect(window.id, &window.window);
}

void AutosaveMenu::Scroll(int32_t rows) {
    const int32_t max_first_row = std::max(0, static_cast<int32_t>(entries.size()) - AutosaveMenu_VisibleRows);
    const int32_t new_first_row = std::clamp(first_row + rows, 0, max_first_row);

    if (new_first_row != first_row) {
        first_row = new_first_row;

        DrawList();
    }
}

void AutosaveMenu::Select(int32_t entry) {
    if (entry >= 0 && entry < static_cast<int32_t>(entries.size())) {
        selected = entry;

        /* the keys move the selection out of the visible rows */
        if (selected < first_row) {
            first_row = selected;

        } else if (selected >= first_row + AutosaveMenu_VisibleRows) {
            first_row = selected - AutosaveMenu_VisibleRows + 1;
        }

        DrawList();
    }
}

bool AutosaveMenu::Run(SaveFileInfo& save_file_info) {
    bool event_release = false;

    MouseWheel_Reset();

    while (!exit_menu) {
        int32_t key = get_input();

        {
            /* the wheel scrolls the list by a row like the up and down buttons, without their click sound */
            const int32_t notches = MouseWheel_TakeNotches();
            int32_t x;
            int32_t y;

            GetCursorPosition(x, y);

            if (notches != 0 && x >= window.window.ulx && x < window.window.lrx && y >= window.window.uly &&
                y < window.window.lry) {
                Scroll(-notches);
            }
        }

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (key >= GNW_INPUT_PRESS) {
            if (!event_release) {
                const int32_t value = key - GNW_INPUT_PRESS;

                if (value == AUTOSAVE_MENU_KEY_LOAD) {
                    button_load->PlaySound();
                } else if (value == AUTOSAVE_MENU_KEY_CANCEL || value == GNW_KB_KEY_ESCAPE) {
                    button_cancel->PlaySound();
                } else if (value == AUTOSAVE_MENU_KEY_UP) {
                    button_up->PlaySound();
                } else if (value == AUTOSAVE_MENU_KEY_DOWN) {
                    button_down->PlaySound();
                }
            }

            event_release = true;

            continue;
        }

        if (key >= AUTOSAVE_MENU_KEY_ROW && key < AUTOSAVE_MENU_KEY_ROW + AutosaveMenu_VisibleRows) {
            Select(first_row + key - AUTOSAVE_MENU_KEY_ROW);

            continue;
        }

        switch (key) {
            case GNW_KB_KEY_RETURN:
            case AUTOSAVE_MENU_KEY_LOAD: {
                if (selected >= 0) {
                    save_file_info = entries[selected].info;

                    accepted = true;
                    exit_menu = true;
                }
            } break;

            case GNW_KB_KEY_ESCAPE:
            case AUTOSAVE_MENU_KEY_CANCEL: {
                exit_menu = true;
            } break;

            case AUTOSAVE_MENU_KEY_UP: {
                Scroll(-1);
            } break;

            case AUTOSAVE_MENU_KEY_DOWN: {
                Scroll(1);
            } break;

            case GNW_KB_KEY_UP: {
                Select(selected - 1);
            } break;

            case GNW_KB_KEY_DOWN: {
                Select(selected + 1);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                Select(std::max(0, selected - AutosaveMenu_VisibleRows));
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                Select(std::min(static_cast<int32_t>(entries.size()) - 1, selected + AutosaveMenu_VisibleRows));
            } break;
        }
    }

    return accepted;
}

}  // namespace

bool AutosaveMenu_Menu(const MissionCategory mission_category, SaveFileInfo& save_file_info) {
    AutosaveMenu menu(mission_category);

    const bool result = menu.Run(save_file_info);

    MouseWheel_Reset();

    return result;
}
