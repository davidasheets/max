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

#include "gameconfigmenu.hpp"

#include <algorithm>
#include <format>

#include "aidifficulty.hpp"
#include "aisettingsmenu.hpp"
#include "button.h"
#include "game_manager.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "resource_manager.hpp"
#include "settings.hpp"
#include "text.hpp"
#include "window_manager.hpp"

/* Slider for the minimum distance between computer opponents and human landing sites ("distant_opponents_percent",
 * a share of the map diagonal: 0 off, 100 as far away as the map allows) in the Play Mode panel, offered when a
 * custom or hot seat game is set up. The button values follow the menu's own button values.
 */
static constexpr int32_t GameConfigMenu_DistantOpponentsValue{1000 + GAME_CONFIG_MENU_ITEM_COUNT};
static constexpr int32_t GameConfigMenu_DistantOpponentsMax{100};
static constexpr int32_t GameConfigMenu_DistantOpponentsCenterX{529};
static constexpr int32_t GameConfigMenu_DistantOpponentsSliderY{159};
static constexpr int32_t GameConfigMenu_SliderMargin{10};
static constexpr int32_t GameConfigMenu_SliderHeight{20};
static constexpr Rect GameConfigMenu_DistantOpponentsCaption{444, 148, 614, 159};
static constexpr Rect GameConfigMenu_DistantOpponentsField{452, 180, 480, 193};
static constexpr Rect GameConfigMenu_DistantOpponentsValueText{484, 180, 614, 194};
static constexpr Point GameConfigMenu_DistantOpponentsAiBox{452, 195};
static constexpr Rect GameConfigMenu_DistantOpponentsAiLabel{474, 195, 619, 211};
static constexpr Point GameConfigMenu_ChooseComputerSitesBox{452, 211};
static constexpr Rect GameConfigMenu_ChooseComputerSitesLabel{474, 211, 619, 227};
static constexpr int32_t GameConfigMenu_DistantOpponentsFieldColor{0x5E};

/* "Elimination only" checkbox between the Victory Condition title and the Duration / Score columns */
static constexpr Point GameConfigMenu_EliminationBox{450, 267};
static constexpr Rect GameConfigMenu_EliminationLabel{472, 267, 622, 283};

/* The Rules and AI buttons in the free space left of Cancel (custom and hot seat games), both buttons are 109 wide and
 * Cancel starts at 354. The host of a new network game has the Rules button: those are the rules of all players.
 */
static constexpr int32_t GameConfigMenu_AiTargetingValue{GameConfigMenu_DistantOpponentsValue + 10};
static constexpr Point GameConfigMenu_RulesButton{133, 438};
static constexpr Point GameConfigMenu_AiButton{243, 438};
static constexpr int32_t GameConfigMenu_AiTargetingControls{2};

/* The Cheating choice of all computer players: a caption and the cheating level in the free space left of the Rules
 * button (the Computer Opponent panel above has no room), a click steps through None to Insufferable.
 */
static constexpr int32_t GameConfigMenu_CheatingValue{GameConfigMenu_DistantOpponentsValue + 20};
static constexpr Rect GameConfigMenu_CheatingArea{20, 438, 130, 470};
static constexpr Rect GameConfigMenu_CheatingCaption{20, 438, 130, 452};
static constexpr Rect GameConfigMenu_CheatingText{22, 454, 128, 470};

static void DrawCaption(WindowInfo* window, MenuTitleItem* menu_item, FontColor color = Fonts_BrightYellowColor,
                        bool horizontal_align = false) {
    if (menu_item->title.length() > 0) {
        Text_TextBox(window, menu_item->title.c_str(), WindowManager_ScaleUlx(window, menu_item->bounds.ulx),
                     WindowManager_ScaleUly(window, menu_item->bounds.uly),
                     menu_item->bounds.lrx - menu_item->bounds.ulx, menu_item->bounds.lry - menu_item->bounds.uly,
                     horizontal_align, true, color);
    }
}

static void DrawSelector(WindowInfo* window, MenuTitleItem* menu_item, int32_t color) {
    draw_box(window->buffer, window->width, WindowManager_ScaleUlx(window, menu_item->bounds.ulx),
             WindowManager_ScaleUly(window, menu_item->bounds.uly),
             WindowManager_ScaleUlx(window, menu_item->bounds.lrx),
             WindowManager_ScaleUly(window, menu_item->bounds.lry), color);
}

void GameConfigMenu::Init() {
    const auto settings = ResourceManager_GetSettings();

    ini_play_mode = settings->GetNumericValue("play_mode");
    ini_timer = settings->GetNumericValue("timer");
    ini_endturn = settings->GetNumericValue("endturn");
    ini_start_gold = settings->GetNumericValue("start_gold");
    ini_opponent = settings->GetNumericValue("opponent");
    ini_cheating_computer = AiDifficulty_GetSettingsGameCheating();

    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_3 && game_mode != GAME_CONFIG_MENU_GAME_MODE_4) {
        ini_victory_type = settings->GetNumericValue("victory_type");
        ini_victory_limit = settings->GetNumericValue("victory_limit");
    }

    ini_raw_resource = settings->GetNumericValue("raw_resource");
    ini_fuel_resource = settings->GetNumericValue("fuel_resource");
    ini_gold_resource = settings->GetNumericValue("gold_resource");
    ini_alien_derelicts = settings->GetNumericValue("alien_derelicts");
    ini_distant_opponents = settings->GetNumericValue("distant_opponents_percent");
    ini_distant_opponents_ai = settings->GetNumericValue("distant_opponents_ai");
    ini_choose_computer_sites = settings->GetNumericValue("choose_computer_sites");
    ini_eliminate_units = settings->GetNumericValue("eliminate_units");
    ini_eliminate_turns = settings->GetNumericValue("eliminate_turns");
    ini_eliminate_humans = settings->GetNumericValue("eliminate_humans");
    ini_repair_upgrades = settings->GetNumericValue("repair_upgrades");
    ini_supply_busy_builders = settings->GetNumericValue("supply_busy_builders");
    ini_bulldozer_pile_fix = settings->GetNumericValue("bulldozer_pile_fix");
    ini_target_clearing_bulldozers = settings->GetNumericValue("target_clearing_bulldozers");
    ini_line_builders_wait = settings->GetNumericValue("line_builders_wait");
    ini_transport_builders = settings->GetNumericValue("transport_builders");
    ini_factory_keeps_progress = settings->GetNumericValue("factory_keeps_progress");
    ini_mining_spare_capacity = settings->GetNumericValue("mining_spare_capacity");
    ini_turrets_abort_attack = settings->GetNumericValue("turrets_abort_attack");
    ini_turrets_target_buildings = settings->GetNumericValue("turrets_target_buildings");
    ini_units_target_buildings = settings->GetNumericValue("units_target_buildings");
    ini_building_attack_button = settings->GetNumericValue("building_attack_button");
    ini_auto_transfer = settings->GetNumericValue("auto_transfer");
    ini_auto_transfer_button = settings->GetNumericValue("auto_transfer_button");
    ini_constructor_roads = settings->GetNumericValue("constructor_roads");
    ini_constructor_platforms = settings->GetNumericValue("constructor_platforms");
    ini_constructor_bridges = settings->GetNumericValue("constructor_bridges");
    ini_small_mining_station = settings->GetNumericValue("small_mining_station");
    ini_auto_bulldozers = settings->GetNumericValue("auto_bulldozers");
    ini_auto_repair = settings->GetNumericValue("auto_repair");
    ini_auto_supply = settings->GetNumericValue("auto_supply");
    ini_auto_scouting = settings->GetNumericValue("auto_scouting");
    ini_surveyor_coverage = settings->GetNumericValue("surveyor_coverage");
    ini_original_game = settings->GetNumericValue("original_game");
    ini_repair_lost_units = settings->GetNumericValue("repair_lost_units");
    ini_safe_save = settings->GetNumericValue("safe_save");
    ini_ai_targeting = AiTargeting_GetSettingsTeamConfigs();
    ini_ai_economy = AiEconomy_GetSettingsTeamConfigs();
    ini_ai_research = AiResearch_GetSettingsTeamConfigs();

    window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    event_click_done = false;
    event_click_cancel = false;

    victory_limit_text[0] = '\0';
    text_edit = nullptr;
    distant_opponents_button = nullptr;
    distant_opponents_field_button = nullptr;
    distant_opponents_ai_button = nullptr;
    choose_computer_sites_button = nullptr;
    elimination_button = nullptr;
    elimination_previous_type = VICTORY_TYPE_DURATION;
    distant_opponents_edit = nullptr;
    rules_button = nullptr;
    ai_button = nullptr;
    bg_cheating = nullptr;
    cheating_button = nullptr;
    active_text_edit_index = 0;

    mouse_hide();
    WindowManager_LoadBigImage(OPTNFRM, window, window->width, false, false, -1, -1, true);

    for (int32_t i = 0; i < GAME_CONFIG_MENU_ITEM_COUNT; ++i) {
        buttons[i] = nullptr;

        if ((i > 5 || (game_mode != GAME_CONFIG_MENU_GAME_MODE_3 && game_mode != GAME_CONFIG_MENU_GAME_MODE_4)) &&
            (i <= 21 || i >= 48 ||
             (game_mode != GAME_CONFIG_MENU_GAME_MODE_2 && game_mode != GAME_CONFIG_MENU_GAME_MODE_4))) {
            ButtonInit(i);
        }
    }

    InitDistantOpponentsControl();
    InitAiTargetingControl();

    Text_SetFont(GNW_TEXT_FONT_5);

    bg_panels[0] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 6), WindowManager_ScaleUly(window, 38), 200, 190);
    bg_panels[1] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 216), WindowManager_ScaleUly(window, 38), 200, 190);
    bg_panels[2] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 426), WindowManager_ScaleUly(window, 38), 200, 190);
    bg_panels[3] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 6), WindowManager_ScaleUly(window, 233), 200, 190);
    bg_panels[4] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 216), WindowManager_ScaleUly(window, 233), 200, 190);
    bg_panels[5] =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, 426), WindowManager_ScaleUly(window, 233), 200, 190);

    for (int32_t i = 0; i < 6; ++i) {
        bg_panels[i]->Copy(window);
    }

    InitCheatingControl();

    menu_draw_menu_title(window, &game_config_menu_items[0], GNW_TEXT_OUTLINE | COLOR_GREEN, true);
    DrawPanels();
    mouse_show();
}

void GameConfigMenu::Deinit() {
    for (int32_t i = 0; i < GAME_CONFIG_MENU_ITEM_COUNT; ++i) {
        delete buttons[i];
    }

    for (int32_t i = 0; i < 6; ++i) {
        delete bg_panels[i];
    }

    delete text_edit;
    delete distant_opponents_button;
    delete distant_opponents_field_button;
    delete distant_opponents_ai_button;
    delete choose_computer_sites_button;
    delete elimination_button;
    delete rules_button;
    delete ai_button;
    delete cheating_button;
    delete bg_cheating;

    if (distant_opponents_edit) {
        distant_opponents_edit->LeaveTextEditField();
        delete distant_opponents_edit;
    }
}

void GameConfigMenu::InitDistantOpponentsControl() {
    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_1) {
        return;
    }

    /* an invisible button over the slit catches the click that starts a drag, DrawDistantOpponentsControl() draws */
    const Rect bounds = GetDistantOpponentsSliderBounds();

    distant_opponents_button = new (std::nothrow)
        Button(WindowManager_ScaleUlx(window, bounds.ulx), WindowManager_ScaleUly(window, bounds.uly),
               bounds.lrx - bounds.ulx, bounds.lry - bounds.uly);
    distant_opponents_button->SetFlags(0);
    distant_opponents_button->SetPValue(GameConfigMenu_DistantOpponentsValue);
    distant_opponents_button->SetRValue(GameConfigMenu_DistantOpponentsValue + 1);
    distant_opponents_button->SetSfx(KCARG0);
    distant_opponents_button->RegisterButton(window->id);

    /* clicking the number below the slider lets the player type the value */
    const Rect& field = GameConfigMenu_DistantOpponentsField;

    distant_opponents_field_button = new (std::nothrow)
        Button(WindowManager_ScaleUlx(window, field.ulx), WindowManager_ScaleUly(window, field.uly),
               field.lrx - field.ulx + 1, field.lry - field.uly + 1);
    distant_opponents_field_button->SetFlags(0);
    distant_opponents_field_button->SetPValue(GNW_INPUT_PRESS + GameConfigMenu_DistantOpponentsValue + 2);
    distant_opponents_field_button->SetRValue(GameConfigMenu_DistantOpponentsValue + 2);
    distant_opponents_field_button->SetSfx(KCARG0);
    distant_opponents_field_button->RegisterButton(window->id);

    /* "also keep computers apart" checkbox, a toggle button: one event per click */
    distant_opponents_ai_button = new (std::nothrow)
        Button(UNCHKED, CHECKED, WindowManager_ScaleUlx(window, GameConfigMenu_DistantOpponentsAiBox.x),
               WindowManager_ScaleUly(window, GameConfigMenu_DistantOpponentsAiBox.y));
    distant_opponents_ai_button->Copy(window->id);
    distant_opponents_ai_button->SetFlags(1);
    distant_opponents_ai_button->SetPValue(GameConfigMenu_DistantOpponentsValue + 3);
    distant_opponents_ai_button->SetRValue(GameConfigMenu_DistantOpponentsValue + 3);
    distant_opponents_ai_button->SetSfx(KCARG0);
    distant_opponents_ai_button->RegisterButton(window->id);
    distant_opponents_ai_button->SetRestState(ResourceManager_GetSettings()->GetNumericValue("distant_opponents_ai") !=
                                              0);

    /* "pick computer sites" checkbox: the player places the computer teams instead of the slider rules */
    choose_computer_sites_button = new (std::nothrow)
        Button(UNCHKED, CHECKED, WindowManager_ScaleUlx(window, GameConfigMenu_ChooseComputerSitesBox.x),
               WindowManager_ScaleUly(window, GameConfigMenu_ChooseComputerSitesBox.y));
    choose_computer_sites_button->Copy(window->id);
    choose_computer_sites_button->SetFlags(1);
    choose_computer_sites_button->SetPValue(GameConfigMenu_DistantOpponentsValue + 4);
    choose_computer_sites_button->SetRValue(GameConfigMenu_DistantOpponentsValue + 4);
    choose_computer_sites_button->SetSfx(KCARG0);
    choose_computer_sites_button->RegisterButton(window->id);
    choose_computer_sites_button->SetRestState(
        ResourceManager_GetSettings()->GetNumericValue("choose_computer_sites") != 0);

    /* "Elimination only": no turn or score limit, the game goes on until one team is left */
    elimination_button =
        new (std::nothrow) Button(UNCHKED, CHECKED, WindowManager_ScaleUlx(window, GameConfigMenu_EliminationBox.x),
                                  WindowManager_ScaleUly(window, GameConfigMenu_EliminationBox.y));
    elimination_button->Copy(window->id);
    elimination_button->SetFlags(1);
    elimination_button->SetPValue(GameConfigMenu_DistantOpponentsValue + 5);
    elimination_button->SetRValue(GameConfigMenu_DistantOpponentsValue + 5);
    elimination_button->SetSfx(KCARG0);
    elimination_button->RegisterButton(window->id);
    elimination_button->SetRestState(ResourceManager_GetSettings()->GetNumericValue("victory_type") ==
                                     VICTORY_TYPE_ELIMINATION);

    distant_opponents_slider_active = false;
}

Rect GameConfigMenu::GetDistantOpponentsSliderBounds() const {
    auto slit = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(PRFSLIT));
    const int32_t slit_width = slit ? slit->width : 120;
    const int32_t ulx = GameConfigMenu_DistantOpponentsCenterX - slit_width / 2 - GameConfigMenu_SliderMargin;

    return {ulx, GameConfigMenu_DistantOpponentsSliderY, ulx + slit_width + 2 * GameConfigMenu_SliderMargin,
            GameConfigMenu_DistantOpponentsSliderY + GameConfigMenu_SliderHeight};
}

void GameConfigMenu::DrawDistantOpponentsControl() {
    if (!distant_opponents_button) {
        return;
    }

    /* the panel background was just restored, draw caption, slider and value on top of it */
    const int32_t percent = std::clamp(ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent"), 0,
                                       GameConfigMenu_DistantOpponentsMax);

    MenuTitleItem caption{GameConfigMenu_DistantOpponentsCaption, _(c0ac)};

    DrawCaption(window, &caption, Fonts_BrightYellowColor, true);

    auto slit = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(PRFSLIT));
    auto knob = reinterpret_cast<struct ImageSimpleHeader*>(ResourceManager_LoadResource(PRFSLIDE));
    const Rect bounds = GetDistantOpponentsSliderBounds();

    if (slit && knob) {
        const int32_t slit_ulx = bounds.ulx + GameConfigMenu_SliderMargin;

        WindowManager_LoadSimpleImage(PRFSLIT, WindowManager_ScaleUlx(window, slit_ulx),
                                      WindowManager_ScaleUly(window, bounds.uly + (GameConfigMenu_SliderHeight -
                                                                                   slit->height) / 2),
                                      true, window);

        const int32_t knob_ulx = slit_ulx + (percent * slit->width) / GameConfigMenu_DistantOpponentsMax -
                                 knob->width / 2;

        WindowManager_LoadSimpleImage(PRFSLIDE, WindowManager_ScaleUlx(window, knob_ulx),
                                      WindowManager_ScaleUly(window, bounds.uly + (GameConfigMenu_SliderHeight -
                                                                                   knob->height) / 2),
                                      true, window);
    }

    if (distant_opponents_edit) {
        DrawDistantOpponentsField(false);
        distant_opponents_edit->DrawFullText(false);

    } else {
        DrawDistantOpponentsField(true);
    }

    const char* label;

    if (percent == 0) {
        label = _(c0ad);

    } else if (percent >= GameConfigMenu_DistantOpponentsMax) {
        label = _(c0af);

    } else {
        label = _(c0ae);
    }

    MenuTitleItem value{GameConfigMenu_DistantOpponentsValueText, label};

    DrawCaption(window, &value, Fonts_BrightBrownColor, false);

    if (distant_opponents_ai_button) {
        const bool checked = ResourceManager_GetSettings()->GetNumericValue("distant_opponents_ai") != 0;

        WindowManager_LoadSimpleImage(checked ? CHECKED : UNCHKED,
                                      WindowManager_ScaleUlx(window, GameConfigMenu_DistantOpponentsAiBox.x),
                                      WindowManager_ScaleUly(window, GameConfigMenu_DistantOpponentsAiBox.y), true,
                                      window);

        MenuTitleItem ai_label{GameConfigMenu_DistantOpponentsAiLabel, _(d7f0)};

        DrawCaption(window, &ai_label, Fonts_BrightBrownColor, false);
    }

    if (choose_computer_sites_button) {
        const bool checked = ResourceManager_GetSettings()->GetNumericValue("choose_computer_sites") != 0;

        WindowManager_LoadSimpleImage(checked ? CHECKED : UNCHKED,
                                      WindowManager_ScaleUlx(window, GameConfigMenu_ChooseComputerSitesBox.x),
                                      WindowManager_ScaleUly(window, GameConfigMenu_ChooseComputerSitesBox.y), true,
                                      window);

        MenuTitleItem sites_label{GameConfigMenu_ChooseComputerSitesLabel, _(d7f1)};

        DrawCaption(window, &sites_label, Fonts_BrightBrownColor, false);
    }
}

void GameConfigMenu::DrawDistantOpponentsField(bool draw_number) {
    const Rect& field = GameConfigMenu_DistantOpponentsField;
    const int32_t ulx = WindowManager_ScaleUlx(window, field.ulx);
    const int32_t uly = WindowManager_ScaleUly(window, field.uly);
    const int32_t width = field.lrx - field.ulx + 1;
    const int32_t height = field.lry - field.uly + 1;

    buf_fill(&window->buffer[uly * window->width + ulx], width, height, window->width, COLOR_BLACK);
    draw_box(window->buffer, window->width, ulx, uly, ulx + width - 1, uly + height - 1,
             GameConfigMenu_DistantOpponentsFieldColor);

    if (draw_number) {
        char number[8];

        snprintf(number, sizeof(number), "%i",
                 std::clamp(ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent"), 0,
                            GameConfigMenu_DistantOpponentsMax));

        Text_SetFont(GNW_TEXT_FONT_5);
        Text_TextBox(window->buffer, window->width, number, ulx, uly + 1, width, height - 1, 0xA2, true);
    }
}

void GameConfigMenu::SetDistantOpponentsPercent(int32_t percent) {
    percent = std::clamp(percent, 0, GameConfigMenu_DistantOpponentsMax);

    if (percent != ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent")) {
        ResourceManager_GetSettings()->SetNumericValue("distant_opponents_percent", percent);

        DrawPanelPlayMode();
        win_draw(window->id);
    }
}

void GameConfigMenu::StartDistantOpponentsEdit() {
    const Rect& field = GameConfigMenu_DistantOpponentsField;

    distant_opponents_edit_initial = std::clamp(
        ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent"), 0, GameConfigMenu_DistantOpponentsMax);

    snprintf(distant_opponents_edit_text, sizeof(distant_opponents_edit_text), "%i", distant_opponents_edit_initial);

    /* an empty field is what the text edit keeps as its background */
    DrawDistantOpponentsField(false);

    distant_opponents_edit = new (std::nothrow) TextEdit(
        window, distant_opponents_edit_text, 4, WindowManager_ScaleUlx(window, field.ulx + 3),
        WindowManager_ScaleUly(window, field.uly + 2), field.lrx - field.ulx - 5, field.lry - field.uly - 2, 0xA2,
        GNW_TEXT_FONT_5);

    distant_opponents_edit->SetMode(TEXTEDIT_MODE_INT);
    distant_opponents_edit->LoadBgImage();
    distant_opponents_edit->SetEditedText(distant_opponents_edit_text);
    distant_opponents_edit->DrawFullText();
    distant_opponents_edit->EnterTextEditField();
}

void GameConfigMenu::UpdateDistantOpponentsFromEdit() {
    if (distant_opponents_edit) {
        /* the slider follows the digits as they are typed, an empty field counts as 0 */
        SetDistantOpponentsPercent(strtol(distant_opponents_edit->GetEditedText(), nullptr, 10));
    }
}

void GameConfigMenu::FinishDistantOpponentsEdit(bool accept) {
    if (!distant_opponents_edit) {
        return;
    }

    if (accept) {
        UpdateDistantOpponentsFromEdit();

    } else {
        SetDistantOpponentsPercent(distant_opponents_edit_initial);
    }

    distant_opponents_edit->LeaveTextEditField();

    delete distant_opponents_edit;
    distant_opponents_edit = nullptr;

    DrawPanelPlayMode();
    win_draw(window->id);
}

bool GameConfigMenu::ProcessDistantOpponentsEdit(int32_t input) {
    if (!distant_opponents_edit) {
        return false;
    }

    if (input == GNW_KB_KEY_RETURN) {
        FinishDistantOpponentsEdit(true);

        return true;
    }

    if (input == GNW_KB_KEY_ESCAPE) {
        FinishDistantOpponentsEdit(false);

        return true;
    }

    /* also keeps the cursor blinking */
    const bool consumed = distant_opponents_edit->ProcessKeyPress(input);

    UpdateDistantOpponentsFromEdit();

    if (consumed) {
        return true;
    }

    /* a click anywhere else takes the typed value and goes on to whatever was clicked */
    if (input > 0) {
        FinishDistantOpponentsEdit(true);
    }

    return false;
}

void GameConfigMenu::UpdateDistantOpponentsSlider() {
    const Rect bounds = GetDistantOpponentsSliderBounds();
    const int32_t slit_ulx = WindowManager_ScaleUlx(window, bounds.ulx + GameConfigMenu_SliderMargin);
    const int32_t slit_width = bounds.lrx - bounds.ulx - 2 * GameConfigMenu_SliderMargin;
    int32_t mouse_x;
    int32_t mouse_y;

    mouse_get_position(&mouse_x, &mouse_y);

    mouse_x -= window->window.ulx;

    const int32_t percent = std::clamp(
        ((mouse_x - slit_ulx) * GameConfigMenu_DistantOpponentsMax + slit_width / 2) / slit_width, 0,
        GameConfigMenu_DistantOpponentsMax);

    if (percent != ResourceManager_GetSettings()->GetNumericValue("distant_opponents_percent")) {
        ResourceManager_GetSettings()->SetNumericValue("distant_opponents_percent", percent);

        DrawPanelPlayMode();
        win_draw(window->id);
    }
}

bool GameConfigMenu::ProcessDistantOpponentsSlider(int32_t input) {
    if (!distant_opponents_button) {
        return false;
    }

    if (distant_opponents_slider_active) {
        const uint32_t mouse_buttons = mouse_get_buttons();

        if ((mouse_buttons & MOUSE_RELEASE_LEFT) == 0 && mouse_buttons) {
            UpdateDistantOpponentsSlider();

        } else {
            distant_opponents_slider_active = false;
        }
    }

    if (input == GameConfigMenu_DistantOpponentsValue) {
        distant_opponents_button->PlaySound();
        distant_opponents_slider_active = true;
        UpdateDistantOpponentsSlider();

        return true;
    }

    if (input == GameConfigMenu_DistantOpponentsValue + 1) {
        UpdateDistantOpponentsSlider();
        distant_opponents_slider_active = false;

        return true;
    }

    if (input == GameConfigMenu_DistantOpponentsValue + 2) {
        distant_opponents_field_button->PlaySound();
        StartDistantOpponentsEdit();

        return true;
    }

    if (input == GNW_INPUT_PRESS + GameConfigMenu_DistantOpponentsValue + 2) {
        return true;
    }

    if (input == GameConfigMenu_DistantOpponentsValue + 4) {
        choose_computer_sites_button->PlaySound();

        ResourceManager_GetSettings()->SetNumericValue("choose_computer_sites",
                                                       win_button_down(choose_computer_sites_button->GetId()) ? 1 : 0);

        DrawPanelPlayMode();
        win_draw(window->id);

        return true;
    }

    if (input == GameConfigMenu_DistantOpponentsValue + 5) {
        const auto settings = ResourceManager_GetSettings();
        const int32_t victory_type = settings->GetNumericValue("victory_type");

        elimination_button->PlaySound();

        if (win_button_down(elimination_button->GetId())) {
            if (victory_type != VICTORY_TYPE_ELIMINATION) {
                elimination_previous_type = victory_type;
            }

            settings->SetNumericValue("victory_type", VICTORY_TYPE_ELIMINATION);

        } else {
            /* back to the turn or score limit used before */
            settings->SetNumericValue("victory_type", elimination_previous_type);
        }

        DrawPanelVictoryCondition();
        win_draw(window->id);

        return true;
    }

    if (input == GameConfigMenu_DistantOpponentsValue + 3) {
        distant_opponents_ai_button->PlaySound();

        ResourceManager_GetSettings()->SetNumericValue("distant_opponents_ai",
                                                       win_button_down(distant_opponents_ai_button->GetId()) ? 1 : 0);

        DrawPanelPlayMode();
        win_draw(window->id);

        return true;
    }

    return false;
}

void GameConfigMenu::InitAiTargetingControl() {
    /* a network game that is loaded has the rules of its save, there are no computer players in a network game */
    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_1 && game_mode != GAME_CONFIG_MENU_GAME_MODE_3) {
        return;
    }

    Text_SetFont(GNW_TEXT_FONT_1);

    rules_button =
        new (std::nothrow) Button(MNUBTN2U, MNUBTN2D, WindowManager_ScaleUlx(window, GameConfigMenu_RulesButton.x),
                                  WindowManager_ScaleUly(window, GameConfigMenu_RulesButton.y));
    rules_button->SetCaption(_(d854));

    if (game_mode == GAME_CONFIG_MENU_GAME_MODE_1) {
        ai_button =
            new (std::nothrow) Button(MNUBTN2U, MNUBTN2D, WindowManager_ScaleUlx(window, GameConfigMenu_AiButton.x),
                                      WindowManager_ScaleUly(window, GameConfigMenu_AiButton.y));
        ai_button->SetCaption(_(d855));
    }

    Button* const controls[] = {rules_button, ai_button};

    for (int32_t i = 0; i < GameConfigMenu_AiTargetingControls; ++i) {
        if (!controls[i]) {
            continue;
        }

        controls[i]->SetFlags(0);
        controls[i]->SetRValue(GameConfigMenu_AiTargetingValue + i);
        controls[i]->SetPValue(GNW_INPUT_PRESS + GameConfigMenu_AiTargetingValue + i);
        controls[i]->SetSfx(KCARG0);
        controls[i]->RegisterButton(window->id);
        controls[i]->Enable();
    }
}

bool GameConfigMenu::ProcessAiTargeting(int32_t input) {
    if (!rules_button) {
        return false;
    }

    if (input >= GNW_INPUT_PRESS + GameConfigMenu_AiTargetingValue &&
        input < GNW_INPUT_PRESS + GameConfigMenu_AiTargetingValue + GameConfigMenu_AiTargetingControls) {
        return true;
    }

    if (input < GameConfigMenu_AiTargetingValue ||
        input >= GameConfigMenu_AiTargetingValue + GameConfigMenu_AiTargetingControls) {
        return false;
    }

    if (input == GameConfigMenu_AiTargetingValue) {
        rules_button->PlaySound();

        /* the rules of the game, nearly dead teams are eliminated; the values go to the new game */
        EliminationMenu_Edit(false);

    } else {
        ai_button->PlaySound();

        /* economy, targeting, research and the level and cheating of all computer players of the new game, the
         * strategies are those of a game being played
         */
        AiPreferencesMenu_Menu(false);

        /* the level and the cheating may have changed */
        Text_SetFont(GNW_TEXT_FONT_5);
        DrawPanels();
    }

    return true;
}

void GameConfigMenu::InitCheatingControl() {
    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_1 && game_mode != GAME_CONFIG_MENU_GAME_MODE_2) {
        return;
    }

    const Rect& area = GameConfigMenu_CheatingArea;

    /* the free wall under the control, kept to draw the changing text on */
    bg_cheating =
        new (std::nothrow) Image(WindowManager_ScaleUlx(window, area.ulx), WindowManager_ScaleUly(window, area.uly),
                                 area.lrx - area.ulx, area.lry - area.uly);
    bg_cheating->Copy(window);

    cheating_button =
        new (std::nothrow) Button(WindowManager_ScaleUlx(window, area.ulx), WindowManager_ScaleUly(window, area.uly),
                                  area.lrx - area.ulx, area.lry - area.uly);
    cheating_button->SetFlags(0);
    cheating_button->SetPValue(GNW_INPUT_PRESS + GameConfigMenu_CheatingValue);
    cheating_button->SetRValue(GameConfigMenu_CheatingValue);
    cheating_button->SetSfx(KCARG0);
    cheating_button->RegisterButton(window->id);
}

void GameConfigMenu::DrawCheatingControl() {
    if (!bg_cheating) {
        return;
    }

    bg_cheating->Write(window);

    MenuTitleItem caption{GameConfigMenu_CheatingCaption, _(deee)};
    MenuTitleItem value{GameConfigMenu_CheatingText,
                        AiDifficulty_GetCheatingName(AiDifficulty_GetSettingsGameCheating())};

    DrawCaption(window, &caption, Fonts_BrightYellowColor, true);
    DrawCaption(window, &value, Fonts_BrightBrownColor, true);
    DrawSelector(window, &value, 0xFF);
}

bool GameConfigMenu::ProcessCheating(int32_t input) {
    if (!cheating_button) {
        return false;
    }

    if (input == GNW_INPUT_PRESS + GameConfigMenu_CheatingValue) {
        return true;
    }

    if (input != GameConfigMenu_CheatingValue) {
        return false;
    }

    cheating_button->PlaySound();

    AiDifficulty_SetSettingsGameCheating(AiDifficulty_StepCheating(AiDifficulty_GetSettingsGameCheating(), 1, false));

    DrawCheatingControl();
    win_draw(window->id);

    return true;
}

void GameConfigMenu::EventComputerOpponent() {
    ResourceManager_GetSettings()->SetNumericValue("opponent", key);
    DrawPanelComputerOpponent();
    win_draw(window->id);
}

void GameConfigMenu::EventTurnTimer() {
    ResourceManager_GetSettings()->SetNumericValue("timer",
                                                   strtol(game_config_menu_items[key + 9].title.c_str(), nullptr, 10));
    DrawPanelTurnTimers();
    win_draw(window->id);
}

void GameConfigMenu::EventEndturn() {
    ResourceManager_GetSettings()->SetNumericValue("endturn",
                                                   strtol(game_config_menu_items[key + 9].title.c_str(), nullptr, 10));
    DrawPanelTurnTimers();
    win_draw(window->id);
}

void GameConfigMenu::EventPlayMode() {
    ResourceManager_GetSettings()->SetNumericValue("play_mode", key - 20);
    DrawPanelPlayMode();
    win_draw(window->id);
}

void GameConfigMenu::EventStartingCredit() {
    ResourceManager_GetSettings()->SetNumericValue("start_gold",
                                                   strtol(game_config_menu_items[key + 15].title.c_str(), nullptr, 10));
    DrawPanelStartingCredit();
    win_draw(window->id);
}

void GameConfigMenu::EventResourceLevelsRaw() {
    ResourceManager_GetSettings()->SetNumericValue("raw_resource", key - 28);
    DrawPanelResourceLevels();
    win_draw(window->id);
}

void GameConfigMenu::EventResourceLevelsFuel() {
    ResourceManager_GetSettings()->SetNumericValue("fuel_resource", key - 31);
    DrawPanelResourceLevels();
    win_draw(window->id);
}

void GameConfigMenu::EventResourceLevelsGold() {
    ResourceManager_GetSettings()->SetNumericValue("gold_resource", key - 34);
    DrawPanelResourceLevels();
    win_draw(window->id);
}

void GameConfigMenu::EventResourceLevelsAlien() {
    ResourceManager_GetSettings()->SetNumericValue("alien_derelicts", key - 37);
    DrawPanelResourceLevels();
    win_draw(window->id);
}

void GameConfigMenu::EventVictoryCondition() {
    int32_t victory_type{0};
    int32_t victory_limit{0};
    int32_t index;

    index = key - 40;

    switch (index) {
        case 0: {
            victory_type = 0;
            victory_limit = 100;
        } break;

        case 1: {
            victory_type = 0;
            victory_limit = 200;
        } break;

        case 2: {
            victory_type = 0;
            victory_limit = 400;
        } break;

        case 3: {
            victory_type = 1;
            victory_limit = 200;
        } break;

        case 4: {
            victory_type = 1;
            victory_limit = 400;
        } break;

        case 5: {
            victory_type = 1;
            victory_limit = 800;
        } break;

        default: {
            SDL_assert(0);
        } break;
    }

    ResourceManager_GetSettings()->SetNumericValue("victory_type", victory_type);
    ResourceManager_GetSettings()->SetNumericValue("victory_limit", victory_limit);

    DrawPanelVictoryCondition();
    win_draw(window->id);
}

void GameConfigMenu::EventVictoryConditionPrefs() {
    GameConfigMenuControlItem* control;
    int32_t victory_type;
    int32_t victory_limit;

    active_text_edit_index = key;

    DrawPanelVictoryCondition();
    win_draw(window->id);

    victory_type = ResourceManager_GetSettings()->GetNumericValue("victory_type");
    victory_limit = ResourceManager_GetSettings()->GetNumericValue("victory_limit");

    if (active_text_edit_index == 46 && victory_type) {
        victory_limit = 0;
    } else if (active_text_edit_index == 47 && victory_type != 1) {
        victory_limit = 0;
    }

    snprintf(victory_limit_text, 30, "%d", victory_limit);

    control = &game_config_menu_controls[active_text_edit_index];

    text_edit = new (std::nothrow)
        TextEdit(window, victory_limit_text, 5, WindowManager_ScaleUlx(window, control->bounds.ulx + 10),
                 WindowManager_ScaleUly(window, control->bounds.uly), control->bounds.lrx - control->bounds.ulx - 20,
                 control->bounds.lry - control->bounds.uly, 0xA2, GNW_TEXT_FONT_5);

    text_edit->SetMode(1);
    text_edit->LoadBgImage();
    text_edit->SetEditedText(victory_limit_text);
    text_edit->DrawFullText();
    text_edit->EnterTextEditField();
}

void GameConfigMenu::EventCancel() {
    const auto settings = ResourceManager_GetSettings();

    settings->SetNumericValue("play_mode", ini_play_mode);
    settings->SetNumericValue("timer", ini_timer);
    settings->SetNumericValue("endturn", ini_endturn);
    settings->SetNumericValue("start_gold", ini_start_gold);
    settings->SetNumericValue("opponent", ini_opponent);
    AiDifficulty_SetSettingsGameCheating(ini_cheating_computer);

    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_3 && game_mode != GAME_CONFIG_MENU_GAME_MODE_4) {
        settings->SetNumericValue("victory_type", ini_victory_type);
        settings->SetNumericValue("victory_limit", ini_victory_limit);
    }

    settings->SetNumericValue("raw_resource", ini_raw_resource);
    settings->SetNumericValue("fuel_resource", ini_fuel_resource);
    settings->SetNumericValue("gold_resource", ini_gold_resource);
    settings->SetNumericValue("alien_derelicts", ini_alien_derelicts);
    settings->SetNumericValue("distant_opponents_percent", ini_distant_opponents);
    settings->SetNumericValue("distant_opponents_ai", ini_distant_opponents_ai);
    settings->SetNumericValue("choose_computer_sites", ini_choose_computer_sites);
    settings->SetNumericValue("eliminate_units", ini_eliminate_units);
    settings->SetNumericValue("eliminate_turns", ini_eliminate_turns);
    settings->SetNumericValue("eliminate_humans", ini_eliminate_humans);
    settings->SetNumericValue("repair_upgrades", ini_repair_upgrades);
    settings->SetNumericValue("supply_busy_builders", ini_supply_busy_builders);
    settings->SetNumericValue("bulldozer_pile_fix", ini_bulldozer_pile_fix);
    settings->SetNumericValue("target_clearing_bulldozers", ini_target_clearing_bulldozers);
    settings->SetNumericValue("line_builders_wait", ini_line_builders_wait);
    settings->SetNumericValue("transport_builders", ini_transport_builders);
    settings->SetNumericValue("factory_keeps_progress", ini_factory_keeps_progress);
    settings->SetNumericValue("mining_spare_capacity", ini_mining_spare_capacity);
    settings->SetNumericValue("turrets_abort_attack", ini_turrets_abort_attack);
    settings->SetNumericValue("turrets_target_buildings", ini_turrets_target_buildings);
    settings->SetNumericValue("units_target_buildings", ini_units_target_buildings);
    settings->SetNumericValue("building_attack_button", ini_building_attack_button);
    settings->SetNumericValue("auto_transfer", ini_auto_transfer);
    settings->SetNumericValue("auto_transfer_button", ini_auto_transfer_button);
    settings->SetNumericValue("constructor_roads", ini_constructor_roads);
    settings->SetNumericValue("constructor_platforms", ini_constructor_platforms);
    settings->SetNumericValue("constructor_bridges", ini_constructor_bridges);
    settings->SetNumericValue("small_mining_station", ini_small_mining_station);
    settings->SetNumericValue("auto_bulldozers", ini_auto_bulldozers);
    settings->SetNumericValue("auto_repair", ini_auto_repair);
    settings->SetNumericValue("auto_supply", ini_auto_supply);
    settings->SetNumericValue("auto_scouting", ini_auto_scouting);
    settings->SetNumericValue("surveyor_coverage", ini_surveyor_coverage);
    settings->SetNumericValue("original_game", ini_original_game);
    settings->SetNumericValue("repair_lost_units", ini_repair_lost_units);
    settings->SetNumericValue("safe_save", ini_safe_save);
    AiTargeting_SetSettingsTeamConfigs(ini_ai_targeting);
    AiEconomy_SetSettingsTeamConfigs(ini_ai_economy);
    AiResearch_SetSettingsTeamConfigs(ini_ai_research);

    event_click_cancel = true;
}

void GameConfigMenu::EventHelp() { HelpMenu_Menu("OPTIONS_SETUP", WINDOW_MAIN_WINDOW); }

void GameConfigMenu::ButtonInit(int32_t index) {
    GameConfigMenuControlItem* control;

    control = &game_config_menu_controls[index];

    Text_SetFont((index < 48) ? GNW_TEXT_FONT_5 : GNW_TEXT_FONT_1);

    if (control->image_id != INVALID_ID && control->label) {
        buttons[index] = new (std::nothrow) Button(control->image_id, static_cast<ResourceID>(control->image_id + 1),
                                                   WindowManager_ScaleUlx(window, control->bounds.ulx),
                                                   WindowManager_ScaleUly(window, control->bounds.uly));
        buttons[index]->SetCaption(control->label);
    } else {
        buttons[index] = new (std::nothrow) Button(
            WindowManager_ScaleUlx(window, control->bounds.ulx), WindowManager_ScaleUly(window, control->bounds.uly),
            control->bounds.lrx - control->bounds.ulx, control->bounds.lry - control->bounds.uly);

        if (control->image_id != INVALID_ID) {
            WindowManager_LoadSimpleImage(control->image_id, WindowManager_ScaleUlx(window, control->bounds.ulx),
                                          WindowManager_ScaleUly(window, control->bounds.uly), true, window);
        }
    }

    buttons[index]->SetFlags(0);
    buttons[index]->SetRValue(1000 + index);
    buttons[index]->SetPValue(GNW_INPUT_PRESS + index);
    buttons[index]->SetSfx(control->sfx);
    buttons[index]->RegisterButton(window->id);
    buttons[index]->Enable();

    menu_item[index].r_value = 1000 + index;
    menu_item[index].event_code = control->event_code;
    menu_item[index].event_handler = control->event_handler;
}

void GameConfigMenu::DrawPanels() {
    if (game_mode == GAME_CONFIG_MENU_GAME_MODE_1 || game_mode == GAME_CONFIG_MENU_GAME_MODE_2) {
        DrawPanelComputerOpponent();
    }

    DrawCheatingControl();
    DrawPanelTurnTimers();
    DrawPanelPlayMode();

    if (game_mode == GAME_CONFIG_MENU_GAME_MODE_1 || game_mode == GAME_CONFIG_MENU_GAME_MODE_3) {
        DrawPanelStartingCredit();
        DrawPanelResourceLevels();
        DrawPanelVictoryCondition();
    }

    win_draw(window->id);
}

void GameConfigMenu::DrawPanelComputerOpponent() {
    const char* text;
    int32_t opponent;

    DrawBgPanel(1);
    opponent = ResourceManager_GetSettings()->GetNumericValue("opponent");
    DrawRadioButtons(6, 7, opponent);
    text = game_config_menu_difficulty_descriptions[opponent];
    Text_TextBox(window->buffer, window->width, text, WindowManager_ScaleUlx(window, 19),
                 WindowManager_ScaleUly(window, 170), 180, 60, GNW_TEXT_OUTLINE | COLOR_YELLOW, false);
}

void GameConfigMenu::DrawPanelTurnTimers() {
    int32_t timer_setting;
    int32_t timer_value;
    int32_t timer_index;
    int32_t endturn_setting;
    int32_t endturn_value;
    int32_t endturn_index;

    DrawBgPanel(2);
    DrawCaption(window, &game_config_menu_items[13], Fonts_BrightYellowColor, true);
    DrawCaption(window, &game_config_menu_items[14], Fonts_BrightYellowColor, true);

    timer_setting = ResourceManager_GetSettings()->GetNumericValue("timer");

    for (timer_index = 6; timer_index > 0; --timer_index) {
        timer_value = strtol(game_config_menu_items[timer_index + 15].title.c_str(), nullptr, 10);

        if (timer_setting >= timer_value) {
            break;
        }
    }

    endturn_setting = ResourceManager_GetSettings()->GetNumericValue("endturn");

    for (endturn_index = 6; endturn_index > 0; --endturn_index) {
        endturn_value = strtol(game_config_menu_items[endturn_index + 22].title.c_str(), nullptr, 10);

        if (endturn_setting >= endturn_value) {
            break;
        }
    }

    DrawRadioButtons(7, 15, timer_index);
    DrawRadioButtons(7, 22, endturn_index);
}

void GameConfigMenu::DrawPanelPlayMode() {
    DrawBgPanel(3);
    DrawRadioButtons(2, 29, ResourceManager_GetSettings()->GetNumericValue("play_mode"));
    DrawDistantOpponentsControl();
}

void GameConfigMenu::DrawPanelStartingCredit() {
    int32_t starting_credits;
    int32_t credits;
    int32_t index;

    DrawBgPanel(4);

    for (int32_t i = 0; i < 6; ++i) {
        DrawCaption(window, &game_config_menu_items[i + 31]);
    }

    starting_credits = ResourceManager_GetSettings()->GetNumericValue("start_gold");

    for (index = 5; index > 0; --index) {
        credits = strtol(game_config_menu_items[index + 37].title.c_str(), nullptr, 10);

        if (starting_credits >= credits) {
            break;
        }
    }

    DrawRadioButtons(6, 37, index);
}

void GameConfigMenu::DrawPanelResourceLevels() {
    DrawBgPanel(5);

    DrawCaption(window, &game_config_menu_items[43]);
    DrawCaption(window, &game_config_menu_items[44]);
    DrawCaption(window, &game_config_menu_items[45]);
    DrawCaption(window, &game_config_menu_items[46]);

    DrawRadioButtons(3, 47, ResourceManager_GetSettings()->GetNumericValue("raw_resource"));
    DrawRadioButtons(3, 50, ResourceManager_GetSettings()->GetNumericValue("fuel_resource"));
    DrawRadioButtons(3, 53, ResourceManager_GetSettings()->GetNumericValue("gold_resource"));
    DrawRadioButtons(3, 56, ResourceManager_GetSettings()->GetNumericValue("alien_derelicts"));
}

void GameConfigMenu::DrawPanelVictoryCondition() {
    int32_t menu_index;
    int32_t victory_limit;

    DrawBgPanel(6);

    DrawCaption(window, &game_config_menu_items[59], Fonts_BrightYellowColor, true);
    DrawCaption(window, &game_config_menu_items[60], Fonts_BrightYellowColor, true);

    victory_limit = ResourceManager_GetSettings()->GetNumericValue("victory_limit");

    const auto text = std::format("{}", victory_limit);
    const int32_t victory_type = ResourceManager_GetSettings()->GetNumericValue("victory_type");

    if (victory_type == VICTORY_TYPE_ELIMINATION) {
        /* no limit: neither column is selected and both fields are empty */
        game_config_menu_items[67].title.clear();
        game_config_menu_items[68].title.clear();

        menu_index = 39;

    } else if (victory_type) {
        game_config_menu_items[67].title.clear();

        if (active_text_edit_index) {
            game_config_menu_items[68].title.clear();
        } else {
            game_config_menu_items[68].title = text;
        }

        if (victory_limit > 200) {
            if (victory_limit > 400) {
                menu_index = 45;
            } else {
                menu_index = 44;
            }
        } else {
            menu_index = 43;
        }

    } else {
        game_config_menu_items[68].title.clear();

        if (active_text_edit_index) {
            game_config_menu_items[67].title.clear();
        } else {
            game_config_menu_items[67].title = text;
        }

        if (victory_limit > 100) {
            if (victory_limit > 200) {
                menu_index = 42;
            } else {
                menu_index = 41;
            }
        } else {
            menu_index = 40;
        }
    }

    menu_index -= 40;

    DrawRadioButtons(8, 61, menu_index);
    menu_draw_menu_title(window, &game_config_menu_items[67], GNW_TEXT_OUTLINE | 0xFF, true);
    menu_draw_menu_title(window, &game_config_menu_items[68], GNW_TEXT_OUTLINE | 0xFF, true);

    DrawCaption(window, &game_config_menu_items[69], Fonts_BrightYellowColor, true);
    DrawCaption(window, &game_config_menu_items[70], Fonts_BrightYellowColor, true);

    if (elimination_button) {
        const bool checked = victory_type == VICTORY_TYPE_ELIMINATION;

        elimination_button->SetRestState(checked);

        WindowManager_LoadSimpleImage(checked ? CHECKED : UNCHKED,
                                      WindowManager_ScaleUlx(window, GameConfigMenu_EliminationBox.x),
                                      WindowManager_ScaleUly(window, GameConfigMenu_EliminationBox.y), true, window);

        MenuTitleItem label{GameConfigMenu_EliminationLabel, _(dd68)};

        DrawCaption(window, &label, Fonts_BrightBrownColor, false);
    }
}

void GameConfigMenu::DrawBgPanel(int32_t group_index) {
    bg_panels[group_index - 1]->Write(window);
    menu_draw_menu_title(window, &game_config_menu_items[group_index], GNW_TEXT_OUTLINE | COLOR_GREEN, true);
}

void GameConfigMenu::DrawRadioButtons(int32_t element_count, int32_t start_index, int32_t selection_index) {
    for (int32_t i = 0; i < element_count; ++i) {
        DrawCaption(window, &game_config_menu_items[start_index + i], Fonts_BrightBrownColor, true);

        if (selection_index == i) {
            DrawSelector(window, &game_config_menu_items[start_index + i], 0xFF);
        }
    }
}

void GameConfigMenu::UpdateTextEdit(int32_t mode) {
    if (text_edit) {
        if (mode) {
            ResourceManager_GetSettings()->SetNumericValue("victory_type", active_text_edit_index - 46);
            ResourceManager_GetSettings()->SetNumericValue("victory_limit", strtol(victory_limit_text, nullptr, 10));
        }

        text_edit->LeaveTextEditField();
        delete text_edit;
        text_edit = nullptr;

        active_text_edit_index = 0;
        DrawPanelVictoryCondition();

        win_draw(window->id);
    }
}

void GameConfigMenu::EventDone() {
    menu_update_resource_levels();

    if (game_mode != GAME_CONFIG_MENU_GAME_MODE_4) {
        ini_setting_victory_type = ResourceManager_GetSettings()->GetNumericValue("victory_type");
        ini_setting_victory_limit = ResourceManager_GetSettings()->GetNumericValue("victory_limit");
    }

    event_click_done = true;
}
