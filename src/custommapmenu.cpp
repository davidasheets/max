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

#include "custommapmenu.hpp"

#include <algorithm>
#include <memory>
#include <new>
#include <string>

#include "button.hpp"
#include "custommaps.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "randomizer.hpp"
#include "randommapmenu.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.h"
#include "text.hpp"
#include "window_manager.hpp"

/* The screen reuses the planet selection background. The six map frames in its middle are covered with stone
 * texture taken from the bottom left corner of the same picture, and the list and preview panels are drawn on top.
 * All coordinates are in the 640 x 480 menu space.
 */
static constexpr Rect CustomMapMenu_CoverArea{178, 36, 600, 320};
static constexpr Rect CustomMapMenu_StonePatch{4, 420, 124, 476};
static constexpr Rect CustomMapMenu_ListPanel{186, 44, 382, 312};
static constexpr Rect CustomMapMenu_PreviewPanel{392, 44, 592, 244};
static constexpr Rect CustomMapMenu_InfoPanel{392, 252, 592, 312};
static constexpr int32_t CustomMapMenu_ListRowHeight{16};
static constexpr int32_t CustomMapMenu_ListRows{15};
static constexpr int32_t CustomMapMenu_ListTextInset{6};
static constexpr int32_t CustomMapMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t CustomMapMenu_FrameColor{0x5E};

enum : int32_t {
    CUSTOM_MAP_MENU_BUTTON_UP,
    CUSTOM_MAP_MENU_BUTTON_DOWN,
    CUSTOM_MAP_MENU_BUTTON_RANDOM,
    CUSTOM_MAP_MENU_BUTTON_CANCEL,
    CUSTOM_MAP_MENU_BUTTON_HELP,
    CUSTOM_MAP_MENU_BUTTON_DONE,
    CUSTOM_MAP_MENU_BUTTON_GENERATE,
    CUSTOM_MAP_MENU_BUTTON_EDIT,
    CUSTOM_MAP_MENU_BUTTON_ROW_0,
    CUSTOM_MAP_MENU_BUTTON_COUNT = CUSTOM_MAP_MENU_BUTTON_ROW_0 + CustomMapMenu_ListRows
};

std::string CustomMapMenu_FitText(const std::string& text, int32_t width) {
    if (Text_GetWidth(text.c_str()) <= width) {
        return text;
    }

    std::string result = text;

    while (!result.empty() && Text_GetWidth((result + "...").c_str()) > width) {
        result.pop_back();
    }

    return result + "...";
}

class CustomMapMenu {
    WindowInfo* m_window{nullptr};
    Button* m_buttons[CUSTOM_MAP_MENU_BUTTON_COUNT]{};
    Image* m_name_background{nullptr};
    Image* m_description_background{nullptr};
    std::unique_ptr<uint8_t[]> m_stone;
    MenuTitleItem m_title{{230, 6, 410, 26}, _(c0a4)};
    MenuTitleItem m_name{{16, 61, 165, 80}, ""};
    MenuTitleItem m_description{{41, 350, 600, 409}, ""};
    int32_t m_selected{-1};
    int32_t m_first_row{0};
    bool m_done{false};
    bool m_cancel{false};
    bool m_generate{false};
    bool m_edit{false};

    [[nodiscard]] int32_t GetCount() const { return static_cast<int32_t>(CustomMaps_GetCount()); }
    [[nodiscard]] int32_t ScaleX(int32_t x) const { return WindowManager_ScaleUlx(m_window, x); }
    [[nodiscard]] int32_t ScaleY(int32_t y) const { return WindowManager_ScaleUly(m_window, y); }
    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const {
        return &m_window->buffer[WindowManager_ScaleOffset(m_window, x, y)];
    }

    void CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption, ResourceID sfx);
    void CoverMapFrames();
    void DrawPanel(const Rect& bounds);
    void DrawList();
    void DrawPreview();
    void DrawTexts();
    void Redraw();
    void Select(int32_t index);
    void Scroll(int32_t rows);

public:
    explicit CustomMapMenu(int32_t world, bool pick = false);
    ~CustomMapMenu();

    [[nodiscard]] bool Run(int32_t& world);
    [[nodiscard]] bool GenerateRequested() const { return m_generate; }
    /* the world index of the map to edit, -1 if EDIT was not clicked */
    [[nodiscard]] int32_t EditRequested() const { return m_edit ? CUSTOM_MAPS_WORLD_BASE + m_selected : -1; }
};

CustomMapMenu::CustomMapMenu(int32_t world, bool pick) {
    m_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);

    if (CustomMaps_IsCustomWorld(world)) {
        m_selected = world - CUSTOM_MAPS_WORLD_BASE;

    } else if (GetCount() > 0) {
        m_selected = 0;
    }

    if (m_selected >= CustomMapMenu_ListRows) {
        m_first_row = m_selected - CustomMapMenu_ListRows / 2;
    }

    mouse_hide();

    WindowManager_LoadBigImage(PLANETSE, m_window, m_window->width, false, false, -1, -1, true);

    CoverMapFrames();

    m_name_background =
        new (std::nothrow) Image(ScaleX(m_name.bounds.ulx), ScaleY(m_name.bounds.uly),
                                 m_name.bounds.lrx - m_name.bounds.ulx + 1, m_name.bounds.lry - m_name.bounds.uly + 1);
    m_name_background->Copy(m_window);

    m_description_background = new (std::nothrow)
        Image(ScaleX(m_description.bounds.ulx), ScaleY(m_description.bounds.uly),
              m_description.bounds.lrx - m_description.bounds.ulx, m_description.bounds.lry - m_description.bounds.uly);
    m_description_background->Copy(m_window);

    CreateButton(CUSTOM_MAP_MENU_BUTTON_UP, MNUUAROU, 60, 248, nullptr, PSELW0);
    CreateButton(CUSTOM_MAP_MENU_BUTTON_DOWN, MNUDAROU, 92, 248, nullptr, PSELW0);
    CreateButton(CUSTOM_MAP_MENU_BUTTON_RANDOM, MNUBTN4U, 243, 438, _(67bc), PDONE0);
    CreateButton(CUSTOM_MAP_MENU_BUTTON_CANCEL, MNUBTN4U, 354, 438, _(9d35), PCANC0);
    CreateButton(CUSTOM_MAP_MENU_BUTTON_HELP, MNUBTN5U, 465, 438, _(8a8d), PHELP0);
    CreateButton(CUSTOM_MAP_MENU_BUTTON_DONE, MNUBTN6U, 514, 438, _(bf2c), PDONE0);

    if (!pick && RandomMapMenu_IsEnabled()) {
        CreateButton(CUSTOM_MAP_MENU_BUTTON_GENERATE, MNUBTN4U, 132, 438, _(dd01), PSELW0);
    }

    if (!pick && RandomMapMenu_IsEnabled() && RandomMapMenu_IsEditorEnabled()) {
        CreateButton(CUSTOM_MAP_MENU_BUTTON_EDIT, MNUBTN4U, 40, 288, _(dd38), PSELW0);
    }

    for (int32_t i = 0; i < CustomMapMenu_ListRows; ++i) {
        CreateButton(CUSTOM_MAP_MENU_BUTTON_ROW_0 + i, INVALID_ID, CustomMapMenu_ListPanel.ulx + 2,
                     CustomMapMenu_ListPanel.uly + 4 + i * CustomMapMenu_ListRowHeight, nullptr, PSELM0);
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    menu_draw_menu_title(m_window, &m_title, COLOR_GREEN, true);

    Redraw();

    mouse_show();
}

CustomMapMenu::~CustomMapMenu() {
    for (auto& button : m_buttons) {
        delete button;
    }

    delete m_name_background;
    delete m_description_background;
}

void CustomMapMenu::CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption,
                                 ResourceID sfx) {
    Button* button;

    Text_SetFont(GNW_TEXT_FONT_1);

    if (image == INVALID_ID) {
        button = new (std::nothrow)
            Button(ScaleX(ulx), ScaleY(uly), CustomMapMenu_ListPanel.lrx - CustomMapMenu_ListPanel.ulx - 4,
                   CustomMapMenu_ListRowHeight);

    } else {
        button = new (std::nothrow) Button(image, static_cast<ResourceID>(image + 1), ScaleX(ulx), ScaleY(uly));

        if (caption) {
            button->SetCaption(caption);
        }
    }

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(sfx);
    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = button;
}

void CustomMapMenu::CoverMapFrames() {
    const int32_t patch_width = CustomMapMenu_StonePatch.lrx - CustomMapMenu_StonePatch.ulx;
    const int32_t patch_height = CustomMapMenu_StonePatch.lry - CustomMapMenu_StonePatch.uly;

    m_stone = std::make_unique<uint8_t[]>(patch_width * patch_height);

    buf_to_buf(BufferAt(CustomMapMenu_StonePatch.ulx, CustomMapMenu_StonePatch.uly), patch_width, patch_height,
               m_window->width, m_stone.get(), patch_width);

    for (int32_t y = CustomMapMenu_CoverArea.uly; y < CustomMapMenu_CoverArea.lry; y += patch_height) {
        for (int32_t x = CustomMapMenu_CoverArea.ulx; x < CustomMapMenu_CoverArea.lrx; x += patch_width) {
            const int32_t width = std::min(patch_width, CustomMapMenu_CoverArea.lrx - x);
            const int32_t height = std::min(patch_height, CustomMapMenu_CoverArea.lry - y);

            buf_to_buf(m_stone.get(), width, height, patch_width, BufferAt(x, y), m_window->width);
        }
    }

    DrawPanel(CustomMapMenu_ListPanel);
    DrawPanel(CustomMapMenu_PreviewPanel);
    DrawPanel(CustomMapMenu_InfoPanel);
}

void CustomMapMenu::DrawPanel(const Rect& bounds) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
             m_window->width, CustomMapMenu_PanelColor);

    draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx - 1), ScaleY(bounds.uly - 1), ScaleX(bounds.lrx + 1),
             ScaleY(bounds.lry + 1), CustomMapMenu_FrameColor);
}

void CustomMapMenu::DrawList() {
    const Rect& panel = CustomMapMenu_ListPanel;

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             CustomMapMenu_PanelColor);

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t text_width = panel.lrx - panel.ulx - 2 * CustomMapMenu_ListTextInset;

    for (int32_t row = 0; row < CustomMapMenu_ListRows; ++row) {
        const int32_t index = m_first_row + row;
        const auto map = CustomMaps_GetMap(index);
        const int32_t row_uly = panel.uly + 4 + row * CustomMapMenu_ListRowHeight;

        if (!map) {
            m_buttons[CUSTOM_MAP_MENU_BUTTON_ROW_0 + row]->Disable(false);
            continue;
        }

        m_buttons[CUSTOM_MAP_MENU_BUTTON_ROW_0 + row]->Enable(true, false);

        const std::string title = CustomMapMenu_FitText(map->title, text_width);

        const bool selected = index == m_selected;

        if (selected) {
            draw_box(m_window->buffer, m_window->width, ScaleX(panel.ulx + 2), ScaleY(row_uly), ScaleX(panel.lrx - 2),
                     ScaleY(row_uly + CustomMapMenu_ListRowHeight - 1), COLOR_RED);
        }

        Text_TextBox(m_window->buffer, m_window->width, title.c_str(), ScaleX(panel.ulx + CustomMapMenu_ListTextInset),
                     ScaleY(row_uly), text_width, CustomMapMenu_ListRowHeight, selected ? COLOR_YELLOW : COLOR_GREEN,
                     false, true);
    }

    /* scroll position, e.g. "16-30 of 42" */
    if (GetCount() > CustomMapMenu_ListRows) {
        char text[40];

        snprintf(text, sizeof(text), _(c0a7), m_first_row + 1,
                 std::min(m_first_row + CustomMapMenu_ListRows, GetCount()), GetCount());

        Text_TextBox(m_window->buffer, m_window->width, text, ScaleX(panel.ulx + CustomMapMenu_ListTextInset),
                     ScaleY(panel.lry - 12), text_width, 10, COLOR_GREEN, true, true);
    }
}

void CustomMapMenu::DrawPreview() {
    const Rect& panel = CustomMapMenu_PreviewPanel;
    const Rect& info = CustomMapMenu_InfoPanel;

    buf_fill(BufferAt(panel.ulx, panel.uly), panel.lrx - panel.ulx + 1, panel.lry - panel.uly + 1, m_window->width,
             CustomMapMenu_PanelColor);
    buf_fill(BufferAt(info.ulx, info.uly), info.lrx - info.ulx + 1, info.lry - info.uly + 1, m_window->width,
             CustomMapMenu_PanelColor);

    const auto map = CustomMaps_GetMap(m_selected);

    if (!map) {
        return;
    }

    /* planet picture of the world type */
    const ResourceID planet_picture = static_cast<ResourceID>(SNOW_PIC + map->world_type);
    uint8_t* picture = ResourceManager_ReadResource(planet_picture);

    if (picture) {
        const auto header = reinterpret_cast<struct ImageBigHeader*>(picture);
        const int32_t ulx = header->ulx;
        const int32_t uly = header->uly;

        delete[] picture;

        WindowManager_LoadBigImage(planet_picture, m_window, m_window->width, false, false, ScaleX(ulx), ScaleY(uly),
                                   false);
    }

    /* minimap */
    const int32_t inset = 4;
    const int32_t slot_width = panel.lrx - panel.ulx + 1 - 2 * inset;
    const int32_t slot_height = panel.lry - panel.uly + 1 - 2 * inset;

    if (!CustomMaps_DrawMinimap(map->path, BufferAt(panel.ulx + inset, panel.uly + inset), m_window->width, slot_width,
                                slot_height)) {
        SDL_Log("Custom map menu: cannot draw the preview of %s.", map->path.string().c_str());
    }

    /* size, world type and file name */
    const char* world_types[CUSTOM_MAP_WORLD_TYPE_COUNT] = {_(c0a8), _(c0a9), _(c0aa), _(c0ab)};
    char size[60];

    snprintf(size, sizeof(size), _(c0a6), map->size.x, map->size.y);

    const std::string lines[] = {size, world_types[map->world_type], map->file_name};

    Text_SetFont(GNW_TEXT_FONT_5);

    for (size_t i = 0; i < std::size(lines); ++i) {
        Text_TextBox(m_window->buffer, m_window->width, lines[i].c_str(), ScaleX(info.ulx + 6),
                     ScaleY(info.uly + 4 + static_cast<int32_t>(i) * 18), info.lrx - info.ulx - 12, 16, COLOR_GREEN,
                     false, true);
    }
}

void CustomMapMenu::DrawTexts() {
    const auto map = CustomMaps_GetMap(m_selected);

    Text_SetFont(GNW_TEXT_FONT_5);

    m_name_background->Write(m_window);
    m_name.title = map ? CustomMapMenu_FitText(map->title, m_name.bounds.lrx - m_name.bounds.ulx - 4) : "";
    menu_draw_menu_title(m_window, &m_name, COLOR_GREEN, true);

    m_description_background->Write(m_window);

    if (map) {
        m_description.title = map->description;

    } else {
        const auto folders = CustomMaps_GetFolders();
        char text[600];

        snprintf(text, sizeof(text), _(c0a5), folders.empty() ? "maps" : folders.front().string().c_str());

        m_description.title = text;
    }

    menu_draw_menu_title(m_window, &m_description, COLOR_GREEN);
}

void CustomMapMenu::Redraw() {
    DrawList();
    DrawPreview();
    DrawTexts();

    if (GetCount() == 0) {
        m_buttons[CUSTOM_MAP_MENU_BUTTON_RANDOM]->Disable(false);
        m_buttons[CUSTOM_MAP_MENU_BUTTON_DONE]->Disable(false);

        if (m_buttons[CUSTOM_MAP_MENU_BUTTON_EDIT]) {
            m_buttons[CUSTOM_MAP_MENU_BUTTON_EDIT]->Disable(false);
        }
    }

    win_draw(m_window->id);
}

void CustomMapMenu::Select(int32_t index) {
    const int32_t count = GetCount();

    if (count == 0) {
        return;
    }

    index = std::clamp(index, 0, count - 1);

    if (index < m_first_row) {
        m_first_row = index;

    } else if (index >= m_first_row + CustomMapMenu_ListRows) {
        m_first_row = index - CustomMapMenu_ListRows + 1;
    }

    if (index != m_selected) {
        m_selected = index;
    }

    Redraw();
}

void CustomMapMenu::Scroll(int32_t rows) {
    const int32_t last_first_row = std::max(0, GetCount() - CustomMapMenu_ListRows);
    const int32_t first_row = std::clamp(m_first_row + rows, 0, last_first_row);

    if (first_row != m_first_row) {
        m_first_row = first_row;
        Redraw();
    }
}

bool CustomMapMenu::Run(int32_t& world) {
    bool event_release = false;

    mouse_reset_wheel_events();

    while (!m_done && !m_cancel && !m_generate && !m_edit) {
        int32_t key = get_input();

        {
            int32_t wheel_x;
            int32_t wheel_y;

            mouse_get_wheel_delta(&wheel_x, &wheel_y);

            if (wheel_y != 0) {
                /* three rows per wheel notch, wheel up scrolls towards the top of the list */
                int32_t notches = wheel_y / std::max(1, mouse_get_wheel_sensitivity());

                if (notches == 0) {
                    notches = wheel_y > 0 ? 1 : -1;
                }

                Scroll(-notches * 3);
            }
        }

        if (key <= 0) {
            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + CUSTOM_MAP_MENU_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;
            continue;
        }

        event_release = false;

        switch (key) {
            case GNW_KB_KEY_UP: {
                Select(m_selected - 1);
            } break;

            case GNW_KB_KEY_DOWN: {
                Select(m_selected + 1);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                Select(m_selected - CustomMapMenu_ListRows);
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                Select(m_selected + CustomMapMenu_ListRows);
            } break;

            case GNW_KB_KEY_HOME: {
                Select(0);
            } break;

            case GNW_KB_KEY_END: {
                Select(GetCount() - 1);
            } break;

            case GNW_KB_KEY_ESCAPE: {
                m_cancel = true;
            } break;

            case GNW_KB_KEY_RETURN: {
                m_done = m_selected >= 0;
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE: {
                HelpMenu_Menu("CUSTOM_MAPS_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_UP: {
                Select(m_selected - 1);
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_DOWN: {
                Select(m_selected + 1);
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_RANDOM: {
                if (GetCount() > 0) {
                    m_selected = Randomizer_Generate(GetCount());
                    m_done = true;
                }
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_CANCEL: {
                m_cancel = true;
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_GENERATE: {
                m_generate = true;
            } break;

            case 'e':
            case 'E':
            case 1000 + CUSTOM_MAP_MENU_BUTTON_EDIT: {
                m_edit = m_buttons[CUSTOM_MAP_MENU_BUTTON_EDIT] && m_selected >= 0 && m_selected < GetCount();
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_HELP: {
                HelpMenu_Menu("CUSTOM_MAPS_SETUP", WINDOW_MAIN_WINDOW);
            } break;

            case 1000 + CUSTOM_MAP_MENU_BUTTON_DONE: {
                m_done = m_selected >= 0;
            } break;

            default: {
                if (key >= 1000 + CUSTOM_MAP_MENU_BUTTON_ROW_0 && key < 1000 + CUSTOM_MAP_MENU_BUTTON_COUNT) {
                    const int32_t index = m_first_row + key - (1000 + CUSTOM_MAP_MENU_BUTTON_ROW_0);

                    if (index < GetCount()) {
                        Select(index);
                    }
                }
            } break;
        }
    }

    if (m_done) {
        world = CUSTOM_MAPS_WORLD_BASE + m_selected;
    }

    return m_done;
}

bool CustomMapMenu_Menu(int32_t& world) {
    /* pick up maps copied into the folders while the game is running; this keeps the "world" setting on the same
     * custom map even if its index changes
     */
    CustomMaps_Refresh();

    int32_t preselect = ResourceManager_GetSettings()->GetNumericValue("world");

    for (;;) {
        bool generate;
        int32_t edit_world;

        {
            CustomMapMenu menu(preselect);

            if (menu.Run(world)) {
                return true;
            }

            generate = menu.GenerateRequested();
            edit_world = menu.EditRequested();
        }

        if (!generate && edit_world < 0) {
            return false;
        }

        /* a saved random or edited map is used right away; back from a cancelled one, show the list again with the
         * same map selected
         */
        int32_t new_world{-1};
        std::string edited_file;

        if (edit_world >= 0) {
            edited_file = CustomMaps_GetMapByWorld(edit_world)->file_name;
        }

        if (edit_world >= 0 ? RandomMapMenu_EditMap(new_world, edit_world) : RandomMapMenu_Menu(new_world)) {
            world = new_world;

            return true;
        }

        CustomMaps_Refresh();

        for (size_t i = 0; i < CustomMaps_GetCount() && !edited_file.empty(); ++i) {
            if (CustomMaps_GetMap(i)->file_name == edited_file) {
                preselect = CUSTOM_MAPS_WORLD_BASE + static_cast<int32_t>(i);
            }
        }
    }
}

bool CustomMapMenu_Pick(int32_t& world) {
    CustomMaps_Refresh();

    CustomMapMenu menu(ResourceManager_GetSettings()->GetNumericValue("world"), true);

    return menu.Run(world);
}
