/* Copyright (c) 2022 M.A.X. Port Team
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

#include "chooseplayermenu.hpp"

#include <algorithm>
#include <array>
#include <tuple>

#include "color.h"
#include "enums.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window_manager.hpp"

/* r_values of the strategy arrow buttons of the first team, the p_values are GNW_INPUT_PRESS higher */
static constexpr int32_t ChoosePlayerMenu_StrategyPrevious{2000};
static constexpr int32_t ChoosePlayerMenu_StrategyNext{2010};

/* r_value of the button that flips between teams 1 to 4 and teams 5 to 8 */
static constexpr int32_t ChoosePlayerMenu_PageValue{2100};

/* names of AI_STRATEGY_RANDOM ("Auto") to AI_STRATEGY_ESPIONAGE */
const char* ChoosePlayerMenu_GetStrategyName(int32_t strategy) {
    switch (strategy) {
        case AI_STRATEGY_DEFENSIVE:
            return _(d7f5);
        case AI_STRATEGY_MISSILES:
            return _(d7f6);
        case AI_STRATEGY_AIR:
            return _(d7f7);
        case AI_STRATEGY_SEA:
            return _(d7f8);
        case AI_STRATEGY_SCOUT_HORDE:
            return _(d7f9);
        case AI_STRATEGY_TANK_HORDE:
            return _(d7fa);
        case AI_STRATEGY_FAST_ATTACK:
            return _(d7fb);
        case AI_STRATEGY_COMBINED_ARMS:
            return _(d7fc);
        case AI_STRATEGY_ESPIONAGE:
            return _(d7fd);
        default:
            return _(d7f4);
    }
}

void ChoosePlayerMenu::ButtonSetState(int32_t row, int32_t rest_state) {
    int32_t team_player_type =
        ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[GetRowTeam(row)]) - 1;

    if (team_player_type < 0) {
        team_player_type = TEAM_TYPE_COMPUTER;
    }

    buttons[team_player_type * CHOOSE_PLAYER_MENU_TEAM_COUNT + row]->SetRestState(rest_state);
}

bool ChoosePlayerMenu::IsPageSelectable() const { return IsComputerClanSelectable() && !Remote_IsNetworkGame; }

void ChoosePlayerMenu::InitPageButton() {
    if (!IsPageSelectable()) {
        return;
    }

    Text_SetFont(GNW_TEXT_FONT_1);

    page_button = new (std::nothrow)
        Button(MNUBTN3U, MNUBTN3D, WindowManager_ScaleUlx(window, 243), WindowManager_ScaleUly(window, 438));
    page_button->SetCaption(team_offset ? _(d72d) : _(d72c));
    page_button->SetRValue(ChoosePlayerMenu_PageValue);
    page_button->SetPValue(GNW_INPUT_PRESS + ChoosePlayerMenu_PageValue);
    page_button->SetSfx(KCARG0);
    page_button->RegisterButton(window->id);
}

/* The numbers 1 to 4 of the background (the fill without its light and dark edges) and the numbers 5 to 8 drawn in the
 * same style: bars 5 pixels high, stems 12 pixels wide, square left ends and rounded right corners. The masks start at
 * the offset below inside the 48x40 area of a number.
 */
static constexpr int32_t ChoosePlayerMenu_NumeralMaskUlx{6};
static constexpr int32_t ChoosePlayerMenu_NumeralMaskUly{5};
static constexpr int32_t ChoosePlayerMenu_NumeralMaskWidth{35};
static constexpr int32_t ChoosePlayerMenu_NumeralMaskHeight{32};
static const char* const
    ChoosePlayerMenu_OldNumerals[CHOOSE_PLAYER_MENU_TEAM_COUNT][ChoosePlayerMenu_NumeralMaskHeight]{
        {
            /* 1 */
            ".....................###...........", "..................######...........",
            "...............#########...........", "............############...........",
            "..........##############...........", ".........###############...........",
            ".........###############...........", ".........################..........",
            ".........###############...........", "........################...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            ".............###########...........", ".............###########...........",
            "...........##############..........", "...................................",
        },
        {
            /* 2 */
            "...#########################.......", "..############################.....",
            ".##############################....", ".###############################...",
            ".###############################...", ".####..............#############...",
            ".....................############..", ".....................############..",
            ".....................############..", "....................#.###########..",
            "...........#.####################..", ".....############################..",
            "...##############################..", "...##############################..",
            "..###############################..", "..###############################..",
            "..##############################...", "..##############################...",
            "..#############################....", "..##########################.......",
            "..###########......................", "..###########......................",
            "..############.....................", "..###########......................",
            "..###########......................", "..###########.#.#..#...#.......##..",
            "..###############################..", "..###############################..",
            "..##############################...", "..##############################...",
            "..##############################...", "...................................",
        },
        {
            /* 3 */
            "......#............................", "..##########################.......",
            "..############################.....", "..#############################....",
            "..##############################...", ".###############################...",
            "######..............############...", "....................############...",
            "....................############...", "....................############...",
            "....................############...", "....................############...",
            "....................############...", ".......##...........############...",
            ".......########################....", ".......#######################.....",
            ".......#####################.......", ".......########################....",
            ".......#########################...", ".......##......#..#.############...",
            "....................############...", "....................############...",
            "....................############...", "....................############...",
            "....................############...", ".#..................############...",
            ".####..#............############...", ".###############################...",
            ".###############################...", ".###############################...",
            "..#############################....", "..############################.....",
        },
        {
            /* 4 */
            "...................................", ".................#############.....",
            "................##############.....", "...............###.###########.....",
            "..............################.....", "............##.###############.....",
            "...........###################.....", "..........########..#########......",
            ".........########...##########.....", "........######........########.....",
            ".......#####........##########.....", "......#####.........##########.....",
            "....########........#.########.....", "...#######..........##########.....",
            "..########..........######.###.....", ".########...........##########.....",
            "#########.....#####.########.#.....", "##########################.########",
            "####.#############################.", "############################.###.##",
            "####.############################.#", "######.############################",
            "#####.#############################", "....................##########.....",
            "....................##########.....", "....................##########.....",
            "....................##########.....", "....................##########.....",
            "....................##########.....", "....................##########.....",
            "...................############....", "...................................",
        },
    };
static const char* const
    ChoosePlayerMenu_NewNumerals[CHOOSE_PLAYER_MENU_TEAM_COUNT][ChoosePlayerMenu_NumeralMaskHeight]{
        {
            /* 5 */
            "..###############################..", "..###############################..",
            "..###############################..", "..###############################..",
            "..###############################..", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..###########################......", "..#############################....",
            "..##############################...", "..##############################...",
            "..###############################..", ".....................############..",
            ".....................############..", ".....................############..",
            ".....................############..", ".....................############..",
            ".....................############..", ".....................############..",
            ".....................############..", "..###############################..",
            "..##############################...", "..##############################...",
            "..#############################....", "..###########################......",
        },
        {
            /* 6 */
            "......###########################..", "....#############################..",
            "...##############################..", "...##############################..",
            "..###############################..", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..############.....................", "..############.....................",
            "..###########################......", "..#############################....",
            "..##############################...", "..##############################...",
            "..###############################..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..###############################..",
            "...#############################...", "...#############################...",
            "....###########################....", "......#######################......",
        },
        {
            /* 7 */
            "..###############################..", "..###############################..",
            "..###############################..", "..###############################..",
            "..###############################..", ".....................############..",
            ".....................############..", "....................############...",
            "....................############...", "...................############....",
            "...................############....", "..................############.....",
            "..................############.....", "..................############.....",
            ".................############......", ".................############......",
            "................############.......", "................############.......",
            "...............############........", "...............############........",
            "...............############........", "..............############.........",
            "..............############.........", ".............############..........",
            ".............############..........", ".............############..........",
            "............############...........", "............############...........",
            "...........############............", "...........############............",
            "..........############.............", "..........############.............",
        },
        {
            /* 8 */
            "......#######################......", "....###########################....",
            "...#############################...", "...#############################...",
            "..###############################..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "...###########.......###########...",
            "...#############################...", "...#############################...",
            "...#############################...", "...#############################...",
            "...#############################...", "...###########.......###########...",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..############.......############..",
            "..############.......############..", "..###############################..",
            "...#############################...", "...#############################...",
            "....###########################....", "......#######################......",
        },
    };

/* the area of a number of the background, one per row */
static constexpr int32_t ChoosePlayerMenu_NumeralUlx{80};
static constexpr int32_t ChoosePlayerMenu_NumeralWidth{48};
static constexpr int32_t ChoosePlayerMenu_NumeralHeight{40};
static constexpr int32_t ChoosePlayerMenu_NumeralUlys[CHOOSE_PLAYER_MENU_TEAM_COUNT]{85, 171, 258, 348};

/* Whether the mask has the pixel \p x, \p y of the number area, outside of the mask is never set. */
static bool ChoosePlayerMenu_IsNumeralPixel(const char* const* mask, int32_t x, int32_t y) {
    x -= ChoosePlayerMenu_NumeralMaskUlx;
    y -= ChoosePlayerMenu_NumeralMaskUly;

    return x >= 0 && y >= 0 && x < ChoosePlayerMenu_NumeralMaskWidth && y < ChoosePlayerMenu_NumeralMaskHeight &&
           mask[y][x] == '#';
}

/* The color of the palette closest to \p color made \p percent as bright. */
static ColorIndex ChoosePlayerMenu_ShadeColor(uint8_t* palette, ColorIndex color, int32_t percent) {
    Color rgb[3];

    for (int32_t i = 0; i < 3; ++i) {
        rgb[i] = static_cast<Color>(std::clamp(palette[color * PALETTE_STRIDE + i] * percent / 100, 0, 63));
    }

    return Color_MapColor(palette, rgb[0], rgb[1], rgb[2], false);
}

void ChoosePlayerMenu::DrawPageNumerals() {
    if (team_offset == 0) {
        /* the background has the numbers 1 to 4 */
        return;
    }

    /* The numbers 1 to 4 of the background with their edges give way to the plain texture left of them, then 5 to 8
     * are drawn as the background draws its numbers: a muted team color, a light edge at the top and left, a darker
     * inner edge and a shadow on the texture at the bottom and right.
     */
    uint8_t* const palette = Color_GetSystemPalette();
    std::array<int16_t, PALETTE_SIZE> shadows;
    std::array<int16_t, PALETTE_SIZE> lights;

    shadows.fill(-1);
    lights.fill(-1);

    for (int32_t row = 0; row < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++row) {
        const int32_t team = GetRowTeam(row);
        const int32_t ulx = WindowManager_ScaleUlx(window, ChoosePlayerMenu_NumeralUlx);
        const int32_t uly = WindowManager_ScaleUly(window, ChoosePlayerMenu_NumeralUlys[row]);
        const char* const* old_mask = ChoosePlayerMenu_OldNumerals[row];
        const char* const* new_mask = ChoosePlayerMenu_NewNumerals[row];
        uint8_t* const buffer = &window->buffer[uly * window->width + ulx];

        /* the old number and the two pixels around it that hold its edges and shadow */
        for (int32_t y = 0; y < ChoosePlayerMenu_NumeralHeight; ++y) {
            for (int32_t x = 0; x < ChoosePlayerMenu_NumeralWidth; ++x) {
                bool is_old = false;

                for (int32_t dy = -2; dy <= 2 && !is_old; ++dy) {
                    for (int32_t dx = -2; dx <= 2 && !is_old; ++dx) {
                        is_old = ChoosePlayerMenu_IsNumeralPixel(old_mask, x + dx, y + dy);
                    }
                }

                if (is_old) {
                    buffer[y * window->width + x] = buffer[y * window->width + x - ChoosePlayerMenu_NumeralWidth];
                }
            }
        }

        const ColorIndex team_color = ResourceManager_GetTeamDisplayColor(team);
        /* the numbers of the background are their team colors about as bright as a dark red of 28 of 63 */
        const int32_t brightest =
            std::max({palette[team_color * PALETTE_STRIDE], palette[team_color * PALETTE_STRIDE + 1],
                      palette[team_color * PALETTE_STRIDE + 2], static_cast<uint8_t>(1)});
        const ColorIndex fill = ChoosePlayerMenu_ShadeColor(palette, team_color, 2800 / brightest);
        const ColorIndex fill_edge = ChoosePlayerMenu_ShadeColor(palette, fill, 75);

        for (int32_t y = 0; y < ChoosePlayerMenu_NumeralHeight; ++y) {
            for (int32_t x = 0; x < ChoosePlayerMenu_NumeralWidth; ++x) {
                uint8_t& pixel = buffer[y * window->width + x];

                if (ChoosePlayerMenu_IsNumeralPixel(new_mask, x, y)) {
                    const bool is_edge = !ChoosePlayerMenu_IsNumeralPixel(new_mask, x + 1, y) ||
                                         !ChoosePlayerMenu_IsNumeralPixel(new_mask, x, y + 1);

                    pixel = is_edge ? fill_edge : fill;

                } else if (ChoosePlayerMenu_IsNumeralPixel(new_mask, x, y - 1) ||
                           ChoosePlayerMenu_IsNumeralPixel(new_mask, x - 1, y) ||
                           ChoosePlayerMenu_IsNumeralPixel(new_mask, x - 1, y - 1)) {
                    if (shadows[pixel] < 0) {
                        shadows[pixel] = ChoosePlayerMenu_ShadeColor(palette, pixel, 58);
                    }

                    pixel = static_cast<uint8_t>(shadows[pixel]);

                } else if (ChoosePlayerMenu_IsNumeralPixel(new_mask, x, y + 1) ||
                           ChoosePlayerMenu_IsNumeralPixel(new_mask, x + 1, y)) {
                    if (lights[pixel] < 0) {
                        lights[pixel] = ChoosePlayerMenu_ShadeColor(palette, pixel, 118);
                    }

                    pixel = static_cast<uint8_t>(lights[pixel]);
                }
            }
        }
    }
}

void ChoosePlayerMenu::Init() {
    const int32_t team_count = 4;
    const int32_t num_buttons = 3;
    ButtonID button_list[num_buttons];

    window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    event_click_done = false;
    event_click_cancel = false;

    mouse_hide();
    WindowManager_LoadBigImage(CHOSPLYR, window, window->width, false, false, -1, -1, true);

    DrawPageNumerals();
    InitStrategyButtons();
    InitPageButton();

    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_ITEM_COUNT; ++i) {
        buttons[i] = nullptr;

        ButtonInit(i, i < 12);
    }

    UpdateButtons();

    for (int32_t i = 0; i < team_count; ++i) {
        for (int32_t j = 0; j < num_buttons; ++j) {
            button_list[j] = buttons[j * team_count + i]->GetId();
        }

        win_group_radio_buttons(num_buttons, button_list);
        ButtonSetState(i, 1);
    }

    mouse_show();
}

void ChoosePlayerMenu::Deinit() {
    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_ITEM_COUNT; ++i) {
        delete buttons[i];
    }

    delete page_button;
    page_button = nullptr;

    DeinitStrategyButtons();
}

bool ChoosePlayerMenu::IsComputerStrategySelectable(int32_t row) const {
    return IsComputerClanSelectable() && ResourceManager_GetSettings()->GetNumericValue(
                                             menu_team_player_setting[GetRowTeam(row)]) == TEAM_TYPE_COMPUTER;
}

Rect ChoosePlayerMenu::GetStrategyBounds(int32_t team) const {
    /* below the team number, above the next row */
    const int32_t uly = choose_player_menu_controls[team].bounds.uly + 59;

    return {8, uly, 166, uly + 31};
}

void ChoosePlayerMenu::InitStrategyButtons() {
    /* only the backgrounds here, DrawStrategyLabels() makes the buttons of the computer teams */
    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
        const Rect bounds = GetStrategyBounds(i);
        const int32_t ulx = WindowManager_ScaleUlx(window, bounds.ulx);
        const int32_t uly = WindowManager_ScaleUly(window, bounds.uly);
        const int32_t width = bounds.lrx - bounds.ulx;
        const int32_t height = bounds.lry - bounds.uly;

        strategy_backgrounds[i] = new (std::nothrow) uint8_t[width * height];

        buf_to_buf(&window->buffer[uly * window->width + ulx], width, height, window->width, strategy_backgrounds[i],
                   width);
    }
}

void ChoosePlayerMenu::DeinitStrategyButtons() {
    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
        delete strategy_previous_buttons[i];
        strategy_previous_buttons[i] = nullptr;

        delete strategy_next_buttons[i];
        strategy_next_buttons[i] = nullptr;

        delete strategy_name_buttons[i];
        strategy_name_buttons[i] = nullptr;

        delete[] strategy_backgrounds[i];
        strategy_backgrounds[i] = nullptr;
    }
}

void ChoosePlayerMenu::DrawStrategyLabels() {
    auto arrow = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(UPGLFT_U));
    const int32_t arrow_width = arrow ? arrow->width : 17;
    const int32_t arrow_height = arrow ? arrow->height : 17;
    constexpr int32_t caption_height = 12;

    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
        if (!strategy_backgrounds[i]) {
            continue;
        }

        const Rect bounds = GetStrategyBounds(i);
        const int32_t ulx = WindowManager_ScaleUlx(window, bounds.ulx);
        const int32_t uly = WindowManager_ScaleUly(window, bounds.uly);
        const int32_t width = bounds.lrx - bounds.ulx;
        const int32_t height = bounds.lry - bounds.uly;
        const int32_t row_uly = uly + caption_height;
        const int32_t name_ulx = ulx + arrow_width + 2;
        const int32_t name_width = width - 2 * (arrow_width + 2);

        /* the buttons copy the background under them, so they go before the background is restored */
        delete strategy_previous_buttons[i];
        strategy_previous_buttons[i] = nullptr;

        delete strategy_next_buttons[i];
        strategy_next_buttons[i] = nullptr;

        delete strategy_name_buttons[i];
        strategy_name_buttons[i] = nullptr;

        buf_to_buf(strategy_backgrounds[i], width, height, width, &window->buffer[uly * window->width + ulx],
                   window->width);

        if (!IsComputerStrategySelectable(i)) {
            continue;
        }

        const int32_t strategy =
            ResourceManager_GetSettings()->GetNumericValue(menu_team_computer_strategy_setting[GetRowTeam(i)]);

        Text_SetFont(GNW_TEXT_FONT_5);

        Text_TextBox(window, _(d7f3), ulx, uly, width, caption_height, true, true, Fonts_BrightYellowColor);

        /* a dark field for the strategy name, like the value fields of the other menus */
        draw_box(window->buffer, window->width, name_ulx, row_uly + 1, name_ulx + name_width - 1,
                 row_uly + arrow_height - 2, COLOR_BLACK);
        buf_fill(&window->buffer[(row_uly + 2) * window->width + name_ulx + 1], name_width - 2, arrow_height - 4,
                 window->width, COLOR_BLACK);

        Text_TextBox(window, ChoosePlayerMenu_GetStrategyName(strategy), name_ulx, row_uly + 1, name_width,
                     arrow_height - 2, true, true, Fonts_BrightBrownColor);

        strategy_previous_buttons[i] = new (std::nothrow) Button(UPGLFT_U, UPGLFT_D, ulx, row_uly);
        strategy_next_buttons[i] = new (std::nothrow) Button(UPGRGT_U, UPGRGT_D, ulx + width - arrow_width, row_uly);

        /* clicking the name steps forward too */
        strategy_name_buttons[i] = new (std::nothrow) Button(name_ulx, row_uly, name_width, arrow_height);

        Button* const controls[] = {strategy_previous_buttons[i], strategy_next_buttons[i], strategy_name_buttons[i]};
        const int32_t r_values[] = {ChoosePlayerMenu_StrategyPrevious + i, ChoosePlayerMenu_StrategyNext + i,
                                    ChoosePlayerMenu_StrategyNext + i};

        for (int32_t j = 0; j < 3; ++j) {
            controls[j]->SetRValue(r_values[j]);
            controls[j]->SetPValue(GNW_INPUT_PRESS + r_values[j]);
            controls[j]->SetSfx(KCARG0);

            if (j < 2) {
                controls[j]->Copy(window->id);
            }

            controls[j]->RegisterButton(window->id);
            controls[j]->Enable(true, false);
        }
    }
}

void ChoosePlayerMenu::StepStrategy(int32_t row, int32_t step) {
    if (!IsComputerStrategySelectable(row)) {
        return;
    }

    const int32_t team = GetRowTeam(row);

    const auto settings = ResourceManager_GetSettings();
    const int32_t strategy =
        std::clamp(settings->GetNumericValue(menu_team_computer_strategy_setting[team]), 0, AI_STRATEGY_MAX - 1);

    /* Auto and every strategy in a circle */
    settings->SetNumericValue(menu_team_computer_strategy_setting[team],
                              (strategy + step + AI_STRATEGY_MAX) % AI_STRATEGY_MAX);

    DrawStrategyLabels();
    win_draw(window->id);
}

bool ChoosePlayerMenu::ProcessStrategyKey(int32_t key) {
    if (page_button) {
        if (key == GNW_INPUT_PRESS + ChoosePlayerMenu_PageValue) {
            page_button->PlaySound();

            return true;
        }

        if (key == ChoosePlayerMenu_PageValue) {
            /* flip between teams 1 to 4 and teams 5 to 8 */
            Deinit();

            team_offset = team_offset ? 0 : CHOOSE_PLAYER_MENU_TEAM_COUNT;

            Init();

            return true;
        }
    }

    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
        for (const auto& [r_value, step, button] :
             {std::tuple{ChoosePlayerMenu_StrategyPrevious + i, -1, strategy_previous_buttons[i]},
              std::tuple{ChoosePlayerMenu_StrategyNext + i, 1, strategy_next_buttons[i]}}) {
            if (key == GNW_INPUT_PRESS + r_value) {
                if (button) {
                    button->PlaySound();
                }

                return true;
            }

            if (key == r_value) {
                StepStrategy(i, step);

                return true;
            }
        }
    }

    return false;
}

void ChoosePlayerMenu::EventSelectHuman() {
    /* humans play the teams 1 to 4 only */
    if (team_offset != 0) {
        return;
    }

    if (is_single_player) {
        for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
            if (ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[i]) == TEAM_TYPE_PLAYER) {
                ButtonSetState(i, 0);
                ResourceManager_GetSettings()->SetNumericValue(
                    menu_team_player_setting[i],
                    ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[key_press]));
                ButtonSetState(i, 1);
                break;
            }
        }
    }

    ResourceManager_GetSettings()->SetNumericValue(menu_team_player_setting[key_press], TEAM_TYPE_PLAYER);
    UpdateButtons();
}

void ChoosePlayerMenu::EventSelectComputer() {
    ResourceManager_GetSettings()->SetNumericValue(menu_team_player_setting[GetRowTeam(key_press - 4)],
                                                   TEAM_TYPE_COMPUTER);
    UpdateButtons();
}

void ChoosePlayerMenu::EventSelectNone() {
    ResourceManager_GetSettings()->SetNumericValue(menu_team_player_setting[GetRowTeam(key_press - 8)], TEAM_TYPE_NONE);
    UpdateButtons();
}

void ChoosePlayerMenu::EventSelectClan() {
    const int32_t team = GetRowTeam(key_press - 12);
    const auto settings = ResourceManager_GetSettings();

    Deinit();

    if (settings->GetNumericValue(menu_team_player_setting[team]) == TEAM_TYPE_COMPUTER) {
        /* the clan menu works on the team's clan setting, keep the computer's choice apart from it */
        const int32_t team_clan = settings->GetNumericValue(menu_team_clan_setting[team]);

        settings->SetNumericValue(menu_team_clan_setting[team],
                                  settings->GetNumericValue(menu_team_computer_clan_setting[team]));

        settings->SetNumericValue(menu_team_computer_clan_setting[team], menu_clan_select_menu_loop(team));
        settings->SetNumericValue(menu_team_clan_setting[team], team_clan);

    } else {
        menu_clan_select_menu_loop(team);
    }

    Init();
}

bool ChoosePlayerMenu::IsComputerClanSelectable() const {
    const auto category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    return category == MISSION_CATEGORY_CUSTOM || category == MISSION_CATEGORY_HOT_SEAT;
}

void ChoosePlayerMenu::EventCancel() { event_click_cancel = true; }

void ChoosePlayerMenu::EventHelp() {
    HelpMenu_Menu(is_single_player == false ? "HOT_SEAT_SETUP" : "NEW_GAME_SETUP", WINDOW_MAIN_WINDOW);
}

void ChoosePlayerMenu::ButtonInit(int32_t index, int32_t mode) {
    ChoosePlayerMenuControlItem* control;

    control = &choose_player_menu_controls[index];

    Text_SetFont(GNW_TEXT_FONT_1);

    if (index >= 12 && index < 16) {
        ResourceID image_id;
        ResourceID clan_logo_id;

        image_id = static_cast<ResourceID>(control->image_id + 1);
        clan_logo_id = CLN0LOGO;

        const int32_t team = GetRowTeam(index - 12);
        const int32_t team_type = ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[team]);

        if (team_type == TEAM_TYPE_PLAYER) {
            const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

            if (mission_category != MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                image_id = control->image_id;
            }

            if (is_single_player || mission_category == MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) {
                clan_logo_id = static_cast<ResourceID>(
                    CLN0LOGO + ResourceManager_GetSettings()->GetNumericValue(menu_team_clan_setting[team]));
            }

        } else if (team_type == TEAM_TYPE_COMPUTER && IsComputerClanSelectable()) {
            /* the clan of a computer team: the question mark leaves it to the AI */
            image_id = control->image_id;
            clan_logo_id = static_cast<ResourceID>(
                CLN0LOGO + ResourceManager_GetSettings()->GetNumericValue(menu_team_computer_clan_setting[team]));
        }

        buttons[index] = new (std::nothrow) Button(image_id, static_cast<ResourceID>(control->image_id + 1),
                                                   WindowManager_ScaleUlx(window, control->bounds.ulx),
                                                   WindowManager_ScaleUly(window, control->bounds.uly));

        buttons[index]->Copy(clan_logo_id, 41, 40);
    } else if (control->image_id == INVALID_ID) {
        buttons[index] = new (std::nothrow) Button(
            WindowManager_ScaleUlx(window, control->bounds.ulx), WindowManager_ScaleUly(window, control->bounds.uly),
            control->bounds.lrx - control->bounds.ulx, control->bounds.lry - control->bounds.uly);
    } else {
        buttons[index] = new (std::nothrow) Button(control->image_id, static_cast<ResourceID>(control->image_id + 1),
                                                   WindowManager_ScaleUlx(window, control->bounds.ulx),
                                                   WindowManager_ScaleUly(window, control->bounds.uly));

        if (control->label) {
            buttons[index]->SetCaption(control->label);
        }
    }

    if (mode) {
        buttons[index]->SetFlags(5);
        buttons[index]->SetPValue(1000 + index);
    } else {
        buttons[index]->SetFlags(0);
        buttons[index]->SetRValue(1000 + index);
        buttons[index]->SetPValue(GNW_INPUT_PRESS + index);
    }

    buttons[index]->SetSfx(control->sfx);
    buttons[index]->RegisterButton(window->id);

    menu_item[index].r_value = 1000 + index;
    menu_item[index].event_code = control->event_code;
    menu_item[index].event_handler = control->event_handler;
}

void ChoosePlayerMenu::UpdateButtons() {
    const auto mission_category = ResourceManager_GetMissionManager()->GetMission()->GetCategory();

    for (int32_t i = 12; i < 16; ++i) {
        delete buttons[i];

        ButtonInit(i, false);
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    choose_player_menu_titles[0].title = is_single_player ? _(5512) : _(55c8);

    for (int32_t i = 0; i < 6; ++i) {
        menu_draw_menu_title(window, &choose_player_menu_titles[i], COLOR_GREEN, true);
    }

    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_ITEM_COUNT; ++i) {
        buttons[i]->Enable();

        /* teams 5 to 8 are computers or nobody */
        if (i < 4 && team_offset != 0) {
            buttons[i]->Disable();
        }

        if (i >= 12 && i < 16) {
            const int32_t team_type =
                ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[GetRowTeam(i - 12)]);
            const bool selectable =
                (team_type == TEAM_TYPE_PLAYER && mission_category != MISSION_CATEGORY_MULTI_PLAYER_SCENARIO) ||
                (team_type == TEAM_TYPE_COMPUTER && IsComputerClanSelectable());

            if (!selectable) {
                buttons[i]->Disable();
            }
        }
    }

    DrawStrategyLabels();

    win_draw(window->id);
}

void ChoosePlayerMenu::EventDone() {
    int32_t human_player_count;
    int32_t computer_player_count;

    human_player_count = 0;
    computer_player_count = 0;

    for (int32_t i = 0; i < PLAYER_TEAM_MAX - 1; ++i) {
        int32_t team_type;

        team_type = ResourceManager_GetSettings()->GetNumericValue(menu_team_player_setting[i]);

        if (team_type == TEAM_TYPE_PLAYER) {
            ++human_player_count;
        } else if (team_type == TEAM_TYPE_COMPUTER) {
            ++computer_player_count;
        }
    }

    if (is_single_player) {
        if (human_player_count + computer_player_count < 2) {
            MessageManager_DrawMessage(_(bc94), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL);
        } else {
            event_click_done = true;
        }

    } else if (human_player_count < 2) {
        MessageManager_DrawMessage(_(06ec), MESSAGE_BOX_INFO, MESSAGE_BOX_MODAL);
    } else {
        event_click_done = true;
    }
}
