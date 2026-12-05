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
#include <tuple>

#include "aicommander.hpp"
#include "aidifficulty.hpp"
#include "aieconomy.hpp"
#include "airesearch.hpp"
#include "aisettingsmenu.hpp"
#include "enums.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "message_manager.hpp"
#include "missionmanager.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "teamnumerals.hpp"
#include "text.hpp"
#include "window_manager.hpp"

/* r_values of the strategy arrow buttons of the first team, the p_values are GNW_INPUT_PRESS higher */
static constexpr int32_t ChoosePlayerMenu_StrategyPrevious{2000};
static constexpr int32_t ChoosePlayerMenu_StrategyNext{2010};

/* r_values of the level and cheating buttons of the first team, the p_values are GNW_INPUT_PRESS higher */
static constexpr int32_t ChoosePlayerMenu_LevelStep{2020};
static constexpr int32_t ChoosePlayerMenu_CheatingStep{2030};

/* the size of a level or cheating selector: a caption above a field, left of the team number */
static constexpr int32_t ChoosePlayerMenu_DifficultyUlx{8};
static constexpr int32_t ChoosePlayerMenu_DifficultyWidth{74};
static constexpr int32_t ChoosePlayerMenu_DifficultyCaptionHeight{12};
static constexpr int32_t ChoosePlayerMenu_DifficultyFieldHeight{17};
static constexpr int32_t ChoosePlayerMenu_DifficultyPartHeight{29};

/* r_value of the button that flips between teams 1 to 4 and teams 5 to 8 */
static constexpr int32_t ChoosePlayerMenu_PageValue{2100};

/* r_value of the button that opens the loadouts of the computer players */
static constexpr int32_t ChoosePlayerMenu_LoadoutValue{2200};

/* names of AI_STRATEGY_RANDOM ("Auto") to AI_STRATEGY_FORTRESS */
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
        case AI_STRATEGY_FORTRESS:
            return _(d8a5);
        case AI_STRATEGY_EVOLVED_RANDOM:
            return "Evolved Auto";
        case AI_STRATEGY_VANGUARD:
            return "Vanguard";
        case AI_STRATEGY_APEX:
            return "Apex";
        case AI_STRATEGY_SOVEREIGN:
            return "Sovereign";
        case AI_STRATEGY_BUILDER:
            return "Builder";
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

void ChoosePlayerMenu::InitLoadoutButton() {
    if (!IsPageSelectable() || !ResourceManager_GetSettings()->GetNumericValue("ai_loadout_button", 1)) {
        return;
    }

    Text_SetFont(GNW_TEXT_FONT_1);

    loadout_button =
        new (std::nothrow) Button(MNUBTN4U, static_cast<ResourceID>(MNUBTN4U + 1), WindowManager_ScaleUlx(window, 132),
                                  WindowManager_ScaleUly(window, 438));
    loadout_button->SetCaption(_(dd64));
    loadout_button->SetRValue(ChoosePlayerMenu_LoadoutValue);
    loadout_button->SetPValue(GNW_INPUT_PRESS + ChoosePlayerMenu_LoadoutValue);
    loadout_button->SetSfx(KCARG0);
    loadout_button->RegisterButton(window->id);
}

/* the area of a number of the background, one per row */
static constexpr int32_t ChoosePlayerMenu_NumeralUlx{80};
static constexpr int32_t ChoosePlayerMenu_NumeralUlys[CHOOSE_PLAYER_MENU_TEAM_COUNT]{85, 171, 258, 348};

void ChoosePlayerMenu::DrawPageNumerals() {
    if (team_offset == 0) {
        /* the background has the numbers 1 to 4 */
        return;
    }

    /* the numbers 1 to 4 give way to 5 to 8, the plain texture left of them covers the old ones */
    for (int32_t row = 0; row < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++row) {
        const int32_t ulx = WindowManager_ScaleUlx(window, ChoosePlayerMenu_NumeralUlx);
        const int32_t uly = WindowManager_ScaleUly(window, ChoosePlayerMenu_NumeralUlys[row]);

        TeamNumerals_Draw(&window->buffer[uly * window->width + ulx], window->width, row, GetRowTeam(row),
                          -TEAM_NUMERALS_WIDTH, 0);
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
    InitLoadoutButton();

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

    delete loadout_button;
    loadout_button = nullptr;

    DeinitStrategyButtons();
}

bool ChoosePlayerMenu::IsComputerStrategySelectable(int32_t row) const {
    return IsComputerClanSelectable() && ResourceManager_GetSettings()->GetNumericValue(
                                             menu_team_player_setting[GetRowTeam(row)]) == TEAM_TYPE_COMPUTER;
}

bool ChoosePlayerMenu::IsComputerDifficultySelectable(int32_t row) const {
    /* in a network game every computer player plays at the level of the game */
    return IsComputerStrategySelectable(row) && !Remote_IsNetworkGame;
}

Rect ChoosePlayerMenu::GetDifficultyBounds(int32_t team) const {
    /* left of the team number, above the strategy */
    const int32_t uly = choose_player_menu_controls[team].bounds.uly;

    return {ChoosePlayerMenu_DifficultyUlx, uly, ChoosePlayerMenu_DifficultyUlx + ChoosePlayerMenu_DifficultyWidth,
            uly + 2 * ChoosePlayerMenu_DifficultyPartHeight};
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

        const Rect difficulty = GetDifficultyBounds(i);
        const int32_t difficulty_ulx = WindowManager_ScaleUlx(window, difficulty.ulx);
        const int32_t difficulty_uly = WindowManager_ScaleUly(window, difficulty.uly);
        const int32_t difficulty_width = difficulty.lrx - difficulty.ulx;
        const int32_t difficulty_height = difficulty.lry - difficulty.uly;

        difficulty_backgrounds[i] = new (std::nothrow) uint8_t[difficulty_width * difficulty_height];

        buf_to_buf(&window->buffer[difficulty_uly * window->width + difficulty_ulx], difficulty_width,
                   difficulty_height, window->width, difficulty_backgrounds[i], difficulty_width);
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

        delete level_buttons[i];
        level_buttons[i] = nullptr;

        delete cheating_buttons[i];
        cheating_buttons[i] = nullptr;

        delete[] difficulty_backgrounds[i];
        difficulty_backgrounds[i] = nullptr;
    }
}

/* One selector of a computer team: a caption and a dark field with the value, the field is the button. \p part is 0 for
 * the level and 1 for the cheating level.
 */
void ChoosePlayerMenu::DrawDifficultyField(int32_t row, int32_t part, const char* caption, const char* text) {
    const Rect bounds = GetDifficultyBounds(row);
    const int32_t ulx = WindowManager_ScaleUlx(window, bounds.ulx);
    const int32_t uly = WindowManager_ScaleUly(window, bounds.uly) + part * ChoosePlayerMenu_DifficultyPartHeight;
    const int32_t width = bounds.lrx - bounds.ulx;
    const int32_t field_uly = uly + ChoosePlayerMenu_DifficultyCaptionHeight;

    Text_SetFont(GNW_TEXT_FONT_5);

    Text_TextBox(window, caption, ulx, uly, width, ChoosePlayerMenu_DifficultyCaptionHeight, true, true,
                 Fonts_BrightYellowColor);

    draw_box(window->buffer, window->width, ulx, field_uly + 1, ulx + width - 1,
             field_uly + ChoosePlayerMenu_DifficultyFieldHeight - 2, COLOR_BLACK);
    buf_fill(&window->buffer[(field_uly + 2) * window->width + ulx + 1], width - 2,
             ChoosePlayerMenu_DifficultyFieldHeight - 4, window->width, COLOR_BLACK);

    /* a name that does not fit (Insufferable, and the longer names of other languages) takes the small font */
    Text_SetFont(GNW_TEXT_FONT_5);

    if (Text_GetWidth(text) > width - 4) {
        Text_SetFont(GNW_TEXT_FONT_2);
    }

    Text_TextBox(window, text, ulx, field_uly + 1, width, ChoosePlayerMenu_DifficultyFieldHeight - 2, true, true,
                 Fonts_BrightBrownColor);

    Button*& button = part == 0 ? level_buttons[row] : cheating_buttons[row];
    const int32_t r_value = (part == 0 ? ChoosePlayerMenu_LevelStep : ChoosePlayerMenu_CheatingStep) + row;

    button = new (std::nothrow) Button(ulx, field_uly, width, ChoosePlayerMenu_DifficultyFieldHeight);
    button->SetRValue(r_value);
    button->SetPValue(GNW_INPUT_PRESS + r_value);
    button->SetSfx(KCARG0);
    button->RegisterButton(window->id);
    button->Enable(true, false);
}

void ChoosePlayerMenu::DrawDifficultyLabels() {
    for (int32_t i = 0; i < CHOOSE_PLAYER_MENU_TEAM_COUNT; ++i) {
        if (!difficulty_backgrounds[i]) {
            continue;
        }

        const Rect bounds = GetDifficultyBounds(i);
        const int32_t ulx = WindowManager_ScaleUlx(window, bounds.ulx);
        const int32_t uly = WindowManager_ScaleUly(window, bounds.uly);
        const int32_t width = bounds.lrx - bounds.ulx;
        const int32_t height = bounds.lry - bounds.uly;

        delete level_buttons[i];
        level_buttons[i] = nullptr;

        delete cheating_buttons[i];
        cheating_buttons[i] = nullptr;

        buf_to_buf(difficulty_backgrounds[i], width, height, width, &window->buffer[uly * window->width + ulx],
                   window->width);

        if (!IsComputerDifficultySelectable(i)) {
            continue;
        }

        const int32_t team = GetRowTeam(i);

        DrawDifficultyField(i, 0, _(deed), AiDifficulty_GetLevelName(AiDifficulty_GetSettingsLevel(team)));
        DrawDifficultyField(i, 1, _(deee), AiDifficulty_GetCheatingName(AiDifficulty_GetSettingsCheating(team)));
    }
}

/* \p part: 0 steps the level, 1 the cheating; "Game" and every value in a circle */
void ChoosePlayerMenu::StepDifficulty(int32_t row, int32_t part) {
    if (!IsComputerDifficultySelectable(row)) {
        return;
    }

    const int32_t team = GetRowTeam(row);

    if (part == 0) {
        const int32_t count = AI_DIFFICULTY_LEVEL_COUNT + 1;

        AiDifficulty_SetSettingsLevel(
            team, AiDifficulty_FromChoice((AiDifficulty_ToChoice(AiDifficulty_GetSettingsLevel(team)) + 1) % count));

    } else {
        /* Game, By level, None, Tolerable, Shameless, Insufferable */
        AiDifficulty_SetSettingsCheating(team,
                                         AiDifficulty_StepCheating(AiDifficulty_GetSettingsCheating(team), 1, true));
    }

    DrawDifficultyLabels();
    win_draw(window->id);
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

    const int32_t new_strategy = (strategy + step + AI_STRATEGY_MAX) % AI_STRATEGY_MAX;

    /* Auto and every strategy in a circle */
    settings->SetNumericValue(menu_team_computer_strategy_setting[team], new_strategy);

    /* Fortress comes with its own economy and research: the team's own values, which the player can still change
     * in the dialogs, other strategies leave them alone */
    if (new_strategy == AI_STRATEGY_FORTRESS) {
        AiEconomy_SetSettingsConfig(
            AiEconomy_ApplyPreset(AiEconomy_GetSettingsConfig(team), AI_ECONOMY_PRESET_FORTRESS), team);
        AiResearch_SetSettingsConfig(AiResearch_GetPresetConfig(AI_RESEARCH_PRESET_ARMOURED), team);

    } else if (AiCommander_IsEvolvedStrategy(new_strategy) || new_strategy == AI_STRATEGY_EVOLVED_RANDOM) {
        AiCommander_ApplyStrategySettings(team, new_strategy);
    }

    DrawStrategyLabels();
    win_draw(window->id);
}

bool ChoosePlayerMenu::ProcessStrategyKey(int32_t key) {
    if (loadout_button) {
        if (key == GNW_INPUT_PRESS + ChoosePlayerMenu_LoadoutValue) {
            loadout_button->PlaySound();

            return true;
        }

        if (key == ChoosePlayerMenu_LoadoutValue) {
            Deinit();
            AiLoadoutMenu_Edit();
            Init();

            return true;
        }
    }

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
        for (const auto& [r_value, part, button] :
             {std::tuple{ChoosePlayerMenu_LevelStep + i, 0, level_buttons[i]},
              std::tuple{ChoosePlayerMenu_CheatingStep + i, 1, cheating_buttons[i]}}) {
            if (key == GNW_INPUT_PRESS + r_value) {
                if (button) {
                    button->PlaySound();
                }

                return true;
            }

            if (key == r_value) {
                StepDifficulty(i, part);

                return true;
            }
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
    DrawDifficultyLabels();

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
