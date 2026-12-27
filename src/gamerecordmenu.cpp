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

#include "gamerecordmenu.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <format>
#include <memory>
#include <new>
#include <set>
#include <string>
#include <vector>

#include "atomicfile.hpp"
#include "button.hpp"
#include "chooseplayermenu.hpp"
#include "clans.hpp"
#include "color.h"
#include "custommapmenu.hpp"
#include "custommaps.hpp"
#include "gamerecordfolder.hpp"
#include "gamereplay.hpp"
#include "grbuf.h"
#include "helpmenu.hpp"
#include "menu.hpp"
#include "mouse.h"
#include "mousewheel.hpp"
#include "replaymenu.hpp"
#include "resource_manager.hpp"
#include "text.h"
#include "text.hpp"
#include "unit.hpp"
#include "window_manager.hpp"

/* The screen looks like the bug report viewer (bugreportmenu.cpp): the planet selection picture, covered with its stone
 * texture between the title and the button row. All coordinates are in the 640 x 480 menu space.
 */
static constexpr Rect GameRecordMenu_CoverArea{6, 34, 634, 430};
static constexpr Rect GameRecordMenu_StonePatch{4, 420, 124, 476};
static constexpr Rect GameRecordMenu_ListPanel{14, 42, 212, 412};
static constexpr Rect GameRecordMenu_MapPanel{222, 42, 457, 277};
static constexpr Rect GameRecordMenu_InfoPanel{465, 42, 627, 277};
static constexpr Rect GameRecordMenu_TeamPanel{222, 285, 627, 412};
static constexpr int32_t GameRecordMenu_ListRowHeight{16};
static constexpr int32_t GameRecordMenu_ListRows{21};
static constexpr int32_t GameRecordMenu_MarkBoxWidth{14};
/* the check box at the bottom of the info panel */
static constexpr int32_t GameRecordMenu_AllTeamsHeight{18};
static constexpr int32_t GameRecordMenu_TeamRowHeight{12};
/* the replay button is 39 rows high and ends above the check box */
static constexpr Point GameRecordMenu_ReplayButton{496, 216};
static constexpr int32_t GameRecordMenu_PanelColor{COLOR_BLACK};
static constexpr int32_t GameRecordMenu_FrameColor{0x5E};

/* as on the Reports screen */
static constexpr ColorIndex GameRecordMenu_TeamColors[PLAYER_TEAM_MAX] = {
    COLOR_RED, COLOR_GREEN, COLOR_BLUE, 0xA9, COLOR_YELLOW, COLOR_CHROME_YELLOW, 45, 241, 0xFF};

enum : int32_t {
    GAME_RECORD_MENU_BUTTON_UP,
    GAME_RECORD_MENU_BUTTON_DOWN,
    GAME_RECORD_MENU_BUTTON_DELETE,
    GAME_RECORD_MENU_BUTTON_MARK,
    GAME_RECORD_MENU_BUTTON_CLOSE,
    GAME_RECORD_MENU_BUTTON_HELP,
    GAME_RECORD_MENU_BUTTON_FOLDER,
    GAME_RECORD_MENU_BUTTON_ALL_TEAMS,
    GAME_RECORD_MENU_BUTTON_REPLAY,
    GAME_RECORD_MENU_BUTTON_ROW_0,
    GAME_RECORD_MENU_BUTTON_COUNT = GAME_RECORD_MENU_BUTTON_ROW_0 + GameRecordMenu_ListRows
};

class GameRecordMenu {
    WindowInfo* m_window{nullptr};
    std::unique_ptr<Button> m_buttons[GAME_RECORD_MENU_BUTTON_COUNT];
    MenuTitleItem m_title{{230, 6, 410, 26}, _(df46)};
    std::vector<uint8_t> m_stone;
    std::filesystem::path m_base;
    std::vector<GameRecordSummary> m_records;
    std::set<std::string> m_marked;
    int32_t m_selected{-1};
    int32_t m_first_row{0};
    /* the whole selected record */
    GameRecordContents m_contents;
    bool m_has_contents{false};
    /* the name of that record, and whether all its teams are shown: at first only when its game is over */
    std::string m_read_name;
    bool m_show_all{false};

    [[nodiscard]] int32_t GetCount() const { return static_cast<int32_t>(m_records.size()); }
    [[nodiscard]] const GameRecordSummary* GetSelected() const {
        return m_selected >= 0 && m_selected < GetCount() ? &m_records[m_selected] : nullptr;
    }
    [[nodiscard]] int32_t ScaleX(int32_t x) const { return WindowManager_ScaleUlx(m_window, x); }
    [[nodiscard]] int32_t ScaleY(int32_t y) const { return WindowManager_ScaleUly(m_window, y); }
    [[nodiscard]] uint8_t* BufferAt(int32_t x, int32_t y) const {
        return &m_window->buffer[WindowManager_ScaleOffset(m_window, x, y)];
    }

    void CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption, ResourceID sfx);
    void CreateArea(int32_t index, int32_t ulx, int32_t uly, int32_t width, int32_t height);
    void CoverBackground();
    void FillPanel(const Rect& bounds, bool frame);
    void DrawText(const std::string& text, int32_t ulx, int32_t uly, int32_t width, int32_t color, bool right = false);
    void DrawCheckBox(int32_t ulx, int32_t uly, bool is_checked, int32_t color);
    [[nodiscard]] bool IsVisible(int32_t team) const {
        return GameRecordFolder_IsVisible(m_records[m_selected], team, m_show_all);
    }
    [[nodiscard]] bool HasCheckBox() const {
        return m_has_contents && GameRecordFolder_CanHide(m_records[m_selected]);
    }
    [[nodiscard]] bool CanReplay() const {
        int32_t viewer;

        return m_has_contents && GameReplay_GetView(m_records[m_selected], m_show_all, viewer);
    }
    bool Replay(SaveFileInfo& restart);
    void DrawList();
    void DrawMap();
    void DrawInfo();
    void DrawTeams();
    void Redraw();
    void RestoreScreen();
    void ReadSelected();
    void Refresh(const std::string& keep_name);
    void Select(int32_t index);
    void ScrollList(int32_t rows);
    void ToggleMark(int32_t index);
    void Delete();
    void OpenFolder();

public:
    GameRecordMenu();

    bool Run(SaveFileInfo& restart);
};

GameRecordUnitKind GameRecordMenu_GetUnitKind(int32_t type) {
    if (type < 0 || type >= UNIT_END) {
        return GAME_RECORD_UNIT_KIND_NONE;
    }

    const uint32_t flags = ResourceManager_GetUnit(static_cast<ResourceID>(type)).GetFlags();

    if (flags & (GROUND_COVER | CONNECTOR_UNIT)) {
        return GAME_RECORD_UNIT_KIND_NONE;
    }

    return flags & STATIONARY ? GAME_RECORD_UNIT_KIND_BUILDING : GAME_RECORD_UNIT_KIND_UNIT;
}

bool GameRecordMenu_ReadMap(const GameRecordSummary& record, std::string& data) {
    bool is_changed;

    if (record.map_place < 0 || (CustomMaps_FindWorldByKey(record.map_key, &is_changed) >= 0 && !is_changed)) {
        return false;
    }

    return GameRecordFolder_ReadSave(record.path, record.map_place, data) &&
           CustomMaps_GetHash(data) == record.map_key.substr(0, record.map_key.find('/'));
}

std::filesystem::path GameRecordMenu_GetMapPath(const GameRecordSummary& record) {
    /* the map is drawn again and again, it is unpacked once */
    static std::string unpacked_key;
    const std::filesystem::path unpacked_path = record.path.parent_path() / "replay.wrl";
    const int32_t world = CustomMaps_FindWorldByKey(record.map_key);
    std::filesystem::path path;
    std::string data;
    std::string error;
    std::error_code ec;

    if (record.map_place >= 0 && unpacked_key == record.map_key && std::filesystem::exists(unpacked_path, ec)) {
        return unpacked_path;
    }

    if (GameRecordMenu_ReadMap(record, data) && AtomicFile_WriteText(unpacked_path, data, error)) {
        unpacked_key = record.map_key;

        return unpacked_path;
    }

    if (CustomMaps_IsOriginalWorld(world)) {
        FILE* fp = ResourceManager_OpenFileResource(static_cast<ResourceID>(SNOW_1 + world), ResourceType_GameData,
                                                    "rb", &path);

        if (fp) {
            fclose(fp);
        }

    } else if (const auto map = CustomMaps_GetMapByWorld(world)) {
        path = map->path;
    }

    return path;
}

GameRecordMenu::GameRecordMenu() {
    m_window = WindowManager_GetWindow(WINDOW_MAIN_WINDOW);
    m_base = (ResourceManager_FilePathGamePref / "game_records").lexically_normal();
    m_records = GameRecordFolder_List(m_base);
    m_selected = m_records.empty() ? -1 : 0;

    mouse_hide();

    WindowManager_LoadBigImage(PLANETSE, m_window, m_window->width, false, false, -1, -1, true);

    CoverBackground();

    CreateButton(GAME_RECORD_MENU_BUTTON_UP, MNUUAROU, 33, 438, nullptr, PSELW0);
    CreateButton(GAME_RECORD_MENU_BUTTON_DOWN, MNUDAROU, 63, 438, nullptr, PSELW0);
    CreateButton(GAME_RECORD_MENU_BUTTON_DELETE, MNUBTN2U, 132, 438, _(e27a), PSELW0);
    CreateButton(GAME_RECORD_MENU_BUTTON_MARK, MNUBTN3U, 243, 438, _(e27b), PSELW0);
    CreateButton(GAME_RECORD_MENU_BUTTON_FOLDER, MNUBTN4U, 354, 438, _(e281), PSELW0);
    CreateButton(GAME_RECORD_MENU_BUTTON_HELP, MNUBTN5U, 465, 438, _(8a8d), PHELP0);
    CreateButton(GAME_RECORD_MENU_BUTTON_CLOSE, MNUBTN6U, 514, 438, _(6b01), PDONE0);

    for (int32_t row = 0; row < GameRecordMenu_ListRows; ++row) {
        CreateArea(GAME_RECORD_MENU_BUTTON_ROW_0 + row, GameRecordMenu_ListPanel.ulx + 2,
                   GameRecordMenu_ListPanel.uly + 4 + row * GameRecordMenu_ListRowHeight,
                   GameRecordMenu_ListPanel.lrx - GameRecordMenu_ListPanel.ulx - 3, GameRecordMenu_ListRowHeight);
    }

    CreateArea(GAME_RECORD_MENU_BUTTON_ALL_TEAMS, GameRecordMenu_InfoPanel.ulx + 2,
               GameRecordMenu_InfoPanel.lry - GameRecordMenu_AllTeamsHeight - 1,
               GameRecordMenu_InfoPanel.lrx - GameRecordMenu_InfoPanel.ulx - 3, GameRecordMenu_AllTeamsHeight);

    CreateButton(GAME_RECORD_MENU_BUTTON_REPLAY, MNUBTN3U, GameRecordMenu_ReplayButton.x, GameRecordMenu_ReplayButton.y,
                 _(df67), PSELW0);

    Text_SetFont(GNW_TEXT_FONT_5);
    menu_draw_menu_title(m_window, &m_title, COLOR_GREEN, true);

    ReadSelected();
    Redraw();

    mouse_show();
}

void GameRecordMenu::CreateButton(int32_t index, ResourceID image, int32_t ulx, int32_t uly, const char* caption,
                                  ResourceID sfx) {
    Text_SetFont(GNW_TEXT_FONT_1);

    auto button = std::make_unique<Button>(image, static_cast<ResourceID>(image + 1), ScaleX(ulx), ScaleY(uly));

    if (caption) {
        button->SetCaption(caption);
    }

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(sfx);
    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = std::move(button);
}

/* an invisible button over a row of the list or the check box */
void GameRecordMenu::CreateArea(int32_t index, int32_t ulx, int32_t uly, int32_t width, int32_t height) {
    auto button = std::make_unique<Button>(ScaleX(ulx), ScaleY(uly), width, height);

    button->SetFlags(0);
    button->SetRValue(1000 + index);
    button->SetPValue(GNW_INPUT_PRESS + index);
    button->SetSfx(PSELM0);
    button->RegisterButton(m_window->id);
    button->Enable();

    m_buttons[index] = std::move(button);
}

void GameRecordMenu::CoverBackground() {
    const int32_t patch_width = GameRecordMenu_StonePatch.lrx - GameRecordMenu_StonePatch.ulx;
    const int32_t patch_height = GameRecordMenu_StonePatch.lry - GameRecordMenu_StonePatch.uly;

    /* taken once, before the arrow buttons stand on it */
    if (m_stone.empty()) {
        m_stone.resize(patch_width * patch_height);

        buf_to_buf(BufferAt(GameRecordMenu_StonePatch.ulx, GameRecordMenu_StonePatch.uly), patch_width, patch_height,
                   m_window->width, m_stone.data(), patch_width);
    }

    for (int32_t y = GameRecordMenu_CoverArea.uly; y < GameRecordMenu_CoverArea.lry; y += patch_height) {
        for (int32_t x = GameRecordMenu_CoverArea.ulx; x < GameRecordMenu_CoverArea.lrx; x += patch_width) {
            const int32_t width = std::min(patch_width, GameRecordMenu_CoverArea.lrx - x);
            const int32_t height = std::min(patch_height, GameRecordMenu_CoverArea.lry - y);

            buf_to_buf(m_stone.data(), width, height, patch_width, BufferAt(x, y), m_window->width);
        }
    }

    FillPanel(GameRecordMenu_ListPanel, true);
    FillPanel(GameRecordMenu_MapPanel, true);
    FillPanel(GameRecordMenu_InfoPanel, true);
    FillPanel(GameRecordMenu_TeamPanel, true);
}

void GameRecordMenu::FillPanel(const Rect& bounds, bool frame) {
    buf_fill(BufferAt(bounds.ulx, bounds.uly), bounds.lrx - bounds.ulx + 1, bounds.lry - bounds.uly + 1,
             m_window->width, GameRecordMenu_PanelColor);

    if (frame) {
        draw_box(m_window->buffer, m_window->width, ScaleX(bounds.ulx - 1), ScaleY(bounds.uly - 1),
                 ScaleX(bounds.lrx + 1), ScaleY(bounds.lry + 1), GameRecordMenu_FrameColor);
    }
}

/* one line in the small font, shortened to \p width */
void GameRecordMenu::DrawText(const std::string& text, int32_t ulx, int32_t uly, int32_t width, int32_t color,
                              bool right) {
    const std::string line = CustomMapMenu_FitText(text, width);

    if (right) {
        ulx += width - Text_GetWidth(line.c_str());
    }

    if (!line.empty()) {
        Text_Blit(BufferAt(ulx, uly), line.c_str(), width, m_window->width, color);
    }
}

/* a box, crossed when it is checked */
void GameRecordMenu::DrawCheckBox(int32_t ulx, int32_t uly, bool is_checked, int32_t color) {
    const int32_t size = GameRecordMenu_ListRowHeight - 7;

    draw_box(m_window->buffer, m_window->width, ScaleX(ulx), ScaleY(uly), ScaleX(ulx + size), ScaleY(uly + size),
             color);

    if (is_checked) {
        draw_line(m_window->buffer, m_window->width, ScaleX(ulx + 2), ScaleY(uly + 2), ScaleX(ulx + size - 2),
                  ScaleY(uly + size - 2), COLOR_RED);
        draw_line(m_window->buffer, m_window->width, ScaleX(ulx + size - 2), ScaleY(uly + 2), ScaleX(ulx + 2),
                  ScaleY(uly + size - 2), COLOR_RED);
    }
}

void GameRecordMenu::DrawList() {
    const Rect& panel = GameRecordMenu_ListPanel;

    FillPanel(panel, false);

    Text_SetFont(GNW_TEXT_FONT_5);

    const int32_t text_ulx = panel.ulx + 4 + GameRecordMenu_MarkBoxWidth;
    const int32_t text_width = panel.lrx - text_ulx - 4;

    if (m_records.empty()) {
        Text_TextBox(m_window->buffer, m_window->width, _(df48), ScaleX(panel.ulx + 6), ScaleY(panel.uly + 6),
                     panel.lrx - panel.ulx - 12, 120, COLOR_GREEN, false, false);
    }

    for (int32_t row = 0; row < GameRecordMenu_ListRows; ++row) {
        const int32_t index = m_first_row + row;
        const int32_t row_uly = panel.uly + 4 + row * GameRecordMenu_ListRowHeight;
        const auto& button = m_buttons[GAME_RECORD_MENU_BUTTON_ROW_0 + row];

        if (index >= GetCount()) {
            button->Disable(false);

            continue;
        }

        button->Enable(true, false);

        const GameRecordSummary& record = m_records[index];
        const bool selected = index == m_selected;
        const int32_t color = selected ? COLOR_YELLOW : COLOR_GREEN;

        if (selected) {
            draw_box(m_window->buffer, m_window->width, ScaleX(panel.ulx + 2), ScaleY(row_uly), ScaleX(panel.lrx - 2),
                     ScaleY(row_uly + GameRecordMenu_ListRowHeight - 1), COLOR_RED);
        }

        DrawCheckBox(panel.ulx + 5, row_uly + 3, m_marked.contains(record.name), color);

        /* "12-25 10:26 T160 Snowcrab" */
        std::string text = record.date.empty() ? record.name : record.date.substr(5);

        if (record.is_valid) {
            text += std::format(" T{} {}", record.last_turn, record.map);
        }

        Text_TextBox(m_window->buffer, m_window->width, CustomMapMenu_FitText(text, text_width).c_str(),
                     ScaleX(text_ulx), ScaleY(row_uly), text_width, GameRecordMenu_ListRowHeight, color, false, true);
    }

    /* scroll position, e.g. "16-30 of 42", and the count of marked records */
    if (GetCount() > GameRecordMenu_ListRows || !m_marked.empty()) {
        char text[80];

        snprintf(text, sizeof(text), _(c0a7), m_first_row + 1,
                 std::min(m_first_row + GameRecordMenu_ListRows, GetCount()), GetCount());

        std::string line = text;

        if (!m_marked.empty()) {
            snprintf(text, sizeof(text), _(e288), static_cast<int32_t>(m_marked.size()));
            line += ", ";
            line += text;
        }

        Text_TextBox(m_window->buffer, m_window->width, line.c_str(), ScaleX(panel.ulx + 6), ScaleY(panel.lry - 12),
                     panel.lrx - panel.ulx - 12, 10, COLOR_GREEN, true, true);
    }
}

/* the map with the units and buildings of the last turn as squares in the colors of their teams */
void GameRecordMenu::DrawMap() {
    const Rect& panel = GameRecordMenu_MapPanel;
    const GameRecordSummary* record = GetSelected();

    FillPanel(panel, false);

    if (!record || !m_has_contents || record->map_width <= 0 || record->map_height <= 0) {
        return;
    }

    const int32_t inset = 2;
    const int32_t slot = panel.lrx - panel.ulx + 1 - 2 * inset;
    const std::filesystem::path path = GameRecordMenu_GetMapPath(*record);

    if (path.empty() || !CustomMaps_DrawMinimap(path, BufferAt(panel.ulx + inset, panel.uly + inset), m_window->width,
                                                slot, slot, false)) {
        Text_SetFont(GNW_TEXT_FONT_5);
        DrawText(_(df51), panel.ulx + 6, panel.uly + 6, slot - 8, GameRecordMenu_FrameColor);
    }

    /* the same fit as CustomMaps_DrawMinimap() */
    const int32_t longest = std::max(record->map_width, record->map_height);
    const int32_t off_x = (slot - record->map_width * slot / longest) / 2;
    const int32_t off_y = (slot - record->map_height * slot / longest) / 2;

    /* buildings first, the units stand out on them */
    for (const GameRecordUnitKind kind : {GAME_RECORD_UNIT_KIND_BUILDING, GAME_RECORD_UNIT_KIND_UNIT}) {
        for (const auto& [id, unit] : m_contents.state.units) {
            const int32_t type = unit.values[TURNRECORD_TYPE];
            const int32_t team = unit.values[TURNRECORD_TEAM];
            const int32_t x = unit.values[TURNRECORD_X];
            const int32_t y = unit.values[TURNRECORD_Y];

            if (GameRecordMenu_GetUnitKind(type) != kind || unit.values[TURNRECORD_INSIDE] != TURNRECORD_NONE ||
                team < 0 || team >= PLAYER_TEAM_MAX || x < 0 || y < 0 || x >= record->map_width ||
                y >= record->map_height || !IsVisible(team)) {
                continue;
            }

            const uint32_t flags = ResourceManager_GetUnit(static_cast<ResourceID>(type)).GetFlags();
            const int32_t cells = flags & BUILDING ? 2 : 1;
            const int32_t ulx = off_x + x * slot / longest;
            const int32_t uly = off_y + y * slot / longest;
            const int32_t size = std::max(2, cells * slot / longest);

            buf_fill(BufferAt(panel.ulx + inset + ulx, panel.uly + inset + uly), std::min(size, slot - ulx),
                     std::min(size, slot - uly), m_window->width, GameRecordMenu_TeamColors[team]);
        }
    }
}

void GameRecordMenu::DrawInfo() {
    const Rect& panel = GameRecordMenu_InfoPanel;
    const GameRecordSummary* record = GetSelected();
    const int32_t width = panel.lrx - panel.ulx - 11;

    FillPanel(panel, false);

    if (!record) {
        return;
    }

    std::vector<std::pair<std::string, int32_t>> lines;
    char text[200];

    if (record->is_valid && m_has_contents) {
        lines.emplace_back(record->map, COLOR_YELLOW);

        snprintf(text, sizeof(text), _(c0a6), record->map_width, record->map_height);
        lines.emplace_back(text, COLOR_GREEN);
        lines.emplace_back(record->date, COLOR_GREEN);

        snprintf(text, sizeof(text), _(df4d), m_contents.first_turn, record->last_turn);
        lines.emplace_back(text, COLOR_GREEN);

        const auto own_team = std::find_if(record->teams.begin(), record->teams.end(), [record](const auto& team) {
            return team.team == record->player && !team.is_computer;
        });

        if (!record->is_over) {
            lines.emplace_back(_(df50), COLOR_GREEN);

        } else if (own_team == record->teams.end()) {
            lines.emplace_back(_(df56), COLOR_GREEN);

        } else {
            lines.emplace_back(record->has_won ? _(df4e) : _(df9a), COLOR_YELLOW);
        }

        lines.emplace_back("M.A.X. Port " + record->version, COLOR_GREEN);
    }

    snprintf(text, sizeof(text), _(df54), static_cast<int32_t>((record->size + 1023) / 1024));
    lines.emplace_back(text, COLOR_GREEN);

    Text_SetFont(GNW_TEXT_FONT_5);

    int32_t uly = panel.uly + 6;

    for (const auto& [line, color] : lines) {
        DrawText(line, panel.ulx + 6, uly, width, color);
        uly += 16;
    }

    const char* hint = nullptr;

    if (!record->is_valid || !m_has_contents) {
        hint = _(df53);

    } else if (record->is_network) {
        hint = _(df5a);

    } else if (HasCheckBox() && !m_show_all && !record->is_over) {
        hint = _(df52);
    }

    const int32_t box_uly = panel.lry - GameRecordMenu_AllTeamsHeight;

    if (hint) {
        Text_TextBox(m_window->buffer, m_window->width, hint, ScaleX(panel.ulx + 6), ScaleY(uly + 8), width,
                     GameRecordMenu_ReplayButton.y - uly - 12, COLOR_YELLOW, false, false);
    }

    if (HasCheckBox()) {
        DrawCheckBox(panel.ulx + 6, box_uly + 3, m_show_all, COLOR_GREEN);
        DrawText(_(df59), panel.ulx + 6 + GameRecordMenu_MarkBoxWidth, box_uly + 3, width - GameRecordMenu_MarkBoxWidth,
                 COLOR_GREEN);
    }
}

void GameRecordMenu::DrawTeams() {
    const Rect& panel = GameRecordMenu_TeamPanel;
    const GameRecordSummary* record = GetSelected();

    FillPanel(panel, false);

    if (!record || !m_has_contents) {
        return;
    }

    struct Column {
        const char* title;
        int32_t ulx;
        int32_t width;
    };

    /* player, clan and the numbers */
    const Column columns[] = {{_(df4b), 14, 95},  {_(bda5), 111, 94},  {_(df57), 200, 38},
                              {_(df58), 240, 58}, {_(df4c), 300, 69}, {_(df55), 371, 32}};
    const auto clans = ResourceManager_GetClans();

    Text_SetFont(GNW_TEXT_FONT_5);

    for (size_t i = 0; i < std::size(columns); ++i) {
        DrawText(columns[i].title, panel.ulx + columns[i].ulx, panel.uly + 5, columns[i].width,
                 GameRecordMenu_FrameColor, i >= 2);
    }

    int32_t uly = panel.uly + 5 + GameRecordMenu_TeamRowHeight + 2;

    for (const GameRecordTeam& team : record->teams) {
        if (team.team < 0 || team.team >= PLAYER_TEAM_MAX || uly + GameRecordMenu_TeamRowHeight > panel.lry) {
            continue;
        }

        const bool is_visible = IsVisible(team.team);
        std::string name = team.is_computer ? _(d74f) : (team.name.empty() ? _(9ffa) : team.name);
        std::string clan;

        /* a computer player goes by its strategy, which is told with the rest */
        if (team.is_computer && is_visible && team.strategy > AI_STRATEGY_RANDOM && team.strategy < AI_STRATEGY_MAX) {
            name = ChoosePlayerMenu_GetStrategyName(team.strategy);
        }

        if (clans && team.clan > TEAM_CLAN_RANDOM && team.clan <= TEAM_CLAN_AXIS_INC) {
            clan = clans->GetName(ResourceManager_GetClanID(static_cast<TeamClanType>(team.clan)));
        }

        const auto number = [is_visible](int32_t value) { return is_visible ? std::to_string(value) : "-"; };
        const std::string cells[] = {name,
                                     clan.empty() ? "-" : clan,
                                     number(team.units),
                                     number(team.buildings),
                                     number(team.destroyed),
                                     number(team.lost)};

        buf_fill(BufferAt(panel.ulx + 4, uly), 7, 7, m_window->width, GameRecordMenu_TeamColors[team.team]);

        for (size_t i = 0; i < std::size(columns); ++i) {
            DrawText(cells[i], panel.ulx + columns[i].ulx, uly, columns[i].width,
                     team.team == record->player && !team.is_computer ? COLOR_YELLOW : COLOR_GREEN, i >= 2);
        }

        uly += GameRecordMenu_TeamRowHeight;
    }
}

void GameRecordMenu::Redraw() {
    DrawList();
    DrawMap();
    DrawInfo();
    DrawTeams();

    const bool has_record = GetSelected() != nullptr;

    m_buttons[GAME_RECORD_MENU_BUTTON_DELETE]->Enable(has_record, false);
    m_buttons[GAME_RECORD_MENU_BUTTON_MARK]->Enable(has_record, false);
    m_buttons[GAME_RECORD_MENU_BUTTON_ALL_TEAMS]->Enable(HasCheckBox(), false);
    m_buttons[GAME_RECORD_MENU_BUTTON_REPLAY]->Enable(CanReplay(), true);

    win_draw(m_window->id);
}

/* after a dialog: in a running game the map was drawn around it */
void GameRecordMenu::RestoreScreen() {
    CoverBackground();
    Redraw();
}

void GameRecordMenu::ReadSelected() {
    m_contents = GameRecordContents();
    m_has_contents = GetSelected() && m_records[m_selected].is_valid &&
                     GameRecordFolder_Read(m_records[m_selected], m_contents, GameRecordMenu_GetUnitKind);

    /* the choice holds for the record it was made for */
    if (const std::string name = GetSelected() ? GetSelected()->name : ""; name != m_read_name) {
        m_read_name = name;
        m_show_all = GetSelected() && GetSelected()->is_over;
    }
}

void GameRecordMenu::Refresh(const std::string& keep_name) {
    const int32_t old_selected = m_selected;

    m_records = GameRecordFolder_List(m_base);

    /* the record that was selected, or the one that took its place */
    m_selected = std::min(old_selected, GetCount() - 1);

    for (int32_t i = 0; i < GetCount(); ++i) {
        if (m_records[i].name == keep_name) {
            m_selected = i;
        }
    }

    std::erase_if(m_marked, [this](const std::string& name) {
        return std::none_of(m_records.begin(), m_records.end(),
                            [&name](const GameRecordSummary& record) { return record.name == name; });
    });

    const int32_t last_first_row = std::max(0, GetCount() - GameRecordMenu_ListRows);

    m_first_row = std::clamp(m_first_row, 0, last_first_row);

    if (m_selected >= 0) {
        m_first_row = std::clamp(m_first_row, std::max(0, m_selected - GameRecordMenu_ListRows + 1), m_selected);
    }

    ReadSelected();
    RestoreScreen();
}

void GameRecordMenu::Select(int32_t index) {
    if (m_records.empty()) {
        return;
    }

    index = std::clamp(index, 0, GetCount() - 1);
    m_first_row = std::clamp(m_first_row, std::max(0, index - GameRecordMenu_ListRows + 1), index);

    if (index != m_selected) {
        m_selected = index;
        ReadSelected();
    }

    Redraw();
}

void GameRecordMenu::ScrollList(int32_t rows) {
    const int32_t first_row = std::clamp(m_first_row + rows, 0, std::max(0, GetCount() - GameRecordMenu_ListRows));

    if (first_row != m_first_row) {
        m_first_row = first_row;
        Redraw();
    }
}

void GameRecordMenu::ToggleMark(int32_t index) {
    if (index < 0 || index >= GetCount()) {
        return;
    }

    const std::string& name = m_records[index].name;

    if (!m_marked.erase(name)) {
        m_marked.insert(name);
    }

    Redraw();
}

/* the marked records, or the selected one when none is marked, after a question */
void GameRecordMenu::Delete() {
    if (!GetSelected()) {
        return;
    }

    const std::string keep_name = GetSelected()->name;
    std::vector<std::filesystem::path> paths;
    std::string name;
    char question[300];

    for (const GameRecordSummary& record : m_records) {
        if (m_marked.empty() ? record.name == keep_name : m_marked.contains(record.name)) {
            paths.push_back(record.path);
            name = record.name;
        }
    }

    if (paths.size() == 1) {
        snprintf(question, sizeof(question), _(df49), name.c_str());

    } else {
        snprintf(question, sizeof(question), _(df4a), static_cast<int32_t>(paths.size()));
    }

    std::string errors;

    if (OKCancelMenu_Menu(question)) {
        for (const auto& path : paths) {
            std::string error;

            if (GameRecordFolder_Delete(m_base, path, error)) {
                SDL_Log("Game records: deleted %s", path.string().c_str());

            } else {
                SDL_Log("Game records: %s", error.c_str());

                errors += error + "\n";
            }
        }

        m_marked.clear();
    }

    Refresh(keep_name);

    if (!errors.empty()) {
        DialogMenu_Menu(errors.c_str());
        RestoreScreen();
    }
}

/* \return true when the player wants to play on from a turn of the record */
bool GameRecordMenu::Replay(SaveFileInfo& restart) {
    if (CanReplay()) {
        if (ReplayMenu_Menu(m_records[m_selected].path, m_show_all, &restart)) {
            return true;
        }

        RestoreScreen();
    }

    return false;
}

/* the folder of the records in the file manager of the system */
void GameRecordMenu::OpenFolder() {
    std::error_code ec;

    std::filesystem::create_directories(m_base, ec);

    std::string path = std::filesystem::absolute(m_base, ec).generic_string();

    if (path.empty() || path.front() != '/') {
        path.insert(path.begin(), '/');
    }

    const std::string url = "file://" + path;

    if (!SDL_OpenURL(url.c_str())) {
        char text[600];

        snprintf(text, sizeof(text), _(e28c), m_base.string().c_str());
        SDL_Log("Game records: %s: %s", url.c_str(), SDL_GetError());

        DialogMenu_Menu(text);
        RestoreScreen();
    }
}

bool GameRecordMenu::Run(SaveFileInfo& restart) {
    bool is_restarted = false;
    bool event_release = false;
    bool exit_loop = false;

    MouseWheel_Reset();

    while (!exit_loop) {
        const int32_t key = get_input();

        if (const int32_t notches = MouseWheel_TakeNotches(); notches != 0) {
            const Rect& list = GameRecordMenu_ListPanel;

            if (MouseWheel_IsOver(ScaleX(list.ulx), ScaleY(list.uly), list.lrx - list.ulx + 1,
                                  list.lry - list.uly + 1)) {
                ScrollList(-notches * 3);
            }
        }

        if (key <= 0) {
            continue;
        }

        if (key >= GNW_INPUT_PRESS && key < GNW_INPUT_PRESS + GAME_RECORD_MENU_BUTTON_COUNT) {
            if (!event_release) {
                m_buttons[key - GNW_INPUT_PRESS]->PlaySound();
            }

            event_release = true;

            continue;
        }

        event_release = false;

        switch (key) {
            case GNW_KB_KEY_UP:
            case 1000 + GAME_RECORD_MENU_BUTTON_UP: {
                Select(m_selected - 1);
            } break;

            case GNW_KB_KEY_DOWN:
            case 1000 + GAME_RECORD_MENU_BUTTON_DOWN: {
                Select(m_selected + 1);
            } break;

            case GNW_KB_KEY_PAGEUP: {
                Select(m_selected - GameRecordMenu_ListRows);
            } break;

            case GNW_KB_KEY_PAGEDOWN: {
                Select(m_selected + GameRecordMenu_ListRows);
            } break;

            case GNW_KB_KEY_HOME: {
                Select(0);
            } break;

            case GNW_KB_KEY_END: {
                Select(GetCount() - 1);
            } break;

            case GNW_KB_KEY_ESCAPE:
            case GNW_KB_KEY_RETURN:
            case 1000 + GAME_RECORD_MENU_BUTTON_CLOSE: {
                exit_loop = true;
            } break;

            case ' ':
            case 1000 + GAME_RECORD_MENU_BUTTON_MARK: {
                ToggleMark(m_selected);
            } break;

            case 'a':
            case 'A':
            case 1000 + GAME_RECORD_MENU_BUTTON_ALL_TEAMS: {
                if (HasCheckBox()) {
                    m_show_all = !m_show_all;
                    Redraw();
                }
            } break;

            case GNW_KB_KEY_DELETE:
            case 1000 + GAME_RECORD_MENU_BUTTON_DELETE: {
                Delete();
            } break;

            case GNW_KB_KEY_SHIFT_DIVIDE:
            case 1000 + GAME_RECORD_MENU_BUTTON_HELP: {
                HelpMenu_Menu("GAME_RECORDS_SETUP", WINDOW_MAIN_WINDOW);
                RestoreScreen();
            } break;

            case 'r':
            case 'R':
            case 1000 + GAME_RECORD_MENU_BUTTON_REPLAY: {
                is_restarted = Replay(restart);
                exit_loop = is_restarted;
            } break;

            case 1000 + GAME_RECORD_MENU_BUTTON_FOLDER: {
                OpenFolder();
            } break;

            default: {
                const int32_t index = m_first_row + key - (1000 + GAME_RECORD_MENU_BUTTON_ROW_0);

                if (key >= 1000 + GAME_RECORD_MENU_BUTTON_ROW_0 && key < 1000 + GAME_RECORD_MENU_BUTTON_COUNT &&
                    index < GetCount()) {
                    int32_t mouse_x;
                    int32_t mouse_y;

                    mouse_get_position(&mouse_x, &mouse_y);

                    /* a click on the mark box marks the record, elsewhere on the row it selects it */
                    if (mouse_x < ScaleX(GameRecordMenu_ListPanel.ulx + 4 + GameRecordMenu_MarkBoxWidth)) {
                        ToggleMark(index);

                    } else {
                        Select(index);
                    }
                }
            } break;
        }
    }

    return is_restarted;
}

bool GameRecordMenu_Menu(SaveFileInfo& restart) {
    GameRecordMenu menu;

    return menu.Run(restart);
}
