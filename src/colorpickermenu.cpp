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

#include "colorpickermenu.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <new>

#include "button.hpp"
#include "color.h"
#include "cursor.hpp"
#include "game_manager.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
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

/* One overlay: the setting that holds its palette index and the index it has by default. */
struct OverlayColor {
    const char* setting_key;
    int32_t default_color;
};

constexpr std::array<OverlayColor, 12> ColorPicker_Overlays{{
    {"color_off_buildings", COLOR_RED},
    {"color_off_generators", COLOR_RED},
    {"color_debris", COLOR_BLUE},
    {"color_idle_builders", COLOR_YELLOW}, /* idle constructors, the name of the setting is older */
    {"color_idle_engineers", 5},           /* amber, a bright orange */
    {"color_idle_surveyors", 45},          /* purple */
    {"color_upgradable", COLOR_GREEN},
    {"color_in_range", COLOR_RED},  /* units in range of an enemy, they blink */
    {"color_hidden_in_range", 48},  /* light blue, units in range of an enemy that does not see them */
    {"color_storage_buildings", 3}, /* blue, the storage bars of buildings */
    {"color_storage_units", 241},   /* lavender, the storage bars of units */
    {"color_auto_badge", 44},       /* white, the A on auto units */
}};

/* The overlays are shown on two pages, the first one of each page is given here: the map markers (off buildings, off
 * generators, debris, idle constructors, engineers and surveyors, upgradable) and the status marks (in enemy range,
 * hidden in range, building storage, unit storage, auto badge). The arrays of the colors stay indexed by overlay.
 */
constexpr int32_t ColorPicker_PageCount{2};
constexpr std::array<size_t, ColorPicker_PageCount> ColorPicker_PageFirst{0, 7};
constexpr std::array<size_t, ColorPicker_PageCount> ColorPicker_PageRows{7, 5};
/* the Page row and the most rows a page has */
constexpr size_t ColorPicker_PositionCount{8};

/* The colors on offer, 32 bright and distinct palette indices: pure and warm colors first, then greens, blues and
 * purples, then browns and pinks, then white, greys, black and tans.
 *
 * Only palette entries that look the same everywhere can be offered. The planet palettes of the WRL files replace the
 * entries 64 to 159 (see World::LoadTilesAndMetadata), the entries 9 to 31 are colour cycled (water, lava, lights, see
 * World::InitColorCycles) and 96 to 127 of the planets cycle as well. The fixed range of the palette of the game
 * screens is therefore 0 to 8, 32 to 63 and 160 to 255, which is also where the colors of the teams come from. All
 * entries below are in it.
 */
constexpr std::array<uint8_t, 32> ColorPicker_Palette{
    1,   7,   5,   4,  8,   2,   32,  47, /* red, red orange, amber, yellow, pale yellow, green, lime */
    233, 235, 48,  3,  51,  243, 241, 45, /* pale green, green, light blue, blue, dark blue, indigo, lavender, purple */
    56,  225, 229, 43, 42,  41,  40,  49, /* salmon, pink, brick, orange, rust, gold, olive, steel blue */
    44,  6,   216, 0,  188, 164, 212, 223}; /* white, blue grey, grey, black, tan, pale tan, dark grey, brown */

/* Layout inside the PREFSPIC frame. */
constexpr int32_t ColorPicker_RowsUly{48};
/* the Page row and seven rows end above the grid of colors */
constexpr int32_t ColorPicker_RowHeight{22};
constexpr int32_t ColorPicker_RowLeft{28};
constexpr int32_t ColorPicker_RowRight{372};
constexpr int32_t ColorPicker_LabelUlx{38};
constexpr int32_t ColorPicker_LabelWidth{200};
constexpr int32_t ColorPicker_RowSwatchUlx{250};
constexpr int32_t ColorPicker_RowSwatchWidth{110};
constexpr int32_t ColorPicker_RowSwatchHeight{16};
constexpr int32_t ColorPicker_GridColumns{8};
constexpr int32_t ColorPicker_GridUlx{40};
constexpr int32_t ColorPicker_GridUly{241};
constexpr int32_t ColorPicker_CellWidth{32};
constexpr int32_t ColorPicker_CellHeight{22};
constexpr int32_t ColorPicker_CellPitchX{40};
constexpr int32_t ColorPicker_CellPitchY{28};
constexpr int32_t ColorPicker_InfoUly{358};
constexpr int32_t ColorPicker_InfoHeight{20};
constexpr int32_t ColorPicker_ButtonsUly{383};

/* the frame that marks the selected row and the color in use, white in the fixed range of the palette */
constexpr int32_t ColorPicker_FrameColor{0xFF};
constexpr int32_t ColorPicker_FrameWidth{2};

/* key values of the controls */
constexpr int32_t COLOR_PICKER_KEY_DONE{1000};
constexpr int32_t COLOR_PICKER_KEY_CANCEL{1001};
constexpr int32_t COLOR_PICKER_KEY_DEFAULTS{1002};
constexpr int32_t COLOR_PICKER_KEY_ROW{1100};
constexpr int32_t COLOR_PICKER_KEY_CELL{1200};

const char* ColorPicker_GetOverlayName(size_t index) {
    switch (index) {
        case 0:
            return _(d787);
        case 1:
            return _(d788);
        case 2:
            return _(d789);
        case 3:
            return _(d78a);
        case 4:
            return _(d89a);
        case 5:
            return _(dd6f);
        case 6:
            return _(d78b);
        case 7:
            return _(dd98);
        case 8:
            return _(dd9b);
        case 9:
            return _(ddc2);
        case 10:
            return _(ddc3);
        default:
            return _(ddc4);
    }
}

class ColorPickerMenu : public Window {
    WindowInfo window;
    bool in_game;
    Button* button_done{nullptr};
    Button* button_cancel{nullptr};
    Button* button_help{nullptr};
    Button* button_defaults{nullptr};
    std::array<Button*, ColorPicker_PositionCount> row_buttons{};
    std::array<Button*, ColorPicker_Palette.size()> cell_buttons{};
    std::array<int32_t, ColorPicker_Overlays.size()> colors{};
    std::unique_ptr<uint8_t[]> background;
    /* the overlay whose color a click on a color sets */
    size_t selected_row{0};
    size_t page{0};
    bool exit_menu{false};

    Button* CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption, int32_t r_value,
                         ResourceID sfx);
    /* position 0 is the Page row, the overlays of the page follow */
    [[nodiscard]] static int32_t GetRowUly(size_t position) {
        return ColorPicker_RowsUly + static_cast<int32_t>(position) * ColorPicker_RowHeight;
    }
    [[nodiscard]] size_t GetOverlay(size_t position) const { return ColorPicker_PageFirst[page] + position - 1; }
    [[nodiscard]] size_t GetPosition(size_t overlay) const { return overlay - ColorPicker_PageFirst[page] + 1; }
    [[nodiscard]] bool IsOverlayPosition(size_t position) const {
        return position >= 1 && position <= ColorPicker_PageRows[page];
    }
    [[nodiscard]] static int32_t GetCellUlx(size_t cell) {
        return ColorPicker_GridUlx + static_cast<int32_t>(cell % ColorPicker_GridColumns) * ColorPicker_CellPitchX;
    }
    [[nodiscard]] static int32_t GetCellUly(size_t cell) {
        return ColorPicker_GridUly + static_cast<int32_t>(cell / ColorPicker_GridColumns) * ColorPicker_CellPitchY;
    }
    void RestoreBackground(int32_t ulx, int32_t uly, int32_t width, int32_t height);
    void FillBox(int32_t ulx, int32_t uly, int32_t width, int32_t height, int32_t color);
    void DrawSwatch(int32_t ulx, int32_t uly, int32_t width, int32_t height, int32_t color, bool framed);
    void DrawRow(size_t position);
    void DrawCell(size_t cell);
    void DrawAll();
    void Accept();

public:
    explicit ColorPickerMenu(bool in_game);
    ~ColorPickerMenu() override;

    void Run();
};

ColorPickerMenu::ColorPickerMenu(bool in_game)
    : Window(PREFSPIC, GameManager_GetDialogWindowCenterMode()), in_game(in_game) {
    Cursor_SetCursor(CURSOR_HAND);
    SetFlags(WINDOW_MODAL);
    Add();
    FillWindowInfo(&window);

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, _(d786), 108, 12, 184, 17, COLOR_GREEN, true, true);

    /* the hint stays, the rows and swatches are drawn over a copy of the window as it is now */
    Text_TextBox(window.buffer, window.width, _(d798), ColorPicker_RowLeft, ColorPicker_InfoUly,
                 ColorPicker_RowRight - ColorPicker_RowLeft, ColorPicker_InfoHeight, COLOR_YELLOW, true);

    const int32_t window_height = window.window.lry - window.window.uly + 1;

    background = std::make_unique<uint8_t[]>(window.width * window_height);

    buf_to_buf(window.buffer, window.width, window_height, window.width, background.get(), window.width);

    for (size_t overlay = 0; overlay < ColorPicker_Overlays.size(); ++overlay) {
        const int32_t value = ResourceManager_GetSettings()->GetNumericValue(
            ColorPicker_Overlays[overlay].setting_key, ColorPicker_Overlays[overlay].default_color);

        colors[overlay] = std::clamp(value, 0, PALETTE_SIZE - 1);
    }

    for (size_t position = 0; position < ColorPicker_PositionCount; ++position) {
        row_buttons[position] =
            new (std::nothrow) Button(ColorPicker_RowLeft, GetRowUly(position),
                                      ColorPicker_RowRight - ColorPicker_RowLeft, ColorPicker_RowHeight);
        row_buttons[position]->SetPValue(COLOR_PICKER_KEY_ROW + static_cast<int32_t>(position));
        row_buttons[position]->SetSfx(MBUTT0);
        row_buttons[position]->RegisterButton(window.id);
    }

    for (size_t cell = 0; cell < ColorPicker_Palette.size(); ++cell) {
        cell_buttons[cell] = new (std::nothrow)
            Button(GetCellUlx(cell), GetCellUly(cell), ColorPicker_CellWidth, ColorPicker_CellHeight);
        cell_buttons[cell]->SetPValue(COLOR_PICKER_KEY_CELL + static_cast<int32_t>(cell));
        cell_buttons[cell]->SetSfx(MBUTT0);
        cell_buttons[cell]->RegisterButton(window.id);
    }

    DrawAll();

    button_defaults =
        CreateButton(SBLNK_UP, SBLNK_DN, 18, ColorPicker_ButtonsUly - 4, _(d717), COLOR_PICKER_KEY_DEFAULTS, KCARG0);
    button_cancel =
        CreateButton(PRFCAN_U, PRFCAN_D, 125, ColorPicker_ButtonsUly, _(3fda), COLOR_PICKER_KEY_CANCEL, NCANC0);
    button_help =
        CreateButton(PRFHLP_U, PRFHLP_D, 188, ColorPicker_ButtonsUly, nullptr, GNW_KB_KEY_SHIFT_DIVIDE, MBUTT0);
    button_done = CreateButton(PRFDNE_U, PRFDNE_D, 215, ColorPicker_ButtonsUly, _(6907), COLOR_PICKER_KEY_DONE, NDONE0);

    win_draw_rect(window.id, &window.window);
}

ColorPickerMenu::~ColorPickerMenu() {
    delete button_done;
    delete button_cancel;
    delete button_help;
    delete button_defaults;

    for (auto button : row_buttons) {
        delete button;
    }

    for (auto button : cell_buttons) {
        delete button;
    }

    MouseEvent::Clear();
}

Button* ColorPickerMenu::CreateButton(ResourceID up, ResourceID down, int32_t ulx, int32_t uly, const char* caption,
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

void ColorPickerMenu::RestoreBackground(int32_t ulx, int32_t uly, int32_t width, int32_t height) {
    buf_to_buf(&background[uly * window.width + ulx], width, height, window.width,
               &window.buffer[uly * window.width + ulx], window.width);
}

void ColorPickerMenu::FillBox(int32_t ulx, int32_t uly, int32_t width, int32_t height, int32_t color) {
    buf_fill(&window.buffer[uly * window.width + ulx], width, height, window.width, color);
}

/* a color with a black border, inside a frame in the frame color when \p framed */
void ColorPickerMenu::DrawSwatch(int32_t ulx, int32_t uly, int32_t width, int32_t height, int32_t color, bool framed) {
    if (framed) {
        FillBox(ulx - 1 - ColorPicker_FrameWidth, uly - 1 - ColorPicker_FrameWidth,
                width + 2 + 2 * ColorPicker_FrameWidth, height + 2 + 2 * ColorPicker_FrameWidth,
                ColorPicker_FrameColor);
    }

    FillBox(ulx - 1, uly - 1, width + 2, height + 2, COLOR_BLACK);
    FillBox(ulx, uly, width, height, color);
}

void ColorPickerMenu::DrawRow(size_t position) {
    const int32_t uly = GetRowUly(position);
    const int32_t width = ColorPicker_RowRight - ColorPicker_RowLeft;

    RestoreBackground(ColorPicker_RowLeft, uly, width, ColorPicker_RowHeight);

    if (position == 0) {
        /* the Page row: the name of the page in the place of the swatch, a click shows the other page */
        Text_SetFont(GNW_TEXT_FONT_5);
        Text_TextBox(window.buffer, window.width, _(d8b6), ColorPicker_LabelUlx, uly, ColorPicker_LabelWidth,
                     ColorPicker_RowHeight, GNW_TEXT_OUTLINE | 0xFF, false);

        const int32_t swatch_uly = uly + (ColorPicker_RowHeight - ColorPicker_RowSwatchHeight) / 2;

        DrawSwatch(ColorPicker_RowSwatchUlx, swatch_uly, ColorPicker_RowSwatchWidth, ColorPicker_RowSwatchHeight,
                   COLOR_BLACK, false);
        Text_TextBox(window.buffer, window.width, page == 0 ? _(ddc5) : _(ddc6), ColorPicker_RowSwatchUlx, swatch_uly,
                     ColorPicker_RowSwatchWidth, ColorPicker_RowSwatchHeight, COLOR_YELLOW, true);

        return;
    }

    if (!IsOverlayPosition(position)) {
        return;
    }

    const size_t row = GetOverlay(position);

    if (row == selected_row) {
        FillBox(ColorPicker_RowLeft, uly, width, ColorPicker_RowHeight, ColorPicker_FrameColor);
        FillBox(ColorPicker_RowLeft + ColorPicker_FrameWidth, uly + ColorPicker_FrameWidth,
                width - 2 * ColorPicker_FrameWidth, ColorPicker_RowHeight - 2 * ColorPicker_FrameWidth, COLOR_BLACK);
    }

    Text_SetFont(GNW_TEXT_FONT_5);
    Text_TextBox(window.buffer, window.width, ColorPicker_GetOverlayName(row), ColorPicker_LabelUlx, uly,
                 ColorPicker_LabelWidth, ColorPicker_RowHeight, GNW_TEXT_OUTLINE | 0xFF, false);

    DrawSwatch(ColorPicker_RowSwatchUlx, uly + (ColorPicker_RowHeight - ColorPicker_RowSwatchHeight) / 2,
               ColorPicker_RowSwatchWidth, ColorPicker_RowSwatchHeight, colors[row], false);
}

void ColorPickerMenu::DrawCell(size_t cell) {
    const int32_t margin = 1 + ColorPicker_FrameWidth;

    RestoreBackground(GetCellUlx(cell) - margin, GetCellUly(cell) - margin, ColorPicker_CellWidth + 2 * margin,
                      ColorPicker_CellHeight + 2 * margin);

    DrawSwatch(GetCellUlx(cell), GetCellUly(cell), ColorPicker_CellWidth, ColorPicker_CellHeight,
               ColorPicker_Palette[cell], ColorPicker_Palette[cell] == colors[selected_row]);
}

void ColorPickerMenu::DrawAll() {
    for (size_t position = 0; position < ColorPicker_PositionCount; ++position) {
        DrawRow(position);
    }

    for (size_t cell = 0; cell < ColorPicker_Palette.size(); ++cell) {
        DrawCell(cell);
    }
}

void ColorPickerMenu::Accept() {
    const auto settings = ResourceManager_GetSettings();

    for (size_t row = 0; row < ColorPicker_Overlays.size(); ++row) {
        settings->SetNumericValue(ColorPicker_Overlays[row].setting_key, colors[row]);
    }

    (void)settings->Save();
}

void ColorPickerMenu::Run() {
    bool event_release = false;

    while (!exit_menu) {
        int32_t key = get_input();

        if (key > 0 && key < GNW_INPUT_PRESS) {
            event_release = false;
        }

        if (in_game && Remote_IsNetworkGame) {
            if (GameManager_RequestMenuExit) {
                key = COLOR_PICKER_KEY_CANCEL;
            }

            GameManager_ProcessState(true);
        }

        if (key >= GNW_INPUT_PRESS) {
            const int32_t value = key - GNW_INPUT_PRESS;

            if (!event_release) {
                if (value == COLOR_PICKER_KEY_DONE) {
                    button_done->PlaySound();
                } else if (value == COLOR_PICKER_KEY_CANCEL) {
                    button_cancel->PlaySound();
                } else if (value == COLOR_PICKER_KEY_DEFAULTS) {
                    button_defaults->PlaySound();
                } else if (value == GNW_KB_KEY_SHIFT_DIVIDE) {
                    button_help->PlaySound();
                }
            }

            event_release = true;

            continue;
        }

        if (key >= COLOR_PICKER_KEY_ROW &&
            key < COLOR_PICKER_KEY_ROW + static_cast<int32_t>(ColorPicker_PositionCount)) {
            const size_t position = static_cast<size_t>(key - COLOR_PICKER_KEY_ROW);
            const size_t previous = selected_row;

            if (position == 0) {
                /* the other page, its first row is selected */
                page = (page + 1) % ColorPicker_PageCount;
                selected_row = ColorPicker_PageFirst[page];

                DrawAll();

                win_draw_rect(window.id, &window.window);

                continue;
            }

            if (!IsOverlayPosition(position)) {
                continue;
            }

            selected_row = GetOverlay(position);

            DrawRow(GetPosition(previous));
            DrawRow(position);

            /* the frame of the color in use moves to the color of this row */
            for (size_t cell = 0; cell < ColorPicker_Palette.size(); ++cell) {
                if (ColorPicker_Palette[cell] == colors[previous] ||
                    ColorPicker_Palette[cell] == colors[selected_row]) {
                    DrawCell(cell);
                }
            }

            win_draw_rect(window.id, &window.window);

        } else if (key >= COLOR_PICKER_KEY_CELL &&
                   key < COLOR_PICKER_KEY_CELL + static_cast<int32_t>(ColorPicker_Palette.size())) {
            const size_t chosen = static_cast<size_t>(key - COLOR_PICKER_KEY_CELL);
            const int32_t previous_color = colors[selected_row];

            colors[selected_row] = ColorPicker_Palette[chosen];

            DrawRow(GetPosition(selected_row));

            for (size_t cell = 0; cell < ColorPicker_Palette.size(); ++cell) {
                if (ColorPicker_Palette[cell] == previous_color || cell == chosen) {
                    DrawCell(cell);
                }
            }

            win_draw_rect(window.id, &window.window);

        } else {
            switch (key) {
                case GNW_KB_KEY_RETURN:
                case COLOR_PICKER_KEY_DONE: {
                    Accept();

                    exit_menu = true;
                } break;

                case GNW_KB_KEY_ESCAPE:
                case COLOR_PICKER_KEY_CANCEL: {
                    exit_menu = true;
                } break;

                case GNW_KB_KEY_SHIFT_DIVIDE: {
                    HelpMenu_Menu(page == 0 ? "COLOR_PICKER_SETUP" : "COLOR_PICKER_SETUP_2", WINDOW_MAIN_WINDOW,
                                  in_game && !Remote_IsNetworkGame);
                } break;

                case COLOR_PICKER_KEY_DEFAULTS: {
                    for (size_t row = 0; row < ColorPicker_Overlays.size(); ++row) {
                        colors[row] = ColorPicker_Overlays[row].default_color;
                    }

                    DrawAll();

                    win_draw_rect(window.id, &window.window);
                } break;

                default:
                    break;
            }
        }
    }
}

}  // namespace

void ColorPickerMenu_Menu(bool in_game) {
    ColorPickerMenu menu(in_game);

    menu.Run();
}
