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

#include "bugreport.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "access.hpp"
#include "aidifficulty.hpp"
#include "autoplay.hpp"
#include "bugreportfolder.hpp"
#include "button.hpp"
#include "cursor.hpp"
#include "crash_reporter.hpp"
#include "custommaps.hpp"
#include "dialogmenu.hpp"
#include "enums.hpp"
#include "game_manager.hpp"
#include "gfx.hpp"
#include "grbuf.h"
#include "hash.hpp"
#include "input.h"
#include "menu.hpp"
#include "message_manager.hpp"
#include "mission.hpp"
#include "missionmanager.hpp"
#include "mouseevent.hpp"
#include "remote.hpp"
#include "resource_manager.hpp"
#include "saveload.hpp"
#include "saveloadmenu.hpp"
#include "savequeue.hpp"
#include "settings.hpp"
#include "sound_manager.hpp"
#include "svga.h"
#include "text.h"
#include "text.hpp"
#include "textedit.hpp"
#include "unitdump.hpp"
#include "unitinfo.hpp"
#include "units_manager.hpp"
#include "version.hpp"
#include "window.hpp"
#include "window_manager.hpp"

/* A unit or a square that the player marked for the report (item 279). */
struct BugReportMark {
    SmartPointer<UnitInfo> unit;
    Point square;
};

/* "M.A.X. Port v0.7.2 Revision ...", the same in a bug report and in one made from a crash */
static std::string BugReport_GetVersionText() {
    return "M.A.X. Port " GAME_VERSION_STRING
#if defined(GAME_VERSION_REVISION)
           " Revision " GAME_VERSION_REVISION
#endif /* defined(GAME_VERSION_REVISION) */
        ;
}

static const char* BugReport_GetPlayModeName() {
    switch (GameManager_PlayMode) {
        case PLAY_MODE_TURN_BASED:
            return "turn based";

        case PLAY_MODE_SIMULTANEOUS_MOVES:
            return "simultaneous moves";

        default:
            return "unknown";
    }
}

static const char* BugReport_GetDifficultyName(int32_t opponent) {
    switch (opponent) {
        case OPPONENT_TYPE_CLUELESS:
            return "Clueless";

        case OPPONENT_TYPE_APPRENTICE:
            return "Apprentice";

        case OPPONENT_TYPE_AVERAGE:
            return "Average";

        case OPPONENT_TYPE_EXPERT:
            return "Expert";

        case OPPONENT_TYPE_MASTER:
            return "Master";

        case OPPONENT_TYPE_GOD:
            return "God";

        default:
            return "unknown";
    }
}

static std::string BugReport_GetTeamsText() {
    const auto team_names = menu_get_team_names();
    std::string text;

    for (int32_t team = PLAYER_TEAM_RED; team < PLAYER_TEAM_ALIEN; ++team) {
        const auto& info = UnitsManager_TeamInfo[team];
        std::string type;

        switch (info.team_type) {
            case TEAM_TYPE_NONE:
                continue;

            case TEAM_TYPE_PLAYER:
                type = "human";
                break;

            case TEAM_TYPE_COMPUTER: {
                const int32_t level = AiDifficulty_GetLevel(team);
                const int32_t cheating = AiDifficulty_GetCheating(team);

                type = std::format("computer, difficulty {} ({}), cheating {}{}", BugReport_GetDifficultyName(level),
                                   level, cheating, cheating == AI_DIFFICULTY_CHEATING_BY_LEVEL ? " (by level)" : "");
            } break;

            case TEAM_TYPE_REMOTE:
                type = "human (remote)";
                break;

            case TEAM_TYPE_ELIMINATED:
                type = "eliminated";
                break;

            default:
                type = std::format("type {}", static_cast<int32_t>(info.team_type));
                break;
        }

        text += std::format("  {} (team {}): {}{}{}\n", team_names[team], team, type,
                            team == GameManager_PlayerTeam ? ", this player" : "",
                            info.finished_turn ? ", turn finished" : "");
    }

    return text;
}

static std::string BugReport_GetUnitText() {
    const UnitInfo* const unit = GameManager_SelectedUnit.Get();

    if (!unit) {
        return "none";
    }

    return std::format("{} id {} team {} at grid square {},{} (the game shows {},{})",
                       ResourceManager_ResourceIdList[unit->GetUnitType()], unit->GetId(), unit->team, unit->grid_x,
                       unit->grid_y, unit->grid_x + 1, unit->grid_y + 1);
}

static std::string BugReport_GetMouseText() {
    const Point mouse = GameManager_MousePosition;

    if (mouse.x < 0 || mouse.y < 0 || mouse.x >= ResourceManager_MapSize.x || mouse.y >= ResourceManager_MapSize.y) {
        return "not on the map";
    }

    return std::format("grid square {},{} (the game shows {},{})", mouse.x, mouse.y, mouse.x + 1, mouse.y + 1);
}

/* the file name of save slot 10 for this kind of game (custom games .dta, hot seat games .hot, ...) */
static std::string BugReport_GetLoadName() {
    const auto mission = ResourceManager_GetMissionManager()->GetMission();

    return SaveLoad_GetSaveFileName(mission ? mission->GetCategory() : MISSION_CATEGORY_CUSTOM, 10);
}

/* "TANK id 26 team 0 at grid square 14,77 (the game shows 15,78), hits 24/24, order 1 state 1" */
static std::string BugReport_DescribeUnit(const UnitInfo* unit) {
    char name[100];

    unit->GetDisplayName(name, sizeof(name));

    return std::format("{} \"{}\" id {} team {} at grid square {},{} (the game shows {},{}), hits {}/{}, order {} state {}",
                       ResourceManager_ResourceIdList[unit->GetUnitType()], name, unit->GetId(), unit->team,
                       unit->grid_x, unit->grid_y, unit->grid_x + 1, unit->grid_y + 1, unit->hits,
                       unit->GetBaseValues() ? unit->GetBaseValues()->GetAttribute(ATTRIB_HITS) : 0,
                       static_cast<int32_t>(unit->GetOrder()), static_cast<int32_t>(unit->GetOrderState()));
}

static std::string BugReport_GetMarksText(const std::vector<BugReportMark>& marks) {
    std::string units;
    std::string points;

    for (const auto& mark : marks) {
        if (mark.unit) {
            units += "  " + BugReport_DescribeUnit(mark.unit.Get()) + "\n";

            continue;
        }

        std::string line = std::format("  grid square {},{} (the game shows {},{})", mark.square.x, mark.square.y,
                                       mark.square.x + 1, mark.square.y + 1);
        std::string there;

        if (const auto list = Hash_MapHash[mark.square]) {
            for (auto it = list->Begin(), it_end = list->End(); it != it_end; ++it) {
                there += std::format("{}{} id {} team {}", there.empty() ? "" : ", ",
                                     ResourceManager_ResourceIdList[(*it).GetUnitType()], (*it).GetId(), (*it).team);
            }
        }

        points += line + (there.empty() ? ", nothing there" : ", units there: " + there) + "\n";
    }

    std::string text;

    if (!units.empty()) {
        text += "Units of interest:\n" + units;
    }

    if (!points.empty()) {
        text += "Points of interest:\n" + points;
    }

    return text;
}

static std::string BugReport_GetInfoText(const std::string& number, const std::string& save_text,
                                         const std::vector<BugReportMark>& marks) {
    const int32_t world = ResourceManager_GetSettings()->GetNumericValue("world");
    const std::time_t now = std::time(nullptr);
    char date[64]{};

    std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&now));

    const std::string version = BugReport_GetVersionText();

    /* what a turn that does not end waits for (bug report 013) */
    const std::string end_turn_wait = GameManager_DescribeEndTurnWait();
    const std::string save_wait = SaveQueue_DescribeWait();
    const std::string task_events = Access_DescribeTaskEvents(8);

    return std::format(
        "Bug report {}\n"
        "Game version: {}\n"
        "Date and time: {}\n"
        "Turn: {}\n"
        "Map: {} (world {})\n"
        "Map size: {} x {}\n"
        "Play mode: {}{}\n"
        "Active team: {}\n"
        "Game state: {}{}\n"
        "A save would wait for: {}\n"
        "Units the end of the turn waits for: {}\n"
        "Teams:\n{}"
        "Selected unit: {}\n"
        "Mouse position: {}\n"
        "{}"
        "Game file: {}\n"
        "To load it: Load Game, Bug reports, select the report and Load; or copy game.dta to the save folder as {} and "
        "load that slot\n",
        number, version, date, GameManager_TurnCounter, CustomMaps_GetWorldTitle(world), world,
        ResourceManager_MapSize.x, ResourceManager_MapSize.y, BugReport_GetPlayModeName(),
        Remote_IsNetworkGame ? ", network game" : "", GameManager_ActiveTurnTeam,
        static_cast<int32_t>(GameManager_GameState), end_turn_wait.empty() ? "" : ", end of turn: " + end_turn_wait,
        save_wait.empty() ? "nothing" : save_wait, task_events.empty() ? "none" : task_events, BugReport_GetTeamsText(),
        BugReport_GetUnitText(), BugReport_GetMouseText(), BugReport_GetMarksText(marks), save_text,
        BugReport_GetLoadName());
}

/* the description at the end of info.txt, the line before it is the one that the viewer and David look for */
static std::string BugReport_GetDescriptionText(const std::string& description) {
    return std::format("\n{}\n{}\n", BugReportFolder_DescriptionLine, description);
}

/* copies a file of the game folder if it exists; a file that cannot be copied is noted in \p notes */
static void BugReport_CopyLog(const std::filesystem::path& folder, const char* name, std::string& notes) {
    const auto source = (ResourceManager_FilePathGamePref / name).lexically_normal();
    std::error_code ec;

    if (!std::filesystem::exists(source, ec)) {
        return;
    }

    std::filesystem::copy_file(source, folder / name, std::filesystem::copy_options::overwrite_existing, ec);

    if (ec) {
        notes += std::format("{} was not copied: {}\n", name, ec.message());
    }
}

/* a modeless message box with the text of the language entry \p format, which has %s for \p first and \p second */
static void BugReport_ShowMessage(const char* format, const char* first, const char* second,
                                  const MessageBoxStyle style) {
    char text[1024];

    snprintf(text, sizeof(text), format, first, second ? second : "");

    MessageManager_DrawMessage(text, style, MESSAGE_BOX_MODELESS);
}

/* the map in its window as the bug report key found it: the marks are drawn on a copy of it (item 279) */
class BugReportMarking {
    WindowInfo* m_window;
    std::vector<uint8_t> m_saved;
    std::vector<BugReportMark>& m_marks;
    std::string m_prompt;

    [[nodiscard]] int32_t GetWidth() const { return WindowManager_MapWidth; }
    [[nodiscard]] int32_t GetHeight() const { return WindowManager_MapHeight; }

    void Restore() {
        for (int32_t y = 0; y < GetHeight(); ++y) {
            std::copy_n(&m_saved[static_cast<size_t>(y) * GetWidth()], GetWidth(),
                        &m_window->buffer[static_cast<size_t>(y) * m_window->width]);
        }
    }

    /* a frame \p thickness pixels wide inside the map pixels \p ulx .. \p lrx, clipped to the map window */
    void DrawFrame(int32_t ulx, int32_t uly, int32_t lrx, int32_t lry, int32_t thickness, int32_t color) {
        for (int32_t y = std::max(0, uly); y <= std::min(GetHeight() - 1, lry); ++y) {
            uint8_t* line = &m_window->buffer[static_cast<size_t>(y) * m_window->width];
            const bool is_edge_row = y < uly + thickness || y > lry - thickness;

            for (int32_t x = std::max(0, ulx); x <= std::min(GetWidth() - 1, lrx); ++x) {
                if (is_edge_row || x < ulx + thickness || x > lrx - thickness) {
                    line[x] = static_cast<uint8_t>(color);
                }
            }
        }
    }

    /* the window pixels of the grid squares \p bounds (lower right exclusive) */
    void DrawSquares(const Rect& bounds, int32_t color, bool cross) {
        const auto to_x = [](int32_t grid) {
            return ((grid * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUlx;
        };
        const auto to_y = [](int32_t grid) {
            return ((grid * GFX_MAP_TILE_SIZE * GFX_SCALE_DENOMINATOR) / Gfx_MapScalingFactor) - Gfx_MapWindowUly;
        };
        const int32_t ulx = to_x(bounds.ulx);
        const int32_t uly = to_y(bounds.uly);
        const int32_t lrx = to_x(bounds.lrx) - 1;
        const int32_t lry = to_y(bounds.lry) - 1;
        const int32_t thickness = std::max(2, (lrx - ulx) / 16);

        DrawFrame(ulx, uly, lrx, lry, thickness, color);

        if (cross) {
            const int32_t size = (lrx - ulx) / 4;
            const int32_t middle_x = (ulx + lrx) / 2;
            const int32_t middle_y = (uly + lry) / 2;

            DrawFrame(middle_x - size, middle_y - thickness / 2, middle_x + size, middle_y + thickness / 2, thickness,
                      color);
            DrawFrame(middle_x - thickness / 2, middle_y - size, middle_x + thickness / 2, middle_y + size, thickness,
                      color);
        }
    }

    void DrawMarks() {
        for (const auto& mark : m_marks) {
            if (mark.unit) {
                DrawSquares(Access_GetUnitBounds(mark.unit.Get()), COLOR_YELLOW, false);

            } else {
                DrawSquares({mark.square.x, mark.square.y, mark.square.x + 1, mark.square.y + 1}, COLOR_RED, true);
            }
        }
    }

    void DrawPrompt() {
        Text_SetFont(GNW_TEXT_FONT_5);

        const int32_t width = GetWidth() - 16;
        const auto lines = BugReportFolder_WrapText(m_prompt, width,
                                                    [](const std::string& line) { return Text_GetWidth(line.c_str()); });
        const int32_t row_height = Text_GetHeight() + 2;
        const int32_t height = static_cast<int32_t>(lines.size()) * row_height + 8;

        buf_fill(m_window->buffer, GetWidth(), std::min(height, GetHeight()), m_window->width, COLOR_BLACK);

        for (size_t i = 0; i < lines.size(); ++i) {
            Text_Blit(&m_window->buffer[(4 + static_cast<int32_t>(i) * row_height) * m_window->width + 8],
                      lines[i].c_str(), width, m_window->width, COLOR_YELLOW);
        }
    }

    void Show(bool with_prompt) {
        Restore();
        DrawMarks();

        if (with_prompt) {
            DrawPrompt();
        }

        win_draw_rect(m_window->id, &m_window->window);
    }

    void Toggle(int32_t grid_x, int32_t grid_y, bool square_only) {
        if (grid_x < 0 || grid_y < 0 || grid_x >= ResourceManager_MapSize.x || grid_y >= ResourceManager_MapSize.y) {
            return;
        }

        UnitInfo* unit = nullptr;

        if (!square_only) {
            unit = Access_GetCellTeamUnit(GameManager_SelectedUnit.Get(), grid_x, grid_y, GameManager_PlayerTeam);

            if (!unit) {
                unit = Access_GetEnemyUnit(GameManager_PlayerTeam, grid_x, grid_y, SELECTABLE);
            }
        }

        const auto found = std::find_if(m_marks.begin(), m_marks.end(), [&](const BugReportMark& mark) {
            return unit ? mark.unit.Get() == unit : !mark.unit && mark.square == Point(grid_x, grid_y);
        });

        if (found != m_marks.end()) {
            m_marks.erase(found);

        } else if (unit) {
            m_marks.push_back({SmartPointer<UnitInfo>(unit), Point(unit->grid_x, unit->grid_y)});

        } else {
            m_marks.push_back({nullptr, Point(grid_x, grid_y)});
        }

        ResourceManager_GetSoundManager().PlaySfx(KCARG0);
    }

public:
    BugReportMarking(std::vector<BugReportMark>& marks, const std::string& number)
        : m_window(WindowManager_GetWindow(WINDOW_MAIN_MAP)), m_marks(marks) {
        char text[600];

        snprintf(text, sizeof(text), _(e28e), number.c_str());
        m_prompt = text;

        m_saved.resize(static_cast<size_t>(GetWidth()) * GetHeight());

        for (int32_t y = 0; y < GetHeight(); ++y) {
            std::copy_n(&m_window->buffer[static_cast<size_t>(y) * m_window->width], GetWidth(),
                        &m_saved[static_cast<size_t>(y) * GetWidth()]);
        }
    }

    ~BugReportMarking() {
        Restore();
        win_draw_rect(m_window->id, &m_window->window);
        GameManager_UpdateDrawBounds();
    }

    /* true when the player goes on to the description, false when the report is cancelled */
    bool Run() {
        bool result = false;
        bool done = false;

        Cursor_SetCursor(CURSOR_HAND);
        MouseEvent::Clear();
        Show(true);

        while (!done) {
            const int32_t key = get_input();
            MouseEvent mouse_event;

            if (key == GNW_KB_KEY_ESCAPE) {
                done = true;

            } else if (key == GNW_KB_KEY_RETURN || key == GNW_KB_KEY_KP_ENTER) {
                result = true;
                done = true;
            }

            while (!done && MouseEvent::PopFront(mouse_event)) {
                if (!(mouse_event.buttons & MOUSE_PRESS_LEFT)) {
                    continue;
                }

                const Rect& bounds = m_window->window;

                if (mouse_event.point.x < bounds.ulx || mouse_event.point.x > bounds.lrx ||
                    mouse_event.point.y < bounds.uly || mouse_event.point.y > bounds.lry) {
                    continue;
                }

                const int32_t grid_x = ((((mouse_event.point.x - bounds.ulx) * Gfx_MapScalingFactor) /
                                         GFX_SCALE_DENOMINATOR) +
                                        GameManager_MapWindowDrawBounds.ulx) /
                                       GFX_MAP_TILE_SIZE;
                const int32_t grid_y = ((((mouse_event.point.y - bounds.uly) * Gfx_MapScalingFactor) /
                                         GFX_SCALE_DENOMINATOR) +
                                        GameManager_MapWindowDrawBounds.uly) /
                                       GFX_MAP_TILE_SIZE;

                Toggle(grid_x, grid_y, input_is_shift_pressed());
                Show(true);
            }
        }

        MouseEvent::Clear();

        return result;
    }

    /* the map with the marks and without the prompt, as a second picture of the report */
    bool Capture(const std::filesystem::path& path) {
        Show(false);

        return Svga_CaptureScreen(path.string().c_str());
    }
};

/* The description of a bug report, typed on up to BugReport_DescriptionLines lines (item 279). */
static constexpr int32_t BugReport_DescriptionLines{5};
static constexpr int32_t BugReport_DescriptionUlx{30};
static constexpr int32_t BugReport_DescriptionUly{62};
static constexpr int32_t BugReport_DescriptionWidth{245};
static constexpr int32_t BugReport_DescriptionRowHeight{22};
static constexpr int32_t BugReport_DescriptionLineKey{2000};

class BugReportDescriptionDialog : public Window {
    WindowInfo m_window;
    Button* m_button_ok{nullptr};
    Button* m_button_cancel{nullptr};
    Button* m_line_buttons[BugReport_DescriptionLines]{};
    TextEdit* m_edits[BugReport_DescriptionLines]{};
    char m_buffers[BugReport_DescriptionLines][120]{};
    /* the line goes on from the one before it (it was wrapped), the two are one sentence */
    bool m_continued[BugReport_DescriptionLines]{};
    int32_t m_line{0};

    void Focus(int32_t line, bool at_start = false) {
        line = std::clamp(line, 0, BugReport_DescriptionLines - 1);

        m_edits[m_line]->LeaveTextEditField();
        m_line = line;
        m_edits[m_line]->EnterTextEditField();

        /* the cursor goes to the end of the line (or its start) and typing adds to the text */
        m_edits[m_line]->ProcessKeyPress(at_start ? GNW_KB_KEY_HOME : GNW_KB_KEY_END);
    }

    /* a line that is full goes on on the next one, with the word that was being typed */
    void WrapLine() {
        if (m_line >= BugReport_DescriptionLines - 1) {
            return;
        }

        Text_SetFont(GNW_TEXT_FONT_5);

        std::string text = m_edits[m_line]->GetEditedText();

        if (Text_GetWidth(text.c_str()) + Text_GetWidth("W|") < BugReport_DescriptionWidth ||
            std::string(m_edits[m_line + 1]->GetEditedText()).size() > 0) {
            return;
        }

        const auto space = text.rfind(' ');
        std::string rest;

        if (space != std::string::npos && space + 1 < text.size()) {
            rest = text.substr(space + 1);
            text.erase(space);
        }

        m_edits[m_line]->SetEditedText(text.c_str());
        m_edits[m_line]->DrawFullText();
        m_edits[m_line + 1]->SetEditedText(rest.c_str());
        m_edits[m_line + 1]->DrawFullText();
        m_continued[m_line + 1] = true;

        Focus(m_line + 1);
    }

public:
    BugReportDescriptionDialog() : Window(HELPFRAM, GameManager_GetDialogWindowCenterMode()) {
        Cursor_SetCursor(CURSOR_HAND);
        Text_SetFont(GNW_TEXT_FONT_5);
        SetFlags(WINDOW_MODAL);
        Add();
        FillWindowInfo(&m_window);

        Text_TextBox(m_window.buffer, m_window.width, _(e28f), 20, 14, 265, 42, 0xA2, true, true);

        draw_box(m_window.buffer, m_window.width, BugReport_DescriptionUlx - 4, BugReport_DescriptionUly - 4,
                 BugReport_DescriptionUlx + BugReport_DescriptionWidth + 3,
                 BugReport_DescriptionUly + BugReport_DescriptionLines * BugReport_DescriptionRowHeight, 0xA2);

        for (int32_t line = 0; line < BugReport_DescriptionLines; ++line) {
            const int32_t uly = BugReport_DescriptionUly + line * BugReport_DescriptionRowHeight;

            m_edits[line] = new (std::nothrow) TextEdit(&m_window, m_buffers[line], sizeof(m_buffers[line]) - 1,
                                                        BugReport_DescriptionUlx, uly, BugReport_DescriptionWidth,
                                                        BugReport_DescriptionRowHeight, 0xA2, GNW_TEXT_FONT_5);
            m_edits[line]->LoadBgImage();
            m_edits[line]->SetMode(TEXTEDIT_MODE_STR);

            /* a click on a line types there */
            m_line_buttons[line] = new (std::nothrow)
                Button(BugReport_DescriptionUlx, uly, BugReport_DescriptionWidth, BugReport_DescriptionRowHeight - 2);
            m_line_buttons[line]->SetRValue(BugReport_DescriptionLineKey + line);
            m_line_buttons[line]->SetPValue(GNW_INPUT_PRESS + BugReport_DescriptionLineKey + line);
            m_line_buttons[line]->RegisterButton(m_window.id);
        }

        m_button_ok = new (std::nothrow) Button(HELPOK_U, HELPOK_D, 70, 193);
        m_button_ok->SetCaption(_(ae0b), 2, 2);
        m_button_ok->SetRValue(GNW_KB_KEY_KP_ENTER);
        m_button_ok->SetPValue(GNW_INPUT_PRESS + GNW_KB_KEY_KP_ENTER);
        m_button_ok->SetSfx(NDONE0);
        m_button_ok->RegisterButton(m_window.id);

        m_button_cancel = new (std::nothrow) Button(HELPOK_U, HELPOK_D, 170, 193);
        m_button_cancel->SetCaption(_(1976), 2, 2);
        m_button_cancel->SetRValue(GNW_KB_KEY_ESCAPE);
        m_button_cancel->SetPValue(GNW_INPUT_PRESS + GNW_KB_KEY_ESCAPE);
        m_button_cancel->SetSfx(NCANC0);
        m_button_cancel->RegisterButton(m_window.id);

        m_edits[0]->EnterTextEditField();

        win_draw(m_window.id);
    }

    ~BugReportDescriptionDialog() {
        for (auto& edit : m_edits) {
            if (edit) {
                edit->LeaveTextEditField();
                delete edit;
            }
        }

        for (auto& button : m_line_buttons) {
            delete button;
        }

        delete m_button_ok;
        delete m_button_cancel;
    }

    /* true with the text in \p description, false when the report is cancelled */
    bool Run(std::string& description) {
        bool accepted = false;
        bool done = false;

        while (!done) {
            const int32_t key = get_input();

            if (key == GNW_KB_KEY_KP_ENTER) {
                accepted = true;
                done = true;

            } else if (key == GNW_KB_KEY_ESCAPE) {
                done = true;

            } else if (key == GNW_KB_KEY_RETURN || key == GNW_KB_KEY_TAB || key == GNW_KB_KEY_DOWN) {
                /* Enter on the last line ends the description, as OK does */
                if (key == GNW_KB_KEY_RETURN && m_line == BugReport_DescriptionLines - 1) {
                    accepted = true;
                    done = true;

                } else {
                    Focus(m_line + 1);
                }

            } else if (key == GNW_KB_KEY_UP) {
                Focus(m_line - 1);

            } else if (key == GNW_KB_KEY_BACKSPACE && m_line > 0 &&
                       std::string(m_edits[m_line]->GetEditedText()).empty()) {
                Focus(m_line - 1);

            } else if (key >= BugReport_DescriptionLineKey &&
                       key < BugReport_DescriptionLineKey + BugReport_DescriptionLines) {
                Focus(key - BugReport_DescriptionLineKey);

            } else if (key > 0 && key < GNW_INPUT_PRESS) {
                m_edits[m_line]->ProcessKeyPress(key);
            }

            if (!done) {
                WrapLine();
            }
        }

        if (!accepted) {
            return false;
        }

        std::vector<std::string> lines;

        for (auto& edit : m_edits) {
            lines.emplace_back(edit->GetEditedText());
        }

        while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) {
            lines.pop_back();
        }

        description.clear();

        for (size_t line = 0; line < lines.size(); ++line) {
            if (line > 0) {
                description += m_continued[line] ? " " : "\n";
            }

            description += lines[line];
        }

        return true;
    }
};

/* the key pauses the game for marks and a description, unless that is switched off; not in network games, where the
 * other computers go on
 */
static bool BugReport_IsInteractive() {
    const auto settings = ResourceManager_GetSettings();

    return !Remote_IsNetworkGame && !Autoplay_IsOn() && settings &&
           settings->GetNumericValue("bug_report_marking", 1) != 0;
}

/* on the map, also while the computer players play (the save waits for the player's turn then) */
bool BugReport_IsAvailable() {
    return GameManager_GameState == GAME_STATE_8_IN_GAME || GameManager_GameState == GAME_STATE_9_END_TURN;
}

void BugReport_Create(bool interactive) {
    std::filesystem::path folder;
    std::string error;
    const auto base = (ResourceManager_FilePathGamePref / "bugreports").lexically_normal();
    const int32_t number = BugReportFolder_Create(base, folder, error);

    if (number == 0) {
        SDL_Log("Bug report: %s", error.c_str());

        BugReport_ShowMessage(_(de19), error.c_str(), nullptr, MESSAGE_BOX_WARNING);

        return;
    }

    const std::string number_text = BugReportFolder_FormatNumber(number);
    std::string notes;

    /* the screen first, before any message box */
    if (!Svga_CaptureScreen((folder / "screen.bmp").string().c_str())) {
        notes += "screen.bmp was not written.\n";
    }

    /* the game stands still while the player marks units and squares and describes the bug (item 279) */
    std::vector<BugReportMark> marks;
    std::string description;

    if (interactive && BugReport_IsInteractive()) {
        bool go_on;

        {
            BugReportMarking marking(marks, number_text);

            go_on = marking.Run();

            if (go_on && !marks.empty() && !marking.Capture(folder / "marks.bmp")) {
                notes += "marks.bmp was not written.\n";
            }
        }

        if (go_on) {
            BugReportDescriptionDialog dialog;

            go_on = dialog.Run(description);
        }

        GameManager_ProcessTick(true);

        if (!go_on) {
            std::error_code ec;

            std::filesystem::remove_all(folder, ec);

            SDL_Log("Bug report %s cancelled.", number_text.c_str());

            MessageManager_DrawMessage(_(e290), MESSAGE_BOX_INFO, MESSAGE_BOX_MODELESS);

            return;
        }
    }

    std::string save_text;

    if (Remote_IsNetworkGame) {
        save_text = "not saved, a network game";

    } else if (!GameManager_IsMainMenuEnabled) {
        save_text = "not saved, the computer players were playing (press the key again in your turn for a save)";

    } else {
        /* the save is written at once, also when the units are busy, which a bug may well be about */
        const bool is_safe = SaveQueue_IsSafeToSave();
        const std::string file_name = std::format("bugreports/{}/game.dta", number_text);

        SaveLoadMenu_Save(file_name.c_str(), std::format("Bug report {}", number_text).c_str(), false);

        std::error_code ec;

        if (std::filesystem::exists(folder / "game.dta", ec)) {
            save_text = is_safe ? "game.dta" : "game.dta (saved while computer players or units were busy)";

        } else {
            save_text = "game.dta was not written";
            notes += "game.dta was not written.\n";
        }
    }

    /* stdout.txt writes every line through (unit buffered) and ai_log.txt flushes every entry, both can be copied as
     * they are
     */
    for (const char* name : {"stdout.txt", "ai_log.txt", "ai_log.prev.txt", "settings.json"}) {
        BugReport_CopyLog(folder, name, notes);
    }

    /* item 291: every unit on the map, to read the report without loading its save */
    if (!UnitDump_Write(folder / "units.csv")) {
        notes += "units.csv was not written.\n";
    }

    {
        std::ofstream info(folder / "info.txt", std::ios::binary | std::ios::trunc);

        info << BugReport_GetInfoText(number_text, save_text, marks) << notes
             << BugReport_GetDescriptionText(description);

        if (!info.good()) {
            error = (folder / "info.txt").string() + ": write error";
        }
    }

    SDL_Log("Bug report %s written to %s", number_text.c_str(), folder.string().c_str());

    if (error.empty()) {
        BugReport_ShowMessage(_(de18), number_text.c_str(), folder.string().c_str(), MESSAGE_BOX_INFO);

    } else {
        BugReport_ShowMessage(_(de19), error.c_str(), nullptr, MESSAGE_BOX_WARNING);
    }
}

void BugReport_CheckCrashOnStartup() {
    static bool checked = false;

    if (checked || Autoplay_IsOn()) {
        return;
    }

    checked = true;

    const auto settings = ResourceManager_GetSettings();

    if (!settings || !settings->GetNumericValue("crash_report_prompt", 1)) {
        return;
    }

    const auto crashes_dir = (ResourceManager_FilePathGamePref / "crashes").lexically_normal();
    std::error_code ec;

    if (!std::filesystem::exists(crashes_dir, ec) || !std::filesystem::is_directory(crashes_dir, ec)) {
        return;
    }

    std::filesystem::path newest_path;
    std::string newest_name;
    const auto current_report = CrashReporter_GetReportPath().lexically_normal();

    for (const auto& entry : std::filesystem::directory_iterator(crashes_dir, ec)) {
        if (ec) {
            break;
        }

        if (!entry.is_regular_file(ec) || ec) {
            ec.clear();
            continue;
        }

        const auto path = entry.path().lexically_normal();

        if (path == current_report || path.extension() != ".txt") {
            continue;
        }

        const std::string name = path.filename().string();

        if (newest_name.empty() || name > newest_name) {
            newest_name = name;
            newest_path = path;
        }
    }

    if (newest_name.empty()) {
        return;
    }

    const std::string last_seen = settings->GetStringValue("last_seen_crash", "");

    if (!last_seen.empty() && newest_name <= last_seen) {
        return;
    }

    /* mark as seen immediately so we ask at most once per crash, whether the user accepts or declines */
    settings->SetStringValue("last_seen_crash", newest_name);
    static_cast<void>(settings->Save());

    char prompt_text[512];
    SDL_snprintf(prompt_text, sizeof(prompt_text), _(df0b), newest_name.c_str());

    if (!OKCancelMenu_Menu(prompt_text)) {
        return;
    }

    std::filesystem::path folder;
    std::string error;
    const auto base = (ResourceManager_FilePathGamePref / "bugreports").lexically_normal();
    const int32_t number = BugReportFolder_Create(base, folder, error);

    if (number == 0) {
        SDL_Log("Crash bug report: %s", error.c_str());

        char err_text[512];
        SDL_snprintf(err_text, sizeof(err_text), _(de19), error.c_str());
        DialogMenu dialog(err_text, false);
        dialog.Run();

        return;
    }

    const std::string number_text = BugReportFolder_FormatNumber(number);
    std::string notes;

    std::filesystem::copy_file(newest_path, folder / newest_name, std::filesystem::copy_options::overwrite_existing, ec);

    if (ec) {
        notes += std::format("{} was not copied: {}\n", newest_name, ec.message());
        ec.clear();
    }

    for (const char* name : {"stdout.txt", "ai_log.txt", "ai_log.prev.txt", "settings.json"}) {
        BugReport_CopyLog(folder, name, notes);
    }

    /* read the opening summary lines of the crash report to show in the dialog */
    std::string crash_preview;
    {
        std::ifstream crash_in(newest_path);
        std::string line;
        int32_t lines_read = 0;

        while (lines_read < 12 && std::getline(crash_in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            crash_preview += line;
            crash_preview += '\n';
            ++lines_read;
        }
    }

    {
        std::ofstream info(folder / "info.txt", std::ios::binary | std::ios::trunc);
        const std::time_t now = std::time(nullptr);
        std::tm local_time{};

#ifdef _WIN32
        localtime_s(&local_time, &now);
#else
        localtime_r(&now, &local_time);
#endif
        char timestamp[32]{};
        std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", &local_time);

        info << std::format(
            "Bug report {} (from crash)\n"
            "Game version: {}\n"
            "Date and time: {}\n"
            "Crash file: {}\n"
            "{}"
            "\n{}\n",
            number_text, BugReport_GetVersionText(), timestamp, newest_name, notes, BugReportFolder_DescriptionLine);

        if (!info.good()) {
            error = (folder / "info.txt").string() + ": write error";
        }
    }

    SDL_Log("Crash bug report %s written to %s", number_text.c_str(), folder.string().c_str());

    if (error.empty()) {
        std::string summary;
        char header[1024];

        SDL_snprintf(header, sizeof(header), _(df0c), number_text.c_str(), folder.string().c_str(),
                     newest_name.c_str());
        summary = header;

        if (!crash_preview.empty()) {
            summary += "\n\n";
            summary += crash_preview;
        }

        DialogMenu dialog(summary.c_str(), false);
        dialog.Run();

    } else {
        char err_text[512];
        SDL_snprintf(err_text, sizeof(err_text), _(de19), error.c_str());
        DialogMenu dialog(err_text, false);
        dialog.Run();
    }
}
