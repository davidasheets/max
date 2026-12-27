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

#include "replaymenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <format>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "atomicfile.hpp"
#include "button.hpp"
#include "chooseplayermenu.hpp"
#include "color.h"
#include "cursor.hpp"
#include "custommapmenu.hpp"
#include "custommaps.hpp"
#include "dialogmenu.hpp"
#include "gamerecord.hpp"
#include "gamerecordmenu.hpp"
#include "gamereplay.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "mousewheel.hpp"
#include "resource_manager.hpp"
#include "text.h"
#include "text.hpp"
#include "unit.hpp"
#include "window.hpp"
#include "window_manager.hpp"

static constexpr int32_t ReplayMenu_Margin{14};
static constexpr int32_t ReplayMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t ReplayMenu_FrameColor{0x5E};
/* what the diary tells of later turns */
static constexpr int32_t ReplayMenu_LaterColor{0x5E};
static constexpr int32_t ReplayMenu_RowHeight{12};
/* the width of the teams and the diary: at least, and at most in a wide window */
static constexpr int32_t ReplayMenu_SideWidth{232};
static constexpr int32_t ReplayMenu_SideWidthLimit{420};
/* at least this for the names of the players */
static constexpr int32_t ReplayMenu_NameWidth{100};
/* the buttons that the screen draws itself */
static constexpr int32_t ReplayMenu_KeyWidth{26};
static constexpr int32_t ReplayMenu_KeyHeight{22};
/* the button in the line of the title */
static constexpr int32_t ReplayMenu_RestartUly{3};
/* turns per second */
static constexpr int32_t ReplayMenu_Speeds[]{1, 2, 4, 8, 16};
/* the patch of stone in PLANETSE (gamerecordmenu.cpp), in the 640 x 480 menu space */
static constexpr Rect ReplayMenu_StonePatch{4, 420, 124, 476};

/* as on the Reports screen */
static constexpr ColorIndex ReplayMenu_TeamColors[PLAYER_TEAM_MAX] = {
    COLOR_RED, COLOR_GREEN, COLOR_BLUE, 0xA9, COLOR_YELLOW, COLOR_CHROME_YELLOW, 45, 241, 0xFF};
/* the same for the file of the diary */
static constexpr const char* ReplayMenu_HtmlColors[PLAYER_TEAM_MAX] = {
    "#e02020", "#20b020", "#4060f0", "#909090", "#e0d020", "#e08020", "#a040c0", "#4b3fa0", "#c0c0c0"};

enum : int32_t {
    REPLAY_MENU_BUTTON_EXPORT,
    REPLAY_MENU_BUTTON_HELP,
    REPLAY_MENU_BUTTON_CLOSE,
    /* only where a game can be loaded */
    REPLAY_MENU_BUTTON_RESTART,
    REPLAY_MENU_BUTTON_COUNT
};

/* the keys below the map, from left to right */
enum ReplayMenuKey : int32_t {
    REPLAY_MENU_KEY_FIRST,
    REPLAY_MENU_KEY_REVERSE,
    REPLAY_MENU_KEY_BACK,
    REPLAY_MENU_KEY_PLAY,
    REPLAY_MENU_KEY_NEXT,
    REPLAY_MENU_KEY_LAST,
    REPLAY_MENU_KEY_SLOWER,
    REPLAY_MENU_KEY_FASTER,
    REPLAY_MENU_KEY_COUNT
};

class ReplayMenu {
    Window m_window_frame;
    WindowInfo m_window{};
    std::unique_ptr<Button> m_buttons[REPLAY_MENU_BUTTON_COUNT];
    std::vector<uint8_t> m_stone;
    GameReplay m_replay;
    /* the team that the record is limited to, or GAMEREPLAY_ALL */
    int32_t m_limit;
    int32_t m_viewer;
    int32_t m_index{0};
    /* 1 plays, -1 plays backwards */
    int32_t m_direction{0};
    int32_t m_speed{1};
    uint64_t m_next_step{0};
    bool m_is_sliding{false};

    Rect m_title{};
    Rect m_map{};
    Rect m_teams{};
    Rect m_diary{};
    Rect m_slider{};
    Rect m_keys[REPLAY_MENU_KEY_COUNT]{};
    Rect m_speed_text{};

    /* the map without units, in the colors of the screen, and what each color becomes in the fog */
    std::vector<uint8_t> m_map_image;
    bool m_has_map_image{false};
    uint8_t m_fog_colors[PALETTE_SIZE]{};

    std::vector<WarDiaryEvent> m_events;

    /* an entry of the diary takes one line or more */
    struct DiaryLine {
        int32_t event;
        bool is_first;
        std::string text;
    };

    std::vector<DiaryLine> m_lines;
    int32_t m_first_line{0};

    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const { return &m_window.buffer[y * m_window.width + x]; }
    [[nodiscard]] const GameReplayTurn& GetTurn() const { return m_replay.turns[m_index]; }
    [[nodiscard]] int32_t GetCount() const { return static_cast<int32_t>(m_replay.turns.size()); }
    [[nodiscard]] int32_t GetDiaryRows() const {
        return (m_diary.lry - m_diary.uly - ReplayMenu_RowHeight - 8) / ReplayMenu_RowHeight;
    }
    [[nodiscard]] bool IsShown(int32_t team) const { return m_limit == GAMEREPLAY_ALL || team == m_limit; }

    void SetLayout();
    int32_t CreateButton(int32_t index, ResourceID image, int32_t right, int32_t uly, const char* caption,
                         ResourceID sfx);
    void DrawBackground();
    void CreateMapImage();
    void FillPanel(const Rect& bounds);
    void DrawText(const std::string& text, int32_t ulx, int32_t uly, int32_t width, int32_t color, bool right = false);
    void DrawTriangle(int32_t x, int32_t y, int32_t size, bool to_left, int32_t color);
    void DrawKey(ReplayMenuKey key);
    void DrawMap();
    void DrawTeams();
    void DrawDiary();
    void DrawSlider();
    void Redraw();
    void RestoreScreen();
    void CreateDiary();
    void ShowDiaryOfTurn();
    void GoTo(int32_t index);
    void Play(int32_t direction);
    void SetSpeed(int32_t speed);
    void SetViewer(int32_t viewer);
    void Press(ReplayMenuKey key);
    void Slide(int32_t mouse_x);
    void Click(int32_t mouse_x, int32_t mouse_y);
    void Export();
    void UpdateRestartButton();
    bool Restart(SaveFileInfo& save_file_info);

public:
    ReplayMenu(GameReplay&& replay, int32_t limit, bool can_restart);

    bool Run(SaveFileInfo* restart);
};

static GameReplayType ReplayMenu_GetType(int32_t type) {
    GameReplayType result;

    result.kind = GameRecordMenu_GetUnitKind(type);
    result.is_mine = type == MININGST;

    switch (type) {
        case GUNTURRT:
        case ANTIAIR:
        case ARTYTRRT:
        case ANTIMSSL:
        case TANK:
        case ARTILLRY:
        case ROCKTLCH:
        case MISSLLCH:
        case SP_FLAK:
        case MINELAYR:
        case BOMBER:
        case FIGHTER:
        case FASTBOAT:
        case CORVETTE:
        case BATTLSHP:
        case SUBMARNE:
        case MSLCR8:
        case COMMANDO:
        case INFANTRY: {
            result.is_notable = true;
        } break;

        default:
            break;
    }

    return result;
}

/* by the color, as the map shows it */
static std::string ReplayMenu_GetTeamName(int32_t team) {
    const char* const names[] = {_(df6e), _(dd1b), _(df6f), _(df70), _(d724), _(d725), _(d726), _(d727)};

    return team >= 0 && team < static_cast<int32_t>(std::size(names)) ? names[team] : _(df5b);
}

static std::string ReplayMenu_GetTypeName(int32_t type) {
    return type >= 0 && type < UNIT_END
               ? std::string(ResourceManager_GetUnit(static_cast<ResourceID>(type)).GetSingularName())
               : std::string();
}

/* the sentence of the diary, without its turn */
static std::string ReplayMenu_GetText(const WarDiaryEvent& event) {
    const std::string team = ReplayMenu_GetTeamName(event.team);
    const std::string other_team = ReplayMenu_GetTeamName(event.other_team);
    const std::string type = ReplayMenu_GetTypeName(event.type);
    char text[300];

    text[0] = '\0';

    switch (event.kind) {
        case WAR_DIARY_FIRST_SHOTS: {
            snprintf(text, sizeof(text), _(df5c), team.c_str(), other_team.c_str());
        } break;

        case WAR_DIARY_FIRST_LOSS: {
            snprintf(text, sizeof(text), _(df5d), type.c_str(), team.c_str(), other_team.c_str());
        } break;

        case WAR_DIARY_FIRST_TYPE: {
            snprintf(text, sizeof(text), _(df5e), type.c_str(), team.c_str());
        } break;

        case WAR_DIARY_LOSSES: {
            snprintf(text, sizeof(text), _(df5f), team.c_str(), event.count, event.last_turn, other_team.c_str());
        } break;

        case WAR_DIARY_MINE_LOST: {
            snprintf(text, sizeof(text), _(df60), type.c_str(), team.c_str(), other_team.c_str());
        } break;

        case WAR_DIARY_CAPTURED: {
            snprintf(text, sizeof(text), _(df61), team.c_str(), type.c_str(), other_team.c_str());
        } break;

        case WAR_DIARY_LEAD: {
            snprintf(text, sizeof(text), _(df62), team.c_str(), event.count);
        } break;

        case WAR_DIARY_OUT: {
            snprintf(text, sizeof(text), _(df63), team.c_str());
        } break;

        case WAR_DIARY_OVER: {
            if (event.team >= 0) {
                snprintf(text, sizeof(text), _(df64), team.c_str());

            } else {
                snprintf(text, sizeof(text), "%s", _(df65));
            }
        } break;
    }

    return text;
}

static std::string ReplayMenu_GetTurnText(int32_t turn) {
    char text[60];

    snprintf(text, sizeof(text), _(d7c4), turn);

    return text;
}

static std::string ReplayMenu_GetHtml(const std::string& text) {
    std::string result;

    for (const char letter : text) {
        switch (letter) {
            case '&':
                result += "&amp;";
                break;
            case '<':
                result += "&lt;";
                break;
            case '>':
                result += "&gt;";
                break;
            case '"':
                result += "&quot;";
                break;
            default:
                result += letter;
                break;
        }
    }

    return result;
}

/* the name of the player, or the strategy of a computer player */
static std::string ReplayMenu_GetPlayerName(const GameRecordTeam& team) {
    if (!team.is_computer) {
        return team.name.empty() ? _(9ffa) : team.name;
    }

    return team.strategy > AI_STRATEGY_RANDOM && team.strategy < AI_STRATEGY_MAX
               ? ChoosePlayerMenu_GetStrategyName(team.strategy)
               : _(d74f);
}

static bool ReplayMenu_IsInside(const Rect& bounds, int32_t x, int32_t y) {
    return x >= bounds.ulx && x < bounds.lrx && y >= bounds.uly && y < bounds.lry;
}

ReplayMenu::ReplayMenu(GameReplay&& replay, int32_t limit, bool can_restart)
    : m_window_frame(0, 0, WindowManager_WindowWidth, WindowManager_WindowHeight),
      m_replay(std::move(replay)),
      m_limit(limit),
      m_viewer(limit) {
    m_window_frame.SetFlags(WINDOW_MODAL);
    m_window_frame.Add();
    m_window_frame.FillWindowInfo(&m_window);

    Cursor_SetCursor(CURSOR_HAND);

    SetLayout();
    DrawBackground();
    CreateMapImage();

    const int32_t uly = m_keys[0].uly - 1;
    int32_t right = m_diary.lrx;

    right = CreateButton(REPLAY_MENU_BUTTON_CLOSE, MNUBTN6U, right, uly, _(6b01), PDONE0) - 4;
    right = CreateButton(REPLAY_MENU_BUTTON_HELP, MNUBTN5U, right, uly, _(8a8d), PHELP0) - 4;
    CreateButton(REPLAY_MENU_BUTTON_EXPORT, MNUBTN4U, right, uly, _(df66), PSELW0);

    /* a small window has no room for it beside the others */
    if (can_restart) {
        CreateButton(REPLAY_MENU_BUTTON_RESTART, SBLNK_UP, m_diary.lrx, ReplayMenu_RestartUly, _(6b98), PSELW0);
    }

    CreateDiary();
    Redraw();
}

/* the map takes all the height there is, the side panels a part of the width that is left */
void ReplayMenu::SetLayout() {
    const int32_t width = WindowManager_WindowWidth;
    const int32_t height = WindowManager_WindowHeight;
    const int32_t top = 34;
    const int32_t keys_uly = height - 40;
    const int32_t slider_uly = keys_uly - 26;
    const int32_t map_size = std::min(slider_uly - 8 - top, width - 2 * ReplayMenu_Margin - 10 - ReplayMenu_SideWidth);
    const int32_t side_width =
        std::min(ReplayMenu_SideWidthLimit, width - 2 * ReplayMenu_Margin - 10 - map_size);
    const int32_t left = (width - map_size - 10 - side_width) / 2;
    const int32_t side = left + map_size + 10;
    const int32_t team_count = std::min(8, static_cast<int32_t>(m_replay.summary.teams.size()));

    m_title = {left, 8, side + side_width, 26};
    m_map = {left, top, left + map_size, top + map_size};
    m_teams = {side, top, side + side_width, top + (team_count + 2) * ReplayMenu_RowHeight + 12};
    m_diary = {side, m_teams.lry + 8, side + side_width, slider_uly - 8};
    m_slider = {left, slider_uly, side + side_width, slider_uly + 16};

    for (int32_t key = 0; key < REPLAY_MENU_KEY_COUNT; ++key) {
        /* the speed stands between its two keys */
        const int32_t ulx = left + key * (ReplayMenu_KeyWidth + 2) + (key >= REPLAY_MENU_KEY_SLOWER ? 10 : 0) +
                            (key >= REPLAY_MENU_KEY_FASTER ? 36 : 0);

        m_keys[key] = {ulx, keys_uly, ulx + ReplayMenu_KeyWidth, keys_uly + ReplayMenu_KeyHeight};
    }

    m_speed_text = {m_keys[REPLAY_MENU_KEY_SLOWER].lrx + 2, keys_uly, m_keys[REPLAY_MENU_KEY_FASTER].ulx - 2,
                    keys_uly + ReplayMenu_KeyHeight};
}

/* \return the left edge of the button */
int32_t ReplayMenu::CreateButton(int32_t index, ResourceID image, int32_t right, int32_t uly, const char* caption,
                                 ResourceID sfx) {
    Text_SetFont(GNW_TEXT_FONT_1);

    ImageSimpleHeader* const header = reinterpret_cast<ImageSimpleHeader*>(ResourceManager_LoadResource(image));
    const int32_t ulx = right - header->width;
    auto button = std::make_unique<Button>(image, static_cast<ResourceID>(image + 1), ulx, uly);

    button->SetCaption(caption);
    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(sfx);
    button->RegisterButton(m_window.id);
    button->Enable();

    m_buttons[index] = std::move(button);

    return ulx;
}

/* the stone of the menus over the whole window */
void ReplayMenu::DrawBackground() {
    const int32_t patch_width = ReplayMenu_StonePatch.lrx - ReplayMenu_StonePatch.ulx;
    const int32_t patch_height = ReplayMenu_StonePatch.lry - ReplayMenu_StonePatch.uly;

    if (m_stone.empty()) {
        WindowManager_LoadBigImage(PLANETSE, &m_window, m_window.width, false, false, -1, -1, true);

        m_stone.resize(patch_width * patch_height);

        buf_to_buf(BufferAt((WindowManager_WindowWidth - WINDOW_WIDTH) / 2 + ReplayMenu_StonePatch.ulx,
                            (WindowManager_WindowHeight - WINDOW_HEIGHT) / 2 + ReplayMenu_StonePatch.uly),
                   patch_width, patch_height, m_window.width, m_stone.data(), patch_width);
    }

    for (int32_t y = 0; y < WindowManager_WindowHeight; y += patch_height) {
        for (int32_t x = 0; x < WindowManager_WindowWidth; x += patch_width) {
            buf_to_buf(m_stone.data(), std::min(patch_width, WindowManager_WindowWidth - x),
                       std::min(patch_height, WindowManager_WindowHeight - y), patch_width, BufferAt(x, y),
                       m_window.width);
        }
    }

    Text_SetFont(GNW_TEXT_FONT_5);

    const std::string title = std::format("{}: {}", _(df67), m_replay.summary.map);

    Text_TextBox(m_window.buffer, m_window.width, title.c_str(), m_title.ulx, m_title.uly, m_title.lrx - m_title.ulx,
                 m_title.lry - m_title.uly, COLOR_GREEN, true, true);
}

void ReplayMenu::CreateMapImage() {
    const int32_t slot = m_map.lrx - m_map.ulx;
    const std::filesystem::path path = GameRecordMenu_GetMapPath(m_replay.summary);

    m_map_image.assign(static_cast<size_t>(slot) * slot, COLOR_BLACK);
    m_has_map_image =
        !path.empty() && CustomMaps_DrawMinimap(path, m_map_image.data(), slot, slot, slot, false);

    uint8_t* const palette = Color_GetColorPalette();

    for (int32_t i = 0; i < PALETTE_SIZE; ++i) {
        m_fog_colors[i] = Color_MapColor(palette, palette[i * PALETTE_STRIDE] * 2 / 5,
                                         palette[i * PALETTE_STRIDE + 1] * 2 / 5,
                                         palette[i * PALETTE_STRIDE + 2] * 2 / 5, false);
    }
}

void ReplayMenu::FillPanel(const Rect& bounds) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx, bounds.lry - bounds.uly, m_window.width,
             ReplayMenu_PanelColor);
    draw_box(m_window.buffer, m_window.width, bounds.ulx - 1, bounds.uly - 1, bounds.lrx, bounds.lry,
             ReplayMenu_FrameColor);
}

/* one line in the small font, shortened to \p width */
void ReplayMenu::DrawText(const std::string& text, int32_t ulx, int32_t uly, int32_t width, int32_t color,
                          bool right) {
    const std::string line = CustomMapMenu_FitText(text, width);

    if (right) {
        ulx += width - Text_GetWidth(line.c_str());
    }

    if (!line.empty()) {
        Text_Blit(BufferAt(ulx, uly), line.c_str(), width, m_window.width, color);
    }
}

/* \p x, \p y is the middle of the left side */
void ReplayMenu::DrawTriangle(int32_t x, int32_t y, int32_t size, bool to_left, int32_t color) {
    for (int32_t i = 0; i < size; ++i) {
        const int32_t half = to_left ? i : size - 1 - i;

        draw_line(m_window.buffer, m_window.width, x + i, y - half, x + i, y + half, color);
    }
}

void ReplayMenu::DrawKey(ReplayMenuKey key) {
    const Rect& bounds = m_keys[key];
    const int32_t x = (bounds.ulx + bounds.lrx) / 2;
    const int32_t y = (bounds.uly + bounds.lry) / 2;
    const bool is_active = (key == REPLAY_MENU_KEY_PLAY && m_direction > 0) ||
                           (key == REPLAY_MENU_KEY_REVERSE && m_direction < 0);
    const int32_t color = is_active ? COLOR_YELLOW : COLOR_GREEN;

    FillPanel(bounds);

    const auto bar = [this, color](int32_t ulx, int32_t uly, int32_t width, int32_t height) {
        buf_fill(BufferAt(ulx, uly), width, height, m_window.width, color);
    };

    switch (key) {
        case REPLAY_MENU_KEY_FIRST: {
            bar(x - 6, y - 5, 2, 11);
            DrawTriangle(x - 3, y, 6, true, color);
        } break;

        case REPLAY_MENU_KEY_LAST: {
            DrawTriangle(x - 3, y, 6, false, color);
            bar(x + 4, y - 5, 2, 11);
        } break;

        case REPLAY_MENU_KEY_REVERSE:
        case REPLAY_MENU_KEY_PLAY: {
            if (is_active) {
                /* a second press makes a pause */
                bar(x - 4, y - 5, 3, 11);
                bar(x + 2, y - 5, 3, 11);

            } else {
                DrawTriangle(x - 4, y, 8, key == REPLAY_MENU_KEY_REVERSE, color);
            }
        } break;

        case REPLAY_MENU_KEY_BACK: {
            DrawTriangle(x - 5, y, 5, true, color);
            bar(x + 2, y - 4, 2, 9);
        } break;

        case REPLAY_MENU_KEY_NEXT: {
            bar(x - 4, y - 4, 2, 9);
            DrawTriangle(x + 1, y, 5, false, color);
        } break;

        case REPLAY_MENU_KEY_SLOWER: {
            bar(x - 4, y, 9, 1);
        } break;

        case REPLAY_MENU_KEY_FASTER: {
            bar(x - 4, y, 9, 1);
            bar(x, y - 4, 1, 9);
        } break;

        default:
            break;
    }
}

void ReplayMenu::DrawMap() {
    const int32_t slot = m_map.lrx - m_map.ulx;
    const int32_t map_width = m_replay.summary.map_width;
    const int32_t map_height = m_replay.summary.map_height;
    const GameReplayTurn& turn = GetTurn();

    FillPanel(m_map);

    if (map_width <= 0 || map_height <= 0) {
        return;
    }

    /* the same fit as CustomMaps_DrawMinimap() */
    const int32_t longest = std::max(map_width, map_height);
    const int32_t draw_width = map_width * slot / longest;
    const int32_t draw_height = map_height * slot / longest;
    const int32_t off_x = (slot - draw_width) / 2;
    const int32_t off_y = (slot - draw_height) / 2;
    const std::vector<bool> sight = GameReplay_GetSight(m_replay, m_index, m_viewer);

    for (int32_t y = 0; y < draw_height; ++y) {
        const uint8_t* const source = &m_map_image[static_cast<size_t>(off_y + y) * slot + off_x];
        uint8_t* const target = BufferAt(m_map.ulx + off_x, m_map.uly + off_y + y);
        const size_t row = static_cast<size_t>(y * map_height / draw_height) * map_width;

        for (int32_t x = 0; x < draw_width; ++x) {
            target[x] = sight[row + x * map_width / draw_width] ? source[x] : m_fog_colors[source[x]];
        }
    }

    if (!m_has_map_image) {
        DrawText(_(df51), m_map.ulx + 6, m_map.uly + 6, slot - 12, ReplayMenu_FrameColor);
    }

    const auto get_x = [&](int32_t x) { return off_x + x * slot / longest; };
    const auto get_y = [&](int32_t y) { return off_y + y * slot / longest; };
    const auto is_on_map = [&](int32_t x, int32_t y) { return x >= 0 && y >= 0 && x < map_width && y < map_height; };

    const int32_t cell = slot / longest;

    /* a part of a shape on the map, cut off at its edges */
    const auto fill = [&](int32_t ulx, int32_t uly, int32_t width, int32_t height, int32_t color) {
        const int32_t left = std::max(ulx, 0);
        const int32_t top = std::max(uly, 0);
        const int32_t right = std::min(ulx + width, slot);
        const int32_t bottom = std::min(uly + height, slot);

        if (left < right && top < bottom) {
            buf_fill(BufferAt(m_map.ulx + left, m_map.uly + top), right - left, bottom - top, m_window.width, color);
        }
    };

    /* with a dark edge where there is room for it. Buildings first, the units stand out on them. */
    for (const bool is_edge : {true, false}) {
        if (is_edge && cell < 4) {
            continue;
        }

        const int32_t edge = is_edge ? 1 : 0;

        for (const GameRecordUnitKind kind : {GAME_RECORD_UNIT_KIND_BUILDING, GAME_RECORD_UNIT_KIND_UNIT}) {
            for (const GameReplayUnit& unit : turn.units) {
                if (unit.kind != kind || unit.team >= PLAYER_TEAM_MAX || !is_on_map(unit.x, unit.y) ||
                    !GameReplay_IsSeen(m_replay, unit, m_viewer)) {
                    continue;
                }

                const uint32_t flags = ResourceManager_GetUnit(static_cast<ResourceID>(unit.type)).GetFlags();
                const int32_t cells = flags & BUILDING ? 2 : 1;
                const int32_t ulx = get_x(unit.x);
                const int32_t uly = get_y(unit.y);
                /* with a gap to the next one where there is room for it */
                const int32_t size = std::max(2, cells * slot / longest - (cell >= 4 ? 1 : 0));
                const int32_t color = is_edge ? COLOR_BLACK : ReplayMenu_TeamColors[unit.team];

                if (kind == GAME_RECORD_UNIT_KIND_UNIT && size >= 5) {
                    /* a diamond */
                    const int32_t half = size / 2;
                    const int32_t radius = half + edge;

                    for (int32_t i = -radius; i <= radius; ++i) {
                        const int32_t reach = radius - std::abs(i);

                        fill(ulx + half - reach, uly + half + i, 2 * reach + 1, 1, color);
                    }

                } else {
                    fill(ulx - edge, uly - edge, size + 2 * edge, size + 2 * edge, color);
                }
            }
        }
    }

    /* a cross where something was destroyed */
    const int32_t reach = std::max(2, slot / longest);

    for (const GameReplayLoss& loss : turn.losses) {
        if (!is_on_map(loss.x, loss.y) ||
            (m_viewer != GAMEREPLAY_ALL && loss.team != m_viewer && loss.attacker_team != m_viewer)) {
            continue;
        }

        const int32_t x = std::clamp(get_x(loss.x), reach, slot - 1 - reach) + m_map.ulx;
        const int32_t y = std::clamp(get_y(loss.y), reach, slot - 1 - reach) + m_map.uly;

        draw_line(m_window.buffer, m_window.width, x - reach, y - reach, x + reach, y + reach, 0xFF);
        draw_line(m_window.buffer, m_window.width, x + reach, y - reach, x - reach, y + reach, 0xFF);
    }

    /* what the diary tells of this turn */
    for (const WarDiaryEvent& event : m_events) {
        if (event.turn == turn.turn && is_on_map(event.x, event.y)) {
            const int32_t radius = std::max(7, 3 * slot / longest);
            const int32_t x = std::clamp(get_x(event.x), radius, slot - 1 - radius) + m_map.ulx;
            const int32_t y = std::clamp(get_y(event.y), radius, slot - 1 - radius) + m_map.uly;

            draw_box(m_window.buffer, m_window.width, x - radius, y - radius, x + radius, y + radius, COLOR_YELLOW);
        }
    }
}

void ReplayMenu::DrawTeams() {
    const GameReplayTurn& turn = GetTurn();
    const auto& last_teams = m_replay.turns.back().teams;
    const bool has_points = std::any_of(last_teams.begin(), last_teams.end(),
                                        [](const GameReplayTeam& team) { return team.points > 0; });

    struct Column {
        const char* title;
        int32_t GameReplayTeam::*value;
        /* the lowest columns go first when there is no room for the names */
        int32_t rank;
        int32_t width;
        int32_t ulx;
    };

    std::vector<Column> columns;

    if (has_points) {
        columns.push_back({_(debe), &GameReplayTeam::points, 5, 0, 0});
    }

    columns.push_back({_(df57), &GameReplayTeam::units, 4, 0, 0});
    columns.push_back({_(df58), &GameReplayTeam::buildings, 2, 0, 0});
    columns.push_back({_(df4c), &GameReplayTeam::destroyed, 1, 0, 0});
    columns.push_back({_(df55), &GameReplayTeam::lost, 3, 0, 0});

    Text_SetFont(GNW_TEXT_FONT_5);

    int32_t first_column = m_teams.lrx - 5;

    for (Column& column : columns) {
        column.width = std::max(Text_GetWidth(column.title), Text_GetWidth("9999"));
        first_column -= column.width + 8;
    }

    while (columns.size() > 1 && first_column - m_teams.ulx - 16 < ReplayMenu_NameWidth) {
        const auto lowest =
            std::min_element(columns.begin(), columns.end(),
                             [](const Column& left, const Column& right) { return left.rank < right.rank; });

        first_column += lowest->width + 8;
        columns.erase(lowest);
    }

    int32_t ulx = first_column;

    for (Column& column : columns) {
        column.ulx = ulx + 8;
        ulx += column.width + 8;
    }

    FillPanel(m_teams);

    int32_t uly = m_teams.uly + 5;

    for (const Column& column : columns) {
        DrawText(column.title, column.ulx, uly, column.width, ReplayMenu_FrameColor, true);
    }

    uly += ReplayMenu_RowHeight;

    for (const GameRecordTeam& team : m_replay.summary.teams) {
        if (team.team < 0 || team.team >= PLAYER_TEAM_MAX || uly + 2 * ReplayMenu_RowHeight > m_teams.lry) {
            continue;
        }

        const int32_t color = team.team == m_viewer ? COLOR_YELLOW : COLOR_GREEN;

        buf_fill(BufferAt(m_teams.ulx + 5, uly + 1), 7, 7, m_window.width, ReplayMenu_TeamColors[team.team]);
        DrawText(ReplayMenu_GetPlayerName(team), m_teams.ulx + 16, uly, first_column - m_teams.ulx - 16, color);

        for (const Column& column : columns) {
            const bool has_value = IsShown(team.team) && static_cast<size_t>(team.team) < turn.teams.size();

            DrawText(has_value ? std::to_string(turn.teams[team.team].*column.value) : "-", column.ulx, uly,
                     column.width, color, true);
        }

        uly += ReplayMenu_RowHeight;
    }

    /* whose view it is */
    char text[200];

    if (m_viewer == GAMEREPLAY_ALL) {
        snprintf(text, sizeof(text), "%s", _(df68));

    } else {
        snprintf(text, sizeof(text), _(df69), ReplayMenu_GetTeamName(m_viewer).c_str());
    }

    DrawText(text, m_teams.ulx + 5, m_teams.lry - ReplayMenu_RowHeight - 2, m_teams.lrx - m_teams.ulx - 10,
             ReplayMenu_FrameColor);
}

void ReplayMenu::DrawDiary() {
    const int32_t rows = GetDiaryRows();
    const int32_t line_count = static_cast<int32_t>(m_lines.size());
    const int32_t turn = GetTurn().turn;

    FillPanel(m_diary);
    Text_SetFont(GNW_TEXT_FONT_5);

    std::string title = _(df6a);

    if (line_count > rows) {
        title += std::format("  {}-{} / {}", m_first_line + 1, std::min(m_first_line + rows, line_count), line_count);
    }

    DrawText(title, m_diary.ulx + 5, m_diary.uly + 4, m_diary.lrx - m_diary.ulx - 10, ReplayMenu_FrameColor);

    for (int32_t row = 0; row < rows && m_first_line + row < line_count; ++row) {
        const DiaryLine& line = m_lines[m_first_line + row];
        const WarDiaryEvent& event = m_events[line.event];
        const int32_t uly = m_diary.uly + 6 + (row + 1) * ReplayMenu_RowHeight;
        const int32_t color = event.turn == turn  ? COLOR_YELLOW
                              : event.turn < turn ? COLOR_GREEN
                                                  : ReplayMenu_LaterColor;

        if (line.is_first && event.team >= 0 && event.team < PLAYER_TEAM_MAX) {
            buf_fill(BufferAt(m_diary.ulx + 5, uly + 1), 7, 7, m_window.width, ReplayMenu_TeamColors[event.team]);
        }

        DrawText(line.text, m_diary.ulx + (line.is_first ? 16 : 40), uly,
                 m_diary.lrx - m_diary.ulx - (line.is_first ? 20 : 44), color);
    }
}

void ReplayMenu::DrawSlider() {
    const int32_t width = m_slider.lrx - m_slider.ulx - 8;
    const int32_t last = std::max(1, GetCount() - 1);

    FillPanel(m_slider);

    const int32_t middle = (m_slider.uly + m_slider.lry) / 2;

    draw_line(m_window.buffer, m_window.width, m_slider.ulx + 4, middle, m_slider.lrx - 5, middle,
              ReplayMenu_FrameColor);

    /* a mark for each turn that the diary tells of, in red for losses */
    for (const bool is_loss : {false, true}) {
        for (const WarDiaryEvent& event : m_events) {
            if (is_loss == (event.kind == WAR_DIARY_LOSSES || event.kind == WAR_DIARY_MINE_LOST ||
                            event.kind == WAR_DIARY_OUT)) {
                const int32_t x = m_slider.ulx + 4 + GameReplay_Find(m_replay, event.turn) * (width - 1) / last;

                draw_line(m_window.buffer, m_window.width, x, middle - 3, x, middle + 3,
                          is_loss ? COLOR_RED : COLOR_GREEN);
            }
        }
    }

    /* the turns that can be restarted, at the lower edge */
    if (m_buttons[REPLAY_MENU_BUTTON_RESTART]) {
        for (const auto& [turn, place] : m_replay.saves) {
            const int32_t x = m_slider.ulx + 4 + GameReplay_Find(m_replay, turn) * (width - 1) / last;

            buf_fill(BufferAt(x - 1, m_slider.lry - 5), 3, 4, m_window.width, 0xFF);
        }
    }

    const int32_t x = m_slider.ulx + 4 + m_index * (width - 1) / last;

    buf_fill(BufferAt(x - 3, m_slider.uly + 1), 7, m_slider.lry - m_slider.uly - 2, m_window.width, COLOR_YELLOW);
    draw_box(m_window.buffer, m_window.width, x - 3, m_slider.uly + 1, x + 3, m_slider.lry - 2, COLOR_BLACK);
}

void ReplayMenu::Redraw() {
    DrawMap();
    DrawTeams();
    DrawDiary();
    DrawSlider();

    for (int32_t key = 0; key < REPLAY_MENU_KEY_COUNT; ++key) {
        DrawKey(static_cast<ReplayMenuKey>(key));
    }

    UpdateRestartButton();

    Text_SetFont(GNW_TEXT_FONT_5);

    FillPanel(m_speed_text);
    Text_TextBox(m_window.buffer, m_window.width, std::format("x{}", ReplayMenu_Speeds[m_speed]).c_str(),
                 m_speed_text.ulx, m_speed_text.uly, m_speed_text.lrx - m_speed_text.ulx,
                 m_speed_text.lry - m_speed_text.uly, COLOR_GREEN, true, true);

    /* the turn over the lower edge of the map */
    char text[80];

    snprintf(text, sizeof(text), _(df6b), GetTurn().turn, m_replay.turns.back().turn);

    const int32_t width = Text_GetWidth(text) + 10;

    buf_fill(BufferAt(m_map.ulx, m_map.lry - 14), width, 14, m_window.width, ReplayMenu_PanelColor);
    DrawText(text, m_map.ulx + 5, m_map.lry - 12, width - 5, COLOR_YELLOW);

    win_draw(m_window.id);
}

/* after a dialog */
void ReplayMenu::RestoreScreen() {
    DrawBackground();

    for (auto& button : m_buttons) {
        if (button) {
            button->Enable(true, true);
        }
    }

    Redraw();
}

/* the entries for the view, broken into lines */
void ReplayMenu::CreateDiary() {
    const int32_t width = m_diary.lrx - m_diary.ulx - 20;

    m_events = GameReplay_GetDiary(m_replay, ReplayMenu_GetType, m_viewer);
    m_lines.clear();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (size_t i = 0; i < m_events.size(); ++i) {
        const std::string text = std::format("{}  {}", m_events[i].turn, ReplayMenu_GetText(m_events[i]));
        std::string line;
        size_t begin = 0;
        bool is_first = true;

        while (begin < text.size()) {
            const size_t end = std::min(text.find(' ', begin), text.size());
            const std::string word = text.substr(begin, end - begin);
            const std::string longer = line.empty() ? word : line + " " + word;

            if (!line.empty() && Text_GetWidth(longer.c_str()) > (is_first ? width : width - 24)) {
                m_lines.push_back({static_cast<int32_t>(i), is_first, line});

                line = word;
                is_first = false;

            } else {
                line = longer;
            }

            begin = end + 1;
        }

        m_lines.push_back({static_cast<int32_t>(i), is_first, line});
    }

    ShowDiaryOfTurn();
}

/* scrolls the diary only when the last entry until this turn is out of view */
void ReplayMenu::ShowDiaryOfTurn() {
    const int32_t rows = GetDiaryRows();
    const int32_t turn = GetTurn().turn;
    int32_t last = -1;

    for (int32_t i = 0; i < static_cast<int32_t>(m_lines.size()); ++i) {
        if (m_events[m_lines[i].event].turn <= turn) {
            last = i;
        }
    }

    if (last < m_first_line || last >= m_first_line + rows) {
        m_first_line = last - rows / 2;
    }

    m_first_line = std::clamp(m_first_line, 0, std::max(0, static_cast<int32_t>(m_lines.size()) - rows));
}

void ReplayMenu::GoTo(int32_t index) {
    index = std::clamp(index, 0, GetCount() - 1);

    if (index != m_index) {
        m_index = index;
        ShowDiaryOfTurn();
    }

    Redraw();
}

/* the same direction again makes a pause */
void ReplayMenu::Play(int32_t direction) {
    m_direction = m_direction == direction ? 0 : direction;
    m_next_step = SDL_GetTicks();

    /* from the end it starts over */
    if (m_direction > 0 && m_index == GetCount() - 1) {
        GoTo(0);

    } else if (m_direction < 0 && m_index == 0) {
        GoTo(GetCount() - 1);

    } else {
        Redraw();
    }
}

void ReplayMenu::SetSpeed(int32_t speed) {
    m_speed = std::clamp(speed, 0, static_cast<int32_t>(std::size(ReplayMenu_Speeds)) - 1);
    m_next_step = SDL_GetTicks();

    Redraw();
}

void ReplayMenu::SetViewer(int32_t viewer) {
    if (m_limit == GAMEREPLAY_ALL && viewer != m_viewer) {
        m_viewer = viewer;
        CreateDiary();
        Redraw();
    }
}

void ReplayMenu::Press(ReplayMenuKey key) {
    switch (key) {
        case REPLAY_MENU_KEY_FIRST: {
            m_direction = 0;
            GoTo(0);
        } break;

        case REPLAY_MENU_KEY_LAST: {
            m_direction = 0;
            GoTo(GetCount() - 1);
        } break;

        case REPLAY_MENU_KEY_BACK: {
            m_direction = 0;
            GoTo(m_index - 1);
        } break;

        case REPLAY_MENU_KEY_NEXT: {
            m_direction = 0;
            GoTo(m_index + 1);
        } break;

        case REPLAY_MENU_KEY_REVERSE: {
            Play(-1);
        } break;

        case REPLAY_MENU_KEY_PLAY: {
            Play(1);
        } break;

        case REPLAY_MENU_KEY_SLOWER: {
            SetSpeed(m_speed - 1);
        } break;

        case REPLAY_MENU_KEY_FASTER: {
            SetSpeed(m_speed + 1);
        } break;

        default:
            break;
    }
}

void ReplayMenu::Slide(int32_t mouse_x) {
    const int32_t width = m_slider.lrx - m_slider.ulx - 9;
    const int32_t offset = std::clamp(mouse_x - m_slider.ulx - 4, 0, width);
    const int32_t index = (offset * (GetCount() - 1) + width / 2) / width;

    if (index != m_index) {
        GoTo(index);
    }
}

void ReplayMenu::Click(int32_t mouse_x, int32_t mouse_y) {
    for (int32_t key = 0; key < REPLAY_MENU_KEY_COUNT; ++key) {
        if (ReplayMenu_IsInside(m_keys[key], mouse_x, mouse_y)) {
            Press(static_cast<ReplayMenuKey>(key));

            return;
        }
    }

    if (ReplayMenu_IsInside(m_slider, mouse_x, mouse_y)) {
        m_direction = 0;
        m_is_sliding = true;
        Slide(mouse_x);
        Redraw();

    } else if (ReplayMenu_IsInside(m_teams, mouse_x, mouse_y)) {
        const int32_t row = (mouse_y - m_teams.uly - 5) / ReplayMenu_RowHeight - 1;

        if (row >= 0 && row < static_cast<int32_t>(m_replay.summary.teams.size())) {
            const int32_t team = m_replay.summary.teams[row].team;

            SetViewer(team == m_viewer ? GAMEREPLAY_ALL : team);
        }

    } else if (ReplayMenu_IsInside(m_diary, mouse_x, mouse_y)) {
        const int32_t row = (mouse_y - m_diary.uly - 6) / ReplayMenu_RowHeight - 1;
        const int32_t line = m_first_line + row;

        if (row >= 0 && row < GetDiaryRows() && line < static_cast<int32_t>(m_lines.size())) {
            m_direction = 0;
            m_index = GameReplay_Find(m_replay, m_events[m_lines[line].event].turn);
            Redraw();
        }
    }
}

/* the diary as a page for the browser, next to the record */
void ReplayMenu::Export() {
    const auto path = std::filesystem::path(m_replay.summary.path).replace_extension(GameRecordFolder_DiaryExtension);
    const std::string title = ReplayMenu_GetHtml(std::format("{}: {}", _(df6a), m_replay.summary.map));
    std::string page = std::format(
        "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n<title>{0}</title>\n<style>\n"
        "body {{ font-family: sans-serif; max-width: 50em; margin: 2em auto; padding: 0 1em; }}\n"
        "td {{ padding: 0.2em 0.6em; vertical-align: top; }}\n"
        ".team {{ display: inline-block; width: 0.8em; height: 0.8em; }}\n"
        "</style>\n</head>\n<body>\n<h1>{0}</h1>\n",
        title);

    /* a record without a date is one of a test game */
    if (!m_replay.summary.date.empty()) {
        page += std::format("<p>{}</p>\n", ReplayMenu_GetHtml(m_replay.summary.date));
    }

    page += "<table>\n";

    const auto get_mark = [](int32_t team) {
        return team >= 0 && team < PLAYER_TEAM_MAX
                   ? std::format("<span class=\"team\" style=\"background: {}\"></span>", ReplayMenu_HtmlColors[team])
                   : std::string();
    };

    for (const GameRecordTeam& team : m_replay.summary.teams) {
        page += std::format("<tr><td>{}</td><td>{}</td><td>{}</td></tr>\n", get_mark(team.team),
                            ReplayMenu_GetHtml(ReplayMenu_GetTeamName(team.team)),
                            ReplayMenu_GetHtml(ReplayMenu_GetPlayerName(team)));
    }

    page += "</table>\n<table>\n";

    for (const WarDiaryEvent& event : m_events) {
        page += std::format("<tr><td>{}</td><td>{}</td><td>{}</td></tr>\n",
                            ReplayMenu_GetHtml(ReplayMenu_GetTurnText(event.turn)), get_mark(event.team),
                            ReplayMenu_GetHtml(ReplayMenu_GetText(event)));
    }

    page += "</table>\n</body>\n</html>\n";

    std::ofstream file(path, std::ios::binary);

    file.write(page.data(), static_cast<std::streamsize>(page.size()));
    file.close();

    char text[600];

    snprintf(text, sizeof(text), file ? _(df6c) : _(df6d), path.string().c_str());

    DialogMenu_Menu(text);
    RestoreScreen();
}

/* off before the first turn that was saved */
void ReplayMenu::UpdateRestartButton() {
    if (const auto& button = m_buttons[REPLAY_MENU_BUTTON_RESTART]) {
        button->Enable(GameReplay_FindSave(m_replay, GetTurn().turn) >= 0, true);
    }
}

/* Asks, and unpacks the last save until the turn shown.
 *
 * \return true when \p save_file_info can be loaded
 */
bool ReplayMenu::Restart(SaveFileInfo& save_file_info) {
    const GameRecordSummary& summary = m_replay.summary;
    const int32_t turn = GameReplay_FindSave(m_replay, GetTurn().turn);
    std::string map;
    /* the map is not installed, but kept with the record */
    const bool has_map = turn >= 0 && GameRecordMenu_ReadMap(summary, map);
    char text[800];

    if (turn < 0) {
        return false;
    }

    /* else the game would tell it when nothing can be done any more */
    if (!has_map && CustomMaps_FindWorldByKey(summary.map_key) < 0) {
        const std::string file_name = CustomMaps_GetKeyFileName(summary.map_key);
        const auto folders = CustomMaps_GetFolders();

        snprintf(text, sizeof(text), _(c0a1), file_name.empty() ? summary.map.c_str() : file_name.c_str(),
                 folders.empty() ? "" : folders.front().string().c_str());

        DialogMenu_Menu(text);
        RestoreScreen();

        return false;
    }

    snprintf(text, sizeof(text), _(df9f), turn);

    std::string question = text;

    if (has_map) {
        snprintf(text, sizeof(text), _(dfa0), summary.map.c_str());

        question += std::string(" ") + text;
    }

    if (!OKCancelMenu_Menu(question.c_str())) {
        RestoreScreen();

        return false;
    }

    const std::filesystem::path path = GameRecord_GetRestartPath();
    std::string save;
    std::string error;
    SaveFileInfo info;

    if (GameRecordFolder_ReadSave(summary.path, m_replay.saves.at(turn), save) &&
        AtomicFile_WriteText(path, save, error) && SaveLoad_GetSaveFileInfo(path, info) &&
        SaveLoad_IsSaveFileFormatSupported(info.version) && !info.damaged) {
        if (has_map && CustomMaps_Install(map, summary.map_key, summary.map, summary.map_type) < 0) {
            const auto folders = CustomMaps_GetFolders();

            snprintf(text, sizeof(text), _(dd34), folders.empty() ? "" : folders.front().string().c_str());

            DialogMenu_Menu(text);
            RestoreScreen();

            return false;
        }

        save_file_info = std::move(info);

        return true;
    }

    SDL_Log("Replay: the save of turn %d of %s cannot be loaded. %s", turn, summary.path.string().c_str(),
            error.c_str());

    DialogMenu_Menu(info.unsupported ? _(b1e8) : _(d897));
    RestoreScreen();

    return false;
}

/* \return true when \p restart was chosen to be loaded */
bool ReplayMenu::Run(SaveFileInfo* restart) {
    bool is_restarted = false;
    bool event_release = false;
    bool exit_loop = false;

    MouseWheel_Reset();

    while (!exit_loop) {
        const int32_t key = get_input();
        const uint32_t buttons = mouse_get_buttons();
        int32_t mouse_x;
        int32_t mouse_y;

        mouse_get_position(&mouse_x, &mouse_y);

        if (m_is_sliding) {
            Slide(mouse_x);

            if (buttons & MOUSE_RELEASE_LEFT) {
                m_is_sliding = false;
            }
        }

        if (m_direction != 0 && SDL_GetTicks() >= m_next_step) {
            m_next_step = SDL_GetTicks() + 1000 / ReplayMenu_Speeds[m_speed];

            const int32_t index = m_index + m_direction;

            if (index < 0 || index >= GetCount()) {
                m_direction = 0;
                Redraw();

            } else {
                GoTo(index);
            }
        }

        if (const int32_t notches = MouseWheel_TakeNotches(); notches != 0) {
            if (MouseWheel_IsOver(m_diary)) {
                m_first_line = std::clamp(m_first_line - notches * 3, 0,
                                          std::max(0, static_cast<int32_t>(m_lines.size()) - GetDiaryRows()));
                Redraw();

            } else {
                m_direction = 0;
                GoTo(m_index - notches);
            }
        }

        if (key == -2) {
            if ((buttons & MOUSE_PRESS_LEFT) && !m_is_sliding) {
                Click(mouse_x, mouse_y);
            }

            continue;
        }

        if (key <= 0) {
            SDL_Delay(1);

            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + REPLAY_MENU_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;

            continue;
        }

        event_release = false;

        switch (key) {
            case GNW_KB_KEY_ESCAPE:
            case GNW_KB_KEY_RETURN:
            case 1000 + REPLAY_MENU_BUTTON_CLOSE: {
                exit_loop = true;
            } break;

            case ' ': {
                Play(m_direction != 0 ? m_direction : 1);
            } break;

            case 'r':
            case 'R': {
                Press(REPLAY_MENU_KEY_REVERSE);
            } break;

            case GNW_KB_KEY_LEFT: {
                Press(REPLAY_MENU_KEY_BACK);
            } break;

            case GNW_KB_KEY_RIGHT: {
                Press(REPLAY_MENU_KEY_NEXT);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                m_direction = 0;
                GoTo(m_index - 10);
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                m_direction = 0;
                GoTo(m_index + 10);
            } break;

            case GNW_KB_KEY_HOME: {
                Press(REPLAY_MENU_KEY_FIRST);
            } break;

            case GNW_KB_KEY_END: {
                Press(REPLAY_MENU_KEY_LAST);
            } break;

            case '-': {
                Press(REPLAY_MENU_KEY_SLOWER);
            } break;

            case '+':
            case '=': {
                Press(REPLAY_MENU_KEY_FASTER);
            } break;

            case 'e':
            case 'E':
            case 1000 + REPLAY_MENU_BUTTON_EXPORT: {
                m_direction = 0;
                Export();
            } break;

            case 's':
            case 'S':
            case 1000 + REPLAY_MENU_BUTTON_RESTART: {
                m_direction = 0;
                is_restarted = restart && Restart(*restart);
                exit_loop = is_restarted;
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE:
            case 1000 + REPLAY_MENU_BUTTON_HELP: {
                m_direction = 0;
                HelpMenu_Menu("REPLAY_SETUP", WINDOW_MAIN_WINDOW);
                RestoreScreen();
            } break;

            default:
                break;
        }
    }

    MouseWheel_Reset();

    return is_restarted;
}

bool ReplayMenu_Menu(const std::filesystem::path& record, bool show_all, SaveFileInfo* restart) {
    GameReplay replay;
    bool result{false};
    int32_t limit{GAMEREPLAY_ALL};

    if (!GameReplay_Read(record, ReplayMenu_GetType, replay)) {
        SDL_Log("Replay: %s has no turns to show.", record.string().c_str());

        DialogMenu_Menu(_(df53));

    } else if (GameReplay_GetView(replay.summary, show_all, limit)) {
        const bool can_restart = restart && !replay.saves.empty();
        ReplayMenu menu(std::move(replay), limit, can_restart);

        result = menu.Run(can_restart ? restart : nullptr);
    }

    return result;
}
